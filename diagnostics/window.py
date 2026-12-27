"""Read-only Brotherhood Xwayland observer. Only the helper process opens X11.

XDamage reports changed rectangles, not physical scanout or GPU render time.
The caller coalesces closely spaced timestamps. No pixel or input access.
"""
import ctypes as C
import json
import os
from pathlib import Path
import re
import select
import subprocess
import sys
import time

_TITLE = b"Assassin's Creed Brotherhood"
_CLASS = b"steam_app_48190"
_LOCAL = re.compile(r"(?:unix)?:[0-9]+(?:\.[0-9]+)?\Z")
_HELPER = [sys.executable, "-I", "-B", str(Path(__file__).resolve())]


def _game(pid):
    try:
        folder = Path("/proc") / str(pid)
        return folder.stat().st_uid == os.getuid() and (
            folder / "comm").read_bytes().rstrip(b"\n") == b"ACBSP.exe"
    except OSError:
        return False


def _environments():
    env = os.environ.copy()
    if not _LOCAL.fullmatch(env.get("DISPLAY", "")):
        env["DISPLAY"] = ":0"
    yield env
    # GNOME may rotate the Xwayland cookie while a service keeps an old env.
    runtime = Path("/run/user") / str(os.getuid())
    for path in runtime.glob(".mutter-Xwaylandauth*"):
        if str(path) != env.get("XAUTHORITY") and path.is_file():
            yield dict(env, XAUTHORITY=str(path))


def discover():
    """Return one verified viewable game window, or None. Never log its env."""
    if not any(_game(p) for p in os.listdir("/proc") if p.isdigit()):
        return None
    for env in _environments():
        try:
            result = subprocess.run(
                _HELPER + ["discover"], env=env, stdin=subprocess.DEVNULL,
                stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=2)
            if result.returncode == 0:
                win = json.loads(result.stdout)
                if win and _game(win["pid"]):
                    return dict(win, display=env["DISPLAY"], env=env)
                return None
        except (OSError, ValueError, subprocess.TimeoutExpired):
            continue
    return None


def events(win, stop):
    """Yield (monotonic seconds, focused). Return on stop or a lost window.

    The first event after a focus change is excluded from active gameplay.
    The child isolates Xlib's fatal I/O errors from the main observer.
    """
    if stop.is_set() or not _game(win["pid"]):
        return
    args = _HELPER + ["watch"] + [str(int(win[k])) for k in ("id", "pid", "width", "height")]
    try:
        proc = subprocess.Popen(args, env=win["env"], stdin=subprocess.DEVNULL,
                                stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    except OSError:
        return
    try:
        pending = b""
        while not stop.is_set():
            if not select.select([proc.stdout], [], [], .2)[0]:
                continue
            data = os.read(proc.stdout.fileno(), 16384)
            if not data:
                return
            *lines, pending = (pending + data).split(b"\n")
            for line in lines:
                if stop.is_set():
                    return
                timestamp, focus = line.split()
                yield float(timestamp), focus == b"1"
    finally:
        proc.stdout.close()
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=.5)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()


class _Clock:
    """Map X's wrapping 32-bit millisecond clock to the local monotonic epoch."""

    def __init__(self):
        self.raw = self.t = None

    def stamp(self, raw, now):
        if self.raw is None:
            self.t = now
        else:
            ms = (raw - self.raw) & 0xffffffff
            predicted = self.t + ms * .001
            # Re-anchor after a server reset or suspend. Preserve normal queue
            # delays: a descheduled reader may receive many frames at once.
            if predicted > now + .005 or now - predicted > 30:
                predicted = now
            self.t = max(self.t, predicted)
        self.raw = raw
        return self.t


# ABI from Xlib.h and extensions/Xdamage.h. The event union is 24 native longs.
I, U, L, P = C.c_int, C.c_ulong, C.c_long, C.c_void_p
B = C.c_char_p
_EVENT_PREFIX = [("kind", I), ("serial", U), ("synthetic", I), ("display", P), ("window", U)]


class _Property(C.Structure):
    _fields_ = _EVENT_PREFIX + [("atom", U)]


class _Damage(C.Structure):
    _fields_ = _EVENT_PREFIX + [("damage", U), ("level", I), ("more", I), ("stamp", U)]


class _Event(C.Union):
    _fields_ = [("kind", I), ("prop", _Property), ("damage", _Damage), ("pad", L * 24)]


class _Attrs(C.Structure):
    _fields_ = list(zip(
        "x y width height border depth visual root cls bit win backing planes pixel save "
        "cmap installed map_state masks own dont override screen".split(),
        [I, I, I, I, I, I, P, U, I, I, I, I, U, U, I, U, I, I, L, L, L, I, P]))


def _function(lib, name, result, *args):
    fn = getattr(lib, name)
    fn.argtypes = args
    fn.restype = result
    return fn


