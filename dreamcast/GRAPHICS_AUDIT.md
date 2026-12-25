# Graphics: what the game uses

## Shared math on KOS Experimental f4dac08f / SH4ZAM 1565dfde

The native profile keeps the fixed member ABI. FSCA replaces quarter-table
interpolation, retaining the game's signed angle rounding and axis values.
Single transforms use FIPR; aligned batches borrow and restore XMTRX for
FTRV. Packed vectors keep byte-safe access. The game uses integer powers
even when the exponent arrives as a float. Large angles and tangent poles
still use range reduction in the resident numeric provider.

With the selected SDK and FTRV-capable simulator on PATH, run
`sh dreamcast/tests/check_draw_math.sh`. Compare phases, joint positions,
normals and signed lighting within their respective tolerances; check
untouched bytes and XMTRX exactly. The surface audit's `--ci` also runs
this test, checks direct libm imports across game, platform and fixed
objects, and checks the game's own numeric and vector objects for the
selected SH-4 instructions. A changed resident requires a fresh link and
fixed packages.

The unlit title roses transform six positions per mesh in one FTRV batch.
No normals are needed for the admitted material pass. The title build
accepts the pinned rose and loading layouts as JSON or their exact cooked
headers; the mesh, atlas and range checks still apply. Run
`python3 -B dreamcast/tests/check_title_direct.py SDK BUILD FILES` for
direct reads and add `--pose` for both cooked meshes, the full yaw track,
half-frame interpolation and a scalar projection comparison (0.01 pixel
before snapping). Use `--build-pose` instead to link the four objects
from BUILD. Use an FTRV-capable simulator on PATH.

## Overlay projection

Use a fused draw for unedited geometry. If a controller needs to move a
corner, derive reflection UVs, or draw an outline, prepare one local
`dotr_mesh_span_t` and submit it synchronously. Its X/Y are view pixels,
Z is reciprocal W, and the fourth component is W. Draw order is separate.
The material record no longer doubles as projected geometry storage.

For projected particles, keep screen positions in pixels and scale the
authored sixteenth-pixel widths once. Beams keep the first point's depth;
trails keep both. Halos and spotlights use SH4ZAM's approximate FSCA
pairs, with the closing rim pinned to the start. Annuli project each
edge once and skip both adjacent sections if an edge is clipped.

Animation samples still update the controller's integer fields, preserving
its flag byte. Independent samples return a validity mask; a short-circuit
strip stops writing at the first rejected point. Screen anchors use the
authored 640 × 448 coordinates. Check these with
`dreamcast/tests/check_battle_jitter.py SDK OBJECTS --c-scenes-only`.

## SDK split and precision recheck

KOS Experimental `d1d8ceab`, SH4ZAM `1365c49d`, SH4DER `a2059d3c`,
KOSMOS Maths `e119f736`, SH-ELF GCC 16.2. The linked libPVR/chunk build
retains FTRV for point/vector batches and FSCA for effect sine/cosine.
Keep weighted-joint order and clipping boundaries. The low-level
`pvr_prim` path can already copy via store queues: switching to DMA
requires checking buffer lifetime through completion, not just submission.

Run `python3 dreamcast/tests/check_ps2_surface.py BUILD MEMBERS --precision`
against the matching compile directory and rooted member set. Use
`-m4-single`, not `-m4-single-only`: the latter changes sizeof(double)
from eight to four in this toolchain. FCNVSD can expose accidental
promotion; FCNVDS alone can be an unsigned-to-float conversion. These
are static leads, not runtime counts. Check surrounding instructions
and rounded output before changing a literal or narrowing an index.

For the migrated game profile, pass `--reject-conversions` to gate both
the resident inputs and all rooted members. The check covers FCNVSD and
FCNVDS and common libgcc binary64 helper imports. Inspect compiler assembly
and the linked ELF separately for direct double arithmetic and SDK archives.
The conversion check must see complete, current inputs.

Use `check_ps2_surface.py BUILD MEMBERS --elf STARTUP/game.elf` to check
the final link against its build report and member hashes. The resident
check excludes discarded sections. Packed-coordinate draw imports are
retired: a single one fails the audit even if other draws are native.
Use `--packed-sections` to locate regressions by rooted text section.
Animation samples and ordering keys are distinct from renderer positions:
submit view-space corners through `dotr_mesh_span_t`. Use
`dotr_mesh_span_project` for independently valid corners, not for strips
that must stop at the first rejected corner.

