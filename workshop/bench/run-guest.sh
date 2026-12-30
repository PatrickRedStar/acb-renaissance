#!/usr/bin/env bash
# Bench side, started by bench.sh as a normal user. Same isolation idea as tests/run.sh,
# with the bwrap bundled in Steam Linux Runtime and headless sway instead of mutter.
# Wine runs inside that runtime: with the plain Debian i386 libraries its win32u.so crashes.
# run-guest.sh 'program.exe args' ...   runs programs of lab/ in turn; they see /lab as cwd
set -euo pipefail
umask 077
D="$(cd -- "$(dirname -- "$0")" && pwd -P)/lab"
C="${ACB_BENCH_STEAM:-$HOME/.local/share/Steam}/steamapps/common"; P="$C/Proton - Experimental/files"
S="${D%/lab}/slr"   # private copy: the runtime takes a lock inside its own tree
(( $# >= 1 )) || { echo "Usage: run-guest.sh 'stone.exe args' ..." >&2; exit 64; }
[[ $(id -u) != 0 ]] || { echo 'Not as root' >&2; exit 77; }
for j in "$@"; do
    e=${j%% *}
    [[ $j =~ ^[a-z0-9_]+\.exe(\ [a-zA-Z0-9_.-]+)*$ && -f $D/$e ]] || { echo "Expected a test program inside $D: $j" >&2; exit 64; }
    file -b "$D/$e" | grep -Eq '^PE32 executable .*(i386|80386)' || { echo "Expected a 32-bit Windows executable: $e" >&2; exit 65; }
done
[[ -x $P/bin/wine && -f $P/lib/wine/dxvk/i386-windows/d3d9.dll && -d $P/share/default_pfx/drive_c ]] || { echo 'Proton files not found' >&2; exit 69; }
quiet() {
    local rc=0
    pgrep -ix 'ACBSP\.exe|ACRSP\.exe|strandtest\.exe|probe\.exe|test\.exe' >/dev/null || rc=$?
    [[ $rc == 1 ]] || { echo 'Game or another test active. No isolated launch.' >&2; exit 75; }
}
quiet
cd -- "$D"
mkdir -p .dxlab/{home,cache,tmp,pv}
if [[ ! -d $S ]]; then
    rm -rf "$S.part"
    cp -a --reflink=auto "$C/SteamLinuxRuntime_4" "$S.part"
    rm -rf "$S.part/var"; mv -T "$S.part" "$S"
fi
exec 9>.dxlab/lock
flock -n 9 || { echo 'This lab is already in use.' >&2; exit 75; }
prefix=.dxlab/pfx
if [[ ! -f $prefix/.complete ]]; then
    [[ ! -e $prefix ]] || { echo "Incomplete private prefix $prefix" >&2; exit 73; }
    src="$P/share/default_pfx"
    tmp=$(mktemp -d "$D/.dxlab/tmp/pfx.XXXXXXXX")
    mkdir "$tmp/dosdevices"
    cp -rL "$src/drive_c" "$tmp/"
    cp "$src"/*.reg "$tmp/"
    ln -s ../drive_c "$tmp/dosdevices/c:"
    ln -s / "$tmp/dosdevices/z:"
    cp --remove-destination "$P/lib/wine/dxvk/i386-windows/d3d9.dll" "$tmp/drive_c/windows/syswow64/d3d9.dll"
    touch "$tmp/.complete"
    mv -T -- "$tmp" "$prefix"
fi
quiet
rm -f .dxlab/*_d3d9.log; : > .dxlab/status; printf '%s\n' "$@" > .dxlab/jobs
r=0
ulimit -n "$(ulimit -Hn)"
cat > .dxlab/sway.conf <<C
output HEADLESS-1 resolution 1600x1000
default_border none
xwayland force
exec "bash /lab/launch-guest.sh; swaymsg exit"
C
# /lab is the only writable directory. No Steam data, home, user sockets, network or game inside.
env -i PATH=/usr/bin:/bin LANG=C.UTF-8 HOME=/lab/.dxlab/home USER=tester XDG_RUNTIME_DIR=/run/u \
  TMPDIR=/lab/.dxlab/tmp XDG_CACHE_HOME=/lab/.dxlab/cache XDG_DATA_DIRS=/usr/share XDG_CONFIG_DIRS=/etc/xdg \
  WINEFSYNC=1 PRESSURE_VESSEL_VARIABLE_DIR=/lab/.dxlab/pv \
  WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDER_DRM_DEVICE=/dev/dri/renderD128 \
  timeout -k 4s 1200s "$S/pressure-vessel/libexec/steam-runtime-tools-0/srt-bwrap" \
  --die-with-parent --unshare-net --unshare-user-try --unshare-pid --unshare-ipc \
  --ro-bind /usr /usr --symlink usr/lib /lib --symlink usr/lib64 /lib64 --symlink usr/bin /bin --symlink usr/sbin /sbin \
  --ro-bind /etc /etc --ro-bind /sys /sys --proc /proc --dev /dev --dev-bind /dev/dri /dev/dri \
  --tmpfs /tmp --tmpfs /run --perms 0700 --dir /run/u --tmpfs /var \
  --bind "$D" /lab --ro-bind "$P" /proton --bind "$S" /slr --chdir /lab -- \
  dbus-run-session -- nice -n 12 sway -c /lab/.dxlab/sway.conf >.dxlab/sandbox.log 2>&1 || r=$?
cat .dxlab/status
grep -hoE 'Driver +: .*' .dxlab/*_d3d9.log | sort | uniq -c
grep -HE '^(err|warn):' .dxlab/*_d3d9.log | grep -v OpenXR | sort | uniq -c | head -20 || :
if (( r != 0 )) || [[ $(wc -l < .dxlab/status) != $# ]] || grep -qv '^0 ' .dxlab/status; then
    echo "Sandbox status $r" >&2
    grep -v dbus-run .dxlab/sandbox.log | tail -n 15 >&2
    exit 1
fi
