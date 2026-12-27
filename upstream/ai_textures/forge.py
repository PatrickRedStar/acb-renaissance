"""Чтение .forge / data-файлов AnvilNext-предшественника (AC Revelations, scimitar v25)."""
import ctypes, struct
lzo = ctypes.CDLL("liblzo2.so.2")

def entries(path):
    f = open(path, "rb"); h = f.read(0x40)
    assert h[:8] == b"scimitar"
    f.seek(struct.unpack_from("<Q", h, 13)[0])
    count = struct.unpack("<I", f.read(4))[0]
    f.read(20 + 4 + 4)                  # служебные поля, max, число таблиц
    pos = struct.unpack("<Q", f.read(8))[0]
    out = []
    while pos not in (0, 0xFFFFFFFFFFFFFFFF):
        f.seek(pos); n, z = struct.unpack("<II", f.read(8))
        idx, nxt = struct.unpack("<QQ", f.read(16)); a, b = struct.unpack("<II", f.read(8))
        names, _ = struct.unpack("<QQ", f.read(16))
        f.seek(idx); raw = f.read(16*n)
        out += [struct.unpack_from("<QII", raw, 16*i) for i in range(n)]
        pos = nxt
    return f, out, names

if __name__ == "__main__":
    import sys
    f, e, names = entries(sys.argv[1]); print(len(e), hex(names))
    f.seek(names); b = f.read(0x180)
    for i in range(0, len(b), 16): print(b[i:i+16].hex(" "), "".join(chr(c) if 32 <= c < 127 else "." for c in b[i:i+16]))
    for o, i, s in (e[0], e[3], e[4], e[len(e)//2]):
        f.seek(o); b = f.read(0x240); print("ENTRY", hex(o), hex(i), s)
        for k in range(0, len(b), 16): print(f"{k:04x}", b[k:k+16].hex(" "), "".join(chr(c) if 32 <= c < 127 else "." for c in b[k:k+16]))
