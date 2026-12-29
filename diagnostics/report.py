"""Standalone, offline Russian report for acb-watch. No filesystem reads."""
from collections import Counter
from html import escape
from math import isfinite
from urllib.parse import quote

MODES = {"live": "Окно игры", "timing": "Только интервалы", "video": "Видеозапись", "demo": "Демонстрационные данные"}
KINDS = {"stutter": "Долгий интервал", "pause": "Пауза", "flash": "Вспышка", "shimmer": "Мерцание"}


def _text(x):
    return escape(str(x or ""), quote=True)


def _num(v):
    try:
        n = float(v)
        return n if isfinite(n) and n >= 0 else 0
    except (ValueError, TypeError, OverflowError):
        return 0


def _fmt(v, precision=0):
    return f"{_num(v):,.{precision}f}".replace(",", " ").replace(".", ",")


def _time(v, precise=False):
    sec, frac = divmod(round(_num(v)*1000), 1000)
    h, rem = divmod(sec, 3600)
    m, s = divmod(rem, 60)
    return (f"{h:d}:" if h else "") + f"{m:02d}:{s:02d}" + (f",{frac:03d}" if precise else "")


def _media(path):
    # Only sibling or descendant files. No protocol, parent, or absolute paths.
    raw = str(path or "").replace(chr(92), "/")
    if ":" in raw or any(c in raw for c in ("\n", "\r", "\t")) or raw.startswith("/") or ".." in raw.split("/"):
        return ""
    return quote(raw, safe="/-._~")


def _metric(label, value, note, unit=""):
    return f'<div><span>{label}</span><b>{value}<small>{unit}</small></b><small>{note}</small></div>'


def _chart(buckets, duration):
    """Bound drawing cost. Preserve maxima when the graph is narrower than the run."""
    samples = sorted((_num(b.get("at")), _num(b.get("worst"))) for b in buckets)
    if not samples or not any(ms for _, ms in samples):
        return ""
    length = max(duration, samples[-1][0], 1)
    width = 900
    bars = {}
    for start, ms in samples:
        x = min(width-1, int(width*start/length))
        bars[x] = max(bars.get(x, 0), ms)
    top = 120 if max(bars.values()) > 60 else 60
    draw = []
    for x, ms in sorted(bars.items()):
        if not ms:
            continue
        w = max(1, min(width-x, width*10/length-1))
        color = "#ac3530" if ms > 50 else "#b67a23" if ms > 25 else "#4b7870"
        draw.append(f'<rect x="{x}" y="{top-min(ms,top):.2f}" width="{w:.2f}" height="{min(ms, top):.2f}" fill="{color}"><title>{_time(length*x/width)} · {_fmt(ms,1)} мс</title></rect>')
    levels = (25, 50, 100) if top == 120 else (25, 50)
    for y in levels:
        draw.append(f'<line x1="0" x2="{width}" y1="{top-y}" y2="{top-y}" stroke="#29342f" stroke-opacity=".38" stroke-dasharray="3 4" vector-effect="non-scaling-stroke"/>')
    ticks = "".join(f'<small style="bottom:{100*y/top:.2f}%">{y}</small>' for y in levels)
    axis = "".join(f"<span>{_time(length*i/4)}</span>" for i in range(5))
    cap = f' · шкала до {top} мс' if max(bars.values()) > top else ''
    return f"""<section class="plot">
      <div class="line"><h2>Пиковый интервал за 10 секунд</h2><small>мс{cap}</small></div>
      <div class="graph">{ticks}<svg role="img" aria-label="Наибольший интервал обновления окна за каждые десять секунд в миллисекундах" viewBox="0 0 {width} {top}" preserveAspectRatio="none">{''.join(draw)}</svg></div>
      <div class="axis">{axis}</div></section>"""


