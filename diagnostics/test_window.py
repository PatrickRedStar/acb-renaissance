import os
import unittest
from unittest.mock import patch, Mock
import threading
import subprocess
import json
from pathlib import Path
import sys
import ctypes
sys.path.insert(0,str(Path(__file__).resolve().parent))
import window as w


class TestClock(unittest.TestCase):
    def test_rollover(self):
        c = w._Clock()
        self.assertAlmostEqual(c.stamp(0xfffffff0, 100), 100)
        self.assertAlmostEqual(c.stamp(0x1, 100.2), 100.017)
        self.assertAlmostEqual(c.stamp(0x1, 100.2), 100.017)
        self.assertAlmostEqual(c.stamp(0x11, 100.2), 100.033)
        self.assertAlmostEqual(c.stamp(0x2, 100.3), 100.3)

    def test_reset_after_suspend(self):
        c = w._Clock()
        self.assertAlmostEqual(c.stamp(5, 125), 125)
        self.assertAlmostEqual(c.stamp(50005, 127), 127)
        self.assertAlmostEqual(c.stamp(50025, 167), 167)

class TestWindow(unittest.TestCase):
    def setUp(self):
        self.x = w._X.__new__(w._X)
        self.x.d = 7
        self.x.root = 5
        self.x.atoms = dict(WM_CLASS=1, WM_NAME=2, _NET_WM_PID=3, _NET_ACTIVE_WINDOW=4)
        self.x.select = Mock()
        self.vals = dict(WM_CLASS=b"ACBSP.exe\0steam_app_48190\0",
                         WM_NAME=b"Assassin's Creed Brotherhood", _NET_WM_PID=(120,),
                         _NET_CLIENT_LIST=(456,123), _NET_ACTIVE_WINDOW=(123,))
        self.x.prop = lambda win, k: self.vals[k]
        self.map_state = 2
        self.width = 2560
        def attrs(d, win, a):
            a._obj.width = self.width
            a._obj.height = 1440
            a._obj.map_state = self.map_state
            return 1
        self.x.attrs = attrs
        g = patch.object(w,"_game",lambda p: int(p) == 120)
        g.start()
        self.addCleanup(g.stop)

    def test_identity(self):
        self.assertEqual(self.x.find(), dict(id=123,pid=120,width=2560,height=1440,focused=True))
        self.map_state = 1
        self.assertIsNone(self.x.find())
        self.map_state = 2
        self.width = 100
        self.assertIsNone(self.x.find())
        self.width = 2560
        for key, bad in [("WM_CLASS",b"steam_app_481900\0"), ("WM_NAME",b"Assassin's Creed Brotherhood - chat"), ("_NET_WM_PID",(140,))]:
            with patch.dict(self.vals,{key: bad}):
                self.assertIsNone(self.x.find())
        with patch.dict(self.vals,{"_NET_WM_PID":()}), patch("os.listdir", return_value=["120","121"]):
            self.assertEqual(self.x.find()["pid"],120)

    def test_discover(self):
        with patch.object(w,"_environments",return_value=[dict(DISPLAY=":3")]), patch("os.listdir",return_value=["120"]), patch("subprocess.run",return_value=Mock(returncode=0,stdout=json.dumps(self.x.find()))):
            self.assertEqual(w.discover(),dict(id=123,pid=120,width=2560,height=1440,focused=True,display=":3",env=dict(DISPLAY=":3")))

    def test_watch_damage(self):
        stream = iter([123,456,123,"off",123,"on",123,123,"destroy"])
        self.x.pending = lambda d: 1
        def nxt(d,ev):
            obj = ev._obj
            k = next(stream)
            if k=="destroy":
                obj.kind = 17
            elif k in ("off","on"):
                obj.kind = 28
                obj.prop.window = self.x.root
                obj.prop.atom = 4
                self.vals["_NET_ACTIVE_WINDOW"] = ((456 if k=="off" else 123),)
            else:
                obj.kind = 82
                obj.damage.synthetic = 0
                obj.damage.window = k
                obj.damage.damage = 10
                obj.damage.stamp += 16
        self.x.next = nxt
        def query(d,base,err):
            base._obj.value = 82
            return 1
        with patch("ctypes.CDLL"), patch.object(w,"_function",side_effect=[query, lambda d,k,f: 10]),patch("os.write") as out:
            self.x.watch(123,120,2560,1440)
            self.assertEqual([call.args[1].split()[1] for call in out.call_args_list],[b'1',b'1',b'0',b'0',b'1'])

    def test_parent_reader(self):
        window = dict(self.x.find(),env=dict(DISPLAY=":3"))
        proc = Mock()
        proc.poll.return_value = None
        with patch("subprocess.Popen",return_value=proc), patch("select.select",return_value=([1], [], [])), patch("os.read",side_effect=[b"12.4 1\n12.", b"6 0\n", b""]):
            self.assertEqual(list(w.events(window,threading.Event())),[(12.4,True),(12.6,False)])
        proc.terminate.assert_called_once()

    def test_stopped(self):
        stop = threading.Event()
        stop.set()
        with patch("subprocess.Popen") as popen:
            self.assertEqual(list(w.events({},stop)),[])
            popen.assert_not_called()

    def test_abi(self):
        if ctypes.sizeof(ctypes.c_long)==8:
            self.assertEqual(ctypes.sizeof(w._Attrs),136)
            self.assertEqual(w._Attrs.map_state.offset,92)
            self.assertEqual(w._Damage.stamp.offset,56)
            self.assertEqual(ctypes.sizeof(w._Event),192)

if __name__=="__main__":
    unittest.main()