The member audit rejects both direct primitive sorting and the resident
`PAINT_PIRM_G4`, `PAINT_PIRM_GT4` and `PAINT_PIRM_LG2` wrappers that call it.
In particular B117's two particle quads must use native mesh projection and
ordered emission even though other draws in that member already do.

Use signed conversions for bounded pixel/texture extents and
`dotr_u32_float` for full-range counters. Keep depth keys integral through
packet submission. The native effect scale and motion formulas now round
in binary32; this is not bit identity with intermediate binary64.
B040 compensates its flare interpolation, and threshold and integer
truncation boundaries need independent checks.

## Renderer source decisions

- Animated visibility uses only the scaled XYZ rows of each node basis.
  Preserve the order of multiplication at tangent planes and stop only
  when visible, viewport and guard are all set. On 122 clips, the SH-4
  simulator matched all 7,320 model and 597,180 individual sphere results
  against the prior transform. Run `sh dreamcast/tests/check_fused_trs.sh`
  for the full-matrix and excluded-node regression check.
- With the battle pool enabled, a single walk of the 24 effect slots
  selects the media recipe and determines whether ordered packets need
  spare opaque space. An effect without media must not hide a later pool
  owner. Draw order, preflight and cold-read ownership are unchanged.
- Keep store-queue submission of retained tile-major packet spans. This
  SDK's buffered list DMA first copies them to another RAM buffer. SH4DER's
  direct strip sender is for an open list, not storage for replay. Keep the
  game-specific glow blend order, sprite projection and C612 wave ordering.
- Keep field highlights separate from cached opaque tiles. Their insets,
  depth offsets, animated colors and invert/add passes differ from the
  underlying tile. Baking these into the cached pass changes coverage.
- The full-board test drains a cancelled motion read before and after
  releasing the replay lease. Both must retire before actor reuse. Measure
  live allocations and frame times separately on the target.

## Earlier resource baseline

Source audit against KOS Experimental `97a997f67`, SH4ZAM `f3c3c017` and
SH4DER `7ec21f87`. This is a resource model and controlled test record, not
a frame-time measurement. The SDK's scene controls are independent options.

## World display

- [Display](platform/kos_display.c): one tile-major scene, four passes.
  Opaque and punch-through clear depth, then ordered field, sorted world
  and ordered UI preserve it. These are packet spans, not four executions
  of the scene. Keep sorted geometry separate from source-ordered effects.
- [Opening](graphics/campaign_opening_world.c) and [Practice](graphics/practice_world.c):
  the game flips alternate banks. Capture can overlap one replayable frame;
  preserve just its populated packet spans before writing the successor.
  Only a committed flip after the exact DISPLAYED ticket releases the old
  frame. Calling present directly does not advance parity. Late tickets
  resume the wait; timeout is not release. History still refers to the
  displayed framebuffer. Other world owners retain their prior policy.
- The two-bank change removes 7,648 B of BSS across the selected SH-4 objects
  and up to one additional replay allocation (Practice cap 1,048,576 B,
  opening cap 1,048,608 B). Actual packet bytes vary. It does not remove
  the current scratch area or the need to copy a replayable frame.

## Practice main RAM

Board actors share packed strips across material variants. Keep the original
float UVs, vertex indices and colors; release the SDK bind cache after packing.
Keep all motion descriptors but only the keys sampled by the active pose,
blend or trails. Drop stale keys across the board before admitting cold
clips. Cold reads must finish before capture, without ticking gameplay
again. Replay uses copied packets and still holds its surface leases.

After decode, store ticks and offsets from each axis minimum as halfwords
where exact; constant axes need only the minimum. Retain raw tracks for
larger ranges. No disc changes. Matching actors on the same medium can
borrow verified immutable keys until the last slot drops the clip. Their
pose clocks, blend weights and sampled transforms remain independent.

| Twelve actors in the board texture stress fixture | Bytes at clip 0 |
| --- | ---: |
| Full geometry | 793,696 |
| Distant geometry | 302,432 |
| Motion allocations | 259,232 |
| Other body and page data | 982,464 |
| Total | 2,337,824 |

