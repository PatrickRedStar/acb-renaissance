#!/usr/bin/env python3
"""Read the acbw.bin v1 ring buffers. Only an explicit probe writes a request.

Frame i ends as the real Present(i) returns. The DLL's subsequent upload,
warm-up and module operations belong to interval i+1. CPU counters can nest.
"""
import argparse
import datetime
import json
import mmap
import os
from pathlib import Path
import secrets
import stat
import struct
import sys
import tempfile

MAGIC, VERSION, REQUEST = 0x39574241, 1, 0x39505241
HEADER = struct.Struct("<14I")
U32 = struct.Struct("<I")
FRAME = (4096, 4096, struct.Struct("<64I"))
DRAW = (FRAME[0] + FRAME[1]*FRAME[2].size, 262144, struct.Struct("<8I"))
MATERIAL = (DRAW[0] + DRAW[1]*DRAW[2].size, 65536, struct.Struct("<32I"))
PIXEL = (MATERIAL[0] + MATERIAL[1]*MATERIAL[2].size, 2048, struct.Struct("<32I"))
LENGTH = PIXEL[0] + PIXEL[1]*PIXEL[2].size
EPOCH = 116444736000000000
DEFAULT_GAME = Path.home()/".local/share/Steam/steamapps/common/Assassins Creed Brotherhood"
KINDS = {1: "DP", 2: "DIP", 3: "UP", 4: "IUP"}
FLAGS = {1: "dump", 2: "reset", 4: "attach", 8: "deep", 16: "thread_skips"}
ERRORS = ("неподдерживаемый формат", "несовпадение формата", "размер вне 8–65535",
          "нет пары", "сброс устройства", "чужое устройство", "неверный буфер")
AFTER = ("upload_ms", "warm_ms", "attach_ms")
TIMING = ("Интервал i заканчивается возвратом Present(i). В него входят upload, warm и attach "
          "из кадра i−1. Самый долгий участок показывает, где прошло время. Причину нужно проверить. "
          "Операции могут пересекаться, GPU измеряется отдельно.")
APPROX = ("В лёгком режиме состояние материала приблизительное. Адреса COM действительны "
          "только в пределах запуска и могут использоваться повторно.")
ZFUNCS = ("unknown", "never", "less", "equal", "less_equal", "greater",
          "not_equal", "greater_equal", "always")
STAGES = {
    "before_draw": "до первого Draw (код игры и другие вызовы)",
    "between_draws": "наибольшая пауза между Draw",
    "after_draw": "от последнего Draw до Present",
    "draw": "внутри Draw суммарно",
    "present": "вызов Present на CPU",
    "previous_upload": "загрузка HD после прошлого Present",
    "previous_warm": "прогрев после прошлого Present",
    "previous_attach": "обслуживание модулей после прошлого Present",
    "other_cpu": "остаток вне Draw и Present без разбивки",
    "unknown": "нет полного интервала",
}


def _hex(value):
    return f"0x{value:08x}"


def _epoch(row):
    return (((row[2] << 32) | row[1]) - EPOCH) / 10_000_000


def _error(status):
    if not status:
        return None
    n = status - 0xe9a10001
    return ERRORS[n] if 0 <= n < len(ERRORS) else f"HRESULT {_hex(status)}"


def _textures(values, hd, crc):
    return [{"slot": i, "id": _hex(v),
             "type": "hd" if hd & (1 << i) else "crc" if crc & (1 << i) else "com"}
            for i, v in enumerate(values) if v]


def _render_state(value):
    # A zero-initialized reserved field in older recordings is not a valid
    # ZFUNC. Don't misreport that as every render state being turned off.
    if not value:
        return None
    z, mask = value & 15, value >> 8 & 15
    return dict(zfunc=z, zfunc_name=ZFUNCS[z] if z < len(ZFUNCS) else "unknown",
                zwrite=bool(value & 16), blend=bool(value & 32), alpha_test=bool(value & 64),
                color_mask=mask, channels="".join(c for i, c in enumerate("RGBA") if mask & (1 << i)))


