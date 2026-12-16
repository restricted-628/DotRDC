# Graphics: what the game uses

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

## Checks

Run the scripts in `dreamcast/tests` with the matching KOS_BASE, SH-4 tools
and generated headers. `check_campaign_card_palette.sh` checks display parity,
replay, late and failed submission with controlled tickets.
`check_practice_hud_palette.sh` checks packet custody and the real SDK
residency code with a simulated VRAM aperture. `check_battle_room.sh`
covers battle transitions. The archive checks are in [AFS.md](storage/AFS.md).
Before selecting a tighter profile, capture maximum live keys, actor
generations, texture bytes, largest free allocation and per-pass packet
peaks across a board replacement, a battle and the return to the board.
