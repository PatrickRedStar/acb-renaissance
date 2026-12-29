"""Read-only live acquisition for the Linux/XWayland setup. No game input or injection."""
import os
import re
import time
import threading
import subprocess as sp
from pathlib import Path
import queue
import signal
import shutil
import fcntl
import json
from timeline import Timeline,encode,write,stamp
import window

now=time.monotonic
GAME=Path.home()/".local/share/Steam/steamapps/common/Assassins Creed Brotherhood"
ATTACH=re.compile(rb"(gfx_[A-Za-z0-9_-]+\.dll):\s*(?:0x)?[0-9a-fA-F]+,\s*Attach\s+(?:0x)?([0-9a-fA-F]+)")


def kill_child(proc):
    if proc:
        if proc.poll() is None:proc.terminate()
        try:proc.wait(timeout=2)
        except sp.TimeoutExpired:
            proc.kill()
            proc.wait()


class Log:
    def __init__(self,game):
        self.game=game
        self.f=game/"gfx_log.txt"
        self.offset=0
        self.inode=None
        self.mod="не определён"
        self.rest=b""

    def read(self):
        item={}
        try:
            with self.f.open("rb") as f:
                s=os.fstat(f.fileno())
                reset=self.inode!=s.st_ino or self.offset>s.st_size
                if reset:
                    self.mod="не определён"
                    self.rest=b""
                a=max(0 if reset else self.offset,s.st_size-2**20)
                f.seek(a)
                b=f.read(2**20)
                self.offset=f.tell()
                self.inode=s.st_ino
            lines=(self.rest+b).split(b"\n")
            self.rest=lines.pop()[-512:]
            for line in lines:
                if b"Attach" in line:
                    found=ATTACH.search(line)
                    if found and int(found[2],16):self.mod=found[1].decode("ascii")
            item=dict(log_offset=self.offset,log_bytes=None if reset else len(b),
                      log_errors=sum("ошиб" in l.decode("utf8","ignore").lower() or b"error" in l.lower() for l in lines))
        except OSError:pass
        try:
            conf=(self.game/"gfx_auto.txt").read_bytes()[:128].strip()
            if re.fullmatch(rb"gfx_[A-Za-z0-9_-]+\.dll",conf):item["next_build"]=conf.decode("ascii")
        except OSError:pass
        return item


def gpu_reader(stop, stats):
    try:
        p=sp.Popen(["nvidia-smi","-i","0","--query-gpu=utilization.gpu,memory.used,clocks.gr,power.draw",
                    "--format=csv,noheader,nounits","-l","1"],stdin=sp.DEVNULL,stdout=sp.PIPE,stderr=sp.DEVNULL)
    except OSError:return
    import select
    try:
        while not stop.is_set():
            if not select.select([p.stdout],[],[],.3)[0]:continue
            row=p.stdout.readline()
            if not row:break
            try:
                g,m,c,w=map(float,row.split(b","))
                stats.update(gpu_pct=g,vram_mb=m,clock_mhz=c,power_w=w,sample=now())
            except ValueError:continue
    finally:
        kill_child(p)
        p.stdout.close()


def io_stat(pid):
    try:
        return {k:int(v) for k,v in [line.split(": ") for line in Path(f"/proc/{pid}/io").read_text().splitlines()]
                if k in ("read_bytes","write_bytes","rchar")}
    except (OSError,ValueError):return {}


def _listen(win,stop,q):
    try:
        for t,f in window.events(win,stop):q.put((t,f))
    finally:q.put(None)


