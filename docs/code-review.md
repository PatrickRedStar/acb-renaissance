# Разбор кода сборки 13 (28.12.2026)

28 находок двух независимых проходов: поиск и проверка. Вердикт `confirmed` значит, что механизм доказан по коду или опытом, а не что его видел игрок. Подтверждённые исправляли в сборках 14–14r (`git log` по файлу); перед правкой сверяйте с нынешним кодом, номера строк относятся к сборке 13. Опыты: `workshop/attic/bughunt/`.

| id | файл | вердикт | суть |
|---|---|---|---|
| [cloth-nature-1](#cloth-nature-1) | `cloth.h:35` | confirmed | One non-finite or huge game vertex poisons Ezio's cloth state for good (cape never recovers) |
| [cloth-nature-2](#cloth-nature-2) | `tear.h:127` | confirmed | Cloth guard cannot see a partly stale mesh: 4 m threshold, 16 samples, and 4 matching samples pass it as healthy |
| [cloth-nature-3](#cloth-nature-3) | `blades.c:1235` | confirmed | Hot swap of the module never frees the straw, ground-straw, pot and cloth buffers of the old module |
| [cloth-nature-4](#cloth-nature-4) | `cloth.h:24` | uncertain | Ezio's cloth is recognised by vertex and triangle counts alone; any other mesh with the same counts takes over the simulation |
| [cloth-nature-5](#cloth-nature-5) | `cloth.h:18` | uncertain | UV copy for the subdivided cloth is cached by buffer address without the declaration, a reference or a checksum |
| [cloth-nature-6](#cloth-nature-6) | `straws.h:49` | confirmed | Haystack visibility probe runs outside the frame budget: up to 3 ms a frame for about 40 frames |
| [core-1](#core-1) | `d3d9.c:46` | uncertain | HD texture cache is limited only by video memory (4000 MB, 4096 entries), but every kept HD texture costs 32-bit address space |
| [core-2](#core-2) | `blades.c:487` | confirmed | Hair mesh table Me[64] fills in about 5 minutes and never frees a slot |
| [core-3](#core-3) | `d3d9.c:98` | confirmed | A queued HD load is matched to its texture by address only, so a texture created at a freed address gets the previous texture's HD picture |
| [core-4](#core-4) | `blades.c:106` | confirmed | Ground patch table Pt[4096] never drops an entry, and each entry keeps a heap copy of the mesh |
| [core-5](#core-5) | `d3d9.c:99` | confirmed | upload() trusts the .tex header and never checks the file length |
| [core-6](#core-6) | `blades.c:255` | uncertain | Shader warm-up table Rp[2048] keeps raw addresses and is never cleared |
| [effects-1](#effects-1) | `wet.h:77` | confirmed | Puddle and flame shader tables pin game shaders and are never swept; when full the effect stops for the rest of the session |
| [effects-2](#effects-2) | `wet.h:72` | confirmed | Reflection uses colour and depth copies that are many frames old on the first frame after eagle vision |
| [effects-3](#effects-3) | `wet.h:42` | uncertain | Once-per-frame tracking budget is spent before it is known that the water mesh can be tracked |
| [effects-4](#effects-4) | `fire.h:28` | confirmed | Flame, spark and cypress shaders are used in the frame they are created, skipping the ripe() warm-up |
| [effects-5](#effects-5) | `hairz.h:28` | uncertain | Hair depth pass sets render target 1 to NULL afterwards instead of what the game had bound |
| [houses-props-holds-shadow-1](#houses-props-holds-shadow-1) | `gfx/props_d9.h:243` | confirmed | Sky light of hanging things, ivy and street items is taken from whichever stone leads the frame; the two kinds of leader carry different values |
| [houses-props-holds-shadow-2](#houses-props-holds-shadow-2) | `gfx/window_d9.h:346` | confirmed | hwPass never accepts the game's house fade state in live play: shutters and boxes are not drawn while a house fades |
| [houses-props-holds-shadow-3](#houses-props-holds-shadow-3) | `gfx/window_d9.h:295` | confirmed | The three mesh rewrites per frame go to the first three houses in draw order; houses drawn later can wait indefinitely |
| [houses-props-holds-shadow-4](#houses-props-holds-shadow-4) | `gfx/props_d9.h:215` | uncertain | prRank caches a pixel shader's rank by address for 300 frames without holding the shader |
| [houses-props-holds-shadow-5](#houses-props-holds-shadow-5) | `gfx/window_d9.h:7` | confirmed | The houses table still fills at 160 in the bench 'rome' lab scene; the player's play logs stay far below it |
| [houses-props-holds-shadow-6](#houses-props-holds-shadow-6) | `gfx/holds_d9.h:286` | confirmed | Re-checks of known hold meshes compete in draw order with first reads for the two buffer reads per frame |
| [houses-props-holds-shadow-7](#houses-props-holds-shadow-7) | `gfx/props_d9.h:133` | confirmed | A wall search spread over several frames resumes by position in a list that is rebuilt every frame |
| [stone-plaster-1](#stone-plaster-1) | `gfx/stone_vs.h:48` | uncertain | Relief mesh puts its displaced position into the sun-space coordinate, so the soft-shadow code takes the receiver plane from 2-6 cm facets that are not in the shadow map |
| [stone-plaster-2](#stone-plaster-2) | `gfx/stone_d9.h:682` | confirmed | Two visible meshes that share a slot of the 4096-entry box table erase each other every draw; under the 8-reads-per-frame cap an already admitted relief wall is drawn flat |
| [stone-plaster-3](#stone-plaster-3) | `gfx/plaster_holds.h:58` | confirmed | plHoldMap searches a window whose size in cells grows as the mesh gets smaller: 1.3-2.6 ms per house, up to 11 ms for a small mesh, on the render thread |
| [stone-plaster-4](#stone-plaster-4) | `gfx/plaster_d9.h:193` | uncertain | A rigid object that moves inside a house's box is stored as a new part at every position and stamped into the hold map for good |

## cloth-nature-1

**One non-finite or huge game vertex poisons Ezio's cloth state for good (cape never recovers)** `cloth.h:35`, confirmed

Failure: The game hands the cape or skirt buffer with a single NaN, Inf or ~1e30 position for one frame (a torn or not yet written dynamic buffer, the case tear.h exists for). From that frame on every coordinate of our cloth is NaN: the cape and robe skirts vanish. The skirts come back only after a teleport of more than 1 m or 20 frames without the cloth being drawn; the cape never comes back until the game is restarted or the module is swapped. hrP (hero position used by fade.h) also becomes NaN, so the leaf fade near the hero misbehaves. Not seen in the player's logs so far ("без точек 0"), so this is latent, but it is unrecoverable when it happens.

Verdict: Mechanism reproduced, trigger never observed (latent hardening, low priority). I rebuilt the reviewer's experiment against build13 cape.h (workshop/attic/bughunt/cloth-nature/skeptic/capenan2.c): one NaN or 1e30 vertex for one frame leaves all coordinates non-finite for the remaining 499 frames, for both cape and skirt parameters. Code facts hold: cl_step's reset tests `jump > 1.f` on pinned particles only (NaN compares false); in cl_lag `lg += (p - lg)*a` stays NaN even with fresh (a = 1), and lg is cleared only by the memset in cl_make, which runs only while !c->ready; nothing ever clears ready after the first build (clothFree is called only inside the !ready branch). Skirts (lag = 0) do recover on a >1 m jump or after 20 undrawn frames, the cape does not. Extra result: a finite outlier also hurts the cape for a long time through the lg low-pass (1e15: 250 bad frames, 5e4: 67 bad frames), while the skirt recovers at once. Against it: no non-finite cloth sample has ever been logged ("без точек 0" and mask ffff in 875106 checks in live/log-build12c-long.txt and 1742396 checks in live/torch/gfx_log-at-torch.txt); the game's cloth does blow up (horse tail to 7.8 m) but stays finite, and finite stretches of a few metres recover in 2 frames. tear() samples only 16 vertices and only draws with b = mi = s = 0, so this is not proof that it cannot happen.

Fix: cloth.h line 27, right after the wcCopy block and before `if (!c->ready)`: `for (UINT i = 0; i < nv; i++) { const float *p = (const float *)(a + i*s0); if (!(p[0] > -1e5f && p[0] < 1e5f && p[1] > -1e5f && p[1] < 1e5f && p[2] > -1e5f && p[2] < 1e5f)) { IDirect3DVertexBuffer9_Unlock(v0); goto out; } }` (same +-1e5 limit as tear.h; the game draws its own cloth that frame, q->fr is not advanced so every pass of the frame behaves the same, and after 20 such frames c->seen resets). This alone is sufficient. The reviewer's second change in cape.h (`lg = fresh ? p : ...`) is optional; cape.h is shared with the test stand, so leave it out unless the baseline tests are rerun.

## cloth-nature-2

**Cloth guard cannot see a partly stale mesh: 4 m threshold, 16 samples, and 4 matching samples pass it as healthy** `tear.h:127`, confirmed

Failure: A horse gallops past at about 10 m/s (0.17 m per frame). For one frame part of its tail or a rider's cloth still holds vertices written 2 to 10 frames earlier, so triangles stretch 0.3 to 1.7 m back along the path: a strip pulled away from the horse for a moment. The 16 samples are all finite, the extent stays under 4 m, and the fresh half matches the previous frame, so the guard counts nothing: not suspicious, not replaced, not even a jump. This is exactly the logged picture (подозрительных 0, замен 0 in 875106 checks in live/log-build12c-long.txt). That it is the cause of the player's sighting is a hypothesis; the blind spot itself is a code fact. Separately, the 402 "jumps" are not evidence of tears: a new instance of a mesh that already has another instance on screen is counted as a jump.

Verdict: The blind spot is real and is proven by logs, but the reviewer's mechanism and fix are wrong. live/torch/gfx_log-at-torch.txt and its snapshots show a 162-vertex/160-triangle mesh (horse tail) logged at 406, 507, 589, 687, 716, 764, 777, 780 cm with mask ffff, "Lock 3888 байт, давность 0" and "кандидат 0+0"; totals: 166 suspicious, 0 replacements in 1742396 checks. So (1) the stretch grows gradually and every frame below 4 m passes `bad = valid != 0xffff || e > 4.f` unseen, and (2) once above 4 m nothing is ever substituted. The stale-vertex hypothesis is refuted by the same lines: Lock 3888 = 162*24 bytes with age 0 means the whole mesh was written that frame; the game's own cloth simulation stretches it. The reviewer's fix (flag a sample more than 1 m from its place one frame earlier) would miss a gradual stretch, would miss its own scenario below about 1.2 m offset (the previous frame is already 0.17 m behind), and can substitute a neighbouring horse's pose when a newly visible instance matches 4 samples of another one. The remark about jumps is correct but only a log counter (seen && !old counts a new second instance); no picture effect. This is already addressed in rome03 by commit 15f8c67 "Never draw a horse tail stretched across the street" (next/tail: tail recognised by texture 0xe0db739e, bad above 2 m, last whole pose up to two frames old or the tail is left out). Note rome03 HEAD is now e9a11e8, not 4e76863; build13/module/gfx does not contain tail.h, so build13 still has the defect.

Fix: Do not apply the reviewer's change. Apply the existing layer rome03/next/tail (apply.py + tail.h, commit 15f8c67) to the next build; it replaces the 4 m test for the horse tail with a 2 m one and adds a third frame of history. No further change to trCheck.

## cloth-nature-3

**Hot swap of the module never frees the straw, ground-straw, pot and cloth buffers of the old module** `blades.c:1235`, confirmed

Failure: Each time a new build is plugged into the running 32-bit game, the old module's caches stay allocated and unreachable: up to 8 haystack buffers of 7.68 MB each (the 12c log shows 40000, 37704 and 19368 straws, 18.6 MB), up to 24 ground-straw buffers of 1.9 MB, up to 48 pot meshes, three cloth states of 567 KB plus their buffers, and the shared index buffers. After several swaps in one session the process runs out of address space and crashes, the failure the code already guards against for the grass ring ("каждая горячая замена съедает адреса до вылета").

Verdict: checkSwap (blades.c:1235-1256) releases only film, rp, ho, hw, pl, sw, pr, tr, hz/sun, far, fmap, Fd, Ws, Cyv. Nothing in the module releases St[8].v and stix (straws.h, m*192 bytes, m up to 40000 = 7.68 MB each; the logs show stacks of 40000, 37704 and 19368 straws), Gs[24].b.v/.ao with their Bi[].w (straws_g.h), Po[48].v/.w/.i (pots_game.h) or Ci[].vb/.ib/.s[].b and the HeapAlloc'ed Cloth. The only other release paths are the in-game eviction after 3600 unseen frames (St, Gs) and slot reuse, which stop running once the old module is unhooked. Rset (ao.h:131) frees only render targets. d3d9.c plug() never calls FreeLibrary and there is no environment registry for these tables like GFX_VB/GFX_WT, so after a swap the old module's MANAGED buffers stay referenced and unreachable. The grass ring comment in Attach ("каждая горячая замена съедает адреса до вылета") shows the author already hit this class of failure. Scope: it only matters for hot swaps (plug.sh), not for a normal play session. The same is true for tables outside this area (for example Bs[64] bush buffers and other CreateVertexBuffer sites in blades.c).

Fix: Add one function after all the tables are declared and call it from checkSwap. It must also zero the pointers, because the same DLL image can be attached again later (A -> B -> A reuses its statics, see the comment in Attach): `static void natRelease(void) { for (int i = 0; i < 8; i++) DROP(St[i].v); memset(St, 0, sizeof St); DROP(stix); stix = 0; for (int i = 0; i < 24; i++) { for (int j = 0; j < 256; j++) if (Bi[j].b == &Gs[i].b) { DROP(Bi[j].w); memset(&Bi[j], 0, sizeof *Bi); } DROP(Gs[i].b.v); if (Gs[i].b.ao) HeapFree(GetProcessHeap(), 0, Gs[i].b.ao); } memset(Gs, 0, sizeof Gs); for (int i = 0; i < 48; i++) { DROP(Po[i].v); DROP(Po[i].w); DROP(Po[i].i); } memset(Po, 0, sizeof Po); for (int k = 0; k < NCK; k++) { clothFree(&Ci[k]); if (Ci[k].c) HeapFree(GetProcessHeap(), 0, Ci[k].c); Ci[k].c = 0; } }` (put the cloth part under #ifndef NOCLOTH). The declarations taken with KEEP in potDecl/skinDecl/bushDecl are small and can stay.

## cloth-nature-4

**Ezio's cloth is recognised by vertex and triangle counts alone; any other mesh with the same counts takes over the simulation** `cloth.h:24`, uncertain

Failure: Another cloth object with 275/357, 536/520 or 686/756 vertices/triangles in the dynamic 24-byte buffer (a second character in the same robes, a cutscene double) is drawn in the same frame. Whichever is drawn first feeds the simulation; the other is drawn with the first one's vertices, so one cloth disappears and the other is drawn twice. When the draw order flips and the two are less than 1 m apart there is no reset, and the cloth is dragged between the two characters. If the foreign mesh comes first at start-up and has a different topology, 20 failed builds set q->bad and Ezio keeps the game's cloth for the whole session. No such second mesh is proven to exist in the game; the logs show each cloth built once and no "не вышло".

Verdict: The code fact is true: cloth.h:24 picks the slot by nv and n only, plus stride 24 and a DYNAMIC buffer, and after c->ready the topology is never checked again. But no second mesh with 275/357, 536/520 or 686/756 is shown to exist: across 17 logged sessions each cloth is built exactly once with identical results (766/1198/1656 particles) and "не вышло" never appears. cl_make also rejects a foreign mesh whose unique edge count differs from the CL table (`nlen != c->ne`), so a different topology fails the build instead of taking over. Missing: a capture showing another draw with one of these count pairs in the same frame (for example a counter of cloth() calls per slot per frame with distinct stream-0 offsets). The reviewer's fix is unsafe as written: (1) returning 0 when the remembered index buffer pointer differs would switch our cloth off for the rest of the session after any reload that recreates the buffer, since ready is never cleared; (2) requiring texture 1 or 2 == 0xec919741 would drop the shadow and depth passes, where cloth carries its texture in slot 0 (see the comment in next/tail/tail.h: "в тенях и глубине слот 0, в цвете слот 2"), which breaks the one thing cloth.h guarantees, that all passes draw the same cloth. EZC itself identifies the skirts by nv alone.

Fix: Remember the index buffer pointer and start index s at build time in Cin and return 0 from cloth() when they differ (the cape's index buffer is static). For the 275-vertex slot also require HdKey of texture 1 or 2 == 0xec919741, as EZC does.

## cloth-nature-5

**UV copy for the subdivided cloth is cached by buffer address without the declaration, a reference or a checksum** `cloth.h:18`, uncertain

Failure: The first pass of a frame that draws the cape has a declaration that does not list the stream 1 elements (a depth or shadow pass) while stream 1 is still bound. The copy is built then: the new midpoint vertices keep vertex A's UV instead of the average. The colour pass reuses that copy because the key matches, and the cape texture is smeared across every subdivided triangle until the 4-entry cache is flushed. If stream 1 in such a pass is a foreign buffer that is too short, clothUv returns 0 and that pass draws the game's cloth while the other passes draw ours, so depth and shadow no longer match the picture. The same stale copy is reused if the game frees the buffer and another one lands at the same address and offset. The cape looks right today, so the first pass currently has a usable declaration; this is a latent hazard.

Verdict: The code facts are true: clothUv keys the copy by buffer address, offset and stride only, the pointer is kept without a reference, only elements with Stream == 1 of the current declaration are averaged, and cloth() calls clothUv whenever stream 1 is bound, even if the declaration does not use it (patchOf at blades.c:104/115 does check this, and vbFits exists because foreign short buffers were seen in stream 1). But no failure is shown: the first build happens on the first cape draw of a frame, the pass order is fixed, and the cape has looked right in every session, so today the first pass either declares stream 1 or has no matching stream-1 binding. Missing: evidence that any pass draws Ezio's cloth with stream 1 bound but absent from the declaration (log the declaration's stream-1 element count once per distinct declaration in cloth()). The address-reuse case needs the same address, offset and stride with different content, which is not demonstrated. If the coordinator wants the hardening, the first half of the reviewer's fix is safe and enough: in cloth() read the declaration and call clothUv only when it has an element with Stream == 1, otherwise leave stream 1 untouched. Do not add the declaration pointer to the 4-entry key: more distinct keys per frame would make the cache flush and rebuild every frame.

Fix: In cloth(), scan the declaration once and set u only when it has an element with Stream == 1; otherwise leave stream 1 untouched. Add the declaration pointer to the Cs1 key.

## cloth-nature-6

**Haystack visibility probe runs outside the frame budget: up to 3 ms a frame for about 40 frames** `straws.h:49`, confirmed

Failure: Ezio approaches a haystack of up to 1536 triangles for the first time (or after its buffer was given up). For n/40 frames each frame spends extra CPU time in stHit, then up to 25 more frames generate 1600 straws each. Frame time rises by about 3 ms for roughly a second. The largest stack in the logs has 522 triangles, which scales to about 1.1 ms for 13 frames, so today this is small.

Verdict: True but minor; not a visible stutter at the sizes that exist in the logs. sticks() (straws.h:49) probes STO = 40 triangles a frame, 3 points, up to 2 rays, each ray over all n triangles, and neither ftG nor ftC is charged or consulted; the call site at blades.c:731 is not wrapped either. The following generation phase (STG = 1600 straws a frame, up to 25 frames) is unbudgeted too. I reran workshop/attic/bughunt/cloth-nature/sthit on cores 12-15 at nice 19: 1536 triangles, 39 frames, mean 3.80 ms, worst 8.96 ms (noisy, the player is playing). All logs contain only three stacks, with 32, 186 and 522 triangles, which scales to roughly 1 ms for 13 frames, once per stack per approach, and live/log-build12c-long.txt has no "рывок" line at all. Only one sticks() does work per frame (fr == frameNo gate). Recommend changing it only together with other work in straws.h.

Fix: The reviewer's fix can starve the probe: ftC already includes coverNote and prNote time of every earlier draw in the frame and may sit above MS/2, in which case t->want stays -1 forever, the straws are never built and the costly shell layers stay on. Budget the loop by its own time and guarantee progress instead: `{ T0 for (int c = 0; c < STO && t->seen < (int)n && (c < 8 || tsc() - t0_ < MS/2); c++, t->seen++) { ...unchanged body... } T1(ftC) }`.

## core-1

**HD texture cache is limited only by video memory (4000 MB, 4096 entries), but every kept HD texture costs 32-bit address space** `d3d9.c:46`, uncertain

Failure: The player walks through new districts. Textures the game releases stay in the cache (0 -> 540 MB in 27 minutes, never evicted). Process memory rises with it: 2367 MB used, 939 MB of holes, largest hole 391 MB at frame 96000. On the way to the 4000 MB limit the remaining address space runs out, and the game dies with an out-of-memory crash after roughly one to two hours of exploring.

Verdict: Code facts are right (d3d9.c:46 CACHEMB 4000, build.sh passes no -DCACHEMB; drop() at d3d9.c:52-53 evicts only at 4096 entries or the MB limit). The measured evidence does not hold on the fuller data. I repeated the reviewer's interval method on live/mem/1228-205239-460436.txt (now 270 samples, to 21:37) against live/watch/gfx_log.txt, aligned one log line per 10 s sample (scripts in workshop/attic/bughunt/core/skeptic/intervals.py, steps.py). The link exists only in frames 6000-45000, when the world is still loading (HD+cache +409 MB, used +163, /dev/nvidia mappings +160). After frame 45000 it reverses: in 148 intervals with HD+cache unchanged, used grew +159 MB; in 37 intervals where HD+cache grew by +149 MB, used grew +23 MB and /dev/nvidia mappings +0. Over that stretch HD+cache went 1582 -> 1722 MB while /dev/nvidia mappings went 458 -> 443 MB. From 21:28:42 to 21:36:42 HD+cache moved +11 MB and used rose +66 MB, so used is driven by something other than cache size. In-process committed memory (MEMORY lines) went 746 -> 774 MB between frames 24101 and 153767 while the cache went 119 -> 378 textures. The crash forecast also fails on the reviewer's own slope: 0.25 MB per MB at the observed ~15 MB/min gives about 2.75 GB used after 2 hours, about 3.3 GB at the full 4000 MB. The earlier session ended at used 2405 MB with the nwc crash, not out of memory. Missing: the cache has never been above 573 MB, so the cost at 1-4 GB is untested. To settle it, play the same route with a -DCACHEMB=384 build and compare memwatch 'used', or trigger a device Reset (caClear, d3d9.c:194) with a large cache and see whether 'used' falls. Do not apply the proposed fix on this evidence: the cache served 1837 hits in 43 minutes.

Fix: None now. If a later test shows a real cost, lower CACHEMB only (for example 1024); leave 'nca == 4096' alone.

## core-2

**Hair mesh table Me[64] fills in about 5 minutes and never frees a slot** `blades.c:487`, confirmed

Failure: After about 5 minutes in the city, 64 hairstyle meshes of passers-by have been learned. From then on learn() returns at once, so every hair mesh loaded later (new characters, and Ezio's own after a reload, cutscene or outfit change) gets no hair inertia for the rest of the session: hair is rigid while the earlier-learned ones still move.

Verdict: Could not refute. blades.c:487 returns when nme == 64. The only removal is blades.c:511, which needs the same vb, at and nv drawn again with a different checksum; Me[].vb is a raw pointer, so a freed buffer keeps its slot. Logs: exactly 64 'волосы: причёска' lines in both live/watch/gfx_log.txt (64th before frame 21600, log now past frame 150000) and live/crash-2037/gfx_log.txt, and no 65th, so no slot was freed in over 130000 frames. After that swayCheck (blades.c:512) gets nme unchanged from learn() and returns -1, so sway() is never called for a new hair mesh. Effect is cosmetic: no hair inertia on meshes loaded later. The reviewer's fix works but wipes every Sway state on each eviction, which snaps all moving hair to rest each time a new hairstyle is learned in a full table.

Fix: blades.c:487, replace 'if (nme == 64) return;' with: if (nme == 64) { int o = 0; for (int i = 1; i < 64; i++) if (Me[i].chk < Me[o].chk) o = i; if (frameNo - Me[o].chk <= 300) return; Me[o] = Me[--nme]; for (int j = 0; j < 96; j++) Sw[j].m = Sw[j].m == o + 1 ? 0 : Sw[j].m == nme + 1 ? o + 1 : Sw[j].m; }  -- chk is refreshed every 90 frames while a mesh is drawn (line 511), so only meshes unseen for 5 s are replaced. The new mesh starts swaying one draw later, because swayCheck sees nme unchanged.

## core-3

**A queued HD load is matched to its texture by address only, so a texture created at a freed address gets the previous texture's HD picture** `d3d9.c:98`, confirmed

Failure: During a district load the queue holds hundreds of files (562 textures took about 60 s in the log). The game releases texture A while its HD file is still queued and creates texture B at the same address, also with an HD pair. A's queued entry passes the liveness check and A's picture is attached to B; B's own entry is then dropped. A wall or prop shows another surface's texture until the district reloads. The same happens if the game rewrites a texture while its load is queued.

Verdict: Could not refute by reading; not observed in a log and no harness was run. Trace: want() (d3d9.c:57) stores Q.e, Q.tex = address, st = 1. TexRelease (line 60) zeroes the entry and leaves a tombstone. A new texture at the same address gets that slot back from find(t,1) (line 39) unless an earlier tombstone sits in the same chain, which is rare with about 1000 live entries in 65536 slots. Its own unlock queues it again with st = 1 (line 69), unless its picture is already in the cache or it has no pair. upload() (line 98) then sees the same address and st == 1 for the old queue entry, attaches the old file's picture and sets st = 3; the texture's own entry is then dropped as not live. The wrong picture stays until that texture is released or rewritten. The game does churn textures (5500 created for about 950 live in 36 minutes), and shader addresses are visibly reused in the log, so the heap does hand addresses back. The window is the time an entry waits in the queue: under a second in normal walking ('очередь 0' in every snapshot), up to a minute during a district load (queue 88 at frame 1800). The reviewer's fix is right but incomplete: with the key check, a read-only or partial lock of level 0 while queued makes TexUnlock's else branch set key = 0, the load then fails the key check and the texture stays at st == 1 with no HD for good.

Fix: Three edits in d3d9.c. (1) line 98: int live = e->tex == Q[i].tex && e->st == 1 && e->key == Q[i].key; (2) line 62: change 'if (e && e->st != 1) {' to 'if (e) {' and add 'e->st = 0;' after drop(e); (3) line 69: change 'else if (e) e->key = 0;' to 'else if (e && e->st != 1) e->key = 0;'. The Reset path (line 196) queues with e->key, so it still matches.

## core-4

**Ground patch table Pt[4096] never drops an entry, and each entry keeps a heap copy of the mesh** `blades.c:106`, confirmed

Failure: Each grass ground draw (vb, s, n, b) the player ever passes gets a slot and a copy of nv*32 + n*6 bytes. Buffers the game freed keep their slot and their copy. Memory grows with every district visited; once 64 neighbouring slots are taken, patchOf returns 0 and grass no longer grows on newly loaded ground. A failed index lock also disables a patch for good.

Verdict: Code facts hold: nothing in the module clears a Pt slot (grep for Pt[ and for vb = 0), and the copy from blades.c:111 is freed only at line 110 for the same key with a new checksum, or at line 118 on failure. The key includes the raw buffer address, so a reloaded district adds new entries. Size of the effect is unmeasured. A simulation of the probe rule (workshop/attic/bughunt/core/skeptic/ptfill.py, 300 runs) puts the first refused patch at 2592-3357 entries, so 'grass stops on new ground' needs thousands of entries, hours of travel. The leak is slow: all in-process committed memory grew only +28 MB between frames 24101 and 153767 (36 minutes) in a session with grass active. The index-lock case is real but needs a failed lock on a managed buffer. The reviewer's fix has a flaw: line 109 returns the old patch when the taken slot's checksum equals the new mesh's, which is exactly the case of the same ground reloaded at another address; the slot then keeps the old key and the old index range.

Fix: blades.c:106: int k = 0, o = -1, take = 0; in the probe loop body add 'if (o < 0 || Pt[i].chk < Pt[o].chk) o = (int)i;' before stepping i; replace 'if (k == 64) return 0;' with 'if (k == 64) { if (frameNo - Pt[o].chk <= 600) return 0; i = o; take = 1; }'. blades.c:109: 'if (!take && p->vb && p->sum == h)'. Lines 110-111 then free the old copy, clear its cells and store the new key. Do not set Pt[i].vb = 0: an early return at line 108 would leave a hole in the probe chains. Optional, for the leak itself: once per frame look at Pt[frameNo % NP]; if it has v and frameNo - chk > 3600, free v, set v = 0 and sum = ~sum, and clear its cells as line 110 does.

## core-5

**upload() trusts the .tex header and never checks the file length** `d3d9.c:99`, confirmed

Failure: A gfx_hd file cut short (interrupted pack build or copy) is queued when its texture appears. The copy loop reads past the end of the heap buffer and the game crashes in Present inside d3d9.dll.

Verdict: Latent, but true as stated. d3d9.c:99 checks only the magic; w, y, f, m come from the file, and the copy loop at line 100 advances p with no comparison against b + tot. slurp() (line 41) only checks that the whole file was read. There is no exception guard around upload(), and no install step verifies the pack (the scripts use plain cp). A .tex file cut after its header makes __movsd read past the heap block; for multi-megabyte files that is a separate mapping, so the read faults in Present. No damaged file is known, and the log has 0 'HD ... ошибка' lines, so the chance is low. The reviewer's check 'p + W*H > b + tot' can wrap at the top of the 32-bit address space; use the subtraction form.

Fix: d3d9.c:99: 'if (live && b && Q[i].n >= 20 && *(DWORD *)b == 0x31304448)'. d3d9.c:100, in the level loop before LockRect: 'if ((DWORD)(b + tot - p) < W*H) { r = E_FAIL; break; }'. The existing error path then releases both textures and logs 'HD ... ошибка'.

## core-6

**Shader warm-up table Rp[2048] keeps raw addresses and is never cleared** `blades.c:255`, uncertain

Failure: Late in a long session a replacement shader is created at an address that an earlier, released one had, or in a full neighbourhood of the table. ripe() answers 'ready' at once, the half-second wait is skipped, and the first draw with that shader stalls the game for 50-150 ms.

Verdict: Half refuted, half unproven. The 'full neighbourhood' branch (16 taken probes, return 1) is not reachable in practice: a simulation of the probe rule (workshop/attic/bughunt/core/skeptic/ptfill.py) puts the first such case at 692-1300 distinct shader addresses, and a 43-minute session registers under 100 (72 'даль', 8 hair, 4 grass, film, paving). The address-reuse branch is real in the code: nothing clears an Rp slot, and SWEEP (blades.c:233), rpRelease and filmRelease release shaders that ripe() has seen. But it needs a table to fill first. The fullest one, WC, held 72 of 256 after 41 minutes (56 after 22 minutes in the crash-2037 log), so about 2 to 2.5 hours at that rate; no log reaches it. The game does release shaders (1201 pixel shader creations for 801 distinct hashes, 45 addresses reused), so a sweep would free many at once, and the next replacement shaders would likely land on those addresses and skip the half-second wait. Missing: a session long enough for a table to fill (or a log line in SWEEP), and proof that the freed address goes to the next replacement shader. The reviewer's fix only changes the unreachable branch and does nothing for address reuse.

Fix: If fixed, forget the address on release instead. blades.c:255, in ripe(): 'if (Rp[h].sh == sh) { if (Rp[h].fr < 0) { Rp[h].fr = frameNo; return RIPE <= 0; } return frameNo - Rp[h].fr >= RIPE; }'. Add after it: static void unripe(void *sh) { UINT h = ((DWORD)sh >> 4)*2654435761u >> 21; for (int i = 0; sh && i < 16 && Rp[h].sh; i++, h = (h + 1) & 2047) if (Rp[h].sh == sh) { Rp[h].fr = -1; return; } }. Call 'unripe(T[i_].sh);' before DROP in SWEEP (line 233; every use of the macro is after line 255), and before the DROPs in rpRelease (paving_d9.h:12) and filmRelease (film_d9.h:14). The slot stays occupied, so probe chains are intact.

## effects-1

**Puddle and flame shader tables pin game shaders and are never swept; when full the effect stops for the rest of the session** `wet.h:77`, confirmed

Failure: The game deletes and recreates pixel shader objects during a long session (the module's own sunSweep comment says so). Every recreated water shader takes a new Wc slot and every shader that draws a fire sheet takes a new Fpc slot; none is ever freed. After 64 distinct water shader objects wet() returns at once for any new one, after 128 fire() returns 0. The player would see: after many area loads or fast travels, puddles and the river in newly loaded places lose their reflections, later torches fall back to the stock flame with no sparks and no halo, until the game is restarted. No crash.

Verdict: Code facts hold in build13/module/gfx. wet.h:77 takes a slot with a plain IDirect3DPixelShader9_AddRef and returns when nwet == 64; fire.h:27 does the same for Fpc with nfpc == 128. grep shows nwet/Wc/nfpc/Fpc are touched nowhere else: no sweep, no reset on device Reset or module unload. Every other shader table in the module (VC, E, PC, WC, SC, Sv, Sp, Fd, Ws, Cyv, Tk) uses KEEP plus SWEEP. The side effect is also real: lone() (blades.c:232) needs refcount == holdOf count, a plain AddRef raises the refcount only, so a shader pinned by Wc/Fpc can never be 'lone' and sunSweep (sun.h:36) never frees its Su entry or spliced variant. Reachability: the game does create many shader objects with identical bytecode during a session, not one per bytecode: live/log-build12c-long.txt has 54 objects of PS hash 84fe4c13 created from log line 354 to line 5040 of 5291, and 8 objects of the fire-particle hash 665960de, so a new pointer per material is normal. NOT verified: how fast water/fire slots are consumed. The 9-minute log used 3 water and 2 fire slots, so reaching 64/128 needs hours of streaming, if the game re-creates those materials at all. Treat as a real but slow, no-crash degradation; the sunSweep blocking part is certain.

Fix: Reviewer's fix is correct and matches the existing pattern (Wsc and Fpc have no .sh field, so the SWEEP macro cannot be used directly; the hand-written loop is right). wet.h:77: replace `if (nwet == 64) return;` with `if (nwet == 64) { for (int i = 0; i < nwet;) if (lone(Wc[i].ps)) { UNKEEP(Wc[i].ps); Wc[i] = Wc[--nwet]; } else i++; if (nwet == 64) return; }` and replace `IDirect3DPixelShader9_AddRef(ps);` with `KEEP(ps);`. fire.h:27: replace `if (nfpc == 128) return 0;` with `if (nfpc == 128) { for (int i = 0; i < nfpc;) if (lone(Fpc[i].ps)) { UNKEEP(Fpc[i].ps); Fpc[i] = Fpc[--nfpc]; } else i++; if (nfpc == 128) return 0; }` and replace `IDirect3DPixelShader9_AddRef(ps);` with `KEEP(ps);`. Safe with psHash's C[64] and samples()'s SM[256] caches: both already pin with KEEP, so a swept address cannot be reused while they still hold it. The KEEP change alone already repairs sunSweep.

## effects-2

**Reflection uses colour and depth copies that are many frames old on the first frame after eagle vision** `wet.h:72`, confirmed

Failure: Use eagle vision for a few seconds while walking or turning, then leave it. In the third frame after the last eagle frame wet() runs in the main pass before ao() has run again, and reflects the frame saved before eagle vision started, reprojected with last frame's camera. The player would see puddles and the river show a misplaced or foreign reflection for one frame when eagle vision ends.

Verdict: Could not refute; the call order holds. eagleFr is set in DrawU (blades.c:366), a post-process draw after the main-pass resolve. SRect (ao.h:119) sets aoDone = frameNo before calling ao(), and ao() returns at ao.h:66 while frameNo - eagleFr < 3, so through eagle vision and the two frames after it aoDone advances but neither aoR->r[aZ] (post_state.h:7-9) nor ltR->r[lC] (light.h:66) is refreshed. aoCap (blades.c:1171, ao.h:31) has no eagle test, so aoF and cam() stay fresh. With L the last eagle frame: at L+3 wet() runs in the main pass, before that frame's resolve; wet.h:72 passes (aoF = L+3, aoDone = L+2, frameNo - eagleFr = 3) and wet.h:78 passes (cmPF = L+2). The textures bound at wet.h:89 are from the frame eagle vision began, reprojected with the camera of L+2. ao() runs again later in L+3, so exactly one frame is wrong. aoZf is the only stamp that says the copies are fresh and wet() does not read it. Assumption not checkable from source: the game still resolves the 4x target every frame during eagle vision (near certain, the eagle pass is a post-process over the resolved frame). Severity is low: one frame of a misplaced reflection at the end of eagle vision.

Fix: wet.h:72: add `|| aoZf < frameNo - 2` to the early return, as proposed. Checked: in a normal frame N, aoZf == N-1 when wet() runs, so nothing changes; after eagle vision wet() resumes at L+4 instead of L+3; a failed post pass (aoZf = -99 in post_state.h:4/21) also turns the reflection off, which is the intended behaviour.

## effects-3

**Once-per-frame tracking budget is spent before it is known that the water mesh can be tracked** `wet.h:42`, uncertain

Failure: A small blended water mesh whose vertex layout has no SHORT4 position (bushDecl gives p < 0) or whose lock is refused never gets a Wp entry, yet it takes the single per-frame slot every frame it is drawn. Every untracked water mesh drawn after it in the same frame returns with wpCur = 0, for as long as the blocker is visible. For those puddles wet() then draws the reflection on the whole mesh including the under-pad quads (double reflection on the pad rectangle), the shallow-pool adjustment and film program are not selected, and the game's ripple squares next to them are not hidden, so their edges show. When the blocker leaves view the puddles change look. Even without a blocker each new puddle is drawn untrimmed for one frame or more while it waits its turn.

Verdict: The code shape is as described: wet.h:42 sets `fr = frameNo` before the three failure tests (bushDecl returned 0, q->p < 0, Lock failed) and a failure is not remembered, so a water mesh that fails takes the one-per-frame slot every frame it is drawn first among untracked meshes. What is missing is any evidence that such a mesh exists. Only draws that pass wet.h:35-40 reach the budget: a water key, kind 2 or kind 1 with n <= 60, blending on, stride >= 8. Of the logged kind-1 meshes, the 87- and 97-triangle ones never reach it (n > 60 returns at wet.h:37); only the 41-triangle one could. bushDecl fails only without a vertex declaration or without a SHORT4 position on stream 0 (blades.c:826-828); no log in the work tree records the declaration of any water mesh (no 'сетка-поле' output anywhere), and a READONLY|NOOVERWRITE Lock is not known to fail on DXVK. Kind-2 puddles do get tracked (POOL draw=1, FILM draw=1 in live/log-build12c-long.txt). The blocking would also not be permanent: blended draws are depth-sorted, so the order changes as the camera moves. The only certain part is the by-design delay: a new puddle is drawn untrimmed for one frame per puddle ahead of it in the queue, once per puddle. To settle it: one WETLOG run, or a single Log on the failure path at wet.h:42, showing whether any draw ever fails there.

Fix: If applied anyway it is harmless: wet.h:42 change `if (fr == frameNo) return 0; fr = frameNo; Bdc *q = bushDecl(d); short *a; if (!q || q->p < 0 || IDirect3DVertexBuffer9_Lock(...)) return 0;` to `if (fr == frameNo) return 0; Bdc *q = bushDecl(d); short *a; if (!q || q->p < 0 || IDirect3DVertexBuffer9_Lock(...)) return 0; fr = frameNo;`. Still at most one successful Lock per frame; bushDecl is a 16-entry cache lookup.

## effects-4

**Flame, spark and cypress shaders are used in the frame they are created, skipping the ripe() warm-up** `fire.h:28`, confirmed

Failure: The first time a flame is drawn in a session fire() creates FireP, FireQ, SparkP and FireV and draws with them in the same call; the first cypress crown does the same with its vertex shader. By the module's own measurement a freshly created shader shown at once stalls the game 50 to 150 ms while DXVK builds it. The player would see one hitch when the first torch or brazier (and the first cypress) comes into view, each session in which DXVK's caches do not already hold these pipelines, for example after a module rebuild that changes the shaders or a driver update.

Verdict: Code facts hold. fire.h:28 creates FireP, FireQ, SparkP and FireV inside `if (!frN)` and the same call binds frP[...] at fire.h:32 and frV/frS in sparks() at fire.h:21; grep shows no ripe() call in fire.h and no earlier creation of these shaders anywhere. crownlit.h:26 stores `crownMake(d, vs)` and crownlit.h:38 binds it in the same call. This contradicts the module's own rule and measurement at blades.c:254-255, which wet.h:79, film_d9.h:58, paving_d9.h, fade.h:95 and blades.c:266/518/582/704 all follow. Both shaders are first needed mid-game (first torch, first cypress), not at start-up where a hitch would be hidden. Not measured for these particular shaders: the stall size depends on DXVK and driver cache state, and it is at most one hitch for the first flame and one for the first cypress per session. Low severity.

Fix: Reviewer's fix is correct. fire.h, directly after the `if (!frN) { ... }` block on line 28: `if (!ripe(frP[0]) | !ripe(frP[1]) | !ripe(frS) | !ripe(frV)) return 0;` (non-short-circuit `|` so all four start their clock in the same frame; returning 0 lets the caller at blades.c:1192 fall through to the game's own flame, the same path as frBad). crownlit.h:26: insert `if (!ripe(sh)) sh = 0;` after `if (i >= 0) sh = Cyv[i].sh;` and before `k->vs = vs; if (!sh) {...}`; ripe(0) returns 0 and the existing `!sh` branch releases vs and skips. Visible cost: the stock flame and unlit cypress crown for the first 30 frames, once.

## effects-5

**Hair depth pass sets render target 1 to NULL afterwards instead of what the game had bound** `hairz.h:28`, uncertain

Failure: Only if the game has a second render target bound in the main 4x pass when a blended, skinned hair mesh is drawn: hairZ replaces it and then leaves slot 1 empty, so every later draw of that pass loses its second output for the rest of the frame (for example objects missing from a depth or mask target, seen as wrong depth of field or soft edges behind hair). If slot 1 is empty in that pass, as is likely with a multisampled main target and a separate R32F depth pass, nothing happens.

Verdict: The code is as quoted: hairz.h:26 binds slot 1, hairz.h:28 sets it to NULL without reading the previous value. Whether that matters depends on the game having a second target bound in the 4x pass, and the source points against it without proving it. hairZ only runs when render target 0 is aoRT, which aoCap accepts only with MultiSampleType == 4 (ao.h:28). The depth map it writes is level 0 of the s8 texture and must equal hzRT (hairz.h:23), and hzRT is recorded by aoCap/hzNote (ao.h:27, hairz.h:10-17) only when that non-multisampled R32F surface was itself render target 0 in an earlier pass of the same frame. So the game fills its depth map in a separate pass, and D3D9 does not allow a non-multisampled target beside a 4x one; slot 1 in the main pass could only hold a 4x surface, for which there is no sign in code or logs. COLORWRITEENABLE1 in wet.h:87, holds_d9.h:177 and props_d9.h:289 is saved defensively and proves nothing. Missing: one frame trace of SetRenderTarget(1, ...) in the main pass (d3d9.c:113 already has DUMP("setRT %d %x") for this; no such dump exists in the work tree).

Fix: If wanted as a defensive change it is correct and costs two calls per hair draw: before hairz.h:26 add `IDirect3DSurface9 *r1 = 0; IDirect3DDevice9_GetRenderTarget(d, 1, &r1);` and on hairz.h:28 replace `IDirect3DDevice9_SetRenderTarget(d, 1, 0);` with `IDirect3DDevice9_SetRenderTarget(d, 1, r1); if (r1) IDirect3DSurface9_Release(r1);` (GetRenderTarget returns D3DERR_NOTFOUND and leaves r1 = 0 when the slot is empty, which reproduces today's behaviour).

## houses-props-holds-shadow-1

**Sky light of hanging things, ivy and street items is taken from whichever stone leads the frame; the two kinds of leader carry different values** `gfx/props_d9.h:243`, confirmed

Failure: Whenever the frame's leading stone switches between the plain wall program (rank 3) and another sun-lit program (rank 2), the ambient cube applied to every added item is pulled 5% per frame toward a different value. In shade the lanterns, cloth, ivy and street items brighten or darken together over about a second when the camera turns or the draw order changes, and do not match the wall they hang on. With a steady mix they sit at an in-between level.

Verdict: Could not refute. Code: props_d9.h:241-243 smooths c24..c29 of whichever draw hosts the frame into pr.amb (5% per frame) and line 258 applies it to every item; line 234 lets a rank-2 or rank-1 draw host after pr.room held draws. Log live/crash-2037/gfx_log.txt, re-paired by me (the reviewer's pairing is right once the 'host tone_milli' line is excluded): ambient_milli is 0 in windows with one host kind after the first such window (frames 22800-24000 sun=600, 33600-34200 wall=600, 47400-48600 sun=600) and 391-447 whenever wall and sun both lead (e.g. 21600: wall=285 sun=315 -> 397); rank-1 windows 52800-54000 show 1042. One correction to the reviewer: a pure window can still show a residue from the previous one (18600: sun=600, 421), so 'exactly 0 in every pure window' is not literally true, but it does not change the conclusion. The values matter in full: the wall shader listing workshop/attic/bughunt/stone-plaster/90aab900.txt lines 963-1016 uses all four components of c24..c29 (rgb weighted by normal squared, then multiplied by w), so a spread of 0.4 cannot be an unused component. So the two host kinds really carry sky-light constants that differ by about 0.4 in at least one component, and items follow whichever leads. Also a steady mismatch: in the 1800 frames 22800-24000 the items were lit only with the rank-2 values while hanging on rank-3 walls. Not established: the size of 0.4 relative to the typical value (so how strong the visible step is), and whether leader switches come in long runs (visible pulse) or alternate frame by frame (steady in-between level). The code comment at line 242 names exactly this condition as the moment to replace the shortcut.

Fix: Reviewer's fix is right in substance. Smallest form: add 'int ambF' to pr. (1) props_d9.h:243: apply the update only if rank == 3 || !pr.ambient || frameNo - pr.ambF > 120, and set pr.ambF = frameNo when rank == 3. (2) props_d9.h:235, before 'if (pr.hostF == frameNo) return;': if rank == 3 and a lower rank already hosted this frame, read c24..c29 (one GetPixelShaderConstantF(d, 24, amb, 6)), smooth it into pr.amb the same way and set pr.ambF. That line is reached at most once per frame for rank 3, because pr.best becomes 3 and line 229 returns afterwards. Tunnels (rank 1 only) still get their own light after 2 s.

## houses-props-holds-shadow-2

**hwPass never accepts the game's house fade state in live play: shutters and boxes are not drawn while a house fades** `gfx/window_d9.h:346`, confirmed

Failure: A house drawn with constant-factor blending and a keep-only stencil test (the state hwPass was written for) gets no window parts; they pop in when the house returns to the plain state instead of fading with it. hwFind is not reached for these draws, so the slot's seen is not refreshed either. Hold edges (hoDraw calls swPass directly) are skipped the same way. How visible this is depends on whether the game fades houses inside the 40 m range of the parts, which I could not determine.

Verdict: Could not refute, and I found direct evidence the reviewer did not cite. swPass (stone_d9.h:180-181) refuses any non-zero DEPTHBIAS or SLOPESCALEDEPTHBIAS in its first test, and hwPass (window_d9.h:354-356) clears only blend and stencil before asking it. Log live/crash-2037/gfx_log.txt has 'STONE code=3 frame=2598 a=1317 b=15': that is swLog(3,...) from the same first test, a=0x525 = z on, write on, func 4, blend on, alpha test off, stencil on, and b=15 is the colour mask. Every term of the first test except the two bias states is thereby shown to pass, so that draw was refused for a depth bias. It is the same state as all four 'HOUSE refused' lines (blend=1(14,15), stencil=1 func=3 keep/keep/keep, mask=f). Across all 21 live logs (live/*.txt, crash-1940, crash-2037, halo, watch) there is not one 'RELIEF detail code=25/26' (a blended draw that got past the first test) and not one code=16, while 6-17 materials per session log 'code=1 a=4 b=505' (first test failed with blend and stencil on). If the fade state ever came without a bias, the stone layer would have logged 25/26 or 16 for it (stencil func 3 = EQUAL is not ALWAYS, so swStencilSafe would refuse it there). So in live play the fade state always fails the first test; the blend branch of swPass is dead code and hwPass's special case never succeeds. Share of window-atlas draws ending in STATE: 64461 of 336485 (19%) in crash-2037, 2591 of 27314 in crash-1940, 100476 of 824868 in watch. Two-sided stencil remains possible in addition but is not needed to explain the refusal. Not established: whether the game fades houses inside the 40 m range of the parts, so how visible the pop is. Side note, not verified: prNote (props_d9.h:85,90) marks a wall mesh st=2 for good when it is read during a blended draw, so a house first read while fading may never get props; worth a separate look.

Fix: In hwPass (window_d9.h:346-359) zero the two bias states together with blend and stencil for the guard only: q[]={ALPHABLENDENABLE,STENCILENABLE,DEPTHBIAS,SLOPESCALEDEPTHBIAS,SRCBLEND,DESTBLEND,TWOSIDEDSTENCILMODE,STENCILFAIL,STENCILZFAIL,STENCILPASS}, DWORD r[10], read 10, shift the indices in the test (blend factors r[4],r[5]; two-sided and ops r[6..9]), and run the set-to-0 and restore loops over the first 4 instead of 2. The game's bias is back before any part is drawn, so the parts get the same bias as the fading house. Also add DEPTHBIAS, SLOPESCALEDEPTHBIAS and TWOSIDEDSTENCILMODE to the hwRefused line (and to its hash) to see whether two-sided stencil still refuses some draws. tests/house_state.c: its swPass stub must refuse a non-zero bias and the fade case must set one, otherwise the test passes with or without the fix. hoDraw (holds_d9.h:242) calls swPass directly and stays refused in the fade state; that is a separate decision.

## houses-props-holds-shadow-3

**The three mesh rewrites per frame go to the first three houses in draw order; houses drawn later can wait indefinitely** `gfx/window_d9.h:295`, confirmed

Failure: While the player runs along a street, or just after several houses were fitted, three or more early-drawn houses change size every frame (unfolding, the 28-40 m size ramp, the 9-14 m slat ramp). A house later in the draw order is refused every frame: if it has no mesh yet its shutters stay absent until the others settle, then appear at once at full size instead of unfolding; otherwise it stays at a stale size.

Verdict: Could not refute the mechanism; reach in play is plausible but not measured. window_d9.h:295 'if(hw.uploads>=HW_UPLOADS) return c->quads>0;' gives the three rewrites to the first three changing slots in draw order, hw.uploads is cleared once per frame (line 405) and nothing remembers a refused slot. A slot changes whenever any of its up to 24 windows moves one 1/64 step: 0.19 m in the 28-40 m ring, 0.08 m in the 9-14 m ring, and most frames of the 45-frame unfolding. At running speed (about 0.1 m per frame) a house with several windows in either ring changes on nearly every frame, so three such houses earlier in the order take every rewrite for as long as the player keeps moving. A refused slot then draws its last mesh (frozen size) or nothing if it has none; the 'wait' counter does not show this, because a stale mesh counts as drawn. Play logs give the load: slots with parts drawn per frame average 1.6-1.8 but reach 7.9 (crash-2037) and 14.0 (watch) as 600-frame averages, so more than three changing slots per frame is realistic at those spots. 'Indefinitely' holds only while at least three earlier slots keep changing, i.e. while moving through a dense street; when the player stops, everything catches up at once (a visible snap). Missing for certainty: a counter of refused rewrites in a play log.

Fix: Reviewer's idea is right; smallest form with one remembered slot. Add 'int owed' to hw. In hwUpload: 'int me=(int)(c-hw.slot)+1, owed=hw.owed && hw.owed!=me && hw.frame-hw.slot[hw.owed-1].seen<2;' Before 'if(!change)': 'if(!change && hw.owed==me) hw.owed=0;'. Replace line 295 by 'if(hw.uploads>=HW_UPLOADS-owed) { if(!owed && hw.owed!=me) hw.owed=me; return c->quads>0; }' and add 'if(hw.owed==me) hw.owed=0;' before 'hw.uploads++'. Effect: while a refused slot is still being drawn, the others get two rewrites and it gets the third on its next draw; refused slots are served one per frame in turn. A slot that left the view or was freed stops counting by itself (seen is old or 0). Add a counter of refusals to the HOUSE count line to measure it in play.

## houses-props-holds-shadow-4

**prRank caches a pixel shader's rank by address for 300 frames without holding the shader** `gfx/props_d9.h:215`, uncertain

Failure: The game or the sun layer releases a shader and a different one is created at the same address within 300 frames. A stale rank 3 makes that unrelated shader the host and all items are drawn with it ('use = own', line 257), every frame it comes first, for up to 300 frames. A stale rank 1 or 2 lights the items with constants of a non-wall draw. A stale 0 hides a real wall host. The player would see lanterns, cloth and ivy wrongly shaded or missing for a few seconds after an area streams in.

Verdict: The code fact holds: prRank (props_d9.h:215, 221) keys its 1024-entry cache by the bare shader address for 300 frames from the frame of computation and takes no reference, unlike psHash, samples and swProgramOf. What limits it: (1) every ps_3_0 shader the game creates is pinned by the sun layer (SunNew -> sunAdd KEEP, sun.h:34, 83) until the game itself has released it and sunSweep finds it (64 places per frame, so within about 64 frames); an address can only be reused after that. (2) A stale rank 3 needs the object with hash 90aab900 to die, but pr.wall[1] holds a plain AddRef on it (lines 225, 237), so lone() never reports it and it is never freed while the layer runs; stale 3 is possible only if the game creates several objects with that same bytecode. (3) Stale 1 or 2 makes an unrelated draw the host, but the items are still drawn with the real wall shader and the device's current constants, so the error is small; stale 0 only hides one candidate host for at most 300 frames. So the described failure (items wrongly shaded or missing for seconds) needs: the game releasing a shader that was bound to an early main-pass draw less than 300 frames before, a new shader created at the same address, and that new shader being the wall or drawn first. Missing: any evidence that the game releases shaders during play (the sun log prints its table size only at every 100th variant, so it cannot show shrinkage) and that addresses are reused inside the window. Nothing in the 21 live logs points to it.

Fix: If fixed anyway, the reviewer's fix is correct and cheap: move the table to file scope, UNKEEP the old pointer and KEEP the new one when storing (KEEP is counted by holdOf, so sunSweep's lone() test keeps working), and UNKEEP all 1024 in prRelease. At most 1024 dead shader objects stay alive.

## houses-props-holds-shadow-5

**The houses table still fills at 160 in the bench 'rome' lab scene; the player's play logs stay far below it** `gfx/window_d9.h:7`, confirmed

Failure: With more than 160 window-atlas submeshes seen within 300 frames, hwFind returns 0 for the ones drawn last and those houses get no shutters or boxes until others have been out of view for 300 frames. In the lab scene this is permanent for 10-39 draws per frame, so bench pictures and timings of the houses layer are of an incomplete scene. In the game it would need a much denser view than the two logged sessions had.

Verdict: The facts hold, but this is a bench matter only, not something the player sees. agent-bench/results/.dxlab/rome-mem-b13-hd.log: 'HOUSE count key=469065ea' full=9711 at frame 600, 33111 at 1200, 56511 at 1800, i.e. 39 draws per frame end in FULL, with 199 window draws per frame; rome-ls-lowt-c12.log also grows. hwFind (window_d9.h:209-218) returns 0 when all 160 slots are in use and none has been unseen for more than 300 frames. In play, full=0 on every HOUSE count line of all live logs I checked (crash-1940, crash-2037, halo, watch and the build logs); peak window draws per frame in play are 23 (crash-2037) to 38 (watch) against 199 in the lab scene. It overlaps the already fixed houses-table item; the new information is only that the lab scene still exceeds 160, so bench pictures and timings of the houses layer are of an incomplete scene.

Fix: Only if bench fidelity matters: raise HW_SLOTS to 320. Static cost is a few KB per slot; hwFind, hwNear and the loop at line 270 scan the whole table but that is negligible at these draw counts. In a 32-bit game process mind the per-slot mesh: n windows x 365 quads x 4 vertices x 28 bytes is about 41 KB per window (up to 24 windows), kept while the slot lives; releasing c->mesh when hwUpload returns -1 is a sensible companion but not required for the game.

## houses-props-holds-shadow-6

**Re-checks of known hold meshes compete in draw order with first reads for the two buffer reads per frame** `gfx/holds_d9.h:286`, confirmed

Failure: With more than 120 listed submeshes in state 2 drawn every frame (2 reads x 60 frames), the first 120 in draw order take every read for their 60-frame re-check. A new submesh drawn after them stays in state 1 and its worn edges never appear until the camera moves enough to change the order. The same pattern at window_d9.h:422 (one content check per frame, 16-frame interval) means only the first 16 houses in draw order are ever re-checked.

Verdict: Could not refute, and play comes closer to the limit than the reviewer found. Line numbers have moved: the test is now holds_d9.h:253 ('c->state<3 && (!c->checked || ho.frame-c->checked>=HO_CHECK) && ho.reads<HO_READS'), HO_READS 2 and HO_CHECK 60 at lines 15-16. I modelled exactly this rule (workshop/attic/bughunt/houses-props-holds-shadow/holds_reads.c): with N known submeshes drawn every frame in a fixed order and one new submesh drawn last, the new one is read after 0 frames at N=60, 11 at N=100, 20 at N=118, and never at N>=120; from 121 on the known ones at the end also never get re-checked. Play log live/watch/gfx_log.txt has a standing view with 118.0 state-2 draws per frame for more than 8000 frames (frames 8422-16222, houses=39, foreign 16 per frame), which is 98% of the read budget, and waiting draws appear in those windows. crash-2037 peaks at 64 per frame, crash-1940 at 90. Caveat: a slot is keyed by buffers and ranges, not by place, so 118 draws may be fewer distinct slots; the limit was approached, not shown exceeded. The same pattern at window_d9.h:422 (one check per frame, 16-frame interval) is real too but only weakens a safety net against buffer reuse. The reviewer's fix is wrong in one respect: limiting re-checks to the first read of a frame halves their capacity to 60 submeshes, so in the logged 118-submesh view 58 known submeshes would never be re-checked again (model: 58 of 118), and stale edges on a reused buffer would stay.

Fix: Keep both reads for re-checks unless a new submesh waited in the previous frame. Add 'int owed' to ho. At holds_d9.h:253: 'int room=c->state==1 || ho.owed<ho.frame-1 ? HO_READS : 1;' and use 'ho.reads<room' in the test; add after the block: 'else if(c->state==1 && !c->checked) ho.owed=ho.frame;'. Model result: the new submesh is read after 1 frame at every N, and re-check coverage is unchanged (all 118 still re-checked; starvation of re-checks starts at 121 as today).

## houses-props-holds-shadow-7

**A wall search spread over several frames resumes by position in a list that is rebuilt every frame** `gfx/props_d9.h:133`, confirmed

Failure: A place is being gathered over two or more frames and in between a live mesh record earlier in prLive is evicted or turns unusable. Every later record moves down one position, so the search skips the rest of the current mesh and the first prJob.face triangles of the next. If those were a door, a window or an obstacle at that spot, an item or hanging thing is put where the rules forbid it, until a later re-check removes it.

Verdict: Could not refute; it is a real logic error with a small chance per check. prGather (props_d9.h:133-134) resumes at prJob.rec and prJob.face, which are positions in prLive[], and prList (line 111) rebuilds prLive at every prStep (line 156). The restart test at line 132 looks only at pr.got and pr.packs. A live record (st==1, n>0) can leave the list without touching either: eviction at line 75 (counted in pr.lost; the play log crash-2037 ends with lost=871 in about 79000 frames), and a re-read of a clipped record that ends in st=2 at line 90 or line 104, and also at lines 84 and 87, which the reviewer did not list. If the record that left has a lower table index than the one being scanned, every later position moves down by one. Since PR_MORE is returned only inside the face loop of a record that passed the box test, the record being scanned is always one near the place: its remaining faces are skipped, and the first prJob.face faces of the next record too. No out-of-bounds read: the loop is bounded by the new record's n. Result is a place judged on incomplete walls: an item accepted where a door or obstacle was skipped, or refused for a missing wall and not retried for 900 frames. An accepted item is re-checked only when a mesh near it is read again (line 107). Not measured: how often a check spans frames.

Fix: The reviewer's three increments miss lines 84 and 87. One change covers all five places and any future one: give prList a signature of the list. Add 'unsigned sig' to pr and to prJob. In prList: start 'unsigned h=0;' and add 'h=h*31u+(unsigned)i+1;' for every index stored in prLive, then 'pr.sig=h;'. In prStart: 'prJob.sig=pr.sig;'. In the restart test at line 132 add '|| prJob.sig != pr.sig'. prStart is always called after prList in the same frame (lines 156-167), and the restart path calls prStart again, so the signature is current.

## stone-plaster-1

**Relief mesh puts its displaced position into the sun-space coordinate, so the soft-shadow code takes the receiver plane from 2-6 cm facets that are not in the shadow map** `gfx/stone_vs.h:48`, uncertain

Failure: Close relief wall (e.g. BaseStone 8cf6cf8c, 48 faces -> 36 subdivisions, lattice cells about 3 cm) crossed by the edge of a soft sun shadow (occluder roughly 9-45 m away, penumbra 7-35 cm). Every sloped lattice facet extrapolates the compare depth along its own tilt; on its downhill side the near taps go below the flat wall that the shadow map holds, so the facet turns fully dark while flat facets stay lit. The player sees hard lit/dark squares the size of a lattice cell (about 12-15 px at 3-4 m) along the shadow edge instead of a penumbra: this fits watcher defect D1 (frame 203148). In full sun the steep facets beside joints can read 25-50 % darker. Not confirmed in the game; quick A/B: ACB_STONE=1 (observation only) at the same spot.

Verdict: The mechanism is real, but the stated failure is overstated and the link to watcher defect D1 does not hold.

Verified in code:
- stone_vs.h:48-49 writes the displaced position into r0. All four game programs then build world position r5 and TEXCOORD5 from r0 (dp4 r5.x at src words 310, 313, 349, 352, exactly pos+138 / pos+158).
- sun.hlsl takes ddx/ddy of that input, builds slope g clamped to +-3, and adds dot(offset,g) to each tap's compare depth.
- The shadow map holds the flat wall.

What kills "the facet turns fully dark":
- Displacement is never inward. stone_mesh.h:462-495 has d=rise*tall>=0 along the normal, with mortar level on the original surface.
- The 8 wide taps are raised by 37.9 x penumbra radius (RAISE in sunps.py). The slope term is at most 4.24 x radius, so the wide taps are unaffected.
- The 4 near taps are two opposite pairs (HARD in sunps.py), so slope alone can close at most 2 of 4. The factor R.z-R.y+1 is therefore never below 0.5.

Simulation of the tap maths (workshop/attic/bughunt/stone-plaster/skeptic/facet.py; 45 degree sun, texel 1.5 mm from the log's cell_cm ~600, rn assumed 4 mm):
- Full sun: only a steep facet at mortar level drops, to 0.62-0.86 of the sun term; 1.00 from 5 mm height up.
- Penumbra 20-35 cm: steep facets keep 0.51-0.74, gentle ones 0.59-1.00.

So the real effect is sloped facets up to half darker in the sun term inside wide penumbras, per triangle. The D1 crops show patches with no sun at all beside fully lit ones, more than a 2:1 step, so this mechanism alone does not explain D1.

Missing: an in-game A/B (ACB_STONE=1 at a wide soft shadow edge on a close relief wall), and the value of c77.x, which sets rn.

If the A/B shows it, the reviewer's fix is sound: the offsets are right, r0 is not read as a position afterwards, 420+60+3 fits 512 words, and the b15 morph branch cannot interfere because swPass refuses b15 draws (stone_d9.h:208).

Fix: In swVertexProgram insert one instruction, mov r0.xyz, v0 (0x02000001,0x80070000,0x90e40000), immediately before the game's 'dp4 r5.x, r0, c8' (src word pos+138 for one layer, pos+158 for two layers; check src[w]==0x03000009 && src[w+3]==0xa0e40008, shift the tail copy by 3 more words; 420+60+3 fits SW_PROGRAM_WORDS). The clip position (dp4 with c0..c3, earlier in the program) stays displaced; world position, TEXCOORD5 and the plaster/parallax inputs return to the wall plane that the shadow map contains. r0.w is already 1 and r0 is not read as a position after that point. Update the vertex-program test in tests/.

## stone-plaster-2

**Two visible meshes that share a slot of the 4096-entry box table erase each other every draw; under the 8-reads-per-frame cap an already admitted relief wall is drawn flat** `gfx/stone_d9.h:682`, confirmed

Failure: Mesh A is a resident relief wall at full weight. Mesh B (any relief-material draw in view, at any distance) hashes to the same sw.sight.mesh entry. Each frame B's draw wipes A's box and A's draw wipes B's, so both take the first-sight path every frame. When 8 first reads were already used in that frame before A's draw (new district, fast camera turn, other colliding pairs, retries of dead meshes), A jumps to end: the game's flat wall is drawn instead of the relief. If this lasts more than 6 frames the lease expires and the relief fades in again over 18 frames. The player sees a nearby relief wall snap flat (stones shift by up to 4.5 cm, parallax back to 100 %) for a frame or pop back in after a turn. Also costs a second swSource per colliding draw every frame, and a dead mesh that collides is re-read and re-planned every frame instead of every 600.

Verdict: Could not refute. The mechanism is certain; the visible flat frame is rare.

Code facts:
- stone_budget.h:181-188: swGuess is direct-mapped on h&4095 and the newcomer always wipes the slot.
- stone_d9.h:680-682: the first-sight path applies the SW_PROBES cap before swProbe, with no exemption for residents. done stays 0, so walls.h:226 draws the flat game mesh.
- The lease is not refreshed on that frame, so more than SW_HOLD=6 such frames drop it and force an 18-frame fade-in.
- sw.budget.enabled is on by default (stone_d9.h:150).
- The eviction happens for any relief-material draw that passes swPass, at any distance, because swSight calls swGuess before the distance test.

Experiment with the real swGuess (workshop/attic/bughunt/stone-plaster/skeptic/guess.c):
- Two colliding meshes take the first-sight path 20 times in 10 frames, i.e. both, every frame.
- With 40 distinct visible meshes, 17.6 % of views hold a colliding pair; with 80, 54.5 %. This matches the ideal N(N-1)/8192, so the hash is not worse than random on structured keys.

Frequency caveat: the flat frame also needs 8 first reads earlier in the same frame. In a steady view only the colliding or dead meshes use reads, so this happens only during bursts of new meshes (streaming, fast turns). Expect an occasional one-to-few-frame flat pop of a near relief wall, not a constant defect.

The secondary cost is also real: a second swSource per colliding draw every frame, and a dead mesh that collides loses its 600-frame back-off.

Fix: Smallest fix for the visible symptom, at stone_d9.h:682:

if((sw.learned>=SW_PROBES && !swResident(&sw.budget,&o.id)) || !swVS(d,&o) || !swLayers(d,&o)) { z->pending++; goto end; }

o.id.world is already filled by swPass at that point.

Optional, to stop the mutual eviction itself, make swGuess two-way in stone_budget.h:

SwGuess *g=v->mesh+(h&(SW_GUESSES-1)),*g2=v->mesh+((h>>12)&(SW_GUESSES-1));
if(g->tag!=h) { if(g2->tag==h) return g2; if(g->tag && !g2->tag) g=g2; memset(g,0,sizeof *g); g->tag=h; g->hi[0]=-1; }

Three-way collisions can still ping-pong but are far rarer. Check tests/ for any test that pins swGuess slot behaviour.

## stone-plaster-3

**plHoldMap searches a window whose size in cells grows as the mesh gets smaller: 1.3-2.6 ms per house, up to 11 ms for a small mesh, on the render thread** `gfx/plaster_holds.h:58`, confirmed

Failure: Each plaster or stone-wall mesh gets its hold map built once on the render thread, again 20 frames after any new part of the house is read, and again after 600 frames out of sight. For a house front of 6-20 m this is a 1.3-2.6 ms spike in that frame; for a mesh 1 m wide 4.7 ms, 0.5 m 6.2 ms, 0.3 m 9.1 ms. Walking into a new street gives a run of frames each carrying one such spike (one map per frame), on top of two plRead calls and a relief slice in the same frame. The player would feel small hitches while new houses come into view.

Verdict: The cost is reproduced; the severity is low.

Re-ran the reviewer's hm.c (real plaster_holds.h, clang -m32 -O2 -msse2, cores 12-15):
- 20x6x9 m: 1.35 ms
- 6x6x11 m: 1.30 ms
- 3x3x4 m: 2.54 ms
- 1x1x3 m: 4.55 ms
- 0.5 m: 5.83 ms
- 0.3 m: 8.67 ms
- 0.1 m: 10.44 ms

Code facts hold:
- plaster_holds.h:58: rx and rz grow as the cell shrinks. Each loop is bounded only by the 128-cell table.
- plaster_d9.h:122: the minimum extent is 0.1 m.
- plKnown runs on the render thread, at most one map per frame (pl.mapFrame). It rebuilds 20 frames after the last new part and after the map was dropped at PL_IDLE=600.

Caveat on "the player would feel hitches": the usual case is +1.3-2.6 ms in a frame, once per frame at most, which is a load bump and not a visible hitch at 60 fps. Only the rare meshes under about 1 m (4 of the 240 logged were 1-2 m, none smaller) give the 4-10 ms spike.

Fix: The reviewer's fix is correct and I verified it: output is byte-identical (out and more[]) on 8 sizes with extra random holds. Time drops from 1.38 to 0.85 ms (20x6x9 m), 2.68 to 1.38 ms (3x3x4 m), 9.30 to 1.57 ms (0.3 m) and 10.78 to 0.89 ms (0.1 m). Working code is in workshop/attic/bughunt/stone-plaster/skeptic/plaster_holds_fast.h, test in hm2.c.

Row pass:
- If the 16 bytes of bits[t][j] are all zero, memset(row[j],0,PLH_N) and continue.
- Otherwise, for k=0..rx, test bit i-k (if i>=k) or bit i+k (if i+k<PLH_N); on the first hit set v=PLH_RAMP((k-1)*cx) and break.

Column pass:
- Skip the k loop when row[*][i] is all zero.
- Otherwise, for k=0..rz: r=PLH_RAMP((k-1)*cz); if(r<=v) break; then take max(v, min(r,row[j-k][i])) if j>=k and max(v, min(r,row[j+k][i])) if j+k<PLH_N.

The nearest-bit walk alone saves only about 15 %; the empty row and column skips are needed for the rest.

## stone-plaster-4

**A rigid object that moves inside a house's box is stored as a new part at every position and stamped into the hold map for good** `gfx/plaster_d9.h:193`, uncertain

Failure: A non-skinned moving object drawn through wall() with a texture in s1 (door leaf, cart, swinging sign) passes within 0.5 m of a plastered house's box. Every frame its world translation differs, so it is taken as a new part, read and rasterised into pl.bits as a hold, until the house has 32 parts. The bits are never cleared while the mesh entry lives. The player sees up to 32 stale footprints on that front: plaster stays whole with a 9-31 cm margin around places where nothing is, dark water streaks run 2 m down from them, and the map is rebuilt (holes shift) 20 frames after each stamp. It also uses one of the two reads per frame while it moves. I found no log line that shows this happening in the session; the trigger depends on what the game draws next to walls.

Verdict: The code path is exactly as described, but the trigger object is not identified.

Verified in plaster_d9.h:
- 180-183: a draw with another world matrix is accepted when its origin is inside the frame +-0.5 m and parts<32.
- 187: part identity includes the translation, so each new position is a new part.
- 189-190: only skinDecl draws are refused.
- 193-195: the part slot is taken before plRead, and plHold stamps pl.bits.
- 160: the bits are cleared only when the entry is reused.

The author's own comment at line 183 ("moving things may not fill the list") shows moving draws were expected here. The mod's own props do not pass through this hook (there is no IDirect3DDevice9_DrawIndexedPrimitive call in the module), so any such parts are game draws.

Log support the reviewer did not have (live/watch/gfx_log.txt, PLASTER house= lines): the part counts tail off smoothly to 25, there are none at 26-31, then 7 entries at exactly 32 and 2 at 33, which is the cap for other-matrix parts. One is a 3x2x5 m mesh with held=1, another a 5x5x7 m mesh with held=0. That pile-up fits a per-frame source of new parts. It also fits a static cause: many separate instanced pieces, or LOD variants of the same props (a different vb/start/n makes a new part), so it is not proof.

Corrections to the claim:
- The map is not rebuilt after each stamp. change moves every frame, so there is one rebuild 20 frames after the last stamp.
- At 2 reads per frame, the 32 stamps of a walking object cover only about 0.4 m, so the result is one false whole-plaster blob with a streak, not 32 spread footprints.
- A consequence the reviewer missed: once parts reaches 32 the house accepts no further other-matrix parts, so real separate ledges and frames read later are ignored.

Missing: one diagnostic log line when a house reaches parts==PL_PARTS/2, giving vb, start, n and the translations of the last few parts. That tells a moving object from static instances.

If it is confirmed, the reviewer's fix as worded ("remember the last candidate") starves when several static parts compete for the one slot. Use this rule instead: accept a part when it equals the stored candidate and the candidate is at least 8 frames old; otherwise store it only if the slot is empty or the stored candidate is older than 8 frames.

Fix: Accept a part with a different world matrix only after it was seen at the same translation in two frames at least a few frames apart (remember the last candidate vb/b/start/n/at and frame per mesh, list it when it repeats). A moving object never repeats, a fixed ledge or sign does.
