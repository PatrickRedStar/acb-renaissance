"""DDS-экспорт и обратная запись текстур. Работает только с КОПИЕЙ forge."""
import ctypes, struct, zlib, io, sys; from concurrent.futures import ThreadPoolExecutor; sys.path.insert(0, __import__("os").path.dirname(__import__("os").path.abspath(__file__)))
from datafile import MAGIC, chunks
FOURCC = {2: b"DXT1", 3: b"DXT1", 4: b"DXT3", 5: b"DXT5"}; D = 0x5A

def dds(w, h, mips, fcc, data):
    pf = struct.pack("<2I4s5I", 32, 4, fcc, 0, 0, 0, 0, 0)
    return b"DDS " + struct.pack("<7I44x", 124, 0xA1007, h, w, max(w//4,1)*max(h//4,1)*(8 if fcc == b"DXT1" else 16), 0, mips) + pf + struct.pack("<5I", 0x401008, 0, 0, 0, 0) + data

def parse(res):
    nl, = struct.unpack_from("<I", res, 8); b = 12 + nl
    w, h, _, fmt = struct.unpack_from("<4I", res, b + 10); mips, = struct.unpack_from("<I", res, b + 0x22)
    size, = struct.unpack_from("<I", res, b + 0x56); return b, w, h, fmt, mips, size

LZO = ctypes.CDLL("liblzo2.so.2")
def squeeze(p):
    dst = ctypes.create_string_buffer(len(p) + len(p)//8 + 256); n = ctypes.c_size_t(len(dst)); wrk = ctypes.create_string_buffer(1 << 20)
    r = LZO.lzo2a_999_compress(p, ctypes.c_size_t(len(p)), dst, ctypes.byref(n), wrk)
    return dst.raw[:n.value] if r == 0 and n.value < len(p) else p
def pack(data):
    """Блоки по 32 КБ, lzo2a как в игре; несжимаемый блок хранится как есть. Сумма считается по сжатым данным."""
    parts = [data[i:i+0x8000] for i in range(0, len(data), 0x8000)]; assert len(parts) < 65536
    with ThreadPoolExecutor(14) as T: z = list(T.map(squeeze, parts))
    return MAGIC + struct.pack("<HBHHH", 1, 2, 0x8000, 0x8000, len(parts)) + b"".join(struct.pack("<HH", len(p), len(c)) for p, c in zip(parts, z)) + b"".join(struct.pack("<I", CHK(c)) + c for c in z)
def CHK(p): return zlib.adler32(p, 0) & 0xFFFFFFFF