def _material(row):
    flags = row[8]
    return {"key": _hex(row[0]), "vs": _hex(row[1]), "ps": _hex(row[2]),
            "rt": _hex(row[3]), "depth": _hex(row[4]), "width": row[5], "height": row[6],
            "format": row[7], "flags": flags, "actual_state": bool(flags & 1),
            "approximate": not bool(flags & 1), "shadow": bool(flags & 2),
            "unknown_shader": bool(flags & 4), "textures": _textures(row[11:27], row[9], row[10]),
            "vs_obj": _hex(row[27]), "ps_obj": _hex(row[28]), "rt_texture_obj": _hex(row[29]),
            "render_state": _render_state(row[30]) if flags & 1 else None}


def _location(r):
    """Compare CPU regions only. GPU and nested calls are separate observations."""
    prev = r["previous_post_present"]
    measured = r["before_draw_ms"] is not None
    regions = {"present": r["present_ms"], "draw": r["draw_ms"]}
    if prev:
        for key in ("upload", "warm", "attach"):
            regions["previous_" + key] = prev[key + "_ms"]
    if measured:
        regions.update(before_draw=r["before_draw_ms"], between_draws=r["max_gap_ms"],
                       after_draw=r["after_draw_ms"])
    else:
        # Older records cannot discriminate a CPU-side pause before/after Draw.
        regions["other_cpu"] = max(0.0, round(r["interval_ms"] - sum(regions.values()), 6))
    stage = max(regions, key=regions.get) if r["interval_ms"] else "unknown"
    elapsed = regions.get(stage)
    diagnostic = bool(r["request"] or r["probe_ms"] or {"deep", "dump"}.intersection(r["flags"]))
    detail = dict(stage=stage, ms=elapsed, label=STAGES[stage], diagnostic=diagnostic,
                  gpu_ms=r["gpu_ms"], draw_id=None, operation=None, split_available=measured,
                  partial=bool(r["thread_skips"] or "thread_skips" in r["flags"] or not prev))
    text = STAGES[stage]
    if elapsed is not None:
        text += f" {elapsed:.2f} мс"
    if stage == "between_draws" and r["next_draw_id"]:
        detail["draw_id"] = r["next_draw_id"]
        text += f' перед №{r["next_draw_id"]}'
    elif stage == "draw" and r["first_seq"] <= r["max_draw_seq"] < r["first_seq"] + r["draw_count"]:
        detail["draw_id"] = r["max_draw_seq"] - r["first_seq"] + 1
        text += f', максимум №{detail["draw_id"]} {r["max_draw_ms"]:.2f} мс'
    elif stage == "previous_upload" and prev:
        detail.update(last_uploaded_hd=prev["last_uploaded_hd"], uploaded_bytes=prev["uploaded_bytes"])
        if prev["last_uploaded_hd"]:
            text += f', последний HD {prev["last_uploaded_hd"]}'
    # These can be nested within a region. Never sum them or infer which gap
    # contained a shader creation from the per-frame aggregate alone.
    calls = [
        ("CreatePixelShader", r["slow_ps_ms"], r["slow_ps"]),
        ("CreateVertexShader", r["slow_vs_ms"], r["slow_vs"]),
        ("UnlockRect", r["slow_unlock_ms"], r["slow_tex"]),
        ("CreateTexture", r["max_create_tex_ms"], None),
        ("Reset", r["reset_ms"], None),
        ("probe", r["probe_ms"], None),
    ]
    op, duration, key = max(calls, key=lambda x:x[1])
    if duration:
        key = None if key == "0x00000000" else key
        detail["operation"] = dict(name=op, ms=duration, key=key)
        if duration >= 1:
            text += f', отдельно {op} {key + " " if key else ""}{duration:.2f} мс'
    if r["gpu_ms"] is not None:
        text += f', GPU отдельно {r["gpu_ms"]:.3f} мс'
    if diagnostic:
        text += ". Проба, для оценки обычной скорости не использовать"
    if detail["partial"]:
        text += ". Данные неполные"
    detail["summary"] = text
    return detail


