#!/bin/bash
# orig_on.sh on|off: on = игра без мода (d3d9.dll прокси временно переименован), off = вернуть мод. Игра должна быть закрыта
G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; pgrep -x ACBSP.exe >/dev/null && { echo "игра открыта"; exit 1; }
[ "$1" = on ] && { [ -f "$G/d3d9.dll" ] && mv "$G/d3d9.dll" "$G/d3d9.dll.mod-off" && echo "мод выключен"; exit; }
[ -f "$G/d3d9.dll.mod-off" ] && mv "$G/d3d9.dll.mod-off" "$G/d3d9.dll"; sha256sum "$G/d3d9.dll" $(dirname "$0")/../proxy/dist/d3d9.dll 2>/dev/null | cut -c1-16
