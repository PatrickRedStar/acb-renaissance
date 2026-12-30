import ctypes, struct, zlib
lzo = ctypes.CDLL("liblzo2.so.2")
MAGIC = bytes.fromhex("33aafb5799fa0410")
ALGO = {0: "lzo1x", 1: "lzo1x", 2: "lzo2a", 5: "lzo1c"}

def chunks(raw, p=0):
    """Разжимает все блоки MAGIC в записи; возвращает список (алгоритм, данные)."""
    out = []
    while (p := raw.find(MAGIC, p)) >= 0:
        ver, algo, a, b, n = struct.unpack_from("<HBHHH", raw, p + 8)   # shortcut: только v1, AC2-ACR
        p += 17
        sizes = [struct.unpack_from("<HH", raw, p + 4*i) for i in range(n)]; p += 4*n
        buf = bytearray()
        for u, c in sizes:
            src = raw[p+4:p+4+c]; p += 4 + c
            if u == c: buf += src; continue
            dst = ctypes.create_string_buffer(u); ln = ctypes.c_size_t(u)
            r = getattr(lzo, ALGO[algo] + "_decompress_safe")(src, ctypes.c_size_t(c), dst, ctypes.byref(ln), None)
            if r or ln.value != u: raise ValueError(f"lzo {r} {ln.value}/{u} algo {algo}")
            buf += dst.raw
        out.append((algo, bytes(buf)))
    return out