Run `DOTR_ACTOR_RAM=1 sh dreamcast/tests/check_actor_work.sh <recipes> <MONSTER.AFS> <ACTORS.BIN>`
and pass its output to `python3 dreamcast/tests/check_board_ram.py <log>`.
The compact sweep covered 685 recipes, 519,956 strips and 4,015,898 corners.
All 11,852,608 keys across 3,482 clips
matched, including 10,734,283 packed rotations. All clips bound in both
raw and packed form. Thirteen clips across eight actors differ in length
from their skeletons: bind only the shared nodes, leave missing tracks at
rest and validate surplus groups without storing them. A partial final
group is still an error. Blend inputs use their own bound counts.

The twelve sampled physical IDs are
676, 182, 679, 677, 168, 90, 184, 202, 629, 644, 47 and 52. This replaces
the separate slot-32 effect (671) with the next board texture. Their largest
single clips bring the actor subtotal to 3,220,896 B; their two largest
to 3,957,152 B. This fixture maximizes texture cost, not main RAM.

Reusing the prior 8,940,116 B non-actor estimate, 192 B more gallery
metadata and up to 1 MiB of replay:

| Retained board data, MiB | Clip 0 | Largest clip | Two largest | Every clip |
| --- | ---: | ---: | ---: | ---: |
| Texture stress fixture | 10.76–11.76 | 11.60–12.60 | 12.30–13.30 | 12.98–13.98 |
| Twelve distinct IDs ranked separately by RAM cost | 11.50–12.50 | 12.50–13.50 | 13.33–14.33 | 14.39–15.39 |

The two-clip RAM stress set is 677, 682, 382, 307, 644, 517, 678, 2,
80, 3, 155 and 650. Round retained blocks up to 32 bytes, assume successful
shrinks and charge full decode allocations for unchanged members. The
every-clip column is a stress control, not an observed trail combination.
These are retained subtotals, not peaks. Temporary bind caches, cold decode
buffers, replacements, metadata, allocator costs and runtime services still
need live heap measurements before claiming a 16 MiB fit.

## World preparation and dealt cards

A pending world draw returns to the main loop after one preparation
attempt, one file service turn and the enabled BGM checkpoint. No new
game tick, camera update, fade or flip until capture completes. This is
still a held picture on a cold miss. Title preparation and render-ticket
retirement are separate waits. Run `sh dreamcast/tests/check_world_resume.sh
<main.o> <szfile.o>` with the shared-window, SECTL.AFS objects.

The duel reuses the 288 KiB picture cache as 16 individually leased
18 KiB rows. Browsing retains two eight-row windows. After capture, a
changed local hand can prefetch one missing row per idle turn, behind
queued reads. It doesn't allocate a second texture or bypass the CRC on
use. This reduces bytes on scattered misses, not necessarily seeks on
adjacent rows. See `hand_direct.c` and `storage/tests/duel_rows.c`.

## Card textures at board distance

The selected build keeps PICTURE.VQ for gallery, hand and alternate art.
Replace DUELLARG.PVR with FLDFACE.BIN and CARDSKIN.PVR with HANDSKIN.BIN.
Regenerate matching headers and the disc manifest from the original bundle.

- Field: two 3 KiB records share three sectors. Each name ID selects one
  verified 4 KiB window with the exact 48×48 picture, its private palette
  and 48×5 name mask. An alternate uses the original name and selected
  gallery art. Cooked badge and digit grids remove a 13,792 B allocation.
  Stats and tints remain live. The shared canvas starts at 20,480 B for
  composed field cards and grows to 64 KiB for the hand. Untinted
  non-faces still DMA to VRAM.
- Hand: five face frames use seven sectors each instead of sixteen. Omit
  only whole tiles outside the card or hidden by the illustration. Expand
  retained spans backwards in the existing canvas. The other three skins,
  physical backs and full gallery artwork keep their original samples.

Run `python3 -B dreamcast/tests/check_hand_direct.py SDK FIRST_PRACTICE SH_CC`.
The host check covers 854 names with three material variants each and all
871 hand illustrations. It compares texture bytes, not timing or PVR output.

## Stonehenge descent

