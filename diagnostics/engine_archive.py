"""Drain low-volume D3D9 frame records so they survive the 4096-frame ring."""
import csv
import json
import threading
from pathlib import Path
from mesh_archive import MeshArchive

COLUMNS=("id","frame","epoch","module","interval_ms","present_ms","gpu_ms","before_draw_ms",
         "max_gap_ms","next_draw_id","after_draw_ms","draw_ms","draw_count","max_draw_ms",
         "max_draw_seq","create_vs_ms","create_ps_ms","create_tex_ms","tex_unlock_ms",
         "upload_ms","warm_ms","attach_ms","uploaded_bytes","queue_depth","probe_ms",
         "reset_ms","stage","flags")


def encode(value):
    # Keep both binary collectors independent of timeline's video dependencies.
    return json.dumps(value,ensure_ascii=False,allow_nan=False)


class FrameArchive:
    def __init__(self, path, source, start):
        self.path,self.source,self.start=Path(path),Path(source),start
        self.last=0
        self.run=None
        self.identity=None
        self.mesh=MeshArchive(self.path,self.source.with_name("acbw-mesh.bin"))
        self.stop=threading.Event()
        self.file=None
        self.slow=None
        self.stats=dict(frames=0, over25=0, over50=0, missing=0, diagnostic=0, runs=0)
        self.thread=threading.Thread(target=self.worker,name="acbw-frame-archive",daemon=True)
        self.thread.start()

    def close(self):
        self.stop.set()
        self.thread.join()

    def worker(self):
        while True:
            final=self.stop.wait(1)
            try:
                if self.source.is_file() and not self.source.is_symlink():self.collect(final)
            except (OSError,ValueError,RuntimeError,ImportError) as e:
                self.stats["error"]=type(e).__name__
            if final:break
        self.mesh.close()
        for f in (self.file,self.slow):
            if f:f.close()

    def collect(self,final):
        from d3d9.trace9 import Reader, FRAME
        r=Reader(self.source)
        try:
            h=r._header()
            if not h or not h[4]:return
            newest=h[4]
            # Leave headroom for lazy, non-blocking timestamp queries.
            end=newest if final else max(0,newest-10)
            identity=(h[2],h[3],h[11])
            changed=self.identity!=identity
            if changed:
                latest=r._row(FRAME,newest)
                if latest is None or r._frame(h,latest)["epoch"]<self.start:return
            first=max(1,newest-FRAME[1]+1)
            gap=0 if changed else max(0,first-self.last-1)
            begin=max(first,1 if changed else self.last+1)
            if begin>end and not changed:
                if r._same(h):self.mesh.poll(h)
                return
            batch=[]
            for n in range(begin,end+1):
                row=r._row(FRAME,n)
                if row is None:
                    gap+=1
                else:
                    v=r._frame(h,row)
                    if v["epoch"]>=self.start:batch.append(v)
            first_frame=1
            if changed:
                if batch:first_frame=batch[0]["frame"]
                else:
                    # The accepted observations may all be in the ten-frame
                    # GPU tail. Locate the start without consuming this tail.
                    first_frame=newest
                    for n in range(max(first,end+1),newest):
                        row=r._row(FRAME,n)
                        if row is not None and r._frame(h,row)["epoch"]>=self.start:
                            first_frame=n
                            break
            if not r._same(h):return
            if changed:self.stats["runs"]+=1
            self.run,self.last=h[2],end
            self.identity=identity
            self.stats["missing"]+=gap
        finally:r.close()
        self.mesh.poll(h,first_frame)
        if not batch:return
        if self.file is None:
            self.file=(self.path/"engine-frames.csv").open("w",encoding="utf-8",newline="")
            self.slow=(self.path/"engine-slow.jsonl").open("w",encoding="utf-8")
            self.writer=csv.writer(self.file)
            self.writer.writerow(COLUMNS)
        for row in batch:
            v=dict(row,flags="|".join(row["flags"]),stage=row["location"]["stage"])
            self.writer.writerow([v[k] for k in COLUMNS])
            self.stats["frames"]+=1
            if row["location"]["diagnostic"]:self.stats["diagnostic"]+=1
            if row["interval_ms"]>25:
                self.stats["over25"]+=1
                self.stats["over50"]+=int(row["interval_ms"]>50)
                self.slow.write(encode(row)+"\n")
        self.file.flush()
        self.slow.flush()
        self.stats.update(last_frame=self.last,run_id=self.run,last_epoch=batch[-1]["epoch"])
        tmp=self.path/"engine-status.json.tmp"
        tmp.write_text(encode(self.stats),encoding="utf-8")
        tmp.replace(self.path/"engine-status.json")
