// Only sdWipe() and the WiGLE upload's directory reads need Arduino File
// after the descriptor writer conversion. Both are outside this test;
// filesystem writes use real POSIX calls instead.
#pragma once
#include <stddef.h>
#include <stdint.h>
#define FILE_READ "r"
class File {
public:
    explicit operator bool() const { return false; }
    File openNextFile() { return {}; }
    const char* name() const { return ""; }
    bool isDirectory() const { return false; }
    size_t size() const { return 0; }
    int read(uint8_t*, size_t) { return -1; }
    void close() {}
};
struct SdWipeShim {
    File open(const char*, const char* = FILE_READ) { return {}; }
    bool remove(const char*) { return false; }
    bool exists(const char*) { return false; }
    bool mkdir(const char*) { return false; }
    bool rmdir(const char*) { return false; }
    bool rename(const char*, const char*) { return false; }
};
inline SdWipeShim SD;
