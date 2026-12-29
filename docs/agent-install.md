# Install spec for an AI agent (or a careful human)

Target: Assassin's Creed Brotherhood, PC. The game folder `GAME` is the one that holds `ACBSP.exe`.
Tested only on Linux with Steam Proton and DXVK. Windows should work and has not been tested on a real machine.

## Inputs (all from the release page, 13 files)

- `acb-renaissance-15-core.zip`: laid out like `GAME`. Root: `d3d9.dll`, `gfx_roma01.dll`, `gfx_auto.txt`, `dxvk.conf`, `gfx_r01/holds.bin`. Folder `acb-renaissance/`: scripts, `manifest.sha256` (the five files above), `textures.sha256` (the 12 parts), texts.
- `acb-renaissance-gfx_hd-01.zip` … `-09.zip`: root folder `gfx_hd/` (9 751 files, 16 983 273 115 bytes unpacked).
- `acb-renaissance-gfx_r01-01.zip` … `-03.zip`: root folder `gfx_r01/` (1 126 files).

All are plain zip. The texture parts are stored, not compressed, and independent of each other.

## Rules

1. Do not proceed while `ACBSP.exe` or `ACBMP.exe` is running.
2. Verify SHA-256 before writing: the 12 parts against `acb-renaissance/textures.sha256`, the five core files against `acb-renaissance/manifest.sha256` (both in `sha256sum` format, paths with `/`).
3. Back up anything in `GAME` you are about to replace: `d3d9.dll`, `dxvk.conf`, `gfx_auto.txt`, `gfx_roma01.dll`, folders `gfx_hd`, `gfx_r01`. A clean game has none of them. An existing `d3d9.dll` means another mod (ReShade, ENB, a wrapper): the two cannot be used together.
4. Write only inside `GAME`. Never touch saves, the launcher, the Wine/Proton prefix or system folders. Never replace a system `d3d9.dll`.
5. Need 21 GB free in `GAME`.

## Install

Preferred: run the bundled installer, which does rules 1–3 itself.

- Linux: `acb-renaissance/install.sh [GAME] --textures FOLDER_WITH_PARTS`
- Windows: `acb-renaissance\install.bat [GAME]` with the parts beside the unpacked archive or one folder above it.

By hand, on any system: unpack all 13 zips into `GAME`, keeping folders, replacing files. Result:

```
GAME/d3d9.dll            50 176 bytes
GAME/gfx_roma01.dll      1 351 168 bytes
GAME/gfx_auto.txt        exactly the 14 bytes "gfx_roma01.dll", no line break
GAME/dxvk.conf           used by DXVK only (Linux)
GAME/gfx_hd/index.bin    82 736 bytes, plus 9 750 more files
GAME/gfx_r01/holds.bin   905 776 bytes, plus 1 126 *.tex
GAME/acb-renaissance/    scripts and texts, not used by the game
```

Linux, non-Steam launchers (Lutris, Heroic, Bottles): DXVK must be enabled, and if the mod does not load set `WINEDLLOVERRIDES=d3d9=n,b`.

## Verify

Start the game and load a save. `GAME/gfx_log.txt` is rewritten at every start and must contain:

- `HD-пар N` with N > 0 (10342 for this release): textures found;
- `модуль gfx_roma01.dll: X, Attach Y` with X and Y non-zero: module loaded;
- `R01 overlay=1`: redrawn maps in use;
- `HOLDS init on=1 env=0 file=1 meshes=1097`: list of climbing edges read;
- `LOD pct=50 …`: draw distance patched (or `LOD off: …` if the game build differs; harmless).

No `gfx_log.txt` at all: `d3d9.dll` from `GAME` was not loaded.

## Uninstall

Run `acb-renaissance/uninstall.sh` or `acb-renaissance\uninstall.bat` (add `--textures` or `/textures` to delete the textures too). By hand, with the game closed, delete from `GAME`:

`d3d9.dll`, `gfx_roma01.dll`, `gfx_auto.txt`, `dxvk.conf`, `gfx_log.txt`, `acbw.bin`, `acbw-mesh.bin`, `acbw-map.bin`, `acbw-stream.bin`, folders `gfx_hd`, `gfx_r01`, `gfx_sh`, `acb-renaissance`, `.acb-renaissance-backup`; then put back whatever you backed up.

## Switches

Environment variables `ACB_*`, read once at start; the table is in README.md. First ones to try on trouble: `ACB_LOD=100` (game's own draw distance), `ACB_STONE=0` (no relief), `ACB_SHADE=0`, `ACB_SHADOW=0`. Do not set any `GFX_*` variable.