def _row(e, current):
    kind = e.get("kind")
    visual = kind in ("flash", "shimmer")
    ms = _num(e.get("ms"))
    count = int(_num(e.get("count")))
    name = KINDS.get(kind, "Эпизод")
    level = "visual" if visual else "pause" if kind == "pause" else "hot" if ms > 50 else "warm"
    value = f'Сигнал {_fmt(e.get("score"), 2)}' if visual else (f"{_fmt(ms,1)} мс" if ms else "—")
    repeat = f' <small>×{count}</small>' if count > 1 else ""
    build = e.get("build") or ""
    details = []
    if build and build != current:
        details.append("Сборка " + _text(build))
    box = e.get("box")
    if isinstance(box, (list, tuple)) and len(box) == 4:
        details.append("Область " + ", ".join(_text(str(x)) for x in box))
    ctx=e.get("context",{})
    if "gpu_pct" in ctx:
        details.append(f'GPU ≈ {_fmt(ctx["gpu_pct"])} %')
    if ctx.get("bench_log_age_s",100)<3:
        details.append("Рядом по времени менялся журнал стенда")
    if _num(ctx.get("log_lines_delta_1s"))>50:
        details.append(f'Строк за секунду в журнале игры +{_fmt(ctx["log_lines_delta_1s"])}')
    if e.get("id"):
        details.append(_text(e["id"]))
    photo, clip = _media(e.get("image")), _media(e.get("clip"))
    media = []
    if photo:
        media.append(f'<a href="{photo}" title="Открыть серию кадров"><img alt="Кадры" loading="lazy" src="{photo}"></a>')
    if clip:
        media.append(f'<a class="clip" href="{clip}">▶ Видео</a>')
    info = " · ".join(details)
    description=e.get("detail")
    if visual:
        description="Проверить повторы на соседних кадрах." if kind=="shimmer" else "Проверить краткую смену яркости."
    elif kind=="stutter":
        description= f'Серия за {_fmt(_num(e.get("last"))-_num(e.get("first")),2)} с' if count>1 else 'Одиночная задержка обновления'
    return f"""<li class="event {level}">
      <div><time>{_time(e.get("at"), True)}</time><strong>{name}{repeat}</strong></div>
      <b>{value}</b>
      <div>{_text(description)}<small>{info}</small></div>
      <div class="media">{''.join(media)}</div></li>"""


def _group(title, items, build, limit):
    if not items:
        return ""
    def listing(rows):
        return '<ul>' + "".join(_row(e, build) for e in rows) + '</ul>'
    more = ""
    if len(items) > limit:
        more = f'<details><summary>Показать ещё {_fmt(len(items)-limit)}</summary>{listing(items[limit:])}</details>'
    return f'<section><h2>{title} <small>· {_fmt(len(items))}</small></h2>{listing(items[:limit])}{more}</section>'


def _mesh(info):
    if not info:return ""
    if info.get("unavailable"):
        return "<aside>Не удалось разобрать замеры геометрии. Проверьте локальный архив.</aside>"
    issues=" Часть замеров потеряна или относится к границе записи." if info["partial"] else ""
    peak=info["peak"]
    link='<a href="mesh-report.json">Разбор по этапам</a>'
    matches=info["matches"]
    return (f'<section><h2>Сборка геометрии</h2><p>Порций · {_fmt(info["rows"])}. '
            f'Кадров с замерами · {_fmt(info["frames"])}. Сопоставлено с журналом · {_fmt(matches)}. '
            f'Из сопоставленных дольше 25 мс · {_fmt(info["gt25"])}, дольше 50 мс · {_fmt(info["gt50"])}. '
            f'Максимальная сумма затрат на сетку за кадр · {_fmt(peak,3)} мс.{issues}</p>'
            f'<p>Совпадение по кадру не доказывает причину паузы. {link}</p></section>')

