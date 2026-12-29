"""Time domains: all event offsets in seconds from start. A redraw is not a GPU fence."""
import datetime as dt
import json
import math
import os
from collections import Counter
from pathlib import Path
import numpy as np


def write(path, data):
    tmp = path.with_suffix(path.suffix + ".tmp")
    tmp.write_text(data, encoding="utf-8")
    os.replace(tmp, path)


def encode(x):
    return json.dumps(x, ensure_ascii=False, allow_nan=False)


def stamp(epoch):
    return dt.datetime.fromtimestamp(epoch).astimezone().isoformat(timespec="milliseconds")


def elapsed(t):
    m, s = divmod(round(t,3), 60)
    return f"{int(m):02d}:{s:06.3f}"


class Timeline:
    def __init__(self, path, mode, start, build="неизвестно", note=""):
        self.path, self.mode, self.start, self.build = Path(path), mode, start, build
        self.path.mkdir(mode=0o700, parents=True, exist_ok=False)
        self.note = note
        self.last = None
        self.end = 0.0
        self.times = []
        self.buckets = {}
        self.events = []
        self.latest = {}
        self.pause_count = self.duplicates = self.unordered = self.focus_breaks = 0
        self.vframes = self.dropped = 0
        self.vfps = self.vsecs = 0
        self.f = (self.path/"frames.csv").open("w", encoding="utf-8")
        self.f.write("elapsed_s,interval_ms,build\n")
        self.e = (self.path/"events.jsonl").open("w", buffering=1, encoding="utf-8")
        self.incidents = (self.path/"signals.jsonl").open("w", buffering=1, encoding="utf-8")
        self.context = {}
        self.rhythm = None

    def signal(self, at, kind, ms=0., score=0., box=None, detail=""):
        at = max(0., round(float(at), 6))
        self.end = max(self.end, at)
        prev = self.latest.get(kind)
        near = True
        if box and prev:
            a,b,w,h = prev["box"]
            near = abs(a + w/2 - box[0] - box[2]/2)<70 and abs(b+h/2-box[1]-box[3]/2)<50
        same = (prev and prev["build"]==self.build and 0 <= at-prev["last"] <=
                (0.65 if not box else 1.1) and at-prev["first"] < (2.0 if not box else 4.0)
                and near)
        # A new long pause is independently actionable, even when it follows
        # a cluster of small frame overruns. Never let a short precursor hide it.
        if same and kind=="stutter":
            if ms>50 and (prev["ms"]<=50 or at-prev["last"]>.16):
                same=False
            elif ms>100/3 and prev["ms"]<=100/3:
                same=False
        if same:
            obj=prev
            obj["count"]+=1
            obj["last"]=at
            ident=obj["id"]
        else:
            ident=f'E{len(self.events)+1:05d}'
            obj={"id":ident, "count":1, "first":at, "last":at, "clip":"", "image":""}
            self.events.append(obj)
            self.latest[kind]=obj
        item=dict(at=at,kind=kind,ms=round(float(ms),3),score=round(float(score),4),
                  box=box,detail=detail,build=self.build,context=dict(self.context))
        if self.mode != "video":
            item["wall_time"]=stamp(self.start+at)
        self.incidents.write(encode(dict(event=ident,**item))+"\n")
        if not same or ((ms or score) > (obj["ms"] or obj["score"]) and "evidence_at" not in obj):
            obj.update(item)
        self.record(obj)
        if self.rhythm: self.rhythm(obj)
        return obj

    def record(self, obj):
        self.e.write(encode(obj)+"\n")

    def gap(self):
        if self.last is not None:
            self.focus_breaks += 1
        self.last = None
        self.latest.clear()

    def frame(self, t, focused=True):
        self.end = max(self.end, t)
        if not focused:
            self.gap()
            return
        if self.last is None:
            self.last=t
            self.f.write(f"{t:.6f},,{self.build.replace(chr(44), chr(32))}\n")
            return
        ms=(t-self.last)*1000
        if ms<0:
            self.unordered+=1
            self.gap()
            return
        if ms<=2.000001:
            self.duplicates+=1
            return
        self.last=t
        ms=round(ms,4)
        self.f.write(f"{t:.6f},{ms:.4f},{self.build.replace(chr(44), chr(32))}\n")
        if ms>1000:
            self.pause_count+=1
            self.signal(t,"pause",ms=ms,detail="Длинная пауза, исключена из статистики. Проверить меню, загрузку, фокус и состояние захвата.")
            return
        self.times.append(ms)
        k=int(t//10)*10
        b=self.buckets.setdefault(k,dict(at=k,over25=0,over50=0,worst=0))
        b["worst"]=max(b["worst"],ms)
        b["over25"]+=int(ms>25)
        b["over50"]+=int(ms>50)
        if ms>25:
            self.signal(t,"stutter",ms=ms,detail="Задержка обновления окна. Сопоставить со сценой, загрузкой и журналом модуля.")

    def summary(self,status):
        x=np.asarray(self.times)
        pc=np.percentile(x,[50,95,99,99.9,100]) if x.size else [0]*5
        d=dict(mode=self.mode,started=stamp(self.start),duration=round(self.end,3),active=round(sum(self.times)*.001,3),
               build=self.build,frames=len(x),fps=round(1000/float(x.mean()),3) if x.size else 0,
               over25=int((x>25).sum()),over33=int((x>100/3).sum()),over50=int((x>50).sum()),
               over100=int((x>100).sum()),pauses=self.pause_count,focus_breaks=self.focus_breaks,
               duplicate_events=self.duplicates, nonmonotonic=self.unordered,video_frames=self.vframes,
               video_fps=round(self.vframes/self.vsecs,2) if self.vsecs else round(self.vfps,2),
               dropped=self.dropped,status=status,note=self.note,buckets=list(self.buckets.values()),
               grouped=dict(Counter(e["kind"] for e in self.events)))
        if getattr(self,"mesh",None): d["mesh"]=self.mesh
        d.update({k:round(float(v),3) for k,v in zip(("p50","p95","p99","p999","worst"),pc)})
        return d

    def save(self,status):
        from report import render
        self.f.flush()
        s=self.summary(status)
        write(self.path/"summary.json",json.dumps(s,ensure_ascii=False,indent=2))
        chosen=[]
        for kind in ("stutter","shimmer","flash","pause"):
            batch=sorted((e for e in self.events if e["kind"]==kind),
                         key=lambda e:(-(e["ms"] or e["score"]),-e["count"]))
            picked=batch[:(18 if kind!="pause" else 3)]
            if kind=="stutter":
                picked.extend(r for r in sorted(batch,key=lambda r:-r["count"])[:3] if r not in picked)
            ids={r["id"] for r in picked}
            picked.extend([r for r in batch if r["image"] and r["id"] not in ids][:5])
            chosen.extend(picked)
        write(self.path/"review.json",json.dumps(chosen,ensure_ascii=False,indent=2))
        write(self.path/"index.html",render(s,self.events if len(self.events)<=200 else chosen))
        write(self.path/"brief.txt",brief(s,chosen))
        return s

    def close(self):
        self.f.close()
        self.e.close()
        self.incidents.close()


def brief(s, events):
    lines=[f'{s["started"]}   {s["status"]}   {s["build"]}',f'От начала {elapsed(s["duration"])}. Время по интервалам {s["active"]:.1f} с.']
    if s["frames"]:
        lines += [f'Обновления окна {s["fps"]:.2f}/с. p99 {s["p99"]:.2f} мс, p99,9 {s["p999"]:.2f} мс, максимум {s["worst"]:.2f} мс.',
                  f'Дольше 25 / 33,33 / 50 / 100 мс  {s["over25"]} / {s["over33"]} / {s["over50"]} / {s["over100"]}. Пауз свыше секунды {s["pauses"]}.']
    else: lines+=["Данных о времени обновления окна нет."]
    lines.append(f'Кадров видео {s["video_frames"]}. Пропусков очереди {s["dropped"]}.')
    if s["note"]: lines.append(s["note"])
    for kind,name in [("stutter","Задержки"),("shimmer","Мерцание"),("flash","Вспышки"),("pause","Паузы")]:
        batch=[e for e in events if e["kind"]==kind]
        if not batch:continue
        lines.append(f'{name} · всего эпизодов {s["grouped"][kind]}. В начале самые важные')
        for e in batch[:4]:
            m=f'{e["ms"]} мс' if e["ms"] else f'оценка {e["score"]} область {e["box"]}'
            lines.append(f'  {e["id"]}  {elapsed(e["at"])}  {m}  ×{e["count"]}  {e["clip"] or e["image"] or "без видео"}')
    lines.append("Сигналы требуют проверки. review.json содержит контекст, events.jsonl хранит обновления по id.")
    return "\n".join(lines)+"\n"


def read_timing(args):
    with open(args.file) as f:
        first=float(next(f))
        if not math.isfinite(first) or first<1e9:raise ValueError("Нужны Unix-секунды из fr.c, одна метка на строку.")
        t=Timeline(args.out,"timing",first,args.build,"Архив XDamage. Фокус окна неизвестен. Видео к этому журналу не привязано.")
        t.frame(0)
        gpu, lg = [], []
        if args.gpu:
            for l in Path(args.gpu).read_text().splitlines():
                v=l.split(",")
                sec=dt.datetime.strptime(v[0].strip(),"%Y/%m/%d %H:%M:%S.%f").timestamp()
                gpu.append([sec,float(v[1]),float(v[4])])
        if args.log:
            lg=np.loadtxt(args.log,ndmin=2)
        for l in f:
            if not l.strip():continue
            u=float(l)
            if not math.isfinite(u):raise ValueError("Повреждённая отметка времени")
            if t.last is not None and (u-first-t.last)>.025:
                t.context={}
                if gpu:
                    r=min(gpu,key=lambda z:abs(u-z[0]))
                    if abs(u-r[0])<1.6:
                        t.context.update(gpu_pct=r[1],vram_mb=r[2],sample_delta_s=round(r[0]-u,3))
                if len(lg):
                    piece=lg[np.abs(lg[:,0]-u)<=.5,1]
                    if len(piece)>1:t.context["log_lines_delta_1s"]=int(piece[-1]-piece[0])
            t.frame(u-first)
        t.save("Архив обработан")
        t.close()
        return t.path
