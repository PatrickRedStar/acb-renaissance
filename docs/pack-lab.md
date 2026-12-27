# Private HD01 material lab

The lab renders one plane under a fixed grazing light. It uses two local versions of a diffuse map and its normal map. Both versions use the same UVs, sampler settings, shaders and render target. It does not need the game executable, a game scene or a game shader.

## Prepare without using the GPU

From the repository root, set `W` to the absolute path of a private working directory **outside Git**. Use local copies of the input folders. The destination must be new. Preparation needs Python 3, `vkd3d-compiler` with legacy HLSL support and `i686-w64-mingw32-gcc`.

```bash
nice -n 15 python3 -B tests/pack_lab.py \
    "$W/vault/y8/gfx_hd" "$W/material40/gfx_r01" "$W/packlab40" \
    --inventory "$W/pairs37/inventory.json"
```

By default this selects five pairs.

| Surface | Diffuse | Normal | Expected normal channels |
|---|---|---|---|
| Roof tile | fc1f7b74 | c3e1033c | AG |
| Broken marble | 4ca101b6 | 600bb116 | AG |
| Old wood | 09b78fe1 | 53d5ce92 | AG |
| Old stone | 0ee03349 | 37b3f468 | AG |
| Plaster | 570fea68 | f7b6c587 | RG |

Use one or more `--pair 0ee03349:37b3f468` arguments to replace the defaults. The selected maps must be BC1 or BC3 with power-of-two dimensions of at least 512 on both axes. Both grids have the same aspect ratio and may differ by a factor of two. Matching 1024 × 128 strips are supported separately. Both need a changed level zero and a common unchanged suffix. The optional inventory checks the roles, dimensions, format, length and pairing. Without it, the caller supplies the roles in diffuse then normal order.

Preparation writes private copies of only the selected inputs, a per-file SHA-256 manifest in `inputs.json`, a generated header containing the current loader fragment, compiled shaders, a 32-bit test executable and the isolated launcher. The private `gfx_auto.txt` is a fixture for the selector. No DLL is installed or loaded from the game. Keep the entire lab, especially its texture copies, screenshots and private prefix, local. Do not publish it.

## Run separately with the game closed

The existing launcher requires Proton Experimental, DXVK, bubblewrap, Mutter, Xwayland and the other tools checked in `tests/run.sh`. The launcher uses a separate display and prefix and disables networking. Use the same host lock as the other lab jobs.

```bash
cd "$W/packlab40"
flock -n /tmp/acb-heavy.lock bash run.sh pack.exe
```

Require exit zero, `PASS pack` and one current `pack-results.jsonl` row per pair in `inputs.json`. On error, read `.dxlab/program.log` and `.dxlab/sandbox.log`. A partial run can leave earlier rows and previews. Each `pair-<diffuse>.ppm` shows the original on the left and the overlay on the right, with no exposure adjustment. These RGB previews omit alpha. The pass criteria use the actual RGBA readbacks.

## What a pass establishes

* The executable runs `rpTexture` from the exact `LAYER` literal in `tools/overlay_proxy.py`. It selects the base path, then simulates a successful attach with the private selector and checks each returned payload against the intended file. It uploads every mip via a pitched system-memory texture and `UpdateTexture` into the default pool.
* Shader model 3 reads both maps at an explicit integer mip with point filtering. The near view shows the central 512 × 512 texels of the denser map at native scale. On the single narrow strip it samples a central 128 × 128 crop at 4× magnification. Coordinates and mip level are shared across both samplers. The far test uses the first common byte-identical tail mip at the same UVs. It checks that the original far color differs from the original near color.
* A 16 × 16 grid of raw samples from each map and view must agree with an independent CPU block decoder within one byte value per channel. For interpolated values in the green channel and the six-entry BC3 alpha table, compare both ideal and fixed-point weights. The latter use 5/16 and 11/16 for green, and nearest sixteenths for interpolated alpha. This matches the measured response of the local test device. Endpoints and the other channels retain the original decoder. Count every use of the alternate model. No tolerance applies to the equality of paired alpha, far frames or repeated frames. The lighting shader decodes BC3 normals from AG and BC1 normals from RG, reconstructs positive Z and preserves diffuse alpha. The CPU checks the light response within six byte values per RGB channel where squared Z is at least 0.20, requiring at least 1/32 of the view. This bound avoids amplifying rounding errors at grazing normals.
* Near diffuse RGB, normal XY and lit RGB must each change somewhere. Diffuse alpha must match exactly across the two views and their lit results. For BC3 diffuse maps all eight alpha bytes of every compressed block must also match. All three far readbacks and repeated near readbacks after switching textures must match byte for byte.

The JSON lines report changed pixel counts, mean absolute RGB difference in byte units and the largest channel difference. Larger changes do not imply better quality. The test samples a single crop of each map with an explicit mip and a simple light. Run the separate CPU pack checker for full coverage. The fixture does not test the live proxy worker, plugin attachment, game lighting, automatic mip selection, motion or frame times.

## Check the whole bundle on the private rig

Use a fresh destination outside Git. Each batch builds and verifies at most 15 pairs. Observed pairs run first. The runner compares local hashes before and after each test, monitors the other experiments, checks GPU utilisation before each D3D9 process and refuses incomplete results. Without `--run` it prepares the inputs only. Never reuse a previous batch directory for a new run.

```bash
python3 -I -B tools/pack_guard.py matrix "$BUNDLE" "$HD" "$INVENTORY" "$W/matrix" --run
python3 -I -B tools/pack_guard.py summary "$BUNDLE" "$W/matrix" > "$W/stats.json"
python3 -I -B tools/pack_guard.py sample "$BUNDLE" "$W/materials.html" "$W"/matrix/batch-* --linked
```

With `--linked`, keep the HTML and the sibling `materials-images` directory together. They contain private readbacks. The [aggregate measurements](bench-materials.json) omit the images and paths. Tests cover a central crop, a specific grazing light and an unchanged far mip. A repeated frame tests determinism at rest. Check camera motion and minification separately in the game.

The [motion check](motion.md) now measures three matched five-frame sequences per material on the same device. The static reference and explicit mip comparisons remain unchanged.
