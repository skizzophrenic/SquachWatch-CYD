"""Copy SquachWatch Theater files onto a board's SD card over the USB cable.

The board's console takes THEATER PUT (include/art_packs.h): the file goes in
256-byte blocks, each answered "[pk]", into /theater/ on the card.

usage: python -I put_reel.py COMx [--bumpers] FILE [FILE ...]   (names: a-z 0-9 _ -, .sqr or .txt)
  --bumpers: into the theater folder's bumpers/ (NEWSROOM plays them between segments)
"""
import re, os, sys, time, zlib
import serial

def wait_for(s, marks, timeout):
    buf = b''; t = time.time()
    while time.time() - t < timeout:
        buf += s.read(s.in_waiting or 1)
        for m in marks:
            if m.encode() in buf:
                i = buf.index(m.encode())
                if b'\n' not in buf[i:]: continue   # the rest of its line is still coming
                rest = buf[i:].split(b'\n', 1)[0]
                return m, rest.decode('utf-8', 'replace')
    return None, buf[-200:].decode('utf-8', 'replace')

port, files = sys.argv[1], sys.argv[2:]
prefix = ''
if files and files[0] == '--bumpers': prefix, files = 'bumpers/', files[1:]
s = serial.Serial()   # opened with DTR/RTS low, so opening the port does not restart the board
s.port = port; s.baudrate = 2000000; s.timeout = 0.05
s.dtr = False; s.rts = False
s.open()
time.sleep(0.3); s.reset_input_buffer()
# The console answers THEATER LS once it is up (a board that just restarted takes a few seconds).
for tries in range(30):
    s.write(b'THEATER LS\n')
    m, why = wait_for(s, ['[theater] ls end'], 1.5)
    if m: break
else:
    sys.exit('the board did not answer THEATER LS (is it locked, or another program on the port?)')
time.sleep(1.0); s.reset_input_buffer()   # any second answer from a repeated LS
PA = re.compile(rb'\[pa (\d+)\]\n')
def put(name, data):
    """One try: None when it arrived, else why not (and whether a retry may help)."""
    crc = zlib.crc32(data) & 0xFFFFFFFF
    s.reset_input_buffer()
    s.write(f'THEATER PUT {name} {len(data)} {crc:08x} FAST\n'.encode())
    m, why = wait_for(s, ['[theater] put ready', '[theater] put failed'], 10)
    if m != '[theater] put ready': return why
    try: ahead = max(1, int(why.split('put ready', 1)[1].split()[0]))
    except (IndexError, ValueError): ahead = 2
    print(f'{name}: {ahead} blocks ahead', flush=True)
    time.sleep(0.2)   # the board is into its receive loop before the first block
    # Two blocks in flight: the board's receive buffer (256 bytes + the UART's
    # 128) holds the next block while it writes this one, so nothing is lost,
    # and the wait for each "[pk]" overlaps the next block on the wire.
    t0 = time.time(); last = 0
    offs = list(range(0, len(data), 256))
    sent = acked = 0; buf = b''
    # Every block the window allows goes in ONE write: Windows takes a
    # millisecond or two per write call, which held 256-byte writes to
    # ~128 KB/s whatever the board could do.
    while acked < len(offs):
        if sent < len(offs) and sent - acked < ahead:
            k = min(ahead - (sent - acked), len(offs) - sent)
            if k >= 16 or sent + k == len(offs) or sent == acked:
                s.write(data[offs[sent]:offs[sent] + 256 * k]); sent += k
        t = time.time()
        while b'[pk]\n' not in buf and not PA.search(buf):
            buf += s.read(s.in_waiting or 1)
            if b'put failed' in buf:
                time.sleep(0.3); buf += s.read(s.in_waiting or 0)
                st = buf[buf.index(b'put stats'):].split(b'\n')[0].decode('utf-8', 'replace') + ' | ' if b'put stats' in buf else ''
                return 'stopped: ' + st + buf[buf.index(b'put failed'):].split(b'\n')[0].decode('utf-8', 'replace')
            if time.time() - t > 8: return f'stopped at {offs[acked]}: no answer'
        pa = PA.findall(buf)
        if pa: acked = max(acked, max(int(x) for x in pa)); buf = buf[buf.rindex(b']\n') + 2:]   # a running total
        else: n = buf.count(b'[pk]\n'); buf = buf[buf.rindex(b'[pk]\n') + 5:]; acked += n
        if time.time() - last > 5:
            last = time.time(); done = acked * 256; rate = done / max(time.time() - t0, 0.001)
            print(f'{name}: {100 * done // len(data)}%  {rate / 1024:.0f} KB/s  about {(len(data) - done) / rate / 60:.0f} min left', flush=True)
    m, why = wait_for(s, ['[theater] put done', '[theater] put failed'], 30)
    if m != '[theater] put done': return why
    print(why, flush=True)
    return None

for path in files:
    name = prefix + os.path.basename(path)
    data = open(path, 'rb').read()
    for attempt in range(3):
        why = put(name, data)
        if why is None: break
        print(f'{name}: try {attempt + 1} failed: {why}', flush=True)
        time.sleep(6)   # past the board's own 4-second give-up
    else:
        sys.exit(f'{name}: gave up')

# The board may have lent its screen memory for the copy: THEATER END gives
# it back (with a restart when that is the only way).
s.reset_input_buffer()
s.write(b'THEATER END\n')
m, why = wait_for(s, ['[theater] end'], 5)
print(why if m else 'the board did not answer THEATER END', flush=True)
