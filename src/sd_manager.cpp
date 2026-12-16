// SquachWatch-CYD — temporary Wi-Fi SD Card Manager (ZLX-ESP32-2 only).
// The card is already mounted by SdLog at /sd. Do not mount it again here.
#if defined(ZLX_ESP32_2)

#include "sd_manager.h"

#include <Arduino.h>
#include <WiFi.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <SD.h>
#include <esp_random.h>
#include <esp_err.h>
#include <Preferences.h>
#include <TFT_eSPI.h>
#if __has_include(<qrcode.h>)
#include <qrcode.h>       // Espressif QR encoder used by the Arduino-ESP32 core.
#else
// Some Arduino-as-component builds keep the QR component's include directory
// private to the core. The C5/IDF 5 build still links that component; mirror
// its small public ABI here when its header is not on this source's include path.
extern "C" {
typedef const uint8_t* esp_qrcode_handle_t;
typedef struct {
    void (*display_func)(esp_qrcode_handle_t qrcode);
    int max_qrcode_version;
    int qrcode_ecc_level;
} esp_qrcode_config_t;
enum { ESP_QRCODE_ECC_LOW, ESP_QRCODE_ECC_MED, ESP_QRCODE_ECC_QUART, ESP_QRCODE_ECC_HIGH };
esp_err_t esp_qrcode_generate(esp_qrcode_config_t* cfg, const char* text);
int esp_qrcode_get_size(esp_qrcode_handle_t qrcode);
bool esp_qrcode_get_module(esp_qrcode_handle_t qrcode, int x, int y);
}
#endif
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#include <esp_vfs_fat.h>

#include "detection.h"
#include "frame_push.h"

namespace {

static constexpr char UPLOAD_TMP[] = ".sdmgr-upload.tmp";
static constexpr char UPLOAD_TMP_PATH[] = "/sd/.sdmgr-upload.tmp";
static constexpr char SD_MANAGER_SSID[] = "SquachWatch-SD";
static constexpr char DEFAULT_PASSWORD[] = "FJZGNfTuZHFcjGs7VUFX759u"; // 24 chars; stable until regenerated.
static constexpr char PREF_NAMESPACE[] = "sdmgr";
static constexpr char PREF_PASSWORD_KEY[] = "password";
static constexpr uint8_t QR_MAX_VERSION = 4;
static constexpr size_t MAX_NAME = 63;
static constexpr uint32_t MAX_UPLOAD_BYTES = 64UL * 1024UL * 1024UL;
static constexpr uint8_t MAX_LIST_ITEMS = 100;

static WebServer s_server(80);
static DNSServer s_dnsServer;
static bool s_dnsStarted = false;
static DetectionEngine* s_engine = nullptr;
static bool s_active = false;
static bool s_pausedRadios = false;
static bool s_stopRequested = false;
static bool s_routesInstalled = false;
static char s_ssid[32] = {};
static char s_password[25] = {};
static char s_error[64] = "";
static char s_screenMessage[72] = "";
static uint8_t s_qrModules[192] = {}; // Plenty for the configured Version 4 (33x33) code.
static uint8_t s_qrSize = 0;
static bool s_qrReady = false;
static bool s_confirmRekey = false;
static uint32_t s_confirmRekeyAt = 0;

static int s_uploadFd = -1;
static bool s_uploadSeen = false;
static bool s_uploadOk = false;
static bool s_uploadFinished = false;
static uint32_t s_uploadBytes = 0;
static char s_uploadName[MAX_NAME + 1] = {};
static char s_uploadResult[80] = "No file received";

static const char PASSWORD_ALPHABET[] =
    "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";
static constexpr size_t PASSWORD_LENGTH = 24;

static void setScreenMessage(const char* message) {
    snprintf(s_screenMessage, sizeof(s_screenMessage), "%s", message ? message : "");
}

static bool validPassword(const String& value) {
    if (value.length() != PASSWORD_LENGTH) return false;
    for (size_t i = 0; i < value.length(); ++i) {
        if (!strchr(PASSWORD_ALPHABET, value[i])) return false;
    }
    return true;
}

static void loadPassword() {
    snprintf(s_password, sizeof(s_password), "%s", DEFAULT_PASSWORD);
    Preferences prefs;
    if (!prefs.begin(PREF_NAMESPACE, true)) return;
    const String stored = prefs.getString(PREF_PASSWORD_KEY, "");
    prefs.end();
    if (validPassword(stored)) {
        snprintf(s_password, sizeof(s_password), "%s", stored.c_str());
    }
}

static bool savePassword(const char* password) {
    Preferences prefs;
    if (!prefs.begin(PREF_NAMESPACE, false)) return false;
    const size_t written = prefs.putString(PREF_PASSWORD_KEY, password);
    prefs.end();
    return written > 0;
}

static void makePassword(char out[PASSWORD_LENGTH + 1]) {
    const uint32_t alphabetSize = (uint32_t)(sizeof(PASSWORD_ALPHABET) - 1);
    const uint64_t range = (uint64_t)1 << 32;
    const uint64_t limit = range - (range % alphabetSize);
    size_t i = 0;
    while (i < PASSWORD_LENGTH) {
        const uint32_t random = esp_random();
        if ((uint64_t)random >= limit) continue; // Avoid modulo bias.
        out[i++] = PASSWORD_ALPHABET[random % alphabetSize];
    }
    out[PASSWORD_LENGTH] = 0;
}

static void captureQr(esp_qrcode_handle_t qr) {
    const int size = esp_qrcode_get_size(qr);
    if (size <= 0 || size > 33) { s_qrSize = 0; return; }
    memset(s_qrModules, 0, sizeof(s_qrModules));
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            if (esp_qrcode_get_module(qr, x, y)) {
                const unsigned bit = (unsigned)y * (unsigned)size + (unsigned)x;
                s_qrModules[bit >> 3] |= (uint8_t)(1U << (bit & 7U));
            }
        }
    }
    s_qrSize = (uint8_t)size;
}