class Video:
    def __init__(self,t,fps,limit,origin):
        import media
        self.m=media
        self.rate=fps
        self.origin=origin
        self.buf=media.Buffer(t,fps,limit)
        self.frames=queue.Queue(maxsize=6)
        self.proc=None
        self.thread=None
        self.drop=0
        self.last_preview=-10
        self.failures=0
        self.retry=0
        self.errors=(t.path/"video.log").open("ab")

    def read(self,proc):
        try:
            while True:
                b=proc.stdout.read(self.m.SIZE)
                if len(b)!=self.m.SIZE:return
                try:self.frames.put_nowait((now()-self.origin,b))
                except queue.Full:self.drop+=1
        finally:proc.stdout.close()

    def update(self,win,at):
        if self.proc and self.proc.poll() is not None:
            self.stop()
            self.failures+=1
            self.retry=at+10
        if not self.proc and at>=self.retry and self.failures<3:
            try:self.proc=self.m.capture(self.rate,win=win,stderr=self.errors)
            except OSError:
                self.failures+=1
                self.retry=at+10
                return
            self.thread=threading.Thread(target=self.read,args=(self.proc,),daemon=True)
            self.thread.start()
        for _ in range(5):
            try:t,b=self.frames.get_nowait()
            except queue.Empty:break
            self.buf.push(t,b)
            if t-self.last_preview>=5:
                out=self.buf.t.path/"latest.jpg"
                tmp=out.with_suffix(".tmp")
                self.m.to_rgb(b).save(tmp,"JPEG",quality=87)
                os.replace(tmp,out)
                write(self.buf.t.path/"latest.json",encode(dict(at=round(t,4),build=self.buf.t.build,
                      wall_time=stamp(self.buf.t.start+t))))
                self.last_preview=t
        self.buf.t.dropped=self.drop

    def stop(self):
        if self.proc:
            kill_child(self.proc)
            self.thread.join(1)
            self.proc=None
        while not self.frames.empty():self.frames.get_nowait()
        self.buf.reset()

    def close(self):
        self.buf.close()
        self.stop()
        self.errors.close()


