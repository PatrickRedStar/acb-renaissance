"""Small rolling video buffer. Nothing is written unless an incident is selected."""
from collections import deque
from concurrent.futures import ThreadPoolExecutor
import json
import math
from fractions import Fraction
import subprocess as sp
import time
import shutil
import os
import numpy as np
from PIL import Image, ImageDraw
from vision import Detector
from timeline import write, encode

W,H=640,360
SIZE=W*H*3//2
FF=["ffmpeg","-nostdin","-hide_banner","-nostats","-loglevel","error","-threads","2","-filter_threads","1"]


def source(file):
    b=sp.check_output(["ffprobe","-loglevel","error","-select_streams","v:0","-show_entries",
                       "stream=avg_frame_rate,r_frame_rate","-of","json",str(file)])
    v=json.loads(b)["streams"][0]
    for k in ("avg_frame_rate","r_frame_rate"):
        if v.get(k) and v[k]!="0/0":
            rate=float(Fraction(v[k]))
            if 1<=rate<=240: return min(rate,60.)
    raise ValueError("В ролике нет известной частоты кадров")


def capture(rate,file=None,win=None,stderr=None,seconds=0):
    args=FF[:]
    env=None
    vf="scale=640:360:flags=fast_bilinear,format=yuv420p"
    if file:
        args+=["-i",str(file)]
        vf+=","+f"fps={rate:.7f}"
        if seconds: args+=["-t",str(seconds)]
    else:
        if not win or int(win["id"])<=0:raise ValueError("Окно игры не найдено")
        args += ["-f","x11grab","-draw_mouse","0","-framerate",str(rate),
                 "-window_id",str(win["id"]),"-video_size",f'{win["width"]}x{win["height"]}',
                 "-i",win["display"]]
        env=win["env"]
    args+=["-map","0:v:0","-an","-sn","-dn","-vf",vf,"-fps_mode","passthrough","-f","rawvideo","pipe:1"]
    return sp.Popen(args,stdin=sp.DEVNULL,stdout=sp.PIPE,stderr=stderr,env=env)


