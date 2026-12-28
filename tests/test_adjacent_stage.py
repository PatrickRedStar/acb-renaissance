"""Run the generated upload loop against strict fake D3D9 resources."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'tools'))
import overlay_proxy as proxy


def generated():
    original = proxy.checked_sources(proxy.ROOT)['d3d9.c'].decode()
    return proxy.instrument_proxy(proxy.protect_pending(proxy.patch(original)))


class Adjacent(unittest.TestCase):
    def test_device_lifetime(self):
        src = generated()
        reset = src[src.index("static HRESULT WINAPI Reset("):src.index("static void hook(Dev *d)")]
        self.assertLess(reset.index("adjPause(d,1)"), reset.index("O.Reset((void *)d"))
        self.assertLess(reset.index("O.Reset((void *)d"), reset.index("if (!r && adjLost==d) adjLost=0;"))
        self.assertLess(reset.index("!r && i < NT"), reset.index("want(&T[i]"))
        self.assertIn("if (SUCCEEDED(r) && adjLost!=d) upload(d);", src)
        self.assertIn("adjPause(d,r==D3DERR_DEVICELOST)", src)
        self.assertEqual(src.count("adjForget(e); drop(e);"), 2)
        self.assertEqual(src.count("adjDevice(skip);"), 1)
        self.assertLess(src.index("adjDevice(skip);"), src.index("hook(*d);"))
        self.assertNotIn("Sleep(", (HERE.parent / 'tools/adjacent_stage.h').read_text())

    def test_generated_loop(self):
        src = generated()
        start = src.index("static void upload(Dev *d) {")
        end = src.index("static HRESULT WINAPI SetTexture(", start)
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp)
            (out / 'upload.inc').write_text(src[start:end])
            exe = out / 'adjacent'
            subprocess.run(['clang', '-std=c11', '-O1', '-g', '-Wall', '-Wextra', '-Werror',
                            '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                            '-I', out, HERE / 'adjacent_stage.c', '-o', exe], check=True)
            subprocess.run([exe], check=True)


if __name__ == '__main__':
    unittest.main()
