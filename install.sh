#!/usr/bin/env bash
# ACB Renaissance: install into / remove from the game folder (Linux: Steam Proton, Steam Deck, Lutris, Heroic, Bottles).
#   acb-renaissance/install.sh [GAME_FOLDER] [--textures FOLDER_WITH_DOWNLOADED_PARTS | --no-textures]
#   acb-renaissance/uninstall.sh [GAME_FOLDER] [--textures]        (the same as install.sh --uninstall ...)
# The unpacked core archive is laid out like the game folder: the mod's files lie beside this script's folder.
# Unpacked straight into the game folder, it is already installed; the script then checks it and adds the textures.
# Nothing is downloaded. Everything replaced goes to GAME_FOLDER/.acb-renaissance-backup/DATE and comes back on uninstall.
# Only the game folder is written: saves live elsewhere and are never touched.
set -euo pipefail
H=$(cd "$(dirname "$(readlink -f "$0")")" && pwd); F=$(dirname "$H")
die() { echo "ОШИБКА / ERROR: $*" >&2; exit 1; }
usage() { sed -n '2,8p' "$0" | sed 's/^# \{0,1\}//'; }

G= X= notex=0 undo=0 purge=0
while [ $# -gt 0 ]; do
    case $1 in
        --uninstall) undo=1 ;;
        --textures) if [ $undo = 1 ]; then purge=1; else [ $# -ge 2 ] || die "--textures needs a folder"; X=$(readlink -f "$2"); shift; fi ;;
        --no-textures) notex=1 ;;
        -h|--help) usage; exit ;;
        -*) usage >&2; exit 2 ;;
        *) G=$1 ;;
    esac
    shift
done

find_game() {      # the Steam library that holds app 48190
    local root lib dir
    for root in "$HOME/.local/share/Steam" "$HOME/.steam/steam" "$HOME/.steam/root" "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam"; do
        [ -f "$root/steamapps/libraryfolders.vdf" ] || continue
        while IFS= read -r lib; do
            [ -f "$lib/steamapps/appmanifest_48190.acf" ] || continue
            dir=$(sed -n 's/^[[:space:]]*"installdir"[[:space:]]*"\(.*\)"[[:space:]]*$/\1/p' "$lib/steamapps/appmanifest_48190.acf" | head -n 1)
            [ -n "$dir" ] && [ -d "$lib/steamapps/common/$dir" ] && { echo "$lib/steamapps/common/$dir"; return; }
        done < <(echo "$root"; sed -n 's/^[[:space:]]*"path"[[:space:]]*"\(.*\)"[[:space:]]*$/\1/p' "$root/steamapps/libraryfolders.vdf")
    done
    return 1
}
[ -n "$G" ] || { [ -f "$F/ACBSP.exe" ] && G=$F; } || G=$(find_game) || die "игра не найдена, укажите папку: $0 /путь/к/Assassins Creed Brotherhood  (game folder not found, pass it as an argument)"
G=$(readlink -f "$G")
[ -f "$G/ACBSP.exe" ] || die "в папке нет ACBSP.exe (not the game folder): $G"
pgrep -x 'ACBSP\.exe|ACBMP\.exe' >/dev/null && die "игра запущена, закройте её (the game is running, close it first)"
K="$G/.acb-renaissance-backup"

if [ $undo = 1 ]; then
    B=$(find "$K" -mindepth 1 -maxdepth 1 -type d 2>/dev/null | LC_ALL=C sort | tail -n 1)
    [ -n "$B" ] && [ -f "$B/meta/installed.sha256" ] || die "нет резервной копии установщика (no backup made by install.sh) в $K"
    while read -r sum name; do      # our files leave only while they are still ours
        [ -f "$G/$name" ] || continue
        if [ "$(sha256sum < "$G/$name" | cut -d' ' -f1)" = "$sum" ]; then rm -f -- "$G/$name"
        else echo "изменён, оставлен (changed since install, kept): $name" >&2; fi
    done < "$B/meta/installed.sha256"
    for d in gfx_hd gfx_r01; do
        if [ -d "$B/files/$d" ]; then rm -rf -- "${G:?}/$d"; mv -- "$B/files/$d" "$G/$d"
        elif [ $purge = 1 ]; then rm -rf -- "${G:?}/$d"
        elif [ -d "$G/$d" ]; then echo "текстуры оставлены (textures kept): $G/$d — удалить: uninstall.sh --textures или вручную"; fi
    done
    (cd "$B/files" && find . -type f) | while IFS= read -r f; do
        [ -e "$G/$f" ] && die "не восстановлено, место занято (cannot restore, the name is taken): $f"
        mkdir -p "$(dirname "$G/$f")"; mv -- "$B/files/$f" "$G/$f"
    done
    rm -f -- "$G/gfx_log.txt" "$G/acbw.bin" "$G/acbw-mesh.bin" "$G/acbw-map.bin" "$G/acbw-stream.bin"      # written by the mod while playing
    [ -f "$B/meta/made-gfx_sh" ] && rm -rf -- "$G/gfx_sh"
    rmdir "$G/gfx_r01" 2>/dev/null || true
    rm -rf -- "$B/meta"; find "$B" -depth -type d -empty -delete; rmdir "$K" 2>/dev/null || true
    [ -d "$B" ] && echo "в резервной копии остались файлы (left in the backup): $B" >&2
    echo "Удалено, прежние файлы возвращены (removed, previous files restored): $G"
    exit
