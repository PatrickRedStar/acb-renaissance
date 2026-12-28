"""Optional SBR1 and SBT1–3 snapshots on the existing FrameArchive worker."""
from collections import Counter
import json
import os
from pathlib import Path
import runpy
import stat
import struct
import sys

from d3d9 import trace9
from engine_archive import FrameArchive
from mesh_archive import BLOCK, CAPACITY, _publish


MAGIC = 0x31524253
TOOLS = Path(__file__).resolve().parents[1] / "tools"
READ_ERRORS = (OSError, ValueError, struct.error)


def _header(path, length, layout, read_data=None, *, recheck=False):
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
            if len(data) != length or layout.unpack_from(data) != h:
                raise ValueError("ring publication in progress")
        if (data is not None or recheck) and layout.unpack(os.pread(fd, layout.size, 0)) != h:
            raise ValueError("ring publication in progress")
        if not os.path.samestat(info, path.stat(follow_symlinks=False)):
            raise ValueError("source changed")
        return h, data
    finally:
        os.close(fd)


def _analyzer(kind="map"):
    # Tool discovery is local to this installation. Never run a file from
    # the game directory or from a captured archive.
    tool = TOOLS / f"{kind}_times.py"
    if (TOOLS.is_symlink() or any(p.is_symlink() or not p.is_file()
                                 for p in (tool, TOOLS / "mesh_times.py"))):
        return None
    sys.path.insert(0, str(TOOLS))
    try:
        return runpy.run_path(str(tool))["report"]
    finally:
        sys.path.pop(0)


class _RingCapture:
    """One bounded in-memory candidate, saved only on a switch or shutdown."""

    def __init__(self, path, source):
        self.path, self.source = Path(path), Path(source)
        self.ring = self.source.with_name(f"acbw-{self.kind}.bin")
        self.size = self.block.size * (CAPACITY + 1)
        self.identity = self.data = None
        self.last = self.end = 0
        self.saved = []
        self.partial = self.final_checked = False
        self.runs = Counter()

    def _layout(self, h):
        return h[1] == 1 and not any(h[6:])

    def _read_ring(self, identity, final):
        previous = self.block.unpack_from(self.data) if self.data is not None else None

        def newer(h):
            if (h[0] != self.magic or not self._layout(h) or not h[4] or h[4] < self.last
                    or (h[2], h[3], h[5]) != identity or (previous and previous[1] != h[1])):
                raise ValueError("unrelated or uninitialized ring")
            # SBT2 and SBT3 backfills can change h[6] without advancing h[4].
            return h != previous

        # On the last poll even an unchanged stream header merits a second
        # look. Retry once on concurrent publication, then keep the cached tail.
        closing = final and self.paired
        try:
            return _header(self.ring, self.size, self.block, newer, recheck=closing)
        except ValueError:
            if not closing:
                raise
            return _header(self.ring, self.size, self.block, newer, recheck=True)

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
            h, data = self._read_ring(identity, final_frame is not None)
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
        out = bytearray(self.size)
        width = self.block.size
        out[:width] = data[:width]
        before = after = torn = kept = invalid_pair = 0
        for seq in range(max(1, self.last - CAPACITY + 1), self.last + 1):
            off = width * (1 + (seq & (CAPACITY - 1)))
            row = self.block.unpack_from(data, off)
            if row[0] != seq or row[-1] != seq:
                torn += 1
            # HD uploads occur after Present(N). The affected interval
            # closes at N+1, so wait for both boundaries before admitting it.
            elif self.paired and (not row[1] or row[2] != row[1] + 1):
                invalid_pair += 1
            elif row[1] < self.first:
                before += 1
            elif row[2 if self.paired else 1] > self.end:
                after += 1
            else:
                out[off:off+width] = data[off:off+width]
                kept += 1
        if not kept:
            return
        if not self.final_checked:
            self.partial = True
        name = f"acbw-{self.kind}-{len(self.saved) + 1:06d}.bin"
        try:
            _publish(self.path / name, out)
        except OSError:
            self.partial = True
            return
        # The offline reader sees all discarded slots as torn, so retain
        # separate counts to distinguish intentional masks from corruption.
        entry = dict(file=name, before_start=before, unpresented=after, torn=torn,
                     cached_tail=not self.final_checked)
        if self.paired:
            entry["invalid_pair"] = invalid_pair
        self.saved.append((self.identity[0], entry))

    def summarize(self):
        """Return plain text for Timeline.note. Called after the CSV is closed."""
        if not self.saved:
            return ""
        prefix = f" Снимки {self.title} сохранены."
        try:
            analyze = _analyzer(self.kind)
            if analyze is None:
                return prefix + " Анализатор отсутствует."
            frames = self.path / "engine-frames.csv"
            captures = []
            for run, entry in self.saved:
                csv_path = frames if self.runs[run] == 1 and frames.is_file() else None
                stats = analyze(self.path / entry["file"], csv_path)
                captures.append(dict(entry, report=stats))
            results = [c["report"] for c in captures]
            report = dict(schema=1, rows=sum(r["rows"] for r in results),
                          errors=sum(r["errors"] for r in results),
                          matched_frames=sum(r["matched_frames"] for r in results),
                          partial=self.partial or any(r["partial"] for r in results),
                          snapshots=captures,
                          coverage="Last retained ring per run. Masked slots count as torn in each report.")
            text = self.describe(report, results)
            name = self.kind + "-report.json"
            _publish(self.path / name, json.dumps(report, allow_nan=False, indent=2).encode())
            if report["partial"]:
                text += " Запись неполная."
            return text + f" Подробности в {name}."
        except (Exception, SystemExit):
            # An optional, separately installed tool must never suppress
            # the already captured engine CSV or the live timeline.
            return prefix + " Разбор недоступен."