static bool makeWifiQr() {
    char payload[96];
    const int length = snprintf(payload, sizeof(payload),
                                "WIFI:T:WPA;S:%s;P:%s;;",
                                SD_MANAGER_SSID, s_password);
    if (length <= 0 || (size_t)length >= sizeof(payload)) return false;

    s_qrSize = 0;
    memset(s_qrModules, 0, sizeof(s_qrModules));
    esp_qrcode_config_t config = {};
    config.display_func = captureQr;
    config.max_qrcode_version = QR_MAX_VERSION;
    config.qrcode_ecc_level = ESP_QRCODE_ECC_LOW;
    return esp_qrcode_generate(&config, payload) == ESP_OK && s_qrSize != 0;
}

static bool startAccessPoint(const char* password) {
    if (!WiFi.mode(WIFI_AP)) return false;
    const IPAddress apIp(192, 168, 4, 1);
    const IPAddress mask(255, 255, 255, 0);
    if (!WiFi.softAPConfig(apIp, apIp, mask) ||
        !WiFi.softAP(SD_MANAGER_SSID, password, 1, false, 1)) return false;

    // Resolve every hostname to the manager so phones can detect the captive
    // network and offer their built-in sign-in page.
    if (!s_dnsStarted) {
        s_dnsStarted = s_dnsServer.start(53, "*", apIp);
        if (!s_dnsStarted) Serial.println("[sdmgr] captive DNS could not start");
    }
    return true;
}

static bool safeName(const String& name) {
    if (!name.length() || name.length() > MAX_NAME || name[0] == '.' ||
        name[0] == ' ' || name[name.length() - 1] == ' ') return false;
    if (name == "." || name == "..") return false;
    for (size_t i = 0; i < name.length(); ++i) {
        const char c = name[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == ' ')) return false;
    }
    return true;
}

static bool reservedLog(const String& name) {
    return name.startsWith("squachwatch-");
}

static String basenameOnly(String name) {
    name.replace('\\', '/');
    const int slash = name.lastIndexOf('/');
    if (slash >= 0) name = name.substring(slash + 1);
    return name;
}

static void sendJsonError(int status, const char* message) {
    String body = F("{\"ok\":false,\"error\":\"");
    body += message ? message : "Request failed";
    body += F("\"}");
    s_server.send(status, "application/json", body);
}

static void installRoutes();
static void cleanupUploadTemp();

