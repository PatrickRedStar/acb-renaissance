#!/usr/bin/env bash
# Run a local, 32-bit test in an isolated Proton prefix with a virtual Xwayland display.
# bash run.sh stone.exe [arguments...]   (the program always sees Z:\lab as cwd)
set -euo pipefail
umask 077
D="$(cd -- "$(dirname -- "$0")" && pwd -P)"
P="$HOME/.local/share/Steam/steamapps/common/Proton - Experimental/files"
cd -- "$D"
if (( $# < 1 )); then echo 'Usage: bash run.sh stone.exe [args...]' >&2; exit 64; fi
if [[ $1 == /* || $1 == -* || ${1,,} != *.exe ]]; then echo "Expected a relative .exe path" >&2; exit 64; fi
exe=$(realpath -e -- "$1") || exit 66
shift
[[ $exe == "$D/"* && -f $exe && ${exe,,} != */acbsp.exe && ${exe,,} != */acrsp.exe ]] || { echo "Expected a test program inside $D" >&2; exit 64; }
rel=${exe#"$D/"}
if ! file -b "$exe" | grep -Eq '^PE32 executable .*Intel (i386|80386)'; then echo 'Expected a 32-bit Windows executable' >&2; exit 65; fi
for f in bwrap mutter dbus-run-session Xwayland timeout flock pgrep; do command -v "$f" >/dev/null || { echo "Missing $f" >&2; exit 69; }; done
[[ -x $P/bin/wine && -f $P/lib/wine/dxvk/i386-windows/d3d9.dll && -d $P/share/default_pfx/drive_c ]] || { echo "Proton Experimental files not found" >&2; exit 69; }
other_load() {
    local rc=0
    local -a scope=()
    pgrep -ix 'ACBSP\.exe|ACRSP\.exe' >/dev/null || rc=$?
    if [[ $rc != 1 ]]; then return 0; fi
    # Do not mistake our own isolated win32 program for a host-side test.
    case "${exe,,}" in
        */test.exe|*/probe.exe|*/strandtest.exe)
            if [[ -n ${job:-} ]]; then scope=(--ns "$$" --nslist pid); fi ;;
    esac
    rc=0
    pgrep -ix "${scope[@]}" 'strandtest\.exe|probe\.exe|test\.exe' >/dev/null || rc=$?
    [[ $rc != 1 ]]
}
quiet() {
    if other_load; then echo 'Game or another test active. No isolated launch.' >&2; exit 75; fi
}
quiet
mkdir -p .dxlab/{home,cache,tmp}
export TMPDIR="$D/.dxlab/tmp"
exec 9>.dxlab/lock
flock -n 9 || { echo 'This lab is already in use.' >&2; exit 75; }
prefix=.dxlab/pfx
if [[ ! -f $prefix/.complete ]]; then
    [[ ! -e $prefix ]] || { echo "Incomplete private prefix $prefix" >&2; exit 73; }
    src="$P/share/default_pfx"
    tmp=$(mktemp -d "$TMPDIR/pfx.XXXXXXXX")
    mkdir "$tmp/dosdevices"
    cp -rL --reflink=auto "$src/drive_c" "$tmp/"
    cp "$src"/*.reg "$tmp/"
    ln -s ../drive_c "$tmp/dosdevices/c:"
    ln -s / "$tmp/dosdevices/z:"
    cp --remove-destination "$P/lib/wine/dxvk/i386-windows/d3d9.dll" "$tmp/drive_c/windows/syswow64/d3d9.dll"
    touch "$tmp/.complete"
    mv -T -- "$tmp" "$prefix"
fi
gpu=()
for f in /dev/dri /dev/nvidiactl /dev/nvidia[0-9]* /dev/nvidia-modeset /dev/nvidia-uvm; do
    if [[ -e "$f" ]]; then gpu+=(--dev-bind "$f" "$f"); fi
done
quiet
: > .dxlab/status
: > .dxlab/program.log
# /lab is the only persistent writable directory. The private root contains
# no Steam data, host home directory, user session sockets or game installation.
env -i PATH=/usr/bin:/bin LANG=C.UTF-8 HOME=/lab/.dxlab/home USER="${USER:-tester}" \
  XDG_RUNTIME_DIR=/run/u TMPDIR=/lab/.dxlab/tmp XDG_CACHE_HOME=/lab/.dxlab/cache \
  GSETTINGS_BACKEND=memory XDG_DATA_DIRS=/usr/share XDG_CONFIG_DIRS=/etc/xdg \
  timeout -k 4s 90s bwrap --die-with-parent --unshare-net --unshare-user-try --unshare-pid --unshare-ipc \
  --ro-bind /usr /usr --symlink usr/lib /lib --symlink usr/lib64 /lib64 --symlink usr/lib32 /lib32 --symlink usr/bin /bin --symlink usr/bin /sbin \
  --ro-bind /etc /etc --ro-bind /sys /sys --proc /proc --dev /dev "${gpu[@]}" \
  --tmpfs /tmp --tmpfs /run --perms 0700 --dir /run/u --tmpfs /var \
  --bind "$D" /lab --ro-bind "$P" /proton --chdir /lab -- \
  dbus-run-session -- nice -n 12 mutter --headless --wayland --wayland-display=stone-test --virtual-monitor 1600x1000 -- \
  bash /lab/launch.sh "$rel" "$@" >.dxlab/sandbox.log 2>&1 &
job=$!
stop() {
    kill -TERM "$job" 2>/dev/null || :
    wait "$job" 2>/dev/null || :
}
trap 'stop; exit 130' INT TERM HUP
while kill -0 "$job" 2>/dev/null; do
    if other_load; then
        stop
        echo 'Game or another test started. Stopped the private sandbox.' >&2
        exit 75
    fi
    sleep .5
done
result=0
wait "$job" || result=$?
trap - INT TERM HUP
cat .dxlab/program.log
status=$(<.dxlab/status)
if (( result != 0 )) || [[ $status != 0 ]]; then
    echo "Sandbox status $result, program status ${status:-unavailable}. See $D/.dxlab/sandbox.log" >&2
    tail -n 15 .dxlab/sandbox.log >&2
    if (( result != 0 )); then exit "$result"; fi
    [[ $status =~ ^[1-9][0-9]*$ ]] && exit "$status"
    exit 1
fi
