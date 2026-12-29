"""Drain optional mesh telemetry on FrameArchive's one-second heartbeat.

Snapshots use the producer's fixed layout for tools/mesh_times.py. The index
identifies each newly covered sequence range. Never sum overlapping reports.
"""
import json
import os
from pathlib import Path
import stat
import struct
import tempfile


BLOCK = struct.Struct("<16I")
CAPACITY = 4096
THRESHOLD = CAPACITY * 3 // 4
SIZE = (CAPACITY + 1) * BLOCK.size


def _read(source, identity, after):
    """Never follow a link, wait on a pipe or map a file that may be truncated."""
    try:
        fd = os.open(source, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW)
    except FileNotFoundError:
        return None
    try:
        st = os.fstat(fd)
        if not stat.S_ISREG(st.st_mode) or st.st_size != SIZE:
            return None
        head = BLOCK.unpack(os.pread(fd, BLOCK.size, 0))
        if (head[:2] != (0x314D4253, 1) or any(head[6:]) or head[4] <= after or
                (head[2], head[3], head[5]) != identity):
            return None
        data = os.pread(fd, SIZE, 0)
        check = BLOCK.unpack(os.pread(fd, BLOCK.size, 0))
        if len(data) != SIZE:
            return None
        copied = BLOCK.unpack_from(data)
        if (head[:4] != copied[:4] or head[5:] != copied[5:] or
                check[:4] != copied[:4] or check[5:] != copied[5:] or
                not head[4] <= copied[4] <= check[4]):
            return None
        return copied[4], data
    finally:
        os.close(fd)


def _publish(path, data, replace=False):
    """Atomic visibility, including cleanup if the archive fills up."""
    tmp = tempfile.NamedTemporaryFile(dir=path.parent, delete=False)
    try:
        with tmp:
            tmp.write(data)
        if replace:
            os.replace(tmp.name, path)
        else:
            os.link(tmp.name, path)
    finally:
        Path(tmp.name).unlink(missing_ok=True)


def _append(path, entry):
    flags = os.O_APPEND | os.O_CREAT | os.O_WRONLY | os.O_NOFOLLOW | os.O_NONBLOCK
    with os.fdopen(os.open(path, flags, 0o600), "ab", buffering=0) as stream:
        st = os.fstat(stream.fileno())
        if not stat.S_ISREG(st.st_mode) or st.st_nlink != 1:
            raise OSError("unsafe mesh index")
        line = (json.dumps(entry) + "\n").encode()
        if stream.write(line) != len(line):
            stream.truncate(st.st_size)
            raise OSError("incomplete mesh index")


class MeshArchive:
    def __init__(self, path, source):
        self.path, self.source = Path(path), Path(source)
        self.identity = self.pending = None
        self.last = self.seen = 0
        self.stats = dict(schema=1, runs=0, snapshots=0, rows=0, missing=0, overlap=0,
                          torn=0, invalid=0, prestart=0, errors=0, index="mesh-index.jsonl",
                          coverage="Снимки перекрываются. Учитывать только first_new..last "
                                   "каждого снимка по порядку в пределах segment. "
                                   "missing считает невидимые номера до начала снимка, "
                                   "включая неизвестную часть до первой записи. "
                                   "Слоты до старта наблюдения обнулены и выглядят как torn.")

    def _error(self, exc):
        self.stats["errors"] += 1
        self.stats["last_error"] = type(exc).__name__

    def poll(self, engine, first_frame=1):
        """Only called for a validated engine run with a frame in this capture."""
        identity = engine[2], engine[3], engine[11]
        if not all(identity):
            return
        try:
            if identity != self.identity:
                self._save("switch")
                self.identity, self.first_frame = identity, first_frame
                self.last = self.seen = 0
                self.stats["runs"] += 1
            sample = _read(self.source, identity, self.seen)
            if sample is None:
                return
            # A burst since the last poll can overwrite the start of the
            # unsaved interval. Rescue the previous poll before replacing it.
            if sample[0] - self.last > CAPACITY:
                self._save("rescue")
            self.seen, self.pending = sample[0], sample
            if self.seen - self.last >= THRESHOLD:
                self._save("pressure")
        except (OSError, ValueError, struct.error) as exc:
            self._error(exc)

    def close(self):
        # Also flush if the two producer files disappeared before the final poll.
        try:
            self._save("close")
        except (OSError, ValueError, struct.error) as exc:
            self._error(exc)

    def _save(self, reason):
        if self.pending is None:
            return
        end, data = self.pending
        first = max(1, end - CAPACITY + 1)
        begin = max(first, self.last + 1)
        counts = dict(overlap=begin - first, missing=max(0, first - self.last - 1),
                      rows=0, torn=0, invalid=0, prestart=0)
        # A watcher may start midway through an existing run. Keep absolute
        # sequence numbers for joins, without including earlier chunks in reports.
        for seq in range(first, end + 1):
            offset = BLOCK.size * (1 + (seq & (CAPACITY - 1)))
            row = BLOCK.unpack_from(data, offset)
            if row[0] != seq or row[-1] != seq:
                kind = "torn"
            elif row[1] < self.first_frame:
                kind = "prestart"
                if isinstance(data, bytes):
                    data = bytearray(data)
                data[offset:offset + BLOCK.size] = bytes(BLOCK.size)
            elif row[13] > 5:
                kind = "invalid"
            else:
                kind = "rows"
            if seq >= begin:
                counts[kind] += 1
        if counts["prestart"] == end - begin + 1:
            self.pending = None
            return
        number = self.stats["snapshots"] + 1
        filename = f"acbw-mesh-{number:06d}.bin"
        entry = dict(file=filename, segment=self.stats["runs"], run_id=self.identity[0],
                     first=first, first_new=begin, last=end, reason=reason, **counts)
        # Publish only complete snapshots. A fresh capture must not overwrite
        # an existing numbered file if the destination was accidentally reused.
        _publish(self.path / filename, data)
        try:
            _append(self.path / "mesh-index.jsonl", entry)
        except OSError:
            (self.path / filename).unlink()
            raise
        self.last, self.pending = end, None
        self.stats.update(snapshots=number, latest=entry)
        for name, count in counts.items():
            self.stats[name] += count
        _publish(self.path / "mesh-status.json",
                 json.dumps(self.stats, ensure_ascii=False).encode(), replace=True)


def summarize_capture(folder):
    """Run after capture shutdown. Older standalone watchers can lack the offline tool."""
    import csv
    import runpy
    folder=Path(folder)
    if not (folder/'mesh-index.jsonl').is_file():
        return None
    tool=Path(__file__).resolve().parents[1]/'tools'/'mesh_times.py'
    try:
        stats=runpy.run_path(str(tool))['report'](folder)
        peak=max((r['total_ms'] for r in stats['slowest_frames']),default=0.)
        result=dict(rows=stats['rows'],frames=stats['frames'],peak=peak,
                    matches=stats['matched_frames'],partial=stats['partial'],
                    gt25=stats['coincidences']['interval_gt25'],gt50=stats['coincidences']['interval_gt50'])
        with (folder/'mesh-report.json').open('x',encoding='utf-8') as f:
            json.dump(stats,f,indent=2,allow_nan=False)
        return result
    except (OSError,ValueError,TypeError,KeyError,ImportError,csv.Error,OverflowError,struct.error):
        return dict(unavailable=True)
