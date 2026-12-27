"""Optional, passive correlation of live Timeline events with the D3D9 ring."""
from concurrent.futures import ThreadPoolExecutor
import gzip
import json
import os
from pathlib import Path
import queue
import stat
import threading
import time


def _reader(path):
    # Video, timing and watch without a producer must work without the parser.
    from d3d9.trace9 import Reader
    return Reader(path)


def _identity(path):
    s = path.stat(follow_symlinks=False)
    if not stat.S_ISREG(s.st_mode):
        raise ValueError("not a regular telemetry file")
    return s.st_dev, s.st_ino, s.st_size


class TraceBridge:
    """Install after media.Buffer. Only a small immutable-by-value input is queued."""
    def __init__(self, timeline, game):
        self.t = timeline
        self.source = Path(game) / "acbw.bin"
        self.remaining = 32
        self.pending = queue.Queue(maxsize=16)
        self.overflow = queue.Queue(maxsize=32)
        # A megabyte of draws may take longer to serialize than the lifetime
        # of a neighbouring incident. Pull it from the ring before compressing.
        self.encoder = ThreadPoolExecutor(max_workers=1, thread_name_prefix="acbw-gzip")
        self.heavy = threading.BoundedSemaphore(4)
        self.index_lock = threading.Lock()
        self.skipped = 0
        self.previous = timeline.rhythm
        self.worker = threading.Thread(target=self._run, name="acbw-engine", daemon=True)
        self.worker.start()
        timeline.rhythm = self.offer

    def offer(self, event):
        # Timeline mutates the representative event as a group grows. Anchor
        # the trace at its first signal while this frame is still in the ring.
        if event["count"] == 1:
            item = {k: event[k] for k in ("id", "at", "kind", "ms")}
            try:
                self.pending.put_nowait(item)
            except queue.Full:
                try:
                    self.overflow.put_nowait(item)
                except queue.Full:
                    self.skipped += 1
        if self.previous:
            self.previous(event)

    def close(self):
        if self.t.rhythm == self.offer:
            self.t.rhythm = self.previous
        self.pending.put(None)
        self.worker.join()
        self.encoder.shutdown()
        if self.skipped:
            self.t.note += f" Не записано привязок к движку: {self.skipped}."

    def _read(self, item, result):
        token = _identity(self.source)
        epoch = self.t.start + item["at"]
        # Give the producer up to two 60 Hz updates to publish the right-hand
        # neighbours. For a video alert that delay has usually elapsed already.
        delay = min(.038, epoch + .038 - time.time())
        if delay > 0:
            time.sleep(delay)
        # Reopen per group: neither a stale mapping nor a failed version check
        # can outlive a reconnect. Never compare a Windows PID with a Wine PID.
        reader = _reader(self.source)
        snapshot = None
        try:
            match = reader.match(epoch, max_ms=90)
            if not match or not abs(float(match["delta_ms"])) <= 90:
                result["status"] = "unmatched"
                return
            heavy = item["kind"] in ("flash", "shimmer") or (
                item["kind"] == "stutter" and item["ms"] > 100 / 3)
            if heavy and self.remaining:
                snapshot = reader.snapshot(match["frame"], radius=2)
                if snapshot.get("id", match["id"]) != match["id"]:
                    raise RuntimeError("session changed during snapshot")
            if _identity(self.source) != token:
                raise RuntimeError("telemetry file changed")
            result.update(status="match", match=match)
        finally:
            reader.close()
        return snapshot

    def _save(self, result, snapshot):
        try:
            dest = self.t.path / "engine" / (result["id"] + ".json.gz")
            dest.parent.mkdir(mode=0o700, exist_ok=True)
            tmp = dest.with_suffix(".tmp")
            try:
                # Stream into the buffered text wrapper: avoid a single large
                # JSON encoding pass holding the GIL for an entire frame.
                with gzip.open(tmp, "wt", encoding="utf-8", compresslevel=1) as stream:
                    json.dump(snapshot, stream, ensure_ascii=False, allow_nan=False,
                              separators=(",", ":"))
                os.replace(tmp, dest)
            finally:
                tmp.unlink(missing_ok=True)
            result.update(status="saved", path="engine/" + dest.name)
        except Exception as exc:
            result.update(status="error", reason=type(exc).__name__)
        finally:
            self.heavy.release()
        self._index(result)

    def _record(self, item, busy=False):
        result = dict(item, status="busy", match=None, path="")
        if not busy:
            try:
                snapshot = self._read(item, result)
                if snapshot is not None:
                    if self.heavy.acquire(blocking=False):
                        self.remaining -= 1
                        self.encoder.submit(self._save, result, snapshot)
                        return
                    result["reason"] = "encoder-busy"
            except (FileNotFoundError, PermissionError, ImportError) as exc:
                result.update(status="unavailable", reason=type(exc).__name__)
            except Exception as exc:
                # A partial write, incompatible parser or replaced ring must not
                # take down the independent timing/video observer.
                result.update(status="error", reason=type(exc).__name__)
        self._index(result)

    def _index(self, result):
        try:
            line = json.dumps(result, ensure_ascii=False, allow_nan=False)
            with self.index_lock, (self.t.path / "engine.jsonl").open("a", encoding="utf-8") as index:
                index.write(line + "\n")
        except (OSError, ValueError, TypeError):
            self.skipped += 1

    def _run(self):
        while True:
            item = self.pending.get()
            if item is not None:
                self._record(item)
            while True:
                try:
                    dropped = self.overflow.get_nowait()
                except queue.Empty:
                    break
                self._record(dropped, busy=True)
            if item is None:
                break
