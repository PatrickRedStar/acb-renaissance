"""Incremental, local work queue for a running agent. No outgoing requests."""
import datetime as dt
import json
import time
from timeline import write, encode, elapsed


def _read_events(path, state):
    # Only complete lines are committed. New clip metadata may arrive after an alarm.
    pending = state["pending"]
    sent = state["sent"]
    with path.open("rb") as stream:
        stream.seek(state["byte"])
        while True:
            line = stream.readline()
            if not line.endswith(b"\n"):
                break
            state["byte"] = stream.tell()
            row = json.loads(line)
            key = row["id"]
            if row["kind"] == "pause":
                continue
            if key not in sent or (row["image"] and not sent[key]):
                pending[key] = row


def _priority(pair):
    _, v = pair
    return (v["ms"] > 50, v["kind"] == "shimmer", v["kind"] == "flash",
            v["count"] > 3, v["ms"] > 100/3, bool(v["image"]),
            v["ms"] or v["score"], v["count"])


def next_batch(folder, wait=0, peek=False):
    if not folder.is_dir():
        raise ValueError("Нет такого каталога наблюдения")
    cursor = folder / ".reviewed.json"
    old = json.loads(cursor.read_text()) if cursor.is_file() else {}
    deadline = time.monotonic() + max(0, min(wait, 1800))
    while True:
        candidates = []
        rounds = sorted(folder.glob("round-*/events.jsonl"))
        direct = not rounds and (folder/"events.jsonl").exists()
        if direct:
            rounds = [folder/"events.jsonl"]
        finished = (folder/"finished.txt").exists()
        for f in rounds:
            run = f.parent
            complete = finished or direct or f != rounds[-1]
            state = old.setdefault(run.name, {"byte": 0, "pending": {}, "sent": {}})
            _read_events(f, state)
            now = time.time()
            for v in state["pending"].values():
                if not complete and not v["image"] and v.get("wall_time"):
                    if now - dt.datetime.fromisoformat(v["wall_time"]).timestamp() < 6:
                        continue
                candidates.append((run, v))
        candidates.sort(key=_priority, reverse=True)
        if finished or direct or time.monotonic() >= deadline or any(
            v["kind"] != "stutter" or v["ms"] > 100/3 or v["count"] > 3
            for _, v in candidates
        ):
            break
        time.sleep(min(4, max(0, deadline-time.monotonic())))
    if not candidates:
        print("Новых эпизодов нет." + (" Наблюдение завершено." if finished else ""))
    else:
        print(f"К проверке {len(candidates)}. Показаны приоритетные эпизоды.")
    indices={}
    for run, v in candidates[:8]:
        if run not in indices:
            index=run/"engine.jsonl"
            merged={}
            if index.exists():
                with index.open() as stream:
                    for line in stream:
                        try:
                            r=json.loads(line)
                            if r.get("id"):merged[r["id"]]=r
                        except ValueError:pass
            indices[run]=merged
        entry = old[run.name]
        entry["sent"][v["id"]] = bool(v["image"])
        del entry["pending"][v["id"]]
        item = {k: v.get(k) for k in ("id", "kind", "build", "ms", "score", "count", "detail",
                                     "box", "context", "wall_time")}
        item.update(folder=str(run), time=elapsed(v["at"]), image=v["image"], clip=v["clip"])
        rec=indices[run].get(v["id"])
        if rec:
            m=rec.get("match") or {}
            item["engine"]={"status":rec["status"],"path":rec.get("path"),"first_signal_at":rec.get("at"),
                            "frame":m.get("frame"),"run_id":m.get("id"),"delta_ms":m.get("delta_ms"),
                            "interval_ms":m.get("interval_ms"),"module":m.get("module"),
                            "location":(m.get("location") or {}).get("summary")}
        print(encode(item))
    if not peek and rounds:
        write(cursor, encode(old))
