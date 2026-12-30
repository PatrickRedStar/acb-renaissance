#!/bin/bash
# recap_all.sh — предел крутизны всем картам высот; карты от Codex из next/ берутся вместо старых. Результат в next/gfx_hd. Только при закрытой игре: bash gfx/heavy.sh bash ai_textures/recap_all.sh
cd "$(dirname "$0")/.."; N=${ACB_NEXT:?папка для готовых карт}; O=${ACB_TMP:-/tmp/acb-lab}/wcap_all; rm -rf "$O"; python3 ai_textures/slopecap.py "$O" | tail -3 && for f in "$O"/w_*.tex; do b=$(basename "$f"); [ -e "$N/$b" ] || cp "$f" "$N/"; done; ls "$N" | wc -l
