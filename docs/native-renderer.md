# Native renderer: what to retain, and when to resubmit

Gameplay owns the clock, RNG, transforms and effect order. The renderer owns
geometry, materials, texture residency and PVR submission. A producer should
describe a mesh instance, card, sprite or ordered effect, not construct a
GIF packet for a backend to decode. Convert a whole producer, including its
alternate draws, before retiring its old service.

| Work | Pay for it when | Reuse boundary |
| --- | --- | --- |
| Compact Chunk decode, bounds and strip/material binding | Model or material generation changes | Share the immutable mesh across instances; animated instances keep separate poses. |
| Projection and lighting | Visible geometry, its camera, pose or lights change | Cache static board geometry separately from actors and effects. A stationary model is not a stationary screen projection when the camera moves. |
| Texture encoding and upload | Cook offline, then read on a residency miss | Use libVQ on suitable static art after comparing the decoded image **and** total bytes including the codebook. Upload directly to the final compatible VRAM allocation. Keep native indexed UI when smaller or when palette changes are part of the effect. |
| TA packets | A visible draw, material or order changes | Replay an immutable span. Pin its texture/palette generation to the last render COMPLETE; a moved texture requires a rebound header. Do not resample the game clock or RNG on replay. |
| Tile passes | The authored ordering or tile-depth policy requires another group | Keep opaque and cutout geometry together where legal. Retain ordered translucent effects and UI where reordering would change blending. Use one scene, not a framebuffer copy per layer. |

The current board renderer can already replay a static prefix; dynamic cards,
poses and effects do not belong in that prefix. The current display uses direct
list submission, so an improvement to buffered-list DMA alone is not a measured
game speedup. Compare the same camera and input with counts for visible strips,
vertices transformed, packet bytes built/replayed, texture bytes transferred,
pass waits, and main/VRAM peaks. Check pixels, draw order and ticket retirement
alongside timings. Do not trade predictable ordering for an unmeasured batching win.

The full shared-window link emits `overlay-render-contracts.json`. Use it to
find legacy submitters and to check each converted producer; a typed import
does not prove the absence of an old draw path.

### Source completion across the overlay catalog

The reviewed source inventory covers **762/762** members: 759 drawing
members (682 B, 76 C, 1 M) and three non-drawing entries. B737 and C000
just return; C572 moves the camera. Run
`python3 -B dreamcast/effects/render_source_progress.py --members`
for the individual dispositions. These counts are not gameplay results.

Rebuild the resident and fixed members together after changing the import
header or alias generator. Vector calls bind to the native SH4ZAM providers;
signed and unsigned float conversions use range-checked SH-4 truncation.
The shared-window link rejects old Sony SDK names and stale conversion
imports. Check the boundary with `dreamcast/tests/check_core_providers.py`
and the conversion cases with `sh dreamcast/tests/check_runtime_division.sh`.

Use `dotr_geom_draw_vectors` and `dotr_geom_draw_points` for long visual
batches (map wakes, weather, ripples and fountain rows). They save XMTRX,
load one matrix for the batch and restore the caller's matrix before returning.
Keep the ordered transforms for state, exact clipping decisions and short
calls. The fixed effects use FSCA with a fractional phase correction within
one turn; larger angles and resident camera/game logic keep full reduction.

Run `sh dreamcast/tests/check_draw_math.sh` with an FTRV-capable simulator.
Run `python3 -B dreamcast/tests/check_ps2_surface.py BUILD MEMBERS` on the
shared-window build and the directory containing the matching rooted
objects and `source-imports.json`. This checks compiled imports, not gameplay.

