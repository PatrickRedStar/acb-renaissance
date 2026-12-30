# ACB Renaissance

**Rome the way you remember it, not the way it looked in 2010.**

A free graphics mod for **Assassin's Creed Brotherhood** (PC). Real grass instead of a flat carpet, stone with every joint visible, sunlight without the yellow haze, and nights where the lamps finally matter. Gameplay, routes, animation, controls and saves are untouched.

![A street by the smithy: original and modded](docs/img/street.jpg)

Left: original, right: modded, same place in the real game (build 14). **[Download](https://github.com/PatrickRedStar/acb-renaissance/releases/latest)** · Full text (Russian): [README.md](README.md) · Spec for an AI agent: [docs/agent-install.md](docs/agent-install.md)

![Garden: original and modded](docs/img/garden.jpg)

![Grass and stones: original and modded](docs/img/grass.jpg)

![Wall, window and door: original and modded](docs/img/wall.jpg)

![Night street: original and modded](docs/img/night.jpg)

**What it adds:** high-resolution and redrawn textures of Rome, real relief on walls, roof tiles, doors and paving, fallen plaster, shutters, flower boxes, laundry and ivy, soft sun shadows, corner and contact shade, a calmer colour grade with a proper night, reflections on open water, richer grass, and twice the draw distance for detailed models. Real climbing holds keep a clear worn edge; the mod draws no false ones.

> **Made and tested on one machine:** Linux (CachyOS), Steam Proton, NVIDIA RTX 5070 12 GB, 2560×1440. On Windows it should work, but nobody has run it on a real Windows machine.
>
> **Open source, no strings attached.** Made for fun and shared out of goodwill: take it and do what you like. Code under the [MIT licence](LICENSE). You need your own copy of the game; the game and all its materials belong to Ubisoft, the project is non-commercial and not affiliated with Ubisoft: [NOTICE](NOTICE).

## Install

The mod is installed by putting files into the game folder (the one with `ACBSP.exe`). **Unpack all 13 release archives into the game folder, replacing files.** That is all; the installers below do the same and also verify the files and keep what they replace.

Download into one folder: `acb-renaissance-15-core.zip` (1 MB), `acb-renaissance-gfx_hd-01…09.zip` (17 GB), `acb-renaissance-gfx_r01-01…03.zip` (4.3 GB). You need 21 GB in the game folder.

Game folder: in Steam, right click the game → Manage → Browse local files. Ubisoft Connect default: `C:\Program Files (x86)\Ubisoft\Ubisoft Game Launcher\games\Assassin's Creed Brotherhood` (that edition is untested).

**By hand, any system:** close the game; if the game folder already has a `d3d9.dll` (another mod, ReShade, ENB), keep a copy, the two cannot be used together; unpack the core archive and all 12 texture parts straight into the game folder so that `d3d9.dll`, `gfx_roma01.dll`, `gfx_auto.txt`, `dxvk.conf`, `gfx_hd\` and `gfx_r01\` lie beside `ACBSP.exe`.

**Windows 10/11** (should work, not tested on a real Windows machine; the scripts were tested under Wine): unpack the core archive beside the downloads, open its `acb-renaissance` folder, double click `install.bat`. It finds the game (Steam, Ubisoft Connect, or asks), checks SHA-256, refuses while the game runs, backs up what it replaces. `uninstall.bat` removes the mod. On Windows the mod runs on the system Direct3D 9: `dxvk.conf` does nothing, the mod forces a borderless window with vsync off, so **cap the frame rate at 60 in the graphics driver**. DXVK cannot be used with this mod on Windows. A 32-bit game with up to 9 GB of mod textures is untested on native Direct3D 9.

**Linux:**

```bash
unzip acb-renaissance-15-core.zip -d core
core/acb-renaissance/install.sh --textures .      # run in the folder with the 13 downloads
```

Steam with Proton is the tested setup. Steam Deck, Flatpak Steam, Lutris, Heroic and Bottles are untested; outside Steam enable DXVK and set `WINEDLLOVERRIDES=d3d9=n,b`. macOS: untested, unsupported.

**Check:** after starting the game, `gfx_log.txt` in the game folder has `HD-пар 10342`, a line `модуль gfx_roma01.dll: …, Attach …` with two non-zero numbers, and `R01 overlay=1`.

**Remove:** `uninstall.sh` / `uninstall.bat` (add `--textures` / `/textures` to delete the textures too). By hand: delete `d3d9.dll`, `gfx_roma01.dll`, `gfx_auto.txt`, `dxvk.conf`, `gfx_log.txt`, `acbw*.bin` and the folders `gfx_hd`, `gfx_r01`, `gfx_sh`, `acb-renaissance`, `.acb-renaissance-backup` from the game folder.

## Made and tested on

AMD Ryzen 7 9800X3D, 32 GB DDR5, NVIDIA GeForce RTX 5070 12 GB (driver 620.85.02), 2560×1440 capped at 60 fps, CachyOS Linux (kernel 7.4), Steam with Proton Experimental (11.0-20261221) and its DXVK 3.2.1, Steam edition of the game (`ACBSP.exe` of 47 824 640 bytes).

Nothing else was tested: no Windows machine, no AMD or Intel graphics card, no card with less than 12 GB, no other resolution, no other edition of the game.

## Switches and trouble

Environment variables `ACB_*` (34 of them) are listed in [README.md](README.md#переключатели). Low frame rate: try `ACB_LOD=100` first (the game's own draw distance), then `ACB_STONE=0`, `ACB_SHADE=0`, `ACB_SHADOW=0`. On Linux put them in Steam launch options (`ACB_LOD=100 %command%`); on Windows run `setx ACB_LOD 100` and restart the launcher.

No `gfx_log.txt`: the game did not load `d3d9.dll` from its folder. `HD-пар 0`: the textures were unpacked into the wrong place (`gfx_hd` must lie directly in the game folder).

Build 15 was checked in normal play: 25 minutes without a fault, about 59 fps on average with a cap of 60. **Not tested in the game:** tunnels, sea, every mission from start to end, sessions over 30 minutes.

## Rights

Made by one person for fun with AI agents, published as is, free of charge, with no warranty and no promise of support. The mod's code: [MIT](LICENSE). Assassin's Creed Brotherhood and all its materials belong to Ubisoft Entertainment; the author claims none of them. The texture archives and `holds.bin` are reworked from the game's materials, are of use only with your own copy of the game, and will be removed on the rights holder's request. See [NOTICE](NOTICE).