class MapCapture(_RingCapture):
    kind, title = "map", "загрузки карт"
    magic, block, paired = MAGIC, BLOCK, False

    def describe(self, report, results):
        peaks = (r["phases"]["read"]["peak"] for r in results)
        peak = report["max_read_ms"] = max((p["ms"] for p in peaks if p), default=0.)
        text = f" Вызовов загрузки карт — {report['rows']}, ошибок — {report['errors']}."
        if peak:
            text += f" Самое долгое чтение файла заняло {peak:.3f} мс."
        return text


class StreamCapture(_RingCapture):
    kind, title = "stream", "очереди HD"
    magic, block, paired = 0x31544253, struct.Struct("<32I"), True

    def _layout(self, h):
        # SBT3 uses row[7] and row[23] for CPU times. The header layout
        # and even-revision rule are unchanged. Keep row bytes verbatim.
        if h[1] in (2, 3):
            return not (h[6] & 1) and not any(h[7:])
        return super()._layout(h)

    def describe(self, report, results):
        for key in ("skipped", "overwritten", "upload_frames", "foreground_ms", "background_read_ms"):
            report[key] = sum(r[key] for r in results)
        report["partial"] |= any(c["invalid_pair"] for c in report["snapshots"])
        peaks = (r["longest_frame"] for r in results)
        peak = max((p["foreground_ms"] for p in peaks if p), default=0.)
        report["max_foreground_ms"] = peak
        text = f" Записей очереди HD — {report['rows']}, ошибок — {report['errors']}."
        if peak:
            text += f" Максимум на потоке отрисовки после Present за кадр — {peak:.3f} мс."
        # One GPU timestamp span covers a group of transfers. It may
        # overlap CPU work, so keep its maximum separate from foreground_ms.
        gpu = [r["gpu"] for r in results if r.get("gpu")]
        if gpu:
            valid = sum(g.get("valid_groups", 0) for g in gpu)
            best = max((g["max_ms"] for g in gpu if g.get("max_ms") is not None), default=None)
            report["gpu"] = dict(valid_groups=valid, max_ms=best,
                                 partial=any(g.get("partial", False) for g in gpu))
            if valid and best is not None:
                text += f" Групп загрузки с метками GPU — {valid}, максимум — {best:.3f} мс."
        return text


class MapFrameArchive(FrameArchive):
    """Use the accepted frame session; leave the mesh collector unchanged."""

    def __init__(self, path, source, start):
        self.maps = MapCapture(path, source)
        self.stream = StreamCapture(path, source)
        super().__init__(path, source, start)

    def collect(self, final):
        super().collect(final)
        identity = getattr(self, "identity", None)
        mesh = getattr(self, "mesh", None)
        if identity and identity == getattr(mesh, "identity", None):
            for capture in (self.maps, self.stream):
                capture.poll(identity, getattr(mesh, "first_frame", 0), self.last if final else None)

    def close(self):
        super().close()
        self.maps.flush()
        self.stream.flush()
