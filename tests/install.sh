#!/usr/bin/env bash
# install.sh and uninstall.sh on a made-up game folder: refusals, backup, restore. No game, no real textures.
set -eu
R=$(cd "$(dirname "$0")/.." && pwd); S=$(mktemp -d); trap 'kill $P 2>/dev/null || true; rm -rf -- "$S"' EXIT; P=
pgrep -x 'ACBSP\.exe|ACBMP\.exe' >/dev/null && { echo "skipped: the game is running"; exit 0; }
mkdir -p "$S/hd" "$S/r01" "$S/build/module/dist" "$S/game/gfx_r01" "$S/dl"
for i in 1 2; do head -c 900 /dev/urandom > "$S/hd/0000000$i.tex"; head -c 500 /dev/urandom > "$S/r01/0000000$i.tex"; done
echo index > "$S/hd/index.bin"; echo dll > "$S/build/module/dist/gfx_roma01.dll"; echo holds > "$S/build/holds.bin"; echo proxy > "$S/proxy.dll"
bash "$R/tools/pack_release.sh" textures gfx_r01 "$S/r01" "$S/dl" >/dev/null
bash "$R/tools/pack_release.sh" textures gfx_hd "$S/hd" "$S/dl" >/dev/null
bash "$R/tools/pack_release.sh" core 0 "$S/build" "$S/proxy.dll" "$S/dl" >/dev/null
(cd "$S/dl" && unzip -q acb-renaissance-0-core.zip); I="$S/dl/acb-renaissance-0"; G="$S/game"
echo exe > "$G/ACBSP.exe"; echo theirs > "$G/d3d9.dll"; echo old > "$G/gfx_r01/holds.bin"; echo save > "$G/SAVE.sav"
state() { (cd "$G" && find . -type f | LC_ALL=C sort | xargs sha256sum | sha256sum); }
refused() { if "$@" >/dev/null 2>&1; then echo "not refused: $*"; exit 1; fi; [ "$(state)" = "$before" ] || { echo "game folder changed by: $*"; exit 1; }; }
before=$(state)
cp /bin/sleep "$S/ACBSP.exe"; "$S/ACBSP.exe" 30 & P=$!; sleep .3
refused "$I/install.sh" "$G" --textures "$S/dl"                                 # the game is running
kill $P; wait $P 2>/dev/null || true; P=
refused "$I/install.sh" "$S/none"                                               # not a game folder
cp -r "$I" "$S/bad"; echo x >> "$S/bad/files/gfx_roma01.dll"; refused "$S/bad/install.sh" "$G" --no-textures      # wrong hash in the archive
cp -r "$S/dl" "$S/dl2"; echo x >> "$S/dl2/acb-renaissance-gfx_hd-01.zip"; refused "$I/install.sh" "$G" --textures "$S/dl2"   # wrong hash of a part
refused "$I/install.sh" "$G"                                                    # no textures in the game and none given
"$I/install.sh" "$G" --textures "$S/dl" >/dev/null
(cd "$G" && sha256sum --quiet -c "$I/manifest.sha256") && cmp -s "$G/gfx_hd/00000001.tex" "$S/hd/00000001.tex" && cmp -s "$G/gfx_r01/00000002.tex" "$S/r01/00000002.tex"
[ "$(cat "$G/gfx_auto.txt")" = gfx_roma01.dll ] && [ "$(cat "$G/SAVE.sav")" = save ]
"$I/uninstall.sh" "$G" --textures >/dev/null
[ "$(state)" = "$before" ] && [ ! -e "$G/.acb-renaissance-backup" ] || { echo "uninstall did not restore the folder"; exit 1; }
echo "install: ok"
