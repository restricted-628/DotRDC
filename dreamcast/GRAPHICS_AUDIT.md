# Graphics: what the game uses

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

| Twelve actors in the texture stress fixture | Previous bytes | New bytes at clip 0 |
| --- | ---: | ---: |
| Geometry | 6,602,112 | 869,504 |
| Motion allocations | 4,258,272 | 241,408 |
| Other body and page data | 1,063,616 | 1,063,616 |
| Total | 11,924,000 | 2,174,528 |

Run `DOTR_ACTOR_RAM=1 sh dreamcast/tests/check_actor_work.sh <recipes> <MONSTER.AFS> <ACTORS.BIN>`
to compare packed data with the SDK cache. The sweep covered 685 recipes,
520,556 strips and 4,017,098 corners. All 11,852,608 keys across 3,482 clips
matched, including 10,734,283 packed rotations. All clips bound in both
raw and packed form. Thirteen clips across eight actors differ in length
from their skeletons: bind only the shared nodes, leave missing tracks at
rest and validate surplus groups without storing them. A partial final
group is still an error. Blend inputs use their own bound counts.

The twelve sampled physical IDs are
676, 182, 679, 677, 168, 671, 184, 202, 629, 644, 47 and 52. Their largest
single clips bring the actor subtotal to 3,095,200 B; their two largest
to 3,797,024 B. This fixture maximizes texture cost, not main RAM.

Reusing the prior 8,940,116 B non-actor estimate plus up to 1 MiB of replay:

| Retained board data, MiB | Clip 0 | Largest clip | Two largest | Every clip |
| --- | ---: | ---: | ---: | ---: |
| Texture stress fixture | 10.60–11.60 | 11.48–12.48 | 12.15–13.15 | 12.77–13.77 |
| Twelve distinct IDs ranked separately by RAM cost | 11.29–12.29 | 12.30–13.30 | 13.09–14.09 | 14.11–15.11 |

The two-clip RAM stress set is 677, 671, 682, 382, 644, 517, 307, 678, 679,
2, 80 and 155. Before rotation packing the largest two-clip set required
15.55–16.55 MiB. Round retained blocks up to 32 bytes, assume successful
shrinks and charge full decode allocations for unchanged members. The
every-clip column is a stress control, not an observed trail combination.
These are retained subtotals, not peaks. Temporary bind caches, cold decode
buffers, replacements, metadata, allocator costs and runtime services still
need live heap measurements before claiming a 16 MiB fit.

## Practice VRAM budget

| Allocation | Bytes | Basis |
| --- | ---: | --- |
| Two PVR banks | 3,814,656 | SDK layout, 640×480 RGB565, 20×15 tiles, 1,052,672 vertex bytes plus background, largest-pass overflow |
| Hand and other small cards | 1,048,576 | 16 × 64 KiB: six hand slots plus two extra per live frame |
| Field cards | 360,448 | 22 × 16 KiB: 20 different cards plus two replacements |
| Field textures | 632,832 | Selected Practice surface extents, sector-rounded |
| Subtotal | 5,856,512 | 2,532,096 B left before the following allocations |
| Two leaders and ten monsters | 1,140,736 | Twelve largest distinct physical IDs by board texture bound, including animation |
| Windows, HUD and effects | 456,704 | Compact clash profile, lesson, portraits, glyphs, bases and optional effect ranges |
| Loading atlas, two HUD previews and pool | 114,688 | 16 + 32 + 64 KiB |
| Selection targets | 524,288 | Two 256² RGB565 crops per frame, two live frames |
| Extra reserve | 65,536 | Allocated in addition to allocator overhead |
| Total before overhead | 8,158,464 | 230,144 B remaining in 8 MiB |

`check_full_board.py` uses the SDK PVR allocator and texture layout code
in GNU SH with relocated VRAM addresses, single-thread locks and simulated
read admission. It charges the SDK layout first, then the generated stage,
HUD ranges, caches, actors and other reserves. With a fresh heap the measured
free space was 225,480 B (225,436 B largest payload). An extra 128 KiB
selection replacement left 94,376 B. Also charging all surfaces of the
special slot 32 summon, even though ID 671 was already present, left
22,472 B. This is a synthetic board, not a claim about a legal deck,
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

The [board cooker](storage/tools/board_vq.py) adds a 13,797,376 B direct-read
pack, still 11,483,136 B smaller together with the archive than the previous
archive alone. Across 1,225 bindings (1,208 stored ranges), an independent
decode matched alpha on 45,219,840 texels. RGB5 RMS was 0.761, but the
largest channel error was 29 of 31. Inspect high-contrast edges in motion.
The SH-4 sweep checks all 683 physical IDs against each of the three
board palettes and verifies a second booking reuses the first's surfaces.
An over-budget top twelve fails the cook. Do not substitute this pack for
the higher-fidelity archive in the viewer or campaign.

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
of up to 60 committed native flips, split on bank kind or world mode.
The game loop does not normally exit. Capture ends and prints once after
180 committed mode-1 world flips (not a check of the tutorial controller).
Earlier close or a native unsupported-scene stop also dumps the ring.
No output during measurement. An early hard reset loses the trace.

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
residency code with a simulated VRAM aperture. `check_battle_room.sh`
covers battle transitions. The archive checks are in [AFS.md](storage/AFS.md).
Before selecting a tighter profile, capture maximum live keys, actor
generations, texture bytes, largest free allocation and per-pass packet
peaks across a board replacement, a battle and the return to the board.
