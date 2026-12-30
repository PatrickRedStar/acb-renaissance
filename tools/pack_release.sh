#!/usr/bin/env bash
# Build the release archives in a folder outside the repository. Reads its inputs only.
#   tools/pack_release.sh core     VERSION BUILD PROXY_DLL OUT
#   tools/pack_release.sh textures NAME SOURCE_DIR OUT        NAME is gfx_hd or gfx_r01
# BUILD holds module/dist/gfx_roma01.dll and holds.bin (see docs/build.md), PROXY_DLL is the d3d9.dll made by
# tools/overlay_proxy.py. Texture parts are plain stored zips under 1.9 GB each: any unzip opens them one by one.
# Pack the textures first: the core archive carries OUT/textures.sha256 so that install.sh can check the parts.
set -euo pipefail
R=$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)
case "$(readlink -m "${@: -1}")/" in "$R"/*) echo "Choose an output folder outside the repository" >&2; exit 1;; esac

if [ "${1:-}" = textures ] && [ $# = 4 ]; then
    mkdir -p "$4"
    python3 -I - "$2" "$3" "$4" <<'P'
import hashlib, os, sys, zipfile
name, src, out = sys.argv[1:]
if name not in ('gfx_hd', 'gfx_r01'): sys.exit('NAME is gfx_hd or gfx_r01')
LIMIT = 1_900_000_000
files = sorted(f for f in os.listdir(src) if f != 'holds.bin' and os.path.isfile(os.path.join(src, f)))   # holds.bin travels in the core archive
parts, size = [[]], 0
for f in files:
    n = os.path.getsize(os.path.join(src, f)) + 2*len(f) + 2*len(name) + 200      # entry, both headers, margin
    if size + n > LIMIT and parts[-1]: parts.append([]); size = 0
    parts[-1].append(f); size += n
lines = []
for i, part in enumerate(parts, 1):
    p = os.path.join(out, f'acb-renaissance-{name}-{i:02d}.zip')
    with zipfile.ZipFile(p + '.tmp', 'w', zipfile.ZIP_STORED, allowZip64=False) as z:
        for f in part:
            info = zipfile.ZipInfo(f'{name}/{f}', (2026, 1, 1, 0, 0, 0)); info.external_attr = 0o644 << 16      # same bytes on every run
            with open(os.path.join(src, f), 'rb') as a, z.open(info, 'w') as b:
                while chunk := a.read(1 << 22): b.write(chunk)
    h = hashlib.sha256()
    with open(p + '.tmp', 'rb') as a:
        while chunk := a.read(1 << 22): h.update(chunk)
    os.replace(p + '.tmp', p)
    assert os.path.getsize(p) <= LIMIT, p
    lines.append(f'{h.hexdigest()}  {os.path.basename(p)}\n'); print(lines[-1], end='', flush=True)
open(os.path.join(out, name + '.sha256'), 'w').writelines(lines)
print(len(files), 'files in', len(parts), 'parts')
P
    cat "$4"/gfx_*.sha256 > "$4/textures.sha256"
    exit
fi

[ "${1:-}" = core ] && [ $# = 5 ] || { sed -n '2,7p' "$0" >&2; exit 1; }
V=$2 B=$3 P=$4 O=$5 N=acb-renaissance-$2
# The archive is laid out like the game folder: unpacked there it is an install. Scripts and texts sit in acb-renaissance/.
S=$(mktemp -d); trap 'rm -rf -- "$S"' EXIT
mkdir -p "$O" "$S/gfx_r01" "$S/acb-renaissance"
cp "$P" "$S/d3d9.dll"
cp "$B/module/dist/gfx_roma01.dll" "$R/stable/dxvk.conf" "$S/"
cp "$B/holds.bin" "$S/gfx_r01/"
printf gfx_roma01.dll > "$S/gfx_auto.txt"      # no newline: the proxy compares the whole file
(cd "$S" && find . -type f -not -path './acb-renaissance/*' | sed 's|^\./||' | LC_ALL=C sort | xargs -d '\n' sha256sum > acb-renaissance/manifest.sha256)
[ -f "$O/textures.sha256" ] && cp "$O/textures.sha256" "$S/acb-renaissance/" || echo "No $O/textures.sha256: this core archive will not accept texture parts" >&2
cp "$R"/{install.sh,uninstall.sh,install.bat,uninstall.bat,README.md,README.en.md,CHANGELOG.md,LICENSE,NOTICE,docs/agent-install.md} "$S/acb-renaissance/"
sed -i 's#](docs/img/#](https://github.com/PatrickRedStar/acb-renaissance/raw/main/docs/img/#' "$S"/acb-renaissance/README*.md      # the pictures stay on GitHub
echo "$V" > "$S/acb-renaissance/VERSION"
python3 -I - "$S" "$O/$N-core.zip" <<'P'
import os, sys, zipfile
root, out = sys.argv[1:]
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for folder, _, files in sorted(os.walk(root)):
        for f in sorted(files):
            p = os.path.join(folder, f)
            info = zipfile.ZipInfo(os.path.relpath(p, root), (2026, 1, 1, 0, 0, 0))      # same bytes on every run
            info.compress_type = zipfile.ZIP_DEFLATED; info.external_attr = (0o755 if f.endswith('.sh') else 0o644) << 16
            z.writestr(info, open(p, 'rb').read())
P
(cd "$O" && sha256sum "$N-core.zip" | tee "$N-core.zip.sha256")