def render(s, events):
    """Build a complete UTF-8 HTML document. Paths in events are relative to the report."""
    events = list(events)
    mode = s.get("mode")
    build = s.get("build") or ""
    n = lambda key: _num(s.get(key))
    f = lambda key, places=0: _fmt(s.get(key), places)
    timings, video = bool(n("frames")), bool(n("video_frames"))
    counts = Counter(s.get("grouped") or (e.get("kind") for e in events))
    date = _text(s.get("started"))
    meta = [MODES.get(mode, "Наблюдение"), date, "Длительность " + _time(n("duration"))]
    if build:
        meta.append("Сборка " + _text(build))
    notices = []
    if sum(counts.values())>len(events):
        notices.append("В списке показаны приоритетные эпизоды. Все события есть в events.jsonl.")
    if not timings:
        notices.append("Интервалы обновления окна не измерены. О плавности игры по этому отчёту судить нельзя.")
    if not video:
        notices.append("Нет кадров изображения для поиска мерцания и вспышек.")
    if s.get("note"):
        notices.append(_text(s["note"]))
    if video:
        meta.append(f'Анализ видео · {f("video_frames")} кадров · {f("video_fps",1)} кадр/с')
    if n("dropped"):
        notices.append(f'Пропущено кадров при анализе видео — {f("dropped")}.')
    metrics = graph = ""
    if timings:
        metrics = "".join((
            _metric("Обновления окна", f("fps",1), f'{f("frames")} интервалов за {_time(n("active"))}', " /с"),
            _metric("99-й процентиль", f("p99",1), f'Медиана {f("p50",1)} мс', " мс"),
            _metric("Худший интервал", f("worst",1), f'Дольше 100 мс · {f("over100")}', " мс"),
            _metric("Дольше 50 мс", f("over50"), f'&gt;25 мс · {f("over25")} &nbsp; &gt;33 мс · {f("over33")}'),
        ))
        graph = _chart(s.get("buckets") or [], n("duration"))
    elif video:
        metrics = "".join((
            _metric("Кадры", f("video_frames"), "Проанализировано"),
            _metric("Частота анализа", f("video_fps",1), "По видеопотоку", " кадр/с"),
            _metric("Мерцание", _fmt(counts["shimmer"]), "Возможные эпизоды"),
            _metric("Вспышки", _fmt(counts["flash"]), "Возможные эпизоды"),
        ))
    if metrics:
        metrics = f'<div class="metrics">{metrics}</div>'
    notice = '<aside>' + " ".join(notices) + '</aside>' if notices else ""
    guide = []
    if timings:
        guide.append("XDamage отмечает изменения окна в XWayland. Интервалы между ними лишь приближённо отражают время кадра игры. Счётчики порогов пересекаются.")
    if timings and n("over25")>=10:
        bursts=sorted((int(e["count"]) for e in events if e["kind"]=="stutter" and e["count"]>1),reverse=True)
        if len(bursts)>=2 and sum(bursts[:2])>=n("over25")*.5:
            guide.append(f'Две самые плотные серии дали {sum(bursts[:2])} из {int(n("over25"))} интервалов дольше 25 мс.')
    if video:
        guide.append("Вспышки и мерцание требуют проверки. Сигнал от 0 до 1 показывает силу изменения, а не вероятность ошибки. Время снимков и задержек может различаться.")
    if events:
        guide.append("Время отсчитывается от начала записи. Длинные интервалы и сильные сигналы стоят первыми в своих группах.")
    order = lambda e: (-_num(e.get("ms")), _num(e.get("at")))
    stalls = sorted((e for e in events if e.get("kind") == "stutter"), key=order)
    visuals = sorted((e for e in events if e.get("kind") in ("flash", "shimmer")), key=lambda e: (-_num(e.get("score")), _num(e.get("at"))))
    pauses = sorted((e for e in events if e.get("kind") == "pause"), key=order)
    rest = [e for e in events if e.get("kind") not in KINDS]
    groups = (_group("Задержки обновления", stalls, build, 4)
              + _group("Кадры для проверки", visuals, build, 4)
              + _group("Паузы", pauses, build, 2)
              + _group("Другие эпизоды", rest, build, 2))
    if not groups and (timings or video):
        groups = "<section><h2>Эпизодов для разбора не записано</h2></section>"
    return f"""<!doctype html>
<html lang="ru"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; img-src 'self' file:; base-uri 'none'">
<title>Brotherhood · {date} · Отчёт</title><style>{STYLE}</style></head>
<body><main><header>
<div class="line"><div class="brand">ACB WATCH &nbsp; / &nbsp; ДИАГНОСТИКА</div><strong>{_text(s.get("status"))}</strong></div>
<h1>Assassin’s Creed <em>Brotherhood</em></h1>
<div class="meta">{''.join('<span>'+item+'</span>' for item in meta if item)}</div></header>
{notice}{metrics}{graph}{_mesh(s.get("mesh"))}
<p class="guide">{' '.join(guide)}</p>
{groups}
</main></body></html>"""