During the 0x2724 descent, sample the remaining half tick for camera height
and spin together. Keep the script, cloud cues and effects on whole ticks.
Fold the viewport into each rigid directional joint before the vertex walk,
including meshes at the screen edge. As in the first port, read two rows
ahead and reuse indexed projections. Keep homogeneous X/Y/W through clipping
for the grass and sky, and keep point lights in view space. Check with
`camera_startup.c`, `opening_strip.c` and `actor_work.c`.

## Practice board reveal and capture

For matching lesson controllers 0x20–0x22, the first turn owns the
reveal. Keep the loading bank black during the effect and file waits,
queue the cursor target and saved orbit for 32 updates, and let the
turn fade uncover that move once. The first update runs under black.
Ordinary duel openings and later turns still use the same camera queue.
Maple keeps cursor follow and scripted moves,
without free orbit or zoom. See `camera_startup.c` and `viewer_transition.c`.

On a terrain cache fill, prepare static models from the same inputs used
to validate the cache. Animated scenery and leader bases stay live.
Each face captures the owning save's artwork selection. The opening hand,
dealt-card prefetch and later draws use the same selection, even on a cold
cache. A pending prefetch reserves one gallery slot; other verified rows
can still be used. Keep the pending draws through success or discard.
Native deck editing uses the same reincarnation rule for input and the
prompt, independent of unrelated file reads.

The deal, turn and placement counters use elapsed refreshes (up to two
animation steps per update). Input and requests still run once. A shrinking
card stays in front until hand control releases it to the board.
Only settled, fully opaque ARGB1555 board cards may
use spare punch-through space. Keep fading cards, effects, the foreground
hand and overflow on the ordered path. No extra list allocation. Check
the reveal, card edges and foreground ordering on target before claiming
visual parity or a speedup.

## Practice VRAM budget

| Allocation | Bytes | Basis |
| --- | ---: | --- |
| Two PVR banks | 3,814,656 | SDK layout, 640×480 RGB565, 20×15 tiles, 1,052,672 vertex bytes plus background, largest-pass overflow |
| Hand and other small cards | 1,048,576 | 16 × 64 KiB: six hand slots plus two extra per live frame |
| Field cards | 360,448 | 22 × 16 KiB: 20 different cards plus two replacements |
| Field textures | 632,832 | Selected Practice surface extents, sector-rounded |
| Subtotal | 5,856,512 | 2,532,096 B left before the following allocations |
| Two leaders and ten monsters | 1,126,400 | Stress set excluding Exodia (671), including animation |
| Windows, HUD and effects | 456,704 | Compact clash profile, lesson, portraits, glyphs, bases and optional effect ranges |
| Loading atlas, two HUD previews and pool | 114,688 | 16 + 32 + 64 KiB |
| Selection targets | 524,288 | Two 256² RGB565 crops per frame, two live frames |
| Extra reserve | 65,536 | Allocated in addition to allocator overhead |
| Total before overhead | 8,144,128 | 244,480 B remaining in 8 MiB |

`check_full_board.py` uses the SDK PVR allocator and texture layout code
in GNU SH with relocated VRAM addresses, single-thread locks and simulated
read admission. It charges the SDK layout first, then the generated stage,
HUD ranges, caches, actors and other reserves. With a fresh heap the measured
free space was 239,368 B (239,324 B largest payload). An extra 128 KiB
selection replacement left 108,264 B. Keeping both while adding the
separate Exodia win effect (slot 32) left 36,360 B. That last overlap is
a stress test, not an ordinary sixth summon or a Practice requirement.
This is a synthetic board, not a claim about a legal deck,
arbitrary allocation history, extra model-shot/matte effects or a concurrent
3D arena. It does not execute GD reads or rasterize.

Only compact board selection colors are downsampled when a crop exceeds
256 pixels on an axis. The composite uses the same UV scale and the original
screen geometry. Campaign leader and model snapshots keep their own sizes.

Two former small slots paid for eight additional field slots; no increase
in card VRAM. The field cache needs 768 B more heap metadata on SH-4.
The SDK residency allocator pins each generation. Twenty old keys and
eighteen hits plus two new keys fit; a 23rd distinct pinned key does not.
Cards are not actors: two leaders and ten visible monsters have their own
textures, with additional images for some animations. Neither a successful
card test nor reclaiming fragmented free space guarantees a full board.

