#!/usr/bin/env python3
"""Read only. Associate a sampled interval with draws, textures, and measured RGB."""
import argparse
import collections
import functools
import gzip
import json
from pathlib import Path
import struct
import sys
sys.dont_write_bytecode=True
from trace9 import DEFAULT_GAME


@functools.lru_cache(maxsize=2048)
def sampled_slots(shader_dir, ps):
    """Statically referenced PS 3.0 samplers. A conditional read can still be skipped."""
    if not ps or int(ps,16)==0:return None
    path=shader_dir/(f"{int(ps,16):08x}.ps")
    try:
        if path.stat().st_size>131072:return None
        raw=path.read_bytes()
        words=struct.unpack("<"+"I"*(len(raw)//4),raw)
        if words[0]!=0xffff0300:return None
        i=1
        slots=set()
        while i<len(words):
            tok=words[i]
            op=tok&65535
            if op==65535:return frozenset(slots)
            if op==65534:
                i+=1+((tok>>16)&32767)
                continue
            n=(tok>>24)&15
            # TEXLD, TEXLDD, TEXLDL. Predicated or relative addressing is ambiguous.
            if op in (66,93,95):
                if tok&(1<<28) or n<3:return None
                arg=words[i+3]
                if arg&(1<<13) or (((arg>>28)&7)|((arg>>8)&24))!=10:return None
                slots.add(arg&2047)
            i+=1+n
    except (OSError,ValueError,struct.error,IndexError):
        return None
    return None


def texture_list(m,game):
    slots=sampled_slots(game/"gfx_sh",m.get("ps"))
    return [(v["slot"],v["type"],v["id"]) for v in m["textures"] if slots is None or v["slot"] in slots]


def label(m,game):
    tex=texture_list(m,game)
    tags=" ".join(f"s{s}={kind}:{h}" for s,kind,h in tex) or "—"
    return f'VS {m["vs"]}  PS {m["ps"]}  RT {m["rt"]}  текстуры {tags}'


def changes(s,game):
    """A B A on aligned draw indices, with stable RT, geometry size and kind.
    This is supporting evidence, not proof of spatial coverage or causation."""
    frames={v["frame"]:v for v in s["frames"]}
    groups=collections.defaultdict(dict)
    mats=s["materials"]
    for row in s["draws"]:
        if row["material"] not in mats:continue
        groups[row["frame"]][row["draw_id"]]=row
    for t,b in groups.items():
        prev=groups.get(t-1)
        nxt=groups.get(t+1)
        if not prev or not nxt:continue
        if len({frames[i]["module"] for i in [t-1,t,t+1]})>1:continue
        for num,v in b.items():
            if num not in prev or num not in nxt:continue
            u,w=prev[num],nxt[num]
            if u["material"]==v["material"]==w["material"]:continue
            if len({(a["kind"],a["primitive_type"],a["primitives"]) for a in (u,v,w)})!=1:continue
            a,m,c=(mats[x["material"]] for x in (u,v,w))
            if a["rt"]!=m["rt"] or a["rt"]!=c["rt"]:continue
            if any(x["unknown_shader"] for x in (a,m,c)):continue
            differences=[]
            for key in ("vs","ps"):
                if a[key]==c[key]!=m[key]:
                    differences.append(f'{key.upper()} {a[key]} → {m[key]} → {c[key]}')
            def stable(x):
                return {slot:(kind,value) for slot,kind,value in texture_list(x,game) if kind!="com"}
            ta,tb,tc=map(stable,(a,m,c))
            for slot in ta.keys()&tb.keys()&tc.keys():
                if ta[slot]==tc[slot]!=tb[slot]:
                    differences.append(f's{slot} {ta[slot][1]} → {tb[slot][1]} → {tc[slot][1]}')
            if differences:yield t,num,m,", ".join(differences)


def summarize(s,game):
    rows=s.get("pixels",[])
    for warning in s.get("warnings",[]):print("Пропуск данных —",warning)
    if "frames" in s:
        target=s["frame"]
        print(f'Запуск {s["id"]} · целевой кадр {target}')
        lookup={d["seq"]:d for d in s["draws"]}
        for r in s["frames"]:
            if abs(r["frame"]-target)>2:continue
            print(f'{"→" if r["frame"]==target else " "} #{r["frame"]}  {r["interval_ms"]:.2f} мс  {r["location"]["summary"]}')
            if r["frame"]!=target:continue
            print(f'   Модуль {r["module"] or "не зафиксирован"} · отрисовок {r["draw_count"]} · очередь HD {r["queue_depth"]}')
            if r["max_draw_seq"] in lookup:
                row=lookup[r["max_draw_seq"]]
                if row["material"] in s["materials"]:
                    print(f'   Самый долгий вызов на CPU №{row["draw_id"]} · {row["draw_ms"]:.4f} мс · {label(s["materials"][row["material"]],game)}')
            for k,t,v in (("Создание PS","slow_ps_ms","slow_ps"),("Создание VS","slow_vs_ms","slow_vs"),("UnlockRect","slow_unlock_ms","slow_tex")):
                if r[t]>=.25:print(f'   {k}  {r[t]:.3f} мс  {r[v]}')
        found=list(changes(s,game))
        print(f'Временных смен ресурса с возвратом за три кадра — {len(found)}.')
        for t,idx,m,change in found[:8]:
            print(f'   #{t} вызов №{idx} · {change} · {label(m,game)}')
        if found:print("Одинаковый порядковый номер и число примитивов не гарантируют тот же объект. Проверьте участок по пикселям.")
    if rows:
        valid=[r for r in rows if not r["error"]]
        hits=sorted((r for r in valid if r["changed"]),key=lambda r:-r["max_delta"])
        print(f'Замеры RGB · изменили участок {len(hits)} · без изменения {len(valid)-len(hits)} · ошибок {len(rows)-len(valid)}')
        for r in hits[:12]:
            print(f'   #{r["frame"]} вызов №{r["draw_id"]} · {r["changed"]}/64 · {r["before"]} → {r["after"]} · {label(r,game)}')
        if len(valid)!=len(rows):print("Ошибки",dict(collections.Counter(r["error"] for r in rows if r["error"])))
    else:print("Покрытие участка не измерялось. Для повторяющейся сцены доступна команда probe --pixels.")
    print("Текстуры показаны по статическим обращениям PS 3.0, при отсутствии байткода — по привязкам. Изменение RGB подтверждает запись в RT0, но не причину мерцания.")


if __name__=="__main__":
    cli=argparse.ArgumentParser(description="Анализ снимка ACB Watch без подключения к игре")
    cli.add_argument("snapshot",type=Path,help="engine/E00001.json.gz или JSON от inspect / pixels")
    cli.add_argument("--game",type=Path,default=DEFAULT_GAME)
    args=cli.parse_args()
    try:
        op=gzip.open if args.snapshot.suffix==".gz" else open
        with op(args.snapshot,"rt",encoding="utf-8") as f:obj=json.load(f)
        if not ("pixels" in obj or "draws" in obj):raise ValueError("Ожидается отчёт inspect, pixels или событие engine")
        summarize(obj,args.game)
    except (OSError,ValueError,KeyError,TypeError) as e:
        cli.exit(1,f"Ошибка чтения снимка — {e}\n")
