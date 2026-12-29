"""Run in a temporary directory only. No access to real game files."""
import hashlib, json, sys, tempfile, unittest
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import trial
class TestSelector(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.game=g=Path(tmp.name)
        self.pkg=b=g/'package'
        b.mkdir(); (g/'gfx_hd').mkdir()
        self.cfg=g/'gfx_auto.txt'
        self.orig=b'gfx_y5.dll\r\n'
        self.cfg.write_bytes(self.orig)
        (g/'ACBSP.exe').write_bytes(b'fake')
        m={'base':'gfx_y5.dll','module':trial.MODULE}
        for path,key in ((g/'gfx_y5.dll','base'), (g/'d3d9.dll','proxy'),
                         (g/'gfx_hd/w_0ee03349.tex','height'),(b/trial.MODULE,'module')):
            path.write_bytes(key.encode())
            m[key+'_sha256']=hashlib.sha256(key.encode()).hexdigest()
        (b/'manifest.json').write_text(json.dumps(m))
    def act(self,c):
        return trial.action(self.game,self.pkg,c)
    @patch('trial.idle',return_value=True)
    def test_roundtrip(self,_):
        self.act('status')
        self.assertFalse((self.game/trial.MODULE).exists())
        self.act('enable')
        self.assertEqual(self.cfg.read_bytes(),trial.MODULE.encode())
        self.act('status')
        self.act('undo')
        self.assertEqual(self.cfg.read_bytes(),self.orig)
        self.assertFalse((self.game/trial.MODULE).exists())
        self.assertFalse((self.game/trial.BACKUP).exists())
    @patch('trial.idle',return_value=True)
    def test_external_release(self,_):
        self.act('enable')
        self.cfg.write_bytes(b'gfx_y6.dll')
        with self.assertRaises(ValueError): self.act('undo')
        self.assertEqual(self.cfg.read_bytes(),b'gfx_y6.dll')
    @patch('trial.idle',return_value=False)
    def test_active(self,_):
        with self.assertRaises(ValueError): self.act('enable')
        self.assertEqual(self.cfg.read_bytes(),self.orig)
    @patch('trial.idle',side_effect=[True,False])
    def test_interrupted(self,_):
        with self.assertRaises(ValueError): self.act('enable')
        self.assertEqual(self.cfg.read_bytes(),self.orig)
        self.assertFalse((self.game/trial.MODULE).exists())
    @patch('trial.idle',return_value=True)
    def test_hashes(self,_):
        for path in [self.game/'gfx_y5.dll', self.game/'d3d9.dll', self.pkg/trial.MODULE,
                     self.game/'gfx_hd/w_0ee03349.tex']:
            old=path.read_bytes()
            path.write_bytes(b'changed')
            with self.assertRaises(ValueError): self.act('enable')
            path.write_bytes(old)
        self.assertEqual(self.cfg.read_bytes(),self.orig)
    @patch('trial.idle',return_value=True)
    def test_pending(self,_):
        (self.game/'gfx_plug.txt').touch()
        with self.assertRaises(ValueError): self.act('enable')
        self.assertEqual(self.cfg.read_bytes(),self.orig)
if __name__=='__main__': unittest.main()