class _X:
    def __init__(self):
        lib = C.CDLL("libX11.so.6")
        self.d = _function(lib, "XOpenDisplay", P, B)(None)
        if not self.d:
            raise OSError("XOpenDisplay")
        self.root = _function(lib, "XDefaultRootWindow", U, P)(self.d)
        self.fd = _function(lib, "XConnectionNumber", I, P)(self.d)
        self.next = _function(lib, "XNextEvent", I, P, P)
        self.pending = _function(lib, "XPending", I, P)
        self.select = _function(lib, "XSelectInput", I, P, U, L)
        self.attrs = _function(lib, "XGetWindowAttributes", I, P, U, P)
        self.get = _function(lib, "XGetWindowProperty", I, P, U, U, L, L, I, U, P, P, P, P, P)
        self.free = _function(lib, "XFree", I, P)
        intern = _function(lib, "XInternAtom", U, P, B, I)
        self.atoms = {k: intern(self.d, k.encode(), 1) for k in (
            "_NET_CLIENT_LIST", "_NET_ACTIVE_WINDOW", "_NET_WM_PID", "WM_CLASS", "WM_NAME")}

    def prop(self, win, key):
        atom = self.atoms[key]
        if not atom:
            return ()
        data, kind, fmt, n, extra = P(), U(), I(), U(), U()
        status = self.get(self.d, win, atom, 0, 4096, 0, 0, C.byref(kind), C.byref(fmt),
                          C.byref(n), C.byref(extra), C.byref(data))
        try:
            if status or not data.value or extra.value:
                return ()
            if fmt.value == 8:
                return C.string_at(data, n.value)
            if fmt.value == 32:
                # Xlib expands CARDINAL and WINDOW values to native unsigned long.
                return tuple(C.cast(data, C.POINTER(U))[:n.value])
            return ()
        finally:
            if data.value:
                self.free(data)

    def focus(self, win):
        return self.prop(self.root, "_NET_ACTIVE_WINDOW") == (win,)

    def identify(self, win):
        cls = self.prop(win, "WM_CLASS")
        if not isinstance(cls, bytes) or _CLASS not in cls.split(b"\0"):
            return None
        if self.prop(win, "WM_NAME") not in (_TITLE, _TITLE + b"\0"):
            return None
        a = _Attrs()
        if not self.attrs(self.d, win, C.byref(a)) or a.map_state != 2:
            return None
        if a.width < 640 or a.height < 360:
            return None
        pids = self.prop(win, "_NET_WM_PID")
        if not pids:  # Older Wine versions may not publish this EWMH property.
            pids = tuple(int(p) for p in os.listdir("/proc") if p.isdigit() and _game(p))
        if not isinstance(pids, tuple) or len(pids) != 1 or not _game(pids[0]):
            return None
        return dict(id=win, pid=pids[0], width=a.width, height=a.height, focused=self.focus(win))

    def find(self):
        wins = self.prop(self.root, "_NET_CLIENT_LIST")
        found = [w for xid in wins if (w := self.identify(xid))]
        return max(found, key=lambda w: (w["focused"], w["width"] * w["height"]), default=None)

    def watch(self, win, pid, width, height):
        prop_mask, structure_mask = 1 << 22, 1 << 17
        self.select(self.d, self.root, prop_mask)
        self.select(self.d, win, prop_mask | structure_mask)
        if win not in self.prop(self.root, "_NET_CLIENT_LIST"):
            return
        current = self.identify(win)
        if not current or (current["pid"], current["width"], current["height"]) != (pid, width, height):
            return
        damage = C.CDLL("libXdamage.so.1")
        base, err = I(), I()
        query = _function(damage, "XDamageQueryExtension", I, P, P, P)
        if not query(self.d, C.byref(base), C.byref(err)):
            return
        handle = _function(damage, "XDamageCreate", U, P, U, I)(self.d, win, 0)
        if not handle:
            return
        focus, resumed = current["focused"], False
        event, clock = _Event(), _Clock()
        parent = os.getppid()
        deadline = time.monotonic() + 2
        check_atoms = {self.atoms[k] for k in ("WM_NAME", "WM_CLASS", "_NET_WM_PID")}
        while True:
            if time.monotonic() >= deadline:
                if os.getppid() != parent or not _game(pid):
                    return
                deadline = time.monotonic() + 2
            # XPending flushes the subscription, including before the first wait.
            if not self.pending(self.d) and not select.select([self.fd], [], [], 1)[0]:
                continue
            while self.pending(self.d):
                self.next(self.d, C.byref(event))
                if event.kind == base.value:
                    d = event.damage
                    if d.synthetic or d.window != win or d.damage != handle:
                        continue
                    t = clock.stamp(d.stamp, time.monotonic())
                    os.write(1, f"{t:.9f} {int(focus and not resumed)}\n".encode())
                    resumed = False
                elif event.kind in (17, 18):  # DestroyNotify, UnmapNotify
                    return
                elif event.kind == 28 and event.prop.window == self.root:
                    if event.prop.atom == self.atoms["_NET_ACTIVE_WINDOW"]:
                        focus = self.focus(win)
                        resumed = True
                elif event.kind == 22 or (event.kind == 28 and event.prop.atom in check_atoms):
                    current = self.identify(win)
                    if not current or (current["pid"], current["width"], current["height"]) != (pid, width, height):
                        return


if __name__ == "__main__":
    # All X resources are scoped to this short-lived client's connection.
    if not _LOCAL.fullmatch(os.getenv("DISPLAY", "")):
        sys.exit(1)
    if sys.argv[1:] == ["discover"]:
        print(json.dumps(_X().find()))
    elif len(sys.argv) == 6 and sys.argv[1] == "watch":
        _X().watch(*map(int, sys.argv[2:]))
    else:
        sys.exit(2)
