"""Optional SBR1 snapshots on the existing FrameArchive worker, never in the game."""
from collections import Counter
import csv
import json
import os
from pathlib import Path
import runpy
import stat
import struct
import sys

from d3d9 import trace9
from engine_archive import FrameArchive
from mesh_archive import BLOCK, CAPACITY, SIZE, _publish


MAGIC = 0x31524253
TOOLS = Path(__file__).resolve().parents[1] / "tools"
READ_ERRORS = (OSError, ValueError, struct.error)


def _header(path, length, layout, read_data=None):
    """Read an ordinary file only. Reject replacements and mid-copy changes."""
    fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW)
    try:
        info = os.fstat(fd)
        if not stat.S_ISREG(info.st_mode) or info.st_size != length:
            raise ValueError("unexpected source type or size")
        h = layout.unpack(os.pread(fd, layout.size, 0))
        data = None
        if read_data and read_data(h):
            data = os.pread(fd, length, 0)
            if (len(data) != length or layout.unpack_from(data) != h or
                    layout.unpack(os.pread(fd, layout.size, 0)) != h):
                raise ValueError("map publication in progress")
        if not os.path.samestat(info, path.stat(follow_symlinks=False)):
            raise ValueError("source changed")
        return h, data
    finally:
        os.close(fd)


def _analyzer():
    # Tool discovery is local to this installation. Never run a file from
    # the game directory or from a captured archive.
    tool = TOOLS / "map_times.py"
    if (TOOLS.is_symlink() or any(p.is_symlink() or not p.is_file()
                                 for p in (tool, TOOLS / "mesh_times.py"))):
        return None
    sys.path.insert(0, str(TOOLS))
    try:
        return runpy.run_path(str(tool))["report"]
    finally:
        sys.path.pop(0)


class MapCapture:
    """One bounded in-memory candidate, saved only on a switch or shutdown."""

    def __init__(self, path, source):
        self.path, self.source = Path(path), Path(source)
        self.ring = self.source.with_name("acbw-map.bin")
        self.identity = self.data = None
        self.last = self.end = 0
        self.saved = []
        self.partial = self.final_checked = False
        self.runs = Counter()

    def poll(self, identity, first, final_frame=None):
        if not identity or not all(identity) or first <= 0:
            return
        if identity != self.identity:
            self.flush()
            self.identity, self.first = identity, first
            self.last = self.end = 0
            self.final_checked = False
            self.runs[identity[0]] += 1
        try:
            def newer(h):
                if (h[:2] != (MAGIC, 1) or any(h[6:]) or not h[4] or h[4] < self.last
                        or (h[2], h[3], h[5]) != identity):
                    raise ValueError("unrelated or uninitialized map ring")
                return h[4] > self.last

            h, data = _header(self.ring, SIZE, BLOCK, newer)
            # FrameArchive has validated the lower boundary against the
            # capture epoch. Confirm the same identity after the ring copy.
            current, _ = _header(self.source, trace9.LENGTH, trace9.HEADER)
            if (current[:2] != (trace9.MAGIC, trace9.VERSION) or
                    (current[2], current[3], current[11]) != identity or
                    current[4] < max(self.first, self.end)):
                raise ValueError("engine changed")
            # The producer may advance between the final CSV drain and
            # this copy. Never admit frames beyond that observed boundary.
            self.end = current[4] if final_frame is None else min(current[4], final_frame)
            self.final_checked = final_frame is not None
            if data is not None:
                self.last, self.data = h[4], data
        except READ_ERRORS:
            # Missing/disabled telemetry is normal. Retain the last checked
            # buffer if the writer disappears during shutdown.
            if self.data is not None:
                self.partial = True

    def flush(self):
        if self.data is None:
            return
        data, self.data = self.data, None
        out = bytearray(SIZE)
        out[:BLOCK.size] = data[:BLOCK.size]
        before = after = torn = kept = 0
        for seq in range(max(1, self.last - CAPACITY + 1), self.last + 1):
            off = BLOCK.size * (1 + (seq & (CAPACITY - 1)))
            row = BLOCK.unpack_from(data, off)
            if row[0] != seq or row[-1] != seq:
                torn += 1
            elif row[1] < self.first:
                before += 1
            elif row[1] > self.end:
                after += 1
            else:
                out[off:off+BLOCK.size] = data[off:off+BLOCK.size]
                kept += 1
        if not kept:
            return
        if not self.final_checked:
            self.partial = True
        name = f"acbw-map-{len(self.saved) + 1:06d}.bin"
        try:
            _publish(self.path / name, out)
        except OSError:
            self.partial = True
            return
        # The offline reader sees all discarded slots as torn, so retain
        # separate counts to distinguish intentional masks from corruption.
        self.saved.append((self.identity[0], dict(file=name, before_start=before,
                                                 unpresented=after, torn=torn,
                                                 cached_tail=not self.final_checked)))

    def summarize(self):
        """Return plain text for Timeline.note. Called after the CSV is closed."""
        if not self.saved:
            return ""
        try:
            analyze = _analyzer()
            if analyze is None:
                return " Снимки загрузки карт сохранены. Анализатор отсутствует."
            frames = self.path / "engine-frames.csv"
            captures = []
            rows = errors = matches = 0
            read_peak = 0.
            partial = self.partial
            for run, entry in self.saved:
                csv_path = frames if self.runs[run] == 1 and frames.is_file() else None
                stats = analyze(self.path / entry["file"], csv_path)
                rows += stats["rows"]
                errors += stats["errors"]
                matches += stats["matched_frames"]
                partial |= stats["partial"]
                peak = stats["phases"]["read"]["peak"]
                if peak:
                    read_peak = max(read_peak, peak["ms"])
                captures.append(dict(entry, report=stats))
            report = dict(schema=1, rows=rows, errors=errors, matched_frames=matches,
                          partial=partial, snapshots=captures, max_read_ms=read_peak,
                          coverage="Last retained ring per run. Masked slots count as torn in each report.")
            _publish(self.path / "map-report.json",
                     json.dumps(report, allow_nan=False, indent=2).encode())
            text = f" Вызовов загрузки карт — {rows}, ошибок — {errors}."
            if read_peak:
                text += f" Самое долгое чтение файла заняло {read_peak:.3f} мс."
            if partial:
                text += " Запись неполная."
            return text + " Подробности в map-report.json."
        except (OSError, ValueError, TypeError, KeyError, IndexError, AttributeError, ImportError, SyntaxError,
                RuntimeError, OverflowError, csv.Error, struct.error):
            return " Снимки загрузки карт сохранены. Разбор недоступен."


class MapFrameArchive(FrameArchive):
    """Use the accepted frame session; leave the mesh collector unchanged."""

    def __init__(self, path, source, start):
        self.maps = MapCapture(path, source)
        super().__init__(path, source, start)

    def collect(self, final):
        super().collect(final)
        identity = getattr(self, "identity", None)
        mesh = getattr(self, "mesh", None)
        if identity and identity == getattr(mesh, "identity", None):
            self.maps.poll(identity, getattr(mesh, "first_frame", 0), self.last if final else None)

    def close(self):
        super().close()
        self.maps.flush()