def to_rgb(raw):
    a=np.frombuffer(raw,np.uint8)
    y=a[:W*H].reshape(H,W)
    # Diagnostic miniatures only. The video itself keeps the original YUV samples.
    c=a[W*H:].reshape(2,H//2,W//2)
    u,v=(Image.fromarray(z).resize((W,H),Image.Resampling.BILINEAR) for z in c)
    return Image.merge("YCbCr",(Image.fromarray(y),u,v)).convert("RGB")


def save_media(folder, ident, seq, center, box, lag):
    pre=f"evidence/{ident}"
    out=folder/pre
    out.parent.mkdir(exist_ok=True)
    near=min(range(len(seq)),key=lambda i:abs(seq[i][0]-center))
    ids=[max(0,near-lag),near,min(len(seq)-1,near+lag)]
    if not box:
        ids=[min(range(len(seq)),key=lambda i:abs(seq[i][0]-(center+d))) for d in (-.25,0,.25)]
    sheet=Image.new("RGB",(3*W,H+(220 if box else 0)+36),"#0d161c")
    draw=ImageDraw.Draw(sheet)
    for k,i in enumerate(ids):
        t,p=seq[i]
        pic=to_rgb(p)
        if box:
            x,y,w,h=[int(v*2) for v in box]
            cx,cy=x+w//2,y+h//2
            x0,y0=max(0,min(cx-160,W-320)),max(0,min(cy-55,H-110))
            zoom=pic.crop((x0,y0,x0+320,y0+110)).resize((W,220))
            sheet.paste(zoom,(k*W,H+36))
            ImageDraw.Draw(pic).rectangle((max(x-3,0),max(0,y-3),min(x+w+3,W-1),min(y+h+3,H-1)),outline="#ffb135",width=2)
        sheet.paste(pic,(k*W,36))
        draw.text((k*W+12,9),f"{ident}    t = {t:.3f} s     delta {1000*(t-center):+.0f} ms",
                  fill="#f3bf64" if k==1 else "#d7edf0",font_size=16)
    sheet.save(str(out)+".jpg",quality=90)
    times=[round(i[0],6) for i in seq]
    write(out.with_suffix(".json"),encode({"event_at":center,"frame_at":times,"box_320x180":box}))
    clip=""
    if len(seq)>=3:
        # Keep files small. Timestamps remain in the sidecar, playback is CFR.
        rate=min(60,max(1,(len(seq)-1)/max(.001,times[-1]-times[0])))
        cmd=FF+["-f","rawvideo","-pix_fmt","yuv420p","-s","640x360","-r",str(rate),"-i","pipe:0",
                "-an","-c:v","libx264","-threads","1","-preset","veryfast","-crf","17",
                "-movflags","+faststart",str(out)+".mp4"]
        proc=sp.Popen(cmd,stdin=sp.PIPE,stdout=sp.DEVNULL,stderr=sp.DEVNULL)
        try:
            for _,r in seq: proc.stdin.write(r)
            proc.stdin.close()
            if proc.wait(timeout=12)==0:clip=pre+".mp4"
        except (BrokenPipeError,sp.TimeoutExpired):
            proc.kill()
            proc.wait()
    return dict(clip=clip,image=pre+".jpg",evidence_frames=len(seq),nearest_ms=round((times[near]-center)*1000,1))


class Buffer:
    def __init__(self,timeline,fps,limit):
        self.t=timeline
        self.fps=fps
        self.ring=deque(maxlen=math.ceil(3*fps)+3)
        self.wait={}
        self.jobs={}
        self.quiet={}
        self.limit=limit
        self.pool=ThreadPoolExecutor(max_workers=1)
        self.det=Detector()
        self.prev=None
        self.n=0
        self.live=timeline.mode=="live"
        self.t.rhythm=self.offer
        self.t.vfps=fps

    def offer(self,e):
        if e["kind"]=="pause" or "evidence_at" in e or self.n>=self.limit:return
        lane="time" if e["ms"] else "video"
        if e["ms"]>50: lane="severe"
        if e["kind"]=="shimmer":lane="repeat"
        if lane not in self.wait and e["at"]>=self.quiet.get(lane,-1):
            self.wait[lane]=(e["at"]+1.05,e)

    def push(self,at,r):
        if len(r)!=SIZE:raise ValueError("Оборван видеокадр")
        self.ring.append((at,r))
        self.t.end=max(self.t.end,at)
        self.t.vframes+=1
        if self.prev is not None and 0<at-self.prev<.5:
            self.t.vsecs+=at-self.prev
        else:self.t.vsecs+=1/self.fps
        self.prev=at
        y=np.frombuffer(r,dtype=np.uint8,count=W*H).reshape(H,W)
        # 2x2 box downsample rather than skipping pixels and creating extra shimmer.
        gray=np.asarray(Image.fromarray(y).resize((320,180),Image.Resampling.BOX))
        hit=self.det.feed(gray,at)
        if hit:
            self.t.signal(hit["t"],hit["kind"],box=hit["box"],score=hit["score"],detail=hit["detail"])
        self.flush(at)

    def flush(self,at,final=False):
        for job,e in list(self.jobs.items()):
            if final or job.done():
                try:e.update(job.result())
                except Exception as x:e["media_error"]=str(x)[:120]
                self.t.record(e)
                del self.jobs[job]
        for lane,(due,e) in list(self.wait.items()):
            if not final and at<max(due,e["at"]+.85):continue
            del self.wait[lane]
            if self.n>=self.limit or len(self.jobs)>=2:continue
            center=e["at"]
            seq=[p for p in self.ring if center-1.25<=p[0]<=center+1.02]
            if not seq or min(abs(t-center) for t,_ in seq)>.15:continue
            if shutil.disk_usage(self.t.path).free < 1024**3:continue
            e["evidence_at"]=center
            self.n+=1
            self.quiet[lane]=center+(12 if self.live and lane!="severe" else 2.5)
            self.jobs[self.pool.submit(save_media,self.t.path,e["id"],seq,center,e["box"],2 if "lag=2" in e["detail"] else 1)]=e

    def reset(self):
        self.wait.clear()
        self.ring.clear()
        self.prev=None
        self.det=Detector()

    def close(self):
        self.flush(self.t.end,True)
        self.pool.shutdown()
        self.flush(self.t.end,True)
        self.t.rhythm=None


def read_video(args):
    from timeline import Timeline
    rate=source(args.file)
    t=Timeline(args.out,"video",time.time(),args.build,
       f"Видеозапись {args.file.name}. Время от начала ролика. Частота анализа {rate:.2f} кадр/с. События XDamage отсутствуют.")
    buf=Buffer(t,rate,args.clips)
    p=capture(rate,file=args.file,seconds=args.seconds)
    try:
        while True:
            frame=p.stdout.read(SIZE)
            if not frame:break
            buf.push(t.vframes/rate,frame)
        if p.wait() or not t.vframes:raise ValueError("Не удалось прочитать видео")
    finally:
        if p.poll() is None:p.terminate()
        p.stdout.close()
        p.wait()
        buf.close()
    t.save("Видео обработано")
    t.close()
    return t.path