## Compact monster cook

The second offline pass in [actor_vq.c](storage/tools/actor_vq.c) reduced
the NTSC-U compact MONSTER.AFS from 246,544,384 to 221,263,872 B. All
previously packed records matched. Another 460 static texture members passed
the same per-image limits (identical alpha, peak RGB channel error ≤6 and
RMS ≤1 in 5-bit steps). This is lossy RGB, not a pixel-perfect conversion.
Recook the archive, ACTORS.BIN and matching recipes together and rebuild
the consumer; never swap just the archive.

Across 543 static pages, 292 required fewer texture bytes and none more.
The original stress sample (physical IDs 671, 1, 7, 12, 14, 15, 23, 26,
33 and 45) fell from 2,818,048 to 2,480,128 B. Re-ranking gives another
ten at 2,818,048 B, still 285,952 B over the remaining budget even before
leaders. That is why just repacking the archive is insufficient.

The [board cooker](storage/tools/board_vq.py) adds a 14,032,896 B direct-read
pack. Across 1,277 bindings (1,260 stored ranges), an independent
decode matched alpha on 45,694,976 texels. RGB5 RMS was 0.761, but the
largest channel error was 29 of 31. Inspect high-contrast edges in motion.
The SH-4 sweep checks all 683 physical IDs against each of the three
board palettes and verifies a second booking reuses the first's surfaces.
An over-budget top twelve fails the cook. Do not substitute this pack for
the higher-fidelity archive in the viewer or campaign.

## Distant board models

