# ACB Renaissance

A graphics mod for **Assassin's Creed Brotherhood** (PC, 2010). Gameplay, routes, animation, controls and saves stay as they are; only the picture changes. Full text (Russian): [README.md](README.md).

**What it adds:** high-resolution and redrawn textures of Rome, real relief on walls, roof tiles, doors and paving, fallen plaster, shutters, flower boxes, laundry and ivy, soft sun shadows, corner and contact shade, a calmer colour grade with a proper night, reflections on open water, richer grass, and twice the draw distance for detailed models. Real climbing holds keep a clear worn edge; the mod draws no false ones.

**You need:** your own copy of the game on Steam (app 48190), Linux with Steam Proton (DXVK), about 21 GB in the game folder plus 21 GB for the downloads. Tested on one machine: 12 GB of video memory, 2560×1440, 60 fps.

**Install (Linux):**

1. Download `acb-renaissance-15-core.zip` and all 12 texture parts (`acb-renaissance-gfx_hd-01…09.zip`, `acb-renaissance-gfx_r01-01…03.zip`) from the release page into one folder.
2. Close the game.
3. `unzip acb-renaissance-15-core.zip && cd acb-renaissance-15 && ./install.sh --textures ..`

The installer finds the game in your Steam libraries (or takes its folder as the first argument), checks SHA-256 of every file and part, refuses to run while the game is running, moves everything it replaces to `GAME/.acb-renaissance-backup/DATE`, and downloads nothing. Saves are not touched.

**Check:** after starting the game, `gfx_log.txt` in the game folder has a line `модуль gfx_roma01.dll: …, Attach …` with two non-zero numbers and `R01 overlay=1`.

**Remove:** `./uninstall.sh` (add `--textures` to delete the 21 GB of textures too).

**Windows:** untested, no installer. The code uses plain Direct3D 9 and loads the system `d3d9.dll`, so it should start on native Direct3D; DXVK cannot be chained on Windows. Manual steps are in the Russian README.

**Switches:** environment variables `ACB_*` (34 of them), listed in [README.md](README.md#переключатели). The most useful: `ACB_LOD=100` restores the game's draw distance.

**Not tested:** build 15 in the game itself (it is the tested build 14r plus the draw-distance layer), tunnels, sea, whole missions, sessions over 30 minutes, Windows, other resolutions, cards with less video memory.

The game is required and is not included. Assassin's Creed Brotherhood and all its materials belong to Ubisoft; this project is not affiliated with Ubisoft. No licence has been chosen for the mod's code yet: see [NOTICE](NOTICE).