fi

[ -f "$H/manifest.sha256" ] || die "запускайте из распакованного архива acb-renaissance-*-core.zip (run from the unpacked core archive)"
(cd "$F" && sha256sum --quiet -c "$H/manifest.sha256") || die "файлы архива повреждены (archive files do not match manifest.sha256), скачайте архив заново"
if [ -n "$X" ]; then
    [ -f "$H/textures.sha256" ] || die "в этом архиве нет списка частей textures.sha256"
    command -v unzip >/dev/null || die "нужна программа unzip (install unzip)"
    need=0
    while read -r sum name; do
        [ -f "$X/$name" ] || die "нет части (missing part) $name в $X"
        need=$((need + $(stat -c %s "$X/$name")))
    done < "$H/textures.sha256"
    free=$(($(df -P -k "$G" | awk 'NR==2 {print $4}') * 1024))
    [ "$free" -gt $((need + (1 << 30))) ] || die "мало места (not enough free space): нужно $((need >> 30)) ГБ, свободно $((free >> 30)) ГБ"
    echo "Проверяю части текстур, это несколько минут (verifying the texture parts)..."
    (cd "$X" && sha256sum --quiet -c "$H/textures.sha256") || die "часть текстур повреждена (a texture part does not match), скачайте её заново"
elif [ $notex = 0 ]; then
    [ -f "$G/gfx_hd/index.bin" ] && [ -d "$G/gfx_r01" ] || die "в игре нет текстур мода: скачайте части и добавьте --textures ПАПКА (или --no-textures, тогда мод почти ничего не изменит)"
fi

B="$K/$(date +%Y%m%d-%H%M%S)"
mkdir -p "$B/files" "$B/meta"
cp "$H/manifest.sha256" "$B/meta/installed.sha256"
trap 'echo "Установка прервана. Вернуть прежнее состояние: ./uninstall.sh (interrupted; run ./uninstall.sh to restore)" >&2' ERR
if [ -n "$X" ]; then
    for d in $(sed -n 's/.*  acb-renaissance-\(gfx_[a-z0-9]*\)-01\.zip$/\1/p' "$H/textures.sha256"); do
        [ -e "$G/$d" ] && [ "$F" != "$G" ] && mv -- "$G/$d" "$B/files/$d"      # in place, holds.bin already lies in gfx_r01
    done
    while read -r sum name; do echo "Распаковываю (unpacking) $name"; unzip -q -o "$X/$name" -d "$G"; done < "$H/textures.sha256"
fi
while read -r sum name; do
    [ "$F" = "$G" ] && continue      # unpacked straight into the game folder: the files are in place
    if [ -e "$G/$name" ]; then mkdir -p "$(dirname "$B/files/$name")"; mv -- "$G/$name" "$B/files/$name"; fi
    mkdir -p "$(dirname "$G/$name")"; cp -- "$F/$name" "$G/$name"
done < "$H/manifest.sha256"
[ -d "$G/gfx_sh" ] || { mkdir "$G/gfx_sh"; : > "$B/meta/made-gfx_sh"; }      # the proxy keeps the game's shaders here to warm them up at the next start
(cd "$G" && sha256sum --quiet -c "$H/manifest.sha256") || die "после копирования файлы не совпали (copied files do not match)"
trap - ERR
echo "Готово (installed): $G"
echo "Прежние файлы (backup): $B"
echo "Проверка: после запуска игры в $G/gfx_log.txt должна быть строка «модуль gfx_roma01.dll» с ненулевыми числами."