static const char PAGE[] PROGMEM = R"HTML(
<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>SquachWatch SD Card</title>
<style>
:root{color-scheme:dark;font-family:system-ui,sans-serif;background:#101820;color:#eef4f7}
body{max-width:760px;margin:0 auto;padding:20px}
h1{font-size:1.45rem;margin:0 0 6px}p,.muted{color:#aab8c2}
.panel{background:#1b2933;border:1px solid #354754;border-radius:12px;padding:14px;margin:14px 0}
button,.file{font:inherit;border:0;border-radius:8px;padding:9px 12px;background:#2c8490;color:white;cursor:pointer}
button.danger{background:#934c4c}button:disabled{opacity:.35;cursor:not-allowed}
input{max-width:100%}table{width:100%;border-collapse:collapse}td{padding:10px 5px;border-bottom:1px solid #354754;vertical-align:middle}
td.size{white-space:nowrap;text-align:right;color:#aab8c2}td.actions{white-space:nowrap;text-align:right}
td.actions button{margin:2px 0 2px 5px;padding:7px 9px}.name{overflow-wrap:anywhere}
#status{min-height:1.5em;color:#a9dce0}.rowhead{display:flex;justify-content:space-between;align-items:center;gap:12px}
small{color:#aab8c2}.locked{font-size:.8rem;color:#c5b88a}
@media(max-width:520px){body{padding:12px}td{font-size:.9rem}td.size{font-size:.8rem}td.actions button{padding:6px}}
</style></head><body>
<h1>SquachWatch SD Card</h1>
<p>Manage files on the ZLX microSD card. Detection scanning is paused while this page is active.</p>
<div class="panel"><b>SD card capacity</b><p id="capacity" class="muted">Reading card capacity…</p></div>
<div class="panel"><div class="rowhead"><b>Files on card</b><button id="refresh">Refresh</button></div>
<div style="overflow-x:auto"><table><tbody id="files"><tr><td>Loading…</td></tr></tbody></table></div></div>
<div class="panel"><b>Upload a file</b><p><input id="pick" type="file" accept="*/*"></p>
<button id="upload">Upload</button> <small>Any file type is accepted. Maximum 64 MB per file. Existing files are never overwritten. If your phone only offers Photos, open this page in your regular browser instead of the Wi-Fi sign-in pop-up.</small></div>
<div class="panel"><div class="rowhead"><div><b>Finish session</b><br><small>Stop the access point and resume scanning.</small></div><button id="stop" class="danger">Stop manager</button></div></div>
<p id="status" role="status"></p>
<script>
const $=id=>document.getElementById(id);const status=s=>{$('status').textContent=s};
function sizeText(n){if(n<1024)return n+' B';if(n<1048576)return (n/1024).toFixed(1)+' KB';if(n<1073741824)return (n/1048576).toFixed(2)+' MB';return (n/1073741824).toFixed(2)+' GB'}
async function request(url,opts){const r=await fetch(url,opts);let j={};try{j=await r.json()}catch(e){}if(!r.ok||j.ok===false)throw Error(j.error||('HTTP '+r.status));return j}
async function load(){const body=$('files');body.replaceChildren();try{const data=await request('/api/files');if(data.capacity){const c=data.capacity;$('capacity').textContent='Total: '+sizeText(c.total)+'  ·  Used: '+sizeText(c.used)+'  ·  Free: '+sizeText(c.free)}else{$('capacity').textContent='Capacity information is unavailable.'}if(!data.files.length){const tr=document.createElement('tr'),td=document.createElement('td');td.textContent='No files in the card root.';tr.append(td);body.append(tr);return}
for(const f of data.files){const tr=document.createElement('tr'),name=document.createElement('td'),size=document.createElement('td'),actions=document.createElement('td');name.className='name';name.textContent=f.name+(f.locked?'  (firmware log)':'');size.className='size';size.textContent=sizeText(f.size);actions.className='actions';
const dl=document.createElement('button');dl.textContent='Download';dl.onclick=()=>location.href='/download?name='+encodeURIComponent(f.name);actions.append(dl);
if(!f.locked){const rn=document.createElement('button');rn.textContent='Rename';rn.onclick=async()=>{const v=prompt('New filename',f.name);if(!v||v===f.name)return;try{await request('/api/rename?old='+encodeURIComponent(f.name)+'&new='+encodeURIComponent(v),{method:'POST'});status('Renamed '+f.name);load()}catch(e){status(e.message)}};actions.append(rn);
const del=document.createElement('button');del.textContent='Delete';del.className='danger';del.onclick=async()=>{if(!confirm('Delete '+f.name+'?'))return;try{await request('/api/delete?name='+encodeURIComponent(f.name),{method:'POST'});status('Deleted '+f.name);load()}catch(e){status(e.message)}};actions.append(del)}
tr.append(name,size,actions);body.append(tr)}
}catch(e){body.textContent='Could not read the card: '+e.message}}
$('refresh').onclick=load;
$('upload').onclick=async()=>{const f=$('pick').files[0];if(!f){status('Choose a file first.');return}if(f.size>64*1024*1024){status('File exceeds the 64 MB limit.');return}const fd=new FormData();fd.append('file',f,f.name);status('Uploading '+f.name+'…');$('upload').disabled=true;try{const r=await request('/api/upload',{method:'POST',body:fd});status(r.message||'Upload complete.');$('pick').value='';await load()}catch(e){status(e.message)}finally{$('upload').disabled=false}};
$('stop').onclick=async()=>{if(!confirm('Stop the SD manager and resume detection scanning?'))return;try{await request('/api/stop',{method:'POST'});status('Manager stopped. You can disconnect from the Wi-Fi network.')}catch(e){status(e.message)}};
load();
</script></body></html>
)HTML";

static void cleanupUploadTemp() {
    FramePush::busLock();
    if (s_uploadFd >= 0) {
        ::close(s_uploadFd);
        s_uploadFd = -1;
    }
    // Use the mounted FAT VFS path, just like download, delete and rename.
    (void)::unlink(UPLOAD_TMP_PATH);
    FramePush::busUnlock();
}

static void handleRoot() {
    s_server.send_P(200, PSTR("text/html; charset=utf-8"), PAGE);
}

static void handleCaptivePortal() {
    s_server.sendHeader("Location", "http://192.168.4.1/", true);
    s_server.send(302, "text/plain", "Opening SquachWatch SD Card Manager…");
}

static void handleFiles() {
    String json;
    json.reserve(2600);
    json = F("{\"ok\":true,");
    bool comma = false;
    uint8_t count = 0;
    bool truncated = false;

    FramePush::busLock();
    uint64_t totalBytes = 0;
    uint64_t freeBytes = 0;
    if (esp_vfs_fat_info("/sd", &totalBytes, &freeBytes) == ESP_OK) {
        const uint64_t usedBytes = totalBytes >= freeBytes ? totalBytes - freeBytes : 0;
        char capacityJson[144];
        snprintf(capacityJson, sizeof(capacityJson),
                 "\"capacity\":{\"total\":%llu,\"used\":%llu,\"free\":%llu},",
                 (unsigned long long)totalBytes,
                 (unsigned long long)usedBytes,
                 (unsigned long long)freeBytes);
        json += capacityJson;
    } else {
        json += F("\"capacity\":null,");
    }
    json += F("\"files\":[");

    File root = SD.open("/");
    if (!root || !root.isDirectory()) {
        if (root) root.close();
        FramePush::busUnlock();
        sendJsonError(500, "Could not open SD root");
        return;
    }

    File f = root.openNextFile();
    while (f) {
        if (!f.isDirectory()) {
            const char* raw = f.name();
            const char* base = raw ? strrchr(raw, '/') : nullptr;
            base = base ? base + 1 : raw;
            String name = base ? String(base) : String();
            if (safeName(name) && name != UPLOAD_TMP) {
                if (count >= MAX_LIST_ITEMS) {
                    truncated = true;
                    f.close();
                    break;
                }
                const uint32_t size = (uint32_t)f.size();
                if (comma) json += ',';
                json += F("{\"name\":\"");
                json += name;  // safeName restricts this to JSON-safe ASCII.
                json += F("\",\"size\":");
                json += String(size);
                json += F(",\"locked\":");
                json += reservedLog(name) ? F("true}") : F("false}");
                comma = true;
                ++count;
            }
        }
        f.close();
        f = root.openNextFile();
    }
    root.close();
    FramePush::busUnlock();

    json += F("],\"truncated\":");
    json += truncated ? F("true}") : F("false}");
    s_server.send(200, "application/json", json);
}

static void handleDownload() {
    const String name = s_server.arg("name");
    if (!safeName(name)) {
        sendJsonError(400, "Invalid filename");
        return;
    }

    // SD is mounted at /sd. Use the same explicit VFS path as sd_log.cpp
    // rather than reopening the basename through the Arduino SD wrapper.
    char path[MAX_NAME + 5];
    snprintf(path, sizeof(path), "/sd/%s", name.c_str());

    struct stat st;
    int fd = -1;
    FramePush::busLock();
    fd = ::open(path, O_RDONLY);
    const bool regularFile = fd >= 0 && ::fstat(fd, &st) == 0 && S_ISREG(st.st_mode);
    FramePush::busUnlock();

    if (!regularFile) {
        if (fd >= 0) {
            FramePush::busLock();
            ::close(fd);
            FramePush::busUnlock();
        }
        sendJsonError(404, "File not found");
        return;
    }

    const size_t fileSize = (size_t)st.st_size;
    s_server.setContentLength(fileSize);
    s_server.sendHeader("Content-Disposition", String("attachment; filename=\"") + name + "\"");
    s_server.send(200, "application/octet-stream", "");
    s_server.setContentLength(CONTENT_LENGTH_NOT_SET);

    uint8_t buffer[1024];
    size_t remaining = fileSize;
    while (remaining && s_server.client().connected()) {
        FramePush::busLock();
        const size_t want = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
        const ssize_t got = ::read(fd, buffer, want);
        FramePush::busUnlock();
        if (got <= 0) break;

        size_t sent = 0;
        while (sent < (size_t)got && s_server.client().connected()) {
            const size_t wrote = s_server.client().write(buffer + sent, (size_t)got - sent);
            if (!wrote) break;
            sent += wrote;
        }
        if (sent != (size_t)got) break;
        remaining -= (size_t)got;
        delay(0);
    }
    FramePush::busLock();
    ::close(fd);
    FramePush::busUnlock();
}

static void handleDelete() {
    const String name = s_server.arg("name");
    if (!safeName(name)) { sendJsonError(400, "Invalid filename"); return; }
    if (reservedLog(name)) { sendJsonError(403, "Firmware log files are download-only"); return; }

    char path[MAX_NAME + 5];
    snprintf(path, sizeof(path), "/sd/%s", name.c_str());
    struct stat st;
    int result = -1;
    int savedErrno = 0;
    FramePush::busLock();
    if (::stat(path, &st) == 0) {
        if (S_ISREG(st.st_mode)) {
            result = ::unlink(path);
            savedErrno = result == 0 ? 0 : errno;
        } else {
            savedErrno = EISDIR;
        }
    } else {
        savedErrno = errno;
    }
    FramePush::busUnlock();

    if (result != 0) {
        Serial.printf("[sdmgr] delete failed for %s (errno=%d)\n", path, savedErrno);
        if (savedErrno == ENOENT) sendJsonError(404, "File not found");
        else sendJsonError(500, "Delete failed (not a regular file or SD error)");
        return;
    }
    s_server.send(200, "application/json", F("{\"ok\":true}"));
}

static void handleRename() {
    const String oldName = s_server.arg("old");
    const String newName = s_server.arg("new");
    if (!safeName(oldName) || !safeName(newName)) { sendJsonError(400, "Invalid filename"); return; }
    if (reservedLog(oldName) || reservedLog(newName)) { sendJsonError(403, "Firmware log files are download-only"); return; }
    if (oldName == newName) { s_server.send(200, "application/json", F("{\"ok\":true}")); return; }

    char oldPath[MAX_NAME + 5];
    char newPath[MAX_NAME + 5];
    snprintf(oldPath, sizeof(oldPath), "/sd/%s", oldName.c_str());
    snprintf(newPath, sizeof(newPath), "/sd/%s", newName.c_str());
    struct stat st;
    bool sourceExists = false;
    bool targetExists = false;
    int result = -1;
    FramePush::busLock();
    sourceExists = (::stat(oldPath, &st) == 0) && S_ISREG(st.st_mode);
    targetExists = (::stat(newPath, &st) == 0);
    if (sourceExists && !targetExists) result = ::rename(oldPath, newPath);
    FramePush::busUnlock();

    if (!sourceExists) { sendJsonError(404, "Source file not found"); return; }
    if (targetExists) { sendJsonError(409, "A file with that name already exists"); return; }
    if (result != 0) { sendJsonError(500, "Rename failed"); return; }
    s_server.send(200, "application/json", F("{\"ok\":true}"));
}

static void handleUploadData() {
    HTTPUpload& upload = s_server.upload();

    if (upload.status == UPLOAD_FILE_START) {
        cleanupUploadTemp();
        s_uploadSeen = true;
        s_uploadOk = false;
        s_uploadFinished = false;
        s_uploadBytes = 0;
        s_uploadName[0] = 0;
        strncpy(s_uploadResult, "Upload rejected", sizeof(s_uploadResult) - 1);
        s_uploadResult[sizeof(s_uploadResult) - 1] = 0;

        const String name = basenameOnly(String(upload.filename));
        if (!safeName(name)) {
            strncpy(s_uploadResult, "Invalid filename", sizeof(s_uploadResult) - 1);
            return;
        }
        if (reservedLog(name)) {
            strncpy(s_uploadResult, "Firmware log filenames are reserved", sizeof(s_uploadResult) - 1);
            return;
        }

        strncpy(s_uploadName, name.c_str(), sizeof(s_uploadName) - 1);
        s_uploadName[sizeof(s_uploadName) - 1] = 0;

        char targetPath[MAX_NAME + 5];
        snprintf(targetPath, sizeof(targetPath), "/sd/%s", s_uploadName);
        struct stat st;
        int openError = 0;
        FramePush::busLock();
        const bool exists = (::stat(targetPath, &st) == 0);
        if (!exists) {
            s_uploadFd = ::open(UPLOAD_TMP_PATH, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (s_uploadFd < 0) openError = errno;
        }
        FramePush::busUnlock();

        if (exists) {
            strncpy(s_uploadResult, "File already exists; choose another name", sizeof(s_uploadResult) - 1);
            return;
        }
        if (s_uploadFd < 0) {
            Serial.printf("[sdmgr] upload temp open failed (errno=%d)\n", openError);
            strncpy(s_uploadResult, "Could not create temporary file on SD card", sizeof(s_uploadResult) - 1);
            return;
        }

        s_uploadOk = true;
        strncpy(s_uploadResult, "Receiving file", sizeof(s_uploadResult) - 1);
    }
    else if (upload.status == UPLOAD_FILE_WRITE) {
        if (s_uploadOk && s_uploadFd >= 0) {
            if (upload.currentSize > MAX_UPLOAD_BYTES - s_uploadBytes) {
                s_uploadOk = false;
                strncpy(s_uploadResult, "Upload exceeds the 64 MB limit", sizeof(s_uploadResult) - 1);
                cleanupUploadTemp();
                return;
            }

            size_t written = 0;
            FramePush::busLock();
            while (written < upload.currentSize) {
                const ssize_t n = ::write(s_uploadFd, upload.buf + written,
                                          upload.currentSize - written);
                if (n < 0 && errno == EINTR) continue;
                if (n <= 0) {
                    if (n == 0) errno = EIO;
                    break;
                }
                written += (size_t)n;
            }
            const int writeError = (written == upload.currentSize) ? 0 : errno;
            FramePush::busUnlock();

            if (written != upload.currentSize) {
                Serial.printf("[sdmgr] SD upload write failed after %lu bytes (errno=%d)\n",
                              (unsigned long)s_uploadBytes, writeError);
                s_uploadOk = false;
                strncpy(s_uploadResult, "SD write failed; temporary file discarded", sizeof(s_uploadResult) - 1);
                cleanupUploadTemp();
            } else {
                s_uploadBytes += (uint32_t)written;
            }
        }
    }
    else if (upload.status == UPLOAD_FILE_END) {
        int closeError = 0;
        if (s_uploadFd >= 0) {
            FramePush::busLock();
            if (::fsync(s_uploadFd) != 0) closeError = errno;
            if (::close(s_uploadFd) != 0 && closeError == 0) closeError = errno;
            s_uploadFd = -1;
            FramePush::busUnlock();
        }

        if (s_uploadOk && closeError == 0 && s_uploadBytes == upload.totalSize) {
            char targetPath[MAX_NAME + 5];
            snprintf(targetPath, sizeof(targetPath), "/sd/%s", s_uploadName);
            struct stat st;
            bool targetExists = false;
            int renameResult = -1;
            int renameError = 0;
            FramePush::busLock();
            targetExists = (::stat(targetPath, &st) == 0);
            if (!targetExists) {
                renameResult = ::rename(UPLOAD_TMP_PATH, targetPath);
                if (renameResult != 0) renameError = errno;
            }
            if (targetExists || renameResult != 0) (void)::unlink(UPLOAD_TMP_PATH);
            FramePush::busUnlock();

            s_uploadOk = !targetExists && renameResult == 0;
            if (targetExists) {
                strncpy(s_uploadResult, "File already exists; choose another name", sizeof(s_uploadResult) - 1);
            } else if (s_uploadOk) {
                strncpy(s_uploadResult, "Upload complete", sizeof(s_uploadResult) - 1);
            } else {
                Serial.printf("[sdmgr] upload commit failed (errno=%d)\n", renameError);
                strncpy(s_uploadResult, "Could not commit uploaded file to SD card", sizeof(s_uploadResult) - 1);
            }
        } else {
            cleanupUploadTemp();
            if (closeError != 0) {
                Serial.printf("[sdmgr] upload close/sync failed (errno=%d)\n", closeError);
                strncpy(s_uploadResult, "Could not finish writing to SD card", sizeof(s_uploadResult) - 1);
            } else if (s_uploadOk) {
                strncpy(s_uploadResult, "Upload size mismatch; temporary file discarded", sizeof(s_uploadResult) - 1);
            }
            s_uploadOk = false;
        }
        s_uploadFinished = true;
    }
    else if (upload.status == UPLOAD_FILE_ABORTED) {
        cleanupUploadTemp();
        s_uploadOk = false;
        s_uploadFinished = true;
        strncpy(s_uploadResult, "Upload aborted; temporary file discarded", sizeof(s_uploadResult) - 1);
    }
}

static void handleUploadDone() {
    if (!s_uploadSeen || !s_uploadFinished || !s_uploadOk) {
        const char* msg = s_uploadSeen ? s_uploadResult : "No upload was received";
        String body = F("{\"ok\":false,\"error\":\"");
        body += msg;
        body += F("\"}");
        s_server.send(400, "application/json", body);
    } else {
        String body = F("{\"ok\":true,\"message\":\"");
        body += s_uploadResult;
        body += F("\"}");
        s_server.send(200, "application/json", body);
    }
    s_uploadSeen = false;
    s_uploadFinished = false;
}

static void handleStop() {
    s_server.send(200, "application/json", F("{\"ok\":true,\"message\":\"Manager stopping\"}"));
    s_stopRequested = true;
}

static void installRoutes() {
    if (s_routesInstalled) return;
    s_server.on("/", HTTP_GET, handleRoot);
    s_server.on("/api/files", HTTP_GET, handleFiles);
    s_server.on("/download", HTTP_GET, handleDownload);
    s_server.on("/api/delete", HTTP_POST, handleDelete);
    s_server.on("/api/rename", HTTP_POST, handleRename);
    s_server.on("/api/upload", HTTP_POST, handleUploadDone, handleUploadData);
    s_server.on("/api/stop", HTTP_POST, handleStop);
    // Captive-network probes (Android/iOS/Windows) request paths which are not
    // part of our API. Redirect those requests to the local manager page.
    s_server.onNotFound([]() {
        if (s_server.uri().startsWith("/api/")) sendJsonError(404, "Not found");
        else handleCaptivePortal();
    });
    s_routesInstalled = true;
}


} // namespace

namespace SdManager {

bool start(DetectionEngine& engine) {
    if (s_active) return true;
    s_error[0] = 0;
    if (!engine.sd().ready()) {
        strncpy(s_error, "SD card is not mounted", sizeof(s_error) - 1);
        return false;
    }

    // Keep the Wi-Fi driver running while putting the detector in REST mode.
    // The ZLX C5 boot path configures the driver's low-heap buffers itself;
    // stopping it here and restarting through Arduino WiFi would bypass that
    // configuration. The optional second argument is added in detection.cpp.
    if (!engine.restRadios(true, false)) {
        strncpy(s_error, "Radio busy: finish the current scan/update first", sizeof(s_error) - 1);
        return false;
    }
    s_engine = &engine;
    s_pausedRadios = true;
    s_stopRequested = false;
    s_confirmRekey = false;

    snprintf(s_ssid, sizeof(s_ssid), "%s", SD_MANAGER_SSID);
    loadPassword();
    installRoutes();

    if (!startAccessPoint(s_password)) {
        strncpy(s_error, "Could not start the Wi-Fi access point", sizeof(s_error) - 1);
        stop();
        return false;
    }

    // Remove an interrupted upload from an earlier power loss/session.
    cleanupUploadTemp();
    s_server.begin();
    s_active = true;
    s_qrReady = makeWifiQr();
    setScreenMessage(s_qrReady ? "SCAN QR; OPEN URL"
                               : "QR FAILED; USE PW");
    Serial.printf("[sdmgr] AP %s; open http://192.168.4.1\n", s_ssid);
    return true;
}

void stop() {
    if (s_active) s_server.stop();
    if (s_dnsStarted) s_dnsServer.stop();
    s_dnsStarted = false;
    s_active = false;
    s_stopRequested = false;
    cleanupUploadTemp();
    WiFi.softAPdisconnect(false);  // keep driver alive for the detector's return to STA mode
    WiFi.mode(WIFI_STA);

    if (s_pausedRadios && s_engine) s_engine->wakeRadios();
    s_pausedRadios = false;
    s_engine = nullptr;
    s_ssid[0] = 0;
    s_password[0] = 0;
    s_qrSize = 0;
    s_qrReady = false;
    s_screenMessage[0] = 0;
    s_confirmRekey = false;
}

void tick() {
    if (!s_active) return;
    if (s_dnsStarted) s_dnsServer.processNextRequest();
    s_server.handleClient();
    if (s_confirmRekey && (uint32_t)(millis() - s_confirmRekeyAt) > 6000) {
        s_confirmRekey = false;
        setScreenMessage(s_qrReady ? "SCAN QR; OPEN URL"
                                   : "QR FAILED; USE PW");
    }
    if (s_stopRequested) stop();
}

static bool regeneratePassword() {
    if (!s_active) return false;

    char oldPassword[PASSWORD_LENGTH + 1];
    char newPassword[PASSWORD_LENGTH + 1];
    snprintf(oldPassword, sizeof(oldPassword), "%s", s_password);
    makePassword(newPassword);

    // Existing phone connections are expected to drop here. The server is
    // restarted only after the new AP is working and the new password is
    // safely committed to NVS. On failure, bring the old AP back unchanged.
    s_server.stop();
    if (s_dnsStarted) {
        s_dnsServer.stop();
        s_dnsStarted = false;
    }
    WiFi.softAPdisconnect(false);
    delay(100);

    const bool apStarted = startAccessPoint(newPassword);
    const bool saved = apStarted && savePassword(newPassword);
    if (!saved) {
        if (s_dnsStarted) {
            s_dnsServer.stop();
            s_dnsStarted = false;
        }
        WiFi.softAPdisconnect(false);
        delay(100);
        if (startAccessPoint(oldPassword)) {
            s_server.begin();
            setScreenMessage(apStarted ? "SAVE FAIL; OLD PW OK"
                                       : "AP FAIL; OLD PW OK");
            return false;
        }
        strncpy(s_error, "Could not restore the SD manager access point", sizeof(s_error) - 1);
        stop();
        return false;
    }

    snprintf(s_password, sizeof(s_password), "%s", newPassword);
    s_qrReady = makeWifiQr();
    s_server.begin();
    setScreenMessage(s_qrReady ? "NEW PW; RE-SCAN QR"
                               : "NEW PW; QR FAILED");
    Serial.println("[sdmgr] password regenerated; reconnect using the displayed QR");
    return true;
}

// Redraw the full manager screen on every call. The ESP32-C5 asynchronous
// frame pusher swaps between two frame buffers while AppState remains SETTINGS.
// A dirty-only draw updates just one buffer, exposing the previous Settings
// page from the other buffer on alternating frames.
void drawScreen(TFT_eSPI& t) {
    const int w = t.width();
    const int h = t.height();
    t.fillScreen(TFT_BLACK);
    t.setTextDatum(TL_DATUM);
    t.setTextColor(TFT_WHITE, TFT_BLACK);
    t.drawString("SD CARD MANAGER", 10, 7, 2);
    t.drawFastHLine(10, 28, w - 20, TFT_DARKCYAN);

    // Landscape has room for a larger, easier-to-scan code; the password is
    // split into two lines beside it. Portrait keeps the compact single-column
    // layout so the address and controls remain visible below the QR.
    const int scale = (w >= h) ? 4 : 3;
    const int quiet = 4;
    const int qrPixels = ((int)s_qrSize + quiet * 2) * scale;
    int qrX = 0;
    int qrY = 0;
    if (w >= h) {
        qrX = 8;
        qrY = 32;
    } else {
        qrX = (w - qrPixels) / 2;
        qrY = 36;
    }

    if (s_qrReady && s_qrSize) {
        // Four white modules of quiet zone on every edge are required for
        // phone cameras to find the QR reliably.
        t.fillRect(qrX, qrY, qrPixels, qrPixels, TFT_WHITE);
        for (int y = 0; y < s_qrSize; ++y) {
            for (int x = 0; x < s_qrSize; ++x) {
                const unsigned bit = (unsigned)y * s_qrSize + (unsigned)x;
                if (s_qrModules[bit >> 3] & (uint8_t)(1U << (bit & 7U))) {
                    t.fillRect(qrX + (x + quiet) * scale,
                               qrY + (y + quiet) * scale, scale, scale, TFT_BLACK);
                }
            }
        }
        t.drawRect(qrX, qrY, qrPixels, qrPixels, TFT_WHITE);
    } else {
        t.setTextColor(TFT_RED, TFT_BLACK);
        if (w >= h) t.drawString("QR unavailable", 12, 72, 1);
        else t.drawCentreString("QR CODE UNAVAILABLE", w / 2, 88, 1);
        t.setTextColor(TFT_WHITE, TFT_BLACK);
    }

    if (w >= h) {
        const int tx = qrX + qrPixels + 10;
        t.drawString("NETWORK", tx, 52, 1);
        t.drawString(s_ssid, tx, 66, 1);
        t.drawString("PASSWORD", tx, 91, 1);
        char passLine1[13], passLine2[13];
        memcpy(passLine1, s_password, 12);
        memcpy(passLine2, s_password + 12, 12);
        passLine1[12] = 0;
        passLine2[12] = 0;
        t.drawString(passLine1, tx, 105, 1);
        t.drawString(passLine2, tx, 117, 1);
        t.drawString("OPEN IN BROWSER", tx, 143, 1);
        t.drawString("http://192.168.4.1", tx, 157, 1);
        t.setTextColor(TFT_CYAN, TFT_BLACK);
        t.drawString(s_screenMessage, tx, 176, 1);
    } else {
        const int infoY = qrY + qrPixels + 5;
        t.setTextDatum(MC_DATUM);
        t.drawString(String("NETWORK: ") + s_ssid, w / 2, infoY, 1);
        t.drawString(String("PASSWORD: ") + s_password, w / 2, infoY + 16, 1);
        t.drawString("OPEN IN BROWSER", w / 2, infoY + 34, 1);
        t.setTextColor(TFT_CYAN, TFT_BLACK);
        t.drawString("http://192.168.4.1", w / 2, infoY + 49, 2);
        t.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        t.drawString(s_screenMessage, w / 2, h - 63, 1);
    }

    const int buttonY = h - 42;
    const int buttonH = 32;
    const int margin = 10;
    const int buttonW = (w - margin * 3) / 2;
    t.fillRoundRect(margin, buttonY, buttonW, buttonH, 5, TFT_DARKCYAN);
    t.drawRoundRect(margin, buttonY, buttonW, buttonH, 5, TFT_CYAN);
    t.fillRoundRect(margin * 2 + buttonW, buttonY, buttonW, buttonH, 5, TFT_MAROON);
    t.drawRoundRect(margin * 2 + buttonW, buttonY, buttonW, buttonH, 5, TFT_RED);
    t.setTextDatum(MC_DATUM);
    t.setTextColor(TFT_WHITE, TFT_DARKCYAN);
    t.drawString(s_confirmRekey ? "CONFIRM NEW PW" : "NEW PASSWORD",
                 margin + buttonW / 2, buttonY + buttonH / 2, 1);
    t.setTextColor(TFT_WHITE, TFT_MAROON);
    t.drawString("STOP / BACK", margin * 2 + buttonW + buttonW / 2,
                 buttonY + buttonH / 2, 1);
    t.setTextDatum(TL_DATUM);
}

bool handleTouch(int x, int y, int screenW, int screenH) {
    const int buttonY = screenH - 42;
    const int buttonH = 32;
    const int margin = 10;
    const int buttonW = (screenW - margin * 3) / 2;
    if (y < buttonY || y >= buttonY + buttonH || x < margin || x >= screenW - margin)
        return false;
    if (x < margin * 2 + buttonW) {
        if (!s_confirmRekey || (uint32_t)(millis() - s_confirmRekeyAt) > 6000) {
            s_confirmRekey = true;
            s_confirmRekeyAt = millis();
            setScreenMessage("TAP AGAIN TO CONFIRM");
        } else {
            s_confirmRekey = false;
            regeneratePassword();
        }
    } else {
        s_confirmRekey = false;
        stop();
    }
    return true;
}

bool active() { return s_active; }
const char* ssid() { return s_ssid; }
const char* password() { return s_password; }
const char* error() { return s_error[0] ? s_error : "Unable to start SD manager"; }

} // namespace SdManager

#endif  // ZLX_ESP32_2