def round_watch(args,path,halt):
    origin=now()
    t=Timeline(path,"live",time.time(),note="Интервалы XDamage в фокусе. Видео синхронизировано по времени получения. Возможны задержки захвата.")
    video=Video(t,args.video_fps,args.clips,origin) if args.video_fps else None
    engine=archive=None
    if getattr(args,"internal",True):
        from tracebridge import TraceBridge
        engine=TraceBridge(t,args.game)
        try:
            from map_archive import MapFrameArchive as FrameArchive
        except ImportError:
            from engine_archive import FrameArchive
        archive=FrameArchive(t.path,Path(args.game)/"acbw.bin",t.start)
    samples=(path/"samples.jsonl").open("w",encoding="utf-8",buffering=1)
    gpu={}
    ended=threading.Event()
    sampler=None
    log=Log(args.game)
    prev_io={}
    bench=getattr(args,"bench_log",None)
    bench_prev=bench_at=None
    win=None
    listen=None
    stop=None
    active=False
    at=next_search=next_stats=next_save=0
    state="Поиск окна Brotherhood"
    status="Завершено"
    def disconnect():
        nonlocal listen,stop,win,active
        if stop:stop.set()
        if listen:listen.join(1)
        if video:
            video.stop()
            video.failures=0
        t.gap()
        listen=stop=win=None
        active=False

    try:
        while not halt.is_set() and at<args.minutes*60:
            at=now()-origin
            t.end=max(t.end,at)
            if (path.parent/"STOP").exists():
                halt.set()
                break
            if win is None and at>=next_search:
                win=window.discover()
                next_search=at+3
                if win:
                    stop=threading.Event()
                    q=queue.SimpleQueue()
                    listen=threading.Thread(target=_listen,args=(win,stop,q),daemon=True)
                    listen.start()
                    prev_io={}
                    next_stats=0
                    active=False
                    state="Ожидание обновлений окна"
                    if args.gpu and not sampler:
                        sampler=threading.Thread(target=gpu_reader,args=(ended,gpu),daemon=True)
                        sampler.start()
            if win and at>=next_stats:
                ctx=log.read()
                if bench:
                    try:
                        stat=bench.stat()
                        marker=(stat.st_ino,stat.st_size,stat.st_mtime_ns)
                        if bench_prev is not None and marker!=bench_prev:bench_at=at
                        bench_prev=marker
                        if bench_at is not None:ctx["bench_log_age_s"]=round(at-bench_at,3)
                    except OSError:bench_prev=()
                if log.mod!=t.build:
                    t.latest.clear()
                    if video:video.buf.reset()
                    t.build=log.mod
                ctx.update(at=round(at,4),pid=win["pid"],build=log.mod,focused=active,
                           video_frames=t.vframes,queue_drops=t.dropped)
                raw=io_stat(win["pid"])
                if prev_io:ctx.update({"delta_"+k:v-prev_io[k] for k,v in raw.items() if k in prev_io})
                prev_io=raw
                g=gpu.copy()
                if g and now()-g["sample"]<3:
                    ctx["gpu_age_s"]=round(now()-g.pop("sample"),3)
                    ctx.update(g)
                t.context=ctx
                if video:
                    ctx["clip_writer_busy"]=any(not j.done() for j in video.buf.jobs)
                    ctx["capture_running"]=bool(video.proc and video.proc.poll() is None)
                samples.write(encode(ctx)+"\n")
                next_stats=at+.5
            if win:
                try:
                    for _ in range(128):
                        event=q.get_nowait()
                        if event is None:
                            disconnect()
                            next_search=at+2
                            state="Окно потеряно, повторный поиск"
                            break
                        tick,f=event
                        if active and not f and video:
                            video.stop()
                        active=f
                        t.frame(max(0,tick-origin),active)
                        state="Идёт запись" if f else "Окно вне фокуса"
                except queue.Empty:pass
                if active and video and win:
                    video.update(win,at)
                    if video.failures and not video.proc:state="Нет видео, см. video.log. Замеры XDamage продолжаются"
            if at>=next_save:
                if shutil.disk_usage(path).free<512*1024**2:
                    status="Остановлено, на диске осталось менее 512 МиБ"
                    halt.set()
                    break
                t.save(state)
                next_save=at+10
            halt.wait(.006 if win else .4)
        if halt.is_set() and status=="Завершено":status="Остановлено"
    except Exception:
        status="Остановлено из-за ошибки, проверьте журнал запуска"
        raise
    finally:
        ended.set()
        if sampler:sampler.join(1)
        if archive:archive.close()
        if engine:engine.close()
        if video:video.close()
        disconnect()
        if archive:
            from mesh_archive import summarize_capture
            t.mesh=summarize_capture(t.path)
            if hasattr(archive,"maps"):
                t.note+=archive.maps.summarize()
            if hasattr(archive,"stream"):
                t.note+=archive.stream.summarize()
        if args.video_fps and t.vframes and t.vsecs>5 and t.vframes/t.vsecs < args.video_fps*.80:
            t.note+=" Темп анализа ниже 80% запрошенной частоты. Проверьте стоимость захвата."
        if not t.times:status+=". Интервалов нет, проверьте доступ к окну XWayland и фокус"
        elif args.video_fps and not t.vframes:status+=". Видео не получено, см. video.log"
        t.save(status)
        samples.close()
        t.close()
    return path


def watch(args):
    os.nice(7)
    halt=threading.Event()
    for sig in [signal.SIGINT,signal.SIGTERM]:
        signal.signal(sig,lambda *unused:halt.set())
    args.out.parent.mkdir(mode=0o700,parents=True,exist_ok=True)
    # Lock is advisory and held for the lifetime of this process only.
    with (args.out.parent/".acb-watch.lock").open("a") as lock:
        try:fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        except BlockingIOError:raise ValueError("Наблюдатель уже работает в этом каталоге")
        args.out.mkdir(mode=0o700,exist_ok=False)
        print(f"Ход работы: {args.out}   Остановка: touch '{args.out}/STOP'",flush=True)
        for i in range(1,args.rounds+1):
            if halt.is_set():break
            path=args.out/f"round-{i:02d}"
            write(args.out/"current.txt",path.name+"\n")
            round_watch(args,path,halt)
            print((path/"brief.txt").read_text(),flush=True)
        write(args.out/"finished.txt",stamp(time.time())+"\n")
        return args.out