“Complete” here means every reachable draw has a native submission path and
the opening or practice source profile selects it. It does not mean every
PS2-era setup helper has been removed or every game mode is playable. No
compile, device test or screenshot is required to count completed source.
Partial conversions get zero credit. C538 and C615 now capture the two units
and the moving unit’s three older poses in authored order. Each trail reuses
its first material and retains its per-pose opacity and priority. The Practice
frame holds the card surfaces through retirement. C503 and C545 use the eight
existing DUELHIT flame cells; the game still owns their particle timers and
C503’s random respawn. C540 combines its card anchor with the two 32-pixel
flame emitters, replaying the cards before the translucent flames. C501/C502
retain the ground and raised glow rings and the final additive flash. They
project at most twelve distinct corners instead of 32, with no texture read.
C514 uses a single 2 KiB PAL8 view of the authored 59×32 crest, with edge
padding for bilinear filtering. The game advances its original clock and the
renderer projects nine points once for the four ordered foreground sectors.
Re-cook DUELGLOW.PVR before packaging; its previous views have unchanged offsets.
C531/C532 reuse the fan projection for the three shrinking/restoring boards,
but sort by mean view W and depth-test each sector against the scene. Their
two 32×32 cells occupy 4 KiB of directly loaded ARGB1555, with no palette
bank. Cook UI/DUELFAN.PVR with `cook_duel_fan.py DISC OUTPUT`. For a
source/packet comparison run `FAN_MEMBER=531 sh dreamcast/tests/check_field_crest.sh`
and repeat for 532. Rasterized pixels and hardware timing remain unmeasured.
C611 submits its slash, reverse-ordered cloud sprites and final flash in one
frame. Both textures reuse held views; their tint follows the original clock.
The renderer clips crossing triangles instead of publishing stale coordinates.
Run `sh dreamcast/tests/check_c611.sh` for the source/packet comparison.
Set `DOTR_GENERATED_HEADERS` to the selected build's generated include directory
to check palette changes and restoration too.

C523 submits both additive emitters and the subtractive spark through the same
ordered buffer. The spark reuses DUELHIT. Cook the other sixteen clamped cells
with `cook_duel_motes.py DISC UI/DUELMOTE.PVR`: one 32 KiB direct read into
VRAM, no new palette. Run `sh dreamcast/tests/check_c523.sh` to compare the
whole 60-tick member with the native packets, including blend changes, sorting,
and RNG. Rule 023 admits up to 22 targets and one C603 breakup. The particles
share one depth sort. The nested card group keeps its key-zero insertion point,
including between same-depth subtractive runs. The SH-4 tests cover 748 quads
plus a 368-fragment card span, not live game memory or timing.

C509 and C547 submit the homing shot, particle emitters, nested trails and
signed life-point number through the practice frame. Cook their additional
32 KiB of texture cells with `cook_homing.py DISC UI/HOMING.PVR`. C547’s
out-of-sheet radial cells use the next uploaded page with the original
palette; they do not wrap. The hit’s ordered cutout reuses its color texture.
Run `dreamcast/tests/check_homing_members.py ENTRIES` and
`dreamcast/tests/check_homing_texture.py DISC GENERATED` with Python to check
complete member ticks, final packet order, texture placement and mask phases.
These are controlled source tests, not console timing or gameplay captures.

C518 and C533 draw the seal board, sixty glyphs, two rings, outline and
rotated stars; C533 adds its red background and duel blackout. Prepare
`UI/SEALS.PVR` with `cook_seals.py DISC OUTPUT`. Two direct reads (32 and
16 KiB) provide the boards, background and glyphs; both effects reuse held
DUELGLOW textures and the existing palette ranges. The SH-4 comparison
(`python3 dreamcast/tests/check_seal_members.py BUILD`) exercises both whole
members through retirement, final TA vertices, and palette replay/restoration.
It is not a game run or a measured retail VRAM peak.

All 729 remaining entries had direct legacy submissions in the last catalog
audit. B272's sprite capture and B540's trail are partial, not completed ports.

The shared billboard projector handles 18 single-sprite and 48 particle-emitter
routines in the original 57-member batch. It transforms four corners against the explicit
camera matrix and reuses a rotated emitter’s offsets across visible particles.
It does not own their texture, blend, draw order or final submission. Test the
actual wrappers together with `python3 dreamcast/tests/check_billboard_batch.py
BUILD/entries` (set `KOS_BASE` and put the selected SH-4 tools on `PATH`).

Run `python3 dreamcast/effects/render_source_progress.py --members` for all
762 dispositions. Maintain this sign-off separately from link and runtime
results. When a member closes, update its disposition and this count together.

The selected terrain effects C513 and C613 advance their radial atlas cell
without building a GS primitive. They sample the cell before ticking the
authored clock, including on fully clipped frames. The existing ordered
quad writer and texture lifetime are unchanged. Run
`sh dreamcast/tests/check_radial_cell.sh /path/to/sh-elf-gcc` for the SH-4
comparison with the original UV writer. The fixed-member import check
rejects an accidental dependency on that writer or the retail order table.