def _pixel(row):
    # Pixel results already carry their own shader and texture snapshot.
    data = {"seq": row[0], "request": row[1], "frame": row[2], "draw_id": row[3],
            "rt": _hex(row[4]), "width": row[5], "height": row[6], "format": row[7],
            "status": _hex(row[8]), "error": _error(row[8]), "material": _hex(row[15]),
            "vs": _hex(row[16]), "ps": _hex(row[17]),
            "textures": _textures(row[20:28], row[18], row[19])}
    if row[8] == 0:
        data.update(changed=row[9], max_delta=row[10], before=_hex(row[11]), after=_hex(row[12]),
                    x=row[13], y=row[14])
    return data


class Reader:
    """One reader per consumer. All returned objects are independent of the mapping."""
    def __init__(self, path):
        self.path = Path(path)
        self._map = self._identity = self._matched_id = None
        self.error = ""

    def close(self):
        if self._map is not None:
            self._map.close()
        self._map = self._identity = self._matched_id = None

    def _open(self):
        st = self.path.stat(follow_symlinks=False)
        if not stat.S_ISREG(st.st_mode) or st.st_size < LENGTH:
            raise ValueError("acbw.bin ещё не создан полностью или имеет неверный размер")
        identity = (st.st_dev, st.st_ino)
        if self._map is not None and self._identity == identity:
            return
        if self._map is not None:
            self._map.close()
            self._map = None
        fd = os.open(self.path, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW)
        try:
            actual = os.fstat(fd)
            if (actual.st_dev, actual.st_ino) != identity or actual.st_size < LENGTH:
                raise ValueError("acbw.bin был заменён")
            self._map = mmap.mmap(fd, LENGTH, access=mmap.ACCESS_READ)
            self._identity = identity
        finally:
            os.close(fd)

    def _header(self):
        try:
            self._open()
            row = HEADER.unpack_from(self._map)
            if row[:2] != (MAGIC, VERSION):
                raise ValueError("неизвестный формат или версия acbw.bin")
            if not row[2] or not row[3]:
                raise ValueError("запуск ещё не инициализирован")
            self.error = ""
            return row
        except (OSError, ValueError, struct.error) as exc:
            self.error = str(exc)
            return None

    def _same(self, header):
        current = self._header()
        if current is None or current[:4] != header[:4] or current[11] != header[11]:
            self.error = "сменился запуск DLL или файл недоступен"
            return False
        return True

    def _row(self, ring, n):
        if not n:
            return None
        base, count, entry = ring
        off = base + (n & (count - 1)) * entry.size
        buf = self._map
        if U32.unpack_from(buf, off)[0] != n:
            return None
        row = entry.unpack_from(buf, off)
        if row[0] != n or row[-1] != n:
            return None
        if U32.unpack_from(buf, off)[0] != n or U32.unpack_from(buf, off + entry.size - 4)[0] != n:
            return None
        return row

    def _frame(self, h, r):
        scale = 1000 / h[3]
        def ms(t):
            return round(t * scale, 6)
        n = r[0]
        prev = self._row(FRAME, n-1)
        previous = dict(frame=n-1, uploaded_bytes=prev[18], last_uploaded_hd=_hex(prev[62]) if prev[62] else None,
                        **{name: ms(prev[i]) for i, name in enumerate(AFTER, 5)}) if prev else None
        gpu = round(r[28]/1000, 3) if r[29] == n and r[28] else None
        module = struct.pack("<16I", *r[40:56]).split(b"\0", 1)[0].decode("ascii", "replace")
        result = dict(id=h[2], frame=n, epoch=_epoch(r), interval_ms=ms(r[3]),
                      present_ms=ms(r[4]), previous_post_present=previous,
                      create_vs_ms=ms(r[8]), create_ps_ms=ms(r[9]), create_tex_ms=ms(r[10]),
                      tex_unlock_ms=ms(r[11]), draw_ms=ms(r[12]), stretch_ms=ms(r[13]),
                      first_seq=r[14], draw_count=r[15], max_draw_ms=ms(r[16]), max_draw_seq=r[17],
                      uploaded_bytes=r[18], queue_depth=r[19], created_vs=r[20], created_ps=r[21],
                      created_tex=r[22], unlocks=r[23], request=r[24], probe_ms=ms(r[25]),
                      flags=[name for bit, name in FLAGS.items() if r[26] & bit],
                      present_result=_hex(r[27]), gpu_ms=gpu, gpu_status=r[56],
                      slow_ps=_hex(r[30]), slow_ps_ms=ms(r[31]), slow_vs=_hex(r[32]), slow_vs_ms=ms(r[33]),
                      slow_tex=_hex(r[34]), slow_unlock_ms=ms(r[35]), clear_ms=ms(r[36]),
                      hd_count=r[37], thread_skips=r[38], reset_ms=ms(r[39]), module=module,
                      max_create_tex_ms=ms(r[61]), last_uploaded_hd=_hex(r[62]) if r[62] else None)
        split = bool(r[15] and any(r[57:61]))
        result.update(before_draw_ms=ms(r[57]) if split else None, max_gap_ms=ms(r[58]) if split else None,
                      next_draw_id=r[59] if split and r[59] else None, after_draw_ms=ms(r[60]) if split else None)
        result.update({name: ms(r[i]) for i, name in enumerate(AFTER, 5)})
        result["location"] = _location(result)
        return result

    def match(self, epoch_seconds, max_ms=90):
        """Closest committed Present. Signed delta_ms = Present UTC minus the input UTC."""
        h = self._header()
        if not h:
            return None
        best, distance = None, float(max_ms)
        tied = 0
        # Coarse Wine wall clocks can stamp several catch-up Presents equally.
        # Prefer the largest interval on an exact tie and report the ambiguity.
        # Newest first. Check the entire 4096-frame window, including clock jumps.
        for n in range(h[4], max(0, h[4]-FRAME[1]), -1):
            row = self._row(FRAME, n)
            if row:
                delta = (_epoch(row)-epoch_seconds)*1000
                if abs(delta) <= distance and (best is None or abs(delta) < distance):
                    best, distance, offset = row, abs(delta), delta
                    tied = 1
                elif best and abs(delta) == distance:
                    tied += 1
                    if row[3] > best[3]:
                        best, offset = row, delta
        if not best:
            self.error = "нет завершённого Present в заданном интервале"
            return None
        result = self._frame(h, best)
        result["delta_ms"] = round(offset, 4)
        result["equidistant_frames"] = tied
        if not self._same(h):
            return None
        self._matched_id = h[2]
        return result

    def status(self):
        h = self._header()
        if not h:
            return None
        r = self._row(FRAME, h[4])
        return dict(id=h[2], version=h[1], qpc_hz=h[3], latest_frame=h[4], latest_draw=h[5],
                    latest_pixel=h[6], accepted=h[7], remaining=h[8], resets=h[9],
                    material_evictions=h[10], pid=h[11], status=h[12], mode=h[13],
                    epoch=_epoch(r) if r else None) if self._same(h) else None

    def worst(self, limit=8):
        h = self._header()
        if not h:
            return None
        rows = [r for n in range(max(1, h[4]-FRAME[1]+1), h[4]+1) if (r := self._row(FRAME, n))]
        rows.sort(key=lambda r:r[3], reverse=True)
        result = dict(id=h[2], frames=[self._frame(h,r) for r in rows[:limit]],
                      missing=min(h[4], FRAME[1])-len(rows), timing=TIMING)
        return result if self._same(h) else None

    def _pixels(self, h, request=None, frames=None):
        data, skipped = [], 0
        for seq in range(max(1, h[6]-PIXEL[1]+1), h[6]+1):
            p = self._row(PIXEL, seq)
            if p is None:
                skipped += 1
            elif (request is None or p[1] == request) and (frames is None or p[2] in frames):
                data.append(_pixel(p))
        return data, skipped

    def pixels(self, request=None):
        h = self._header()
        if not h:
            return None
        if request is None:
            request = h[7] or None
        data, skipped = self._pixels(h, request)
        result = dict(id=h[2], request=request, accepted=h[7], remaining=h[8],
                      pixels=data, missing_slots=skipped, overwritten=h[6] > PIXEL[1])
        return result if self._same(h) else None

    def snapshot(self, frame, radius=2):
        """Copy committed rows around frame. Invalid/overwritten data is never substituted."""
        if frame < 1 or not 0 <= radius <= 16:
            raise ValueError("нужен положительный кадр и радиус от 0 до 16")
        h = self._header()
        result = dict(id=h[2] if h else None, frame=frame, frames=[], draws=[], materials={},
                      pixels=[], incomplete=True, warnings=[], notes=[TIMING, APPROX])
        warnings = result["warnings"]
        if not h:
            warnings.append(self.error)
            return result
        if self._matched_id is not None and self._matched_id != h[2]:
            warnings.append("с момента выбора кадра изменился запуск DLL")
            return result
        if frame > h[4] or h[4]-frame >= FRAME[1] or not self._row(FRAME, frame):
            warnings.append("кадр ещё не готов, перезаписан или находится за пределами кольца")
            return result
        frames, materials = result["frames"], result["materials"]
        missing, unknown, missing_frames = 0, set(), []
        for n in range(max(1,frame-radius), frame+radius+1):
            r = self._row(FRAME, n) if n <= h[4] and h[4]-n < FRAME[1] else None
            if r is None:
                missing_frames.append(n)
                continue
            frames.append(self._frame(h, r))
            if r[38] or r[26] & 16:
                warnings.append(f"кадр {n}: были пропуски в других потоках")
            start, end = r[14], r[14]+r[15]
            lo, hi = max(start, 1, h[5]-DRAW[1]+1), min(end, h[5]+1)
            missing += r[15]-max(0, hi-lo)
            for seq in range(lo, hi):
                d = self._row(DRAW, seq)
                if d is None or d[1] != n:
                    missing += 1
                    continue
                key = _hex(d[2])
                if key not in materials and key not in unknown:
                    material = self._row(MATERIAL, d[2])
                    if material is None:
                        unknown.add(key)
                    else:
                        materials[key] = _material(material)
                result["draws"].append(dict(frame=n, seq=seq, draw_id=seq-start+1, material=key,
                                            material_available=key in materials,
                                            draw_ms=round(d[3]*1000/h[3], 6), primitives=d[4],
                                            kind=KINDS.get(d[5]&255,"?"), primitive_type=d[5]>>8,
                                            result=_hex(d[6])))
        if missing_frames:
            warnings.append(f"нет кадров {missing_frames}: не завершены или перезаписаны")
        if missing:
            warnings.append(f"недоступно вызовов отрисовки: {missing}")
        if unknown:
            warnings.append(f"материалы отсутствуют или вытеснены: {len(unknown)}")
        result["pixels"], skipped = self._pixels(h, frames={f["frame"] for f in frames})
        if skipped:
            warnings.append(f"незавершённых или перезаписанных записей в кольце пикселей: {skipped}")
        result.update(incomplete=bool(warnings), missing_draws=missing, missing_frames=missing_frames,
                      missing_materials=sorted(unknown), pixel_ring_wrapped=h[6] > PIXEL[1])
        if not self._same(h):
            return dict(id=h[2], frame=frame, frames=[], draws=[], materials={}, pixels=[],
                        incomplete=True, warnings=[self.error])
        return result


