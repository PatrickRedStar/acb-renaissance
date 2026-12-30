#!/bin/bash
# savewatch.sh: раз в минуту, если сохранения изменились, кладёт их копию в T/saves-auto/<время>. Только читает папку игры. Хранит последние 40 копий. Пустую папку (после удаления) не копирует поверх: старые копии остаются.
T=$(readlink -f "$(dirname "$0")/.."); SV=$(find ${ACB_PREFIX:-$HOME/.local/share/Steam/steamapps/compatdata/48190/pfx}/drive_c/users/steamuser/"Saved Games" -name SAVES -type d); mkdir -p $T/saves-auto; last=
while :; do s=$(cd "$SV" && sha256sum * 2>/dev/null | sha256sum | cut -c1-16); if [ -n "$s" ] && [ "$s" != "$last" ]; then d=$T/saves-auto/$(date +%m%d-%H%M%S); mkdir -p $d && cp -p "$SV"/* $d/ 2>/dev/null; last=$s; ls -d $T/saves-auto/* | head -n -40 | xargs -r rm -rf; fi; sleep 60; done
