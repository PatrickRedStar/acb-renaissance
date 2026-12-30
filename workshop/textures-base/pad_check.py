"""Следит за Xbox-геймпадом: настоящие нажатия и обрывы. Аргумент: сколько секунд."""
import glob, os, struct, subprocess, sys, time, select
end = time.time() + int(sys.argv[1]); f = None; n = 0; t0 = 0; keys = set(); log = lambda s: print(time.strftime("%H:%M:%S"), s, flush=True)
def pop(s): subprocess.run(["notify-send", "-a", "Геймпад", "Геймпад Xbox", s], check=False)
def find():
    for d in glob.glob("/sys/class/input/event*"):
        try:
            if open(d + "/device/name").read().strip() == "Xbox Wireless Controller" and int(open(d + "/device/capabilities/abs").read().split()[-1], 16): return "/dev/input/" + os.path.basename(d)
        except OSError: pass
while time.time() < end:
    if not f:
        p = find()
        if not p: time.sleep(.5); continue
        try: f = os.open(p, os.O_RDONLY | os.O_NONBLOCK)
        except OSError: time.sleep(.3); continue
        t0 = time.time(); log(f"геймпад появился {p}"); pop("Подключён к компьютеру. Нажми A"); n = 0
    try:
        if select.select([f], [], [], 1)[0]:
            b = os.read(f, 24*64)
            for i in range(0, len(b), 24):
                _, _, t, c, v = struct.unpack_from("qqHHi", b, i)
                if t == 1 and v == 1:
                    n += 1; keys.add(c)
                    if n == 1: pop("Нажатия доходят, можно играть")
                    if n <= 12: log(f"нажата кнопка {c}")
    except OSError: log(f"ОБРЫВ через {time.time()-t0:.0f} с, нажатий было {n}"); pop("Связь оборвалась"); os.close(f); f = None
log(f"итог: нажатий {n}, разных кнопок {len(keys)}, сейчас {'на связи %.0f с' % (time.time()-t0) if f else 'не подключён'}")