def _uint(s, base=10):
    try:
        v = int(s, 16 if s.lower().startswith("0x") else base)
        if 0 <= v <= 0xffffffff:
            return v
    except ValueError:
        pass
    raise argparse.ArgumentTypeError("ожидается беззнаковое 32-битное число")


def _hash(s):
    return _uint(s, 16)


def _screen(s):
    try:
        width, height = (int(a) for a in s.lower().split("x"))
        if 1 <= width <= 65535 and 1 <= height <= 65535:
            return width, height
    except ValueError:
        pass
    raise argparse.ArgumentTypeError("укажите размер, например 320x180")


def _probe(reader, args):
    game = args.game
    dest = game/"acbw.req"
    if not game.is_dir():
        raise ValueError(f"нет такого каталога: {game}")
    if not 1 <= args.frames <= 8 or not 1 <= args.cap <= 128 or args.first < 1:
        raise ValueError("frames 1–8, cap 1–128 и first от 1")
    if args.step not in ("0", "cap", str(args.cap)):
        raise ValueError("step должен равняться 0 или cap")
    step = 0 if args.step == "0" else args.cap
    if args.first + (args.frames-1)*step + args.cap-1 > 0xffffffff:
        raise ValueError("слишком большой номер вызова")
    w, h = args.screen
    x = args.x if args.x is not None else w / 2
    y = args.y if args.y is not None else h / 2
    if not (0 <= x < w and 0 <= y < h):
        raise ValueError("координаты вне --screen")
    previous = None
    if reader.path.exists():
        previous = reader.status()
        if previous is None:
            raise ValueError(reader.error)
        if previous["remaining"]:
            raise ValueError("предыдущий запрос ещё выполняется")
    request = secrets.randbelow(0xffffffff)+1
    while previous and request == previous["accepted"]:
        request = secrets.randbelow(0xffffffff)+1
    packet = struct.pack("<16I", REQUEST, request, args.frames, args.ps, args.vs, args.texture,
                         args.first, args.cap, round(x*65535/w), round(y*65535/h),
                         args.format, args.rt, int(args.pixels), step, 0, 0)
    # Link only once every byte is visible. link() is atomic and never replaces
    # another observer's request, including if two agents run this concurrently.
    fd, temp = tempfile.mkstemp(prefix=".acbw-", dir=game)
    try:
        with os.fdopen(fd,"wb") as stream:
            stream.write(packet)
        try:
            os.link(temp, dest)
        except FileExistsError as exc:
            raise ValueError("acbw.req уже существует, оставил его без изменений") from exc
    finally:
        os.unlink(temp)
    detail = "сравнение RGB 8×8" if args.pixels else "состояние без копий пикселей"
    print(f"Создан запрос {request} на следующие {args.frames} кадр(а), {detail}. "
          "Он не восстанавливает прошлые кадры и может замедлить игру.")
    if args.pixels:
        print(f"Проверка результата — pixels --request {request}")


