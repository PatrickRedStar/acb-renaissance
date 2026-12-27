#!/usr/bin/env python3
"""ACB Watch. Run with --help. An explicit watch command is required for live observation."""
import os
import sys
sys.dont_write_bytecode=True
os.environ["OPENBLAS_NUM_THREADS"]="1"
os.environ["OMP_NUM_THREADS"]="1"
import datetime
import argparse
import json
import shutil
import subprocess as sp
from pathlib import Path
from timeline import read_timing,encode
from live import GAME


def overview(parent):
    rows=[]
    for path in sorted(parent.glob("round-*/summary.json")):
        s=json.loads(path.read_text())
        rows.append(f'{path.parent.name}  {s["status"]}  {s["build"]}   {s["active"]:.0f} c   p99 {s["p99"]} мс  >50 мс {s["over50"]}   мерцания {s["grouped"].get("shimmer",0)}   вспышки {s["grouped"].get("flash",0)}')
    if rows:print("\n".join(rows))
    p=parent/(parent/"current.txt").read_text().strip() if (parent/"current.txt").is_file() else parent
    file=p/"brief.txt"
    print(file.read_text() if file.exists() else "Отчёт ещё не готов.")
    internal=p/"engine-status.json"
    if internal.is_file():
        k=json.loads(internal.read_text())
        print(f'D3D9 · записано {k["frames"]} кадров · >25 мс {k["over25"]} · >50 мс {k["over50"]} · с диагностикой {k["diagnostic"]} · пропущено {k["missing"]}')
    print("Каталог",p)


def doctor():
    import ctypes
    from PIL import Image,ImageDraw
    import numpy as np
    print("Python",sys.version.split()[0],"NumPy",np.__version__,"Pillow",Image.__version__)
    for n in ["ffmpeg","ffprobe"]:
        if not shutil.which(n):raise ValueError("Нет программы "+n)
    for check,want in [("-devices","x11grab"),("-encoders","libx264 ")]:
        s=sp.check_output(["ffmpeg","-hide_banner",check],stderr=sp.STDOUT)
        if want.encode() not in s:raise ValueError("Нет компонента ffmpeg "+want)
    for n in ["libX11.so.6","libXdamage.so.1"]:ctypes.CDLL(n)
    print("Доступны ffmpeg, ffprobe, x11grab, libx264, X11 и XDamage. Окно игры не открывалось.")


def main():
    os.umask(0o077)
    ap=argparse.ArgumentParser(description="Сбор и разбор эпизодов Brotherhood. Работает локально.")
    sub=ap.add_subparsers(dest="command",required=True)
    sub.add_parser("doctor",help="проверить зависимости без подключения к дисплею")
    cli=sub.add_parser("status",help="краткое резюме для агента")
    cli.add_argument("folder",type=Path)
    inbox=sub.add_parser("next",help="выдать новые эпизоды агенту")
    inbox.add_argument("folder",type=Path)
    inbox.add_argument("--wait",type=int,default=0,help="ждать до N секунд, не более 1800")
    inbox.add_argument("--peek",action="store_true",help="не отмечать записи как переданные")
    for cmd,desc in [("watch","наблюдение за игрой"),("video","анализ готового видео"),("timing","архив меток fr.c")]:
        p=sub.add_parser(cmd,help=desc)
        if cmd!="watch":
            p.add_argument("file",type=Path)
            p.add_argument("--build",default="архив, версия неизвестна")
        p.add_argument("--out",type=Path,help="новая папка для результатов")
        if cmd!="timing":p.add_argument("--clips",default=48,type=int,help="лимит эпизодов с медиа за раунд")
        if cmd=="timing":
            p.add_argument("--gpu",type=Path,help="live_gpu.txt")
            p.add_argument("--log",type=Path,help="live_lg.txt")
        if cmd=="video":p.add_argument("--seconds",type=float,default=0,help="первые N секунд, по умолчанию весь файл")
        if cmd=="watch":
            p.add_argument("--video-fps",choices=[0,15,20,30,60],default=30,type=int,help="0 отключает видеозахват")
            p.add_argument("--minutes",default=30,type=float,help="длина раунда в минутах")
            p.add_argument("--rounds",type=int,default=1,help="число последовательных раундов")
            p.add_argument("--game",type=Path,default=GAME,help="папка с gfx_log.txt")
            p.add_argument("--bench-log",type=Path,help="журнал тестового стенда. Отмечаем изменения файла")
            p.add_argument("--internal",action=argparse.BooleanOptionalAction,default=True,
                           help="читать acbw.bin, когда доступна телеметрия D3D9")
            p.add_argument("--gpu",action=argparse.BooleanOptionalAction,default=True)
    a=ap.parse_args()
    if a.command=="doctor":return doctor()
    if a.command=="status":return overview(a.folder.expanduser().resolve())
    if a.command=="next":
        from inbox import next_batch
        return next_batch(a.folder.expanduser().resolve(),a.wait,a.peek)
    if a.out is None:
        a.out=Path.cwd()/"acb-records"/datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    a.out=a.out.expanduser().resolve()
    if a.out.exists():ap.error("--out должен указывать на новую папку. Чужие данные не перезаписываются.")
    if not 0<=getattr(a,"clips",0)<=300:ap.error("Допустимо от 0 до 300 эпизодов за раунд.")
    if a.command=="watch":
        if not (0<a.minutes<=180 and 1<=a.rounds<=24 and a.minutes*a.rounds<=720):
            ap.error("Допустимо 1–24 раунда, до 180 минут каждый и не больше 12 часов всего.")
        if a.video_fps:
            if not shutil.which("ffmpeg"):ap.error("Нет ffmpeg. Доступен режим --video-fps 0.")
        from live import watch
        watch(a)
    else:
        a.file=a.file.expanduser().resolve(strict=True)
        if a.command=="timing":p=read_timing(a)
        else:
            from media import read_video
            p=read_video(a)
        overview(p)


if __name__=="__main__":
    try:main()
    except (OSError,ValueError,sp.CalledProcessError,IndexError,StopIteration) as e:
        print("Ошибка:",str(e) or "нет данных",file=sys.stderr)
        sys.exit(1)
