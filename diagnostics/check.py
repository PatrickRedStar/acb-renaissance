"""Offline end-to-end checks. No DISPLAY, game or network access required."""
import json
import tempfile
from pathlib import Path
import sys
sys.dont_write_bytecode=True
import time
import threading
import subprocess as sp
from types import SimpleNamespace
from unittest.mock import patch
import numpy as np
from timeline import Timeline
from media import Buffer, capture
from vision import Detector
import live, window, media


def simulate(folder):
    t=Timeline(folder,"demo",time.time(),"test","Синтетическая проверка. Игра не запускалась.")
    buf=Buffer(t,30,4)
    t.frame(0)
    t.frame(.001)
    t.frame(.017)
    t.frame(.180,False)
    t.frame(.4)
    t.frame(.417)
    t.frame(.489)
    t.frame(1.7)
    assert t.pause_count==1 and t.focus_breaks==1 and t.duplicates==1
    assert [round(x) for x in t.times]==[17,17,72]
    for i in range(90):
        a=np.full((360,640),145,np.uint8)
        if i in (27,29,31,33,35,37,39):a[120:154,310:360]=27
        buf.push(i/30,a.tobytes()+bytes([128])*(320*180*2))
    buf.close()
    s=t.save("OK")
    t.close()
    print("Тестовая шкала",s["grouped"])
    assert s["over50"]==1 and s["over100"]==0 and s["p50"]==17
    assert {"stutter","shimmer","flash","pause"}<=set(s["grouped"])
    assert any(e.get("clip") for e in t.events if e["box"])
    for e in t.events:
        if e["clip"]:
            assert (folder/e["image"]).exists()
            sp.run(["ffmpeg","-v","error","-nostdin","-threads","1","-i",str(folder/e["clip"]),"-f","null","-"],check=True)


def controls():
    a=np.full((180,320),135,np.uint8)
    b=a.copy()
    b[:30,:]=245
    b[120:,250:]=5
    noise=np.random.default_rng(42).integers(50,210,size=a.shape,dtype=np.uint8)
    for seq in ([a,b,a]*3,[a,255-a,a]*4,[np.roll(noise,i*3,axis=1) for i in range(60)]):
        detector=Detector()
        assert all(detector.feed(x,i/60) is None for i,x in enumerate(seq))
    clock=window._Clock()
    assert abs(clock.stamp(0xfffffff0,10)-10)<.001 and abs(clock.stamp(1,10.03)-10.017)<.001
    with patch("subprocess.Popen") as popen:
        try:capture(30,win={"id":0})
        except ValueError:pass
        else:raise AssertionError("root window")
        popen.assert_not_called()


def bridge_checks(folder):
    import gzip
    import tracebridge
    game=folder/"engine-game"
    game.mkdir()
    (game/"acbw.bin").write_bytes(b"test")
    t=Timeline(folder/"engine-test","live",time.time()-30)
    observed=[]
    t.rhythm=lambda event: observed.append(event["id"])
    bridge=tracebridge.TraceBridge(t,game)
    assert bridge.remaining==32
    bridge.remaining=1
    closed=[]

    class FakeReader:
        def __init__(self,path):
            assert path==game/"acbw.bin"
        def match(self,epoch,max_ms):
            assert max_ms==90 and threading.current_thread() is bridge.worker
            self.frame=round(epoch-t.start)
            if self.frame==6:raise PermissionError
            if self.frame==7:raise RuntimeError
            return dict(frame=self.frame,id=4,delta_ms=91 if self.frame==5 else 3,
                        interval_ms=31,present_ms=11)
        def snapshot(self,frame,radius):
            assert radius==2
            return dict(id=9 if frame==1 else 4,frame=frame,draws=[1,2])
        def close(self):
            closed.append(self.frame)

    with patch.object(tracebridge,"_reader",FakeReader):
        t.signal(1,"flash")
        t.signal(2,"stutter",ms=62)
        t.signal(2.1,"stutter",ms=85)  # contiguous long frames form a single group
        t.signal(2.3,"stutter",ms=63)  # another long pause gets a new ID
        t.signal(3,"shimmer")
        t.signal(5,"stutter",ms=28)
        t.signal(6,"stutter",ms=32)
        t.signal(7,"stutter",ms=36)
        t.signal(8,"stutter",ms=36)
        bridge.close()
    t.close()
    indexed=[json.loads(line) for line in (t.path/"engine.jsonl").read_text().splitlines()]
    indexed.sort(key=lambda r:r["id"])
    assert [r["status"] for r in indexed]==["error","saved","match","match","unmatched","unavailable","error","match"]
    assert closed==[1,2,2,3,5,6,7,8]
    assert len(observed)==9 and observed[1]==observed[2]!=observed[3]
    assert indexed[2]["at"]==2.3
    assert indexed[1]["match"]["id"]==4 and indexed[1]["at"]==2
    assert indexed[1]["path"]=="engine/E00002.json.gz"
    with gzip.open(t.path/indexed[1]["path"],"rt") as f:
        assert json.load(f)==dict(id=4,frame=2,draws=[1,2])
    assert len(list((t.path/"engine").iterdir()))==1
    print("Привязка к кадрам движка проверена на синтетических данных.")


def mock_round(folder):
    # The observer loop and ffmpeg pipe run normally, using a moving test source.
    game=folder/"fake"
    game.mkdir()
    (game/"gfx_auto.txt").write_text("gfx_future.dll")
    (game/"gfx_log.txt").write_text("модуль gfx_test.dll: 7123a, Attach 1234\n")
    args=SimpleNamespace(video_fps=20,minutes=.052,game=game,gpu=False,clips=3)
    def feed(win,stop):
        start=time.monotonic()
        for i in range(200):
            due=start+i/60+(.072 if i>=75 else 0)
            if stop.wait(max(0,due-time.monotonic())):return
            yield due,True
    def stream(rate,**kw):
        return sp.Popen(["ffmpeg","-nostdin","-loglevel","error","-re","-f","lavfi","-i",
                         "color=c=gray:size=640x360:rate=20","-vf",
                         "drawbox=x=180:y=100:w=60:h=60:c=white:t=fill:enable='eq(n,16)'",
                         "-pix_fmt","yuv420p","-threads","1","-f","rawvideo","pipe:1"],stdout=sp.PIPE)
    w={"id":333,"pid":0}
    p=folder/"mock"
    with patch.object(window,"discover",return_value=w),patch.object(window,"events",feed),patch.object(media,"capture",stream):
        live.round_watch(args,p,threading.Event())
    s=json.loads((p/"summary.json").read_text())
    assert s["over50"]==1 and s["video_frames"]>32 and s["build"]=="gfx_test.dll",s
    assert (p/"latest.jpg").exists()
    reviewed=json.loads((p/"review.json").read_text())
    assert any(r["kind"]=="stutter" and r["clip"] for r in reviewed)
    assert any(r["kind"]=="flash" and r["image"] for r in reviewed)
    print("Имитация захвата",s["frames"],s["video_frames"],s["grouped"])


if __name__=="__main__":
    with tempfile.TemporaryDirectory() as d:
        folder=Path(d)
        controls()
        bridge_checks(folder)
        simulate(folder/"mock-data")
        mock_round(folder)
    print("OK")