With the [compact board cook](storage/AFS.md#compact-monster-build), slots
20–31 switch at 240 camera-depth units, including terrain displacement.
The threshold is a tuning choice, not a measured visual limit. Close views,
portraits, summons in slot 32, map leaders and battles keep the full mesh.
Only two-sided smooth opaque runs can change. The original skin, pose, texture
and animation clocks still run. This reduces strip emission, not skinning.

On a native board the two leaders (30–31) load normally. A new face-down
monster (20–29) keeps its slot and card, but the pending loader defers mesh,
motion and texture reads until reveal, an explicit tutorial wait (e.g. lesson
1 step 0x6D) or battle demand. Camera checks are passive. The five monster
slots per side are independent: a scripted wait requests its whole group
in one tick. Lesson 1 also preloads the known pair (156, 21) during the
explanation after step 0x31. These are private assets until the real 0x38
booking matches slot, model and physical ID. Hand requests go first; only
one speculative actor advances per captured frame.
Spells and traps have card graphics but no board actor. A loaded monster
remains resident when hidden again or off camera. Removal or replacement
clears demand; unfinished reads and frame leases still retire normally.
`sh dreamcast/tests/check_board_reveal.sh` tests the real SH-4 pending walk
and flip setters with controlled load, release and publication endpoints.

The board skips a zero-alpha base model before acquiring its frame lease.
Ordinary hidden slots also skip motion reads; battle trails remain independent.
A retiring board slot blocks reuse of that slot, not unrelated admissions.
Use the live fade state, not the face-down flag: a reveal may already be
in progress.
For clip-zero float motion, a cooked sphere tests the whole animation first.
Outside the camera, evaluate only the skeleton prefix needed for live effect
anchors; fully inside, skip individual node sphere tests. Intersections and
other animations keep the original bounds path. This does not unload textures.

SH-4 simulation, material bindings with controlled textures, all corners of
shown models visible. Actor packet bytes only; one near restores the costliest
single model. Extra RAM counts 32-byte-rounded tier allocations per booked
instance, excluding allocator metadata, load scratch and resident tables.

| Lesson:step | Full | Distant | One near | Extra RAM |
|---|---:|---:|---:|---:|
| 1:93 | 1,275,872 | 385,472 | 553,408 | 163,168 |
| 2:21 | 1,343,712 | 354,112 | 526,880 | 156,544 |
| 2:25 | 418,816 | 123,904 | 272,576 | 156,544 |
| 2:29 | 954,080 | 264,992 | 432,128 | 156,544 |
| 3:03 | 1,268,032 | 331,552 | 501,184 | 146,016 |

Lesson 2 hides five without deleting them, then restores three. The combined
test uses the stage fixture's 342,528 B opaque base and 32 KiB cutouts,
112 KiB sorted, 80 KiB ordered field (including cards and effects), 32 KiB
UI, two fade quads and 4 KiB overhead. Distant 1:93, 2:21 and 3:03 leave
58,112, 89,472 and 112,032 B respectively in the 1,052,672 B TA bank.
At 1:93, adding two history passes costs 81,984 B. Separately, forcing one
model near at full visibility exceeds opaque space by 109,504 B. Large
terrain cutouts also borrow opaque space. These are synthetic overlaps,
not evidence they coincide in play. Check visible counts, per-list use
and heap peaks during actual camera crossings.

MONSTER.AFS grows from 220,327,936 to 222,494,720 bytes. There are no new
textures. The actor test found 675 reduced plans out of 685 including aliases;
the remaining plans use the full topology. Run from the game root in the SDK
environment:

```sh
python3 -B dreamcast/tests/check_board_lod.py "$KOS_BASE" FIRST_PRACTICE COMPACT_BUILD sh-elf-gcc
DOTR_TEST_IDLE_BOUNDS=1 sh dreamcast/tests/check_actor_work.sh COMPACT_BUILD/afs-recipes \
    COMPACT_BUILD/files/DATA/MONSTER.AFS COMPACT_BUILD/files/DATA/ACTORS.BIN
```

The controlled idle comparison uses 12 camera/time samples per plan with
raw and packed motion. Across 685 plans, 9,080 of 16,440 cases rejected
early, skipping 598,326 of 1,294,344 nodes. This is not a gameplay hit rate.

## Which SDK features to use

| Capability | Decision and constraint |
| --- | --- |
| Hardware background | Solid planes already serve loading, gallery, title roses, field preview, selection tint, sea and battle shadows. No textured-plane call. The [title](graphics/title_draw.c) uses six retained opaque tiles covering 640×448. A single padded 1024×512 PAL8 replacement would add 237,568 texels to remove 960 packet bytes. Use a textured plane for a single opaque mapping with stable texture and palette through COMPLETE, not for the moving sky or ordered fades. |
| Compact, SH4ZAM and SH4DER | [Placement](../src/render/dotr_model_placement.c) uses fused TRS. [Retained models](graphics/retained_model_draw.c) reuse transformed indices and preserve XMTRX. Keep animated bounds and attachment points; a rigid sphere test alone cannot replace them. SH4DER's OPB observer classifies allocation faults, not occupancy. Measure packet and bin pressure before shrinking bins or adding subdivision/modifier geometry. |
| Transfer and texture residency | Keep verified direct texture reads into their final VRAM spans and share matching immutable actors. PTX1 simplifies packaging, not sampling size. SH4DER upload budgets apply to submitted uploads, not to GD reads. Movable allocations must not invalidate physical addresses baked into packets. Compact only after all related writes, readers and replays retire or rebind. |
| PAL and VQ | A PAL8 image fits one bank, but four banks share the global palette with the HUD, effects and PAL4. Count simultaneous independent palettes, not just colors per image. Prefer hardware VQ without an extra palette where quality permits. Keep dynamic card markings and alternate actor images distinct. See [archive policy](storage/AFS.md). |
| Routed lists, regions and deferred display | Buffer routing needs separate storage and measured savings over retained spans. A scene region is not a retained partial redraw. Delaying presentation still requires the correct DISPLAYED ticket for history and reuse. |
| Offscreen and shadow effects | Choose ARGB1555/4444 only for a target that needs alpha; both cost the same bytes as RGB565. Preserve feedback and shadow ordering. Replacing a sampled target with modifier geometry requires matching receiver behavior and an explicit list/bin budget. |

## Board contact comparison

With `--first-practice-assets`, add `--board-shadows` to compare cheap
opaque modifier contacts. Only terrain slots 74–83 receive them. Each of
the twelve board units can emit a clipped diamond at its live XZ offset
and terrain height, not the first port's animated silhouette. At full
visibility this adds 2,304 packet bytes. A clipped list that cannot fit
in the remaining opaque span is omitted in full. Replay keeps the bytes
as a suffix and submits them to OP_MOD before punch-through in pass zero.
No extra pass or intermediate depth clear. Check raised cells, movement,
camera edges, replay and OPB pressure on target before enabling by default.
The 76,800-byte bin cost below applies even outside the board.

## Battle shadows

Stages 3 and 7 request projected shadows for slot 7 and up to two combatants.
The 512×128 RGB565 target holds three filtered 160×112 masks. The opaque
mask pass must advance through the empty passes before requesting COMPLETE.
Finishing on pass one returned EPERM and no ticket in a four-pass Flycast
probe. The same probe produced a completed target after advancing.

With the same projected outline and floor, cheap opaque modifier volumes
preserved a sharp silhouette but not the receiver's row-dependent attenuation
or independent alpha in overlaps. The test used controlled geometry, not a
gameplay capture. Keep the projected path. This does not rule out a separate
two-volume material with explicit receiver shading.

At 20×15 tiles the smallest opaque modifier list adds 32 bytes per tile to
both the first pass and each of three largest-pass overflow reserves in
both banks: 76,800 bytes (3,814,656 → 3,891,456). Dropping one live shadow
target would recover 131,072 bytes during battle, but a global list would
also cost 76,800 bytes on boards that allocate no shadow target.

## Strided render targets and profiling

Native loading feedback stores 640×512 RGB565 (640 KiB), preserving the
1024×512 UV domain. This saves 384 KiB only while that target is live.
Legacy scanout still writes 1024-pixel rows. Deck Edit's moving card rows
use 320 pixels of pitch for a 304-pixel image and retain 512-wide UVs.
At 64/128/256/512 rows this saves 24/48/96/192 KiB per distinct page.
These are different scenes, not extra space on a full duel board. X32
stride is shared: bind the pitch on each sampling pass after the previous
use retires. Do not combine a 320-pitch page with 640-pitch history.

For a diagnostic build, add `--pvr-trace` to `compile_c.py` with
`--kos-base`. Rebuild the display object and relink the resident and
its overlay set together. The display owner retains the last 96 windows
of up to 60 committed native flips, split on bank kind, world mode or
Stonehenge descent (`reveal=1`). A checkpoint prints after 180 mode-1 flips;
recording continues. Close or a native unsupported-scene stop dumps the
remaining ring. A rejected world prepare/capture reports its last phase,
status and VRAM pressure separately, without counting a flip. A hard reset
can still lose undumped data.

* Kinds 0–4 are empty, boot, title, loading and world. Owner time is
  world preparation (including retries) plus capture. Flip measures the
  successful call's presentation path. An ahead submission occurred
  earlier; its submit time overlaps other work. Do not add the maxima.
* `replay_us` and `replay_bytes` cover captured packet copies for the
  opening and practice successor, including retries, not allocation.
  `scene_us` covers CPU scene begin through tracked finish for the
  matching ticket, not the subsequent completion wait.
* CPU times are microseconds. Prefix and dynamic are peak submitted span
  bytes, not total TA consumption. Registration, rendering, vertex usage
  and overflow require matching registration, completion and display IDs.
  Check `matched` before interpreting zeros. Overflow is not list occupancy.
* Free and largest are a single VRAM sample at window start, before bank
  release, valid only if `vram_ok=1`. They are not route low-water marks.

## Checks

The shared-window link checks both overlay imports and the resident ELF's
global definitions for retired packet writers, VIF cursor accessors and
projection scratch. This catches named dependencies through shared helpers;
it does not prove which paths execute at runtime.

Run the scripts in `dreamcast/tests` with the matching KOS_BASE, SH-4 tools
and generated headers. `check_campaign_card_palette.sh` checks display parity,
replay, late and failed submission with controlled tickets.
`check_practice_hud_palette.sh` checks packet custody and the real SDK
residency code with a simulated VRAM aperture. Pass a compiler path
with an FTRV-capable `sh-elf-gdb` alongside it: the opening strip test
uses a nonidentity matrix and fails on simulators that stub FTRV.
`check_battle_room.sh`
covers battle transitions. The archive checks are in [AFS.md](storage/AFS.md).
Before selecting a tighter profile, capture maximum live keys, actor
generations, texture bytes, largest free allocation and per-pass packet
peaks across a board replacement, a battle and the return to the board.