def _clock(epoch):
    if not epoch:
        return "—"
    try:
        return datetime.datetime.fromtimestamp(epoch, datetime.timezone.utc).isoformat(timespec="milliseconds")
    except (OSError, OverflowError, ValueError):
        return "—"


def _brief(r):
    flags = ", ".join(r["flags"]) or "—"
    print(f'#{r["frame"]}  {r["interval_ms"]:.2f} мс  {r["location"]["summary"]}  [{flags}]')


def _write(path, result):
    if path:
        # Never truncate an existing trace or report.
        with path.open("x", encoding="utf-8") as f:
            json.dump(result, f, ensure_ascii=False, separators=(",", ":"), allow_nan=False)
            f.write("\n")
        print(f"Сохранено в {path}")


def _show(reader, args):
    if args.command == "status":
        result = reader.status()
        if result is None:
            raise ValueError(reader.error)
        print(f'Запуск {result["id"]}  PID {result["pid"]}  режим {result["mode"]}  '
              f'кадр {result["latest_frame"]}  {_clock(result["epoch"])}')
        print(f'Последние номера draw {result["latest_draw"]}, пикселя {result["latest_pixel"]}. '
              f'Сбросов {result["resets"]}, вытеснений материалов {result["material_evictions"]}.')
        print(f'Принят запрос {result["accepted"]}, осталось кадров {result["remaining"]}. '
              f'Файл запроса {"есть" if (args.game/"acbw.req").exists() else "отсутствует"}.')
        print("Файл хранится и после выхода из игры. Сверяйте время последнего кадра.")
    elif args.command == "inspect":
        result = reader.snapshot(args.frame, args.radius)
        for r in result["frames"]:
            _brief(r)
        print(f'Вызовов {len(result["draws"])}, материалов {len(result["materials"])}, '
              f'сравнений пикселей {len(result["pixels"])}.')
        for text in result["warnings"]:
            print("Внимание —", text)
        print(APPROX)
        print(TIMING)
    elif args.command == "worst":
        if not 1 <= args.limit <= 100:
            raise ValueError("limit должен находиться в диапазоне 1–100")
        result = reader.worst(args.limit)
        if result is None:
            raise ValueError(reader.error)
        print(f'Запуск {result["id"]}. Самые длинные интервалы в кольце. '
              f'Неполных записей {result["missing"]}.')
        for r in result["frames"]:
            _brief(r)
        print(TIMING)
    else:
        result = reader.pixels(args.request)
        if result is None:
            raise ValueError(reader.error)
        records = result["pixels"]
        valid = [p for p in records if not p["error"]]
        changed = [p for p in valid if p["changed"]]
        print(f'Запуск {result["id"]}, запрос {result["request"] or "—"}. '
              f'Успешно {len(valid)}/{len(records)}, изменили RGB {len(changed)}.')
        if result["remaining"]:
            print(f'Активен запрос {result["accepted"]}, осталось кадров {result["remaining"]}.')
        if result["overwritten"] or result["missing_slots"]:
            print("Кольцо перезаписано или содержит неполные записи. Часть результатов может отсутствовать.")
        for p in sorted(changed, key=lambda x:x["max_delta"], reverse=True)[:6]:
            print(f'#{p["frame"]} draw {p["draw_id"]} PS {p["ps"]}  '
                  f'{p["changed"]}/64  Δ {p["max_delta"]}  ({p["x"]},{p["y"]}) '
                  f'{p["before"]} → {p["after"]}')
        errs = sorted({p["error"] for p in records if p["error"]})
        if errs:
            print("Ошибки —", ", ".join(errs[:5]))
        print("Нулевая разница RGB на участке 8×8 не исключает запись глубины или влияние вне участка.")
    _write(args.out, result)
    return 1 if args.command == "inspect" and not result["frames"] else 0