STYLE = """
*{box-sizing:border-box}
:root{--ink:#212c2a;--red:#982e2b;--muted:#57635f;--rule:#d8d8ce}
body{margin:0;background:#f7f6f1;color:var(--ink);font:15px/1.45 system-ui,sans-serif;font-variant-numeric:tabular-nums}
main{width:min(1120px,93%);margin:22px auto 70px;overflow-wrap:anywhere}
header{border-top:4px solid var(--red);padding-top:15px}
.line,.meta,.media,.axis{display:flex;align-items:center;justify-content:space-between;gap:12px}
.brand{font-size:11px;font-weight:800;letter-spacing:.16em;color:var(--red)}
header strong{font-size:13px;font-weight:600}
h1,h2{font-family:Georgia,"Liberation Serif",serif;font-weight:400;line-height:1.12}
h1{font-size:clamp(31px,4vw,47px);letter-spacing:-.03em;margin:12px 0}
em{color:var(--red)}
h2{font-size:25px;margin:0 0 12px}
small,.meta,.guide,.axis,.metrics span{font:13px/1.45 system-ui,sans-serif;color:var(--muted);font-variant-numeric:tabular-nums}
.meta{justify-content:flex-start;gap:4px 20px;flex-wrap:wrap}
aside{font-size:14px;margin:18px 0 0;border-left:3px solid #b67a23;padding:9px 14px;background:#f4ebd6}
.metrics{display:grid;grid-template-columns:repeat(4,1fr);margin:22px 0 0;background:#203935;color:#fbfbf6;padding:17px 0}
.metrics div{padding:0 8%;border-right:1px solid #516461}
.metrics div:last-child{border:0}
.metrics b{display:block;font:500 clamp(26px,3vw,36px)/1.3 system-ui;font-variant-numeric:tabular-nums}
.metrics span,.metrics small{color:#d8e3dd}
.metrics b small{font-size:16px}
section{margin-top:24px}
.plot .line{align-items:baseline}
.graph{height:104px;position:relative;margin-left:34px;border-bottom:1px solid #939a92}
.graph small{position:absolute;right:calc(100% + 7px);transform:translateY(50%)}
svg{display:block;width:100%;height:100%}
.axis{margin-left:34px;margin-top:5px;font-size:12px;gap:0}
.guide{margin:17px 0}
ul{padding:0;margin:0;list-style:none}
.event{display:grid;grid-template-columns:183px 123px 1fr auto;align-items:center;gap:14px;padding:11px 0 11px 15px;border-top:1px solid var(--rule);position:relative;font-size:14px;break-inside:avoid}
.event:before{content:"";position:absolute;left:0;top:14px;bottom:14px;width:3px;background:var(--accent)}
.hot{--accent:#ac3530}.warm{--accent:#b67a23}.visual{--accent:#4b7870}.pause{--accent:#787a73}
time,.event div>small{display:block;color:var(--muted);font-size:12px}
.event b{white-space:nowrap}
a,summary{color:#235a53;font-weight:600;text-underline-offset:3px}
summary{cursor:pointer;padding:9px 0 12px;font-size:14px}
.media{justify-content:flex-end;flex-wrap:wrap}
.media:empty{display:none}
img{display:block;max-width:170px;max-height:68px}
.clip{white-space:nowrap}
@media(max-width:850px){
.metrics{grid-template-columns:repeat(2,1fr);row-gap:19px}
.metrics div:nth-child(even){border:0}
.event{grid-template-columns:1fr auto;gap:6px 12px}
.event div:nth-child(3),.media{grid-column:1/-1}
.media{justify-content:flex-start}
}
@media(max-width:530px){
main{margin-top:12px}
.metrics span,.metrics small,.meta{font-size:12px}
.axis span:nth-child(even){display:none}
.plot h2{font-size:20px}
.plot .line small{min-width:62px;text-align:right}
}
@media print{body{background:white}main{width:100%;margin:0}.metrics{print-color-adjust:exact}h2{break-after:avoid}}
"""