def main(argv=None):
    parser = argparse.ArgumentParser(description="Сводка D3D9. Только probe создаёт запрос на следующие кадры.")
    parser.add_argument("--game", type=Path, default=DEFAULT_GAME, help="каталог рядом с acbw.bin")
    commands = parser.add_subparsers(dest="command", required=True)
    for name, help_text in (("status", "состояние кольца"), ("inspect", "кадр и соседи"),
                            ("worst", "длинные интервалы"), ("pixels", "ответы на probe --pixels")):
        cmd = commands.add_parser(name, help=help_text)
        cmd.add_argument("--out", type=Path, help="подробный JSON в новый файл")
        if name == "inspect":
            cmd.add_argument("--frame", required=True, type=_uint)
            cmd.add_argument("--radius", type=int, default=2)
        elif name == "worst":
            cmd.add_argument("--limit", type=int, default=8)
        elif name == "pixels":
            cmd.add_argument("--request", type=_uint, help="по умолчанию последний принятый запрос")
    cmd = commands.add_parser("probe", help="поставить запрос на будущие кадры",
        description="Явный разовый запрос. Игра не запускается. Проба влияет на время следующих 1–8 кадров.")
    cmd.add_argument("--frames", type=int, default=1)
    cmd.add_argument("--pixels", action="store_true", help="сравнивать 8×8 до и после draw, влияет на время кадра")
    cmd.add_argument("--screen", type=_screen, default=(320,180), help="размер системы координат (320x180)")
    cmd.add_argument("--x", type=int, help="по умолчанию центр")
    cmd.add_argument("--y", type=int, help="по умолчанию центр")
    cmd.add_argument("--first", type=_uint, default=1, help="номер первого draw с 1")
    cmd.add_argument("--cap", type=int, default=8, help="лимит на кадр, 1–128")
    cmd.add_argument("--step", default="0", help="0 или cap для сдвига диапазона каждый кадр")
    cmd.add_argument("--format", type=_uint, default=0, help="формат RT, 0 автоматически")
    for option in ("ps","vs","texture","rt"):
        cmd.add_argument("--"+option, type=_hash, default=0, help="hex, 0 без фильтра")
    args = parser.parse_args(argv)
    reader = Reader(args.game/"acbw.bin")
    try:
        if args.command == "probe":
            _probe(reader, args)
            return 0
        return _show(reader, args)
    except (ValueError, OSError) as exc:
        print(f"Ошибка — {exc}", file=sys.stderr)
        return 2
    finally:
        reader.close()


if __name__ == "__main__":
    sys.exit(main())
