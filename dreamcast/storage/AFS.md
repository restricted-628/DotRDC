# Dreamcast disc archive migration

The NTSC-U disc inventory (`disc_files.txt`) contains 17 MRG files.
The table describes the archive inventory, not a requirement to open every
original family in the game. Some consumers use named textures or sound
banks instead. An AFS is not an MRG renamed or nested as a single payload.

| Original path family | Dreamcast contents |
| --- | --- |
| `DATA/{B,C,M}MODULE.AFS` | Fixed P1 DCo@ members and original physical ordinal holes. Verify canonical packages with `dreamcast/effects/overlay_afs.py`; match group and active slot, never pre-load an archive. |
| `DATA/{ICON,TEXSYS,TEXEFF,TEXANM,TEXEVE,TEXETC,PICMINI,PICPACK,PICTURE}.AFS` | Bounded cooked UI, texture, animation, and portrait ranges. Prefer verified indexed/VQ layouts when they save bytes without changing the presentation. |
| `DATA/{STAGECAM,MODEL,MONSTER}.AFS` | Camera and model inputs selected by authored IDs; prepared Compact geometry, motion and native textures in independently loadable ranges. |
| `SOUND/CARD/SECTL.AFS`, `SOUND/MONSTER/SEGRP.AFS` | Authored controls and native sound bank ranges. Preserve cue, timing, loop and voice ownership; separate from executable overlays. |

### Field caches

The original MODEL input is immutable. The campaign build regenerates the
ten terrain and five stage caches from their vertex and polygon members
with the selected libPVR, checks them with its host loader, and rebinds the
range hashes. Stage the generated `files/DATA/MODEL.AFS` from the same build,
not the input archive. The new `CACH` header is incompatible with `PCC1`.

### Compact fixed overlays

Use the same libOVL revision to generate and read the packages. Its
`layout` field is `PK` for compact or `EL` for a full ELF. Rebuild older
numbered projects, including the address-probe seed.

After linking the fixed P1 ELFs to the resident probe, pass `compact=True`
to the SDK's `project.packages` (CLI: `project.py package --compact`). Keep
the normal resident check and original `fixed/<member>.elf` files. For example,
from a checked package directory and a fresh archive destination:

```sh
python3 dreamcast/effects/overlay_afs.py "$run/package/project.json" "$run/afs" \
    --sdk "$KOS_BASE" --fixed-elfs "$run/fixed"
```

This verifies each compact package against the full linked ELF before writing
an archive. The ELF stays on the build host. Final-link the regenerated project
and AFS catalogue against the same probe bindings. Ship only that executable
and its matching archives. Compact storage changes neither the execution
window size nor the game's physical member numbers.

### G1 model reads

Submit a member's aligned CPU span as one asynchronous request. KOS splits
ordinary direct DMA into commands of up to 128 sectors (256 KiB), yielding
between commands. This is independent of 32 KiB texture bands, verification
budgets and the 16-sector AICA limit.

Exact SzFile and direct texture reads reuse one idle cursor each for
MODEL.AFS, MONSTER.AFS and ACTORS.BIN. Seek explicitly even at offset zero.
Simultaneous requests get separate cursors; return a cursor only after the
driver releases the request. Check with `sh dreamcast/tests/check_asset_handles.sh`.

Pass the writable capacity, not the allocation's neighbours. If the stored
span fits, DMA includes its zero padding. Otherwise the one outstanding
exact SzFile ticket borrows a shared sector for the tail. Both paths check
padding and expose only the logical bytes. Board motion input keeps
the original in-place LZ4 offset and releases padding when the clip is trimmed.

For Practice and Map Edit the AFS binder emits a stage read order, separate
from model and texture indices. Decode the two largest geometry caches first,
then walk the other caches in disc order, followed by the CPU and texture
members together in disc order. Optional leaders follow the stage as before.
The host checks asset hashes when cooking and packaging. The game checks
ranges, transfer lengths, ownership and retirement without hashing RAM or
reading textures back from VRAM. Only standalone fixtures opt into
`DOTR_TEST_ASSET_HASHES` to exercise corruption controls. VMU save checksums
are part of the save format and remain in use.

### Opening texture bank

`--narration-bank` with `--campaign-opening-assets` uses libOVL for all six
textures in `UI/CAMNARR.PVR`. The generated bank directory lives in the
resident; the original file is unchanged. Direct reads target the existing
twiddled surfaces without a verification pass. The opening owner
holds the bank until the last visible replay retires. Partial departure
panels and individual monster ranges stay on their selective readers.

`--scene-banks` includes narration and indexes the existing title, Stonehenge
AFS, Simon and Kaiba portraits, standard windows, name font and tiles, and
map font (when selected). The cooker checks the original file hashes and
requires byte-identical layouts. The eight additional files take 28 direct
requests instead of 54 when loaded once each. The bank writes to the scene's
final surfaces and retires after verification; the scene keeps those surfaces
through render completion. Practice uses its own selected PRACPAL ranges.
With Practice effects selected, four more banks cover the curse frames,
numerals, fan and seals. They keep separate destinations but open each file
once. Run `sh dreamcast/tests/check_scene_banks.sh <opening-bundle> <map-enabled-build> <title-files> [effect-files]`
with the SDK and SH simulator selected.

For sparse files the same option reads only the chosen surface. One request
covers contiguous bands of one MODEL.AFS or BATPAL image, one PRACPAL VQ
window or one HANDBASE card. Lesson palettes and unrelated actor data
stay separate.
The ten arena plans need 126 texture requests instead of 257 for one load
each. This excludes geometry and palette reads; the texture bytes are unchanged.

Map portraits, departure panels and B/C effect sheets also load one selected
surface at a time. Reading each catalog once takes 22 + 2 + 226 + 23 requests
instead of 88 + 12 + 252 + 44. The second departure panel stays optional.
Run `sh dreamcast/tests/check_scene_spans.sh <opening-bundle> <map-enabled-build>`
with the SDK and SH simulator to exercise the original per-band digests.

During a mode switch, the map and deck-family screens can pass their identical
190 KiB window set directly to the next owner after render retirement. Only a
fully verified set with no frame loans and an unchanged loading-atlas media
epoch can cross. The new owner rebinds its palettes and headers. Unclaimed
sets close before the switch returns; Practice keeps its separate VQ layout.

### Compact monster build

Add `--compact-monsters` to a first-practice build with the SDK's libLZ4 archive.
Use the resulting `files/DATA/{MONSTER.AFS,ACTORS.BIN,BOARDVQ.BIN}`, generated recipes and
resident together. The original manifests are cooker inputs, not the repacked
disc. No ordinals move. Never mix the repacked archive with older recipes,
even if the member count matches.

Build the SDK host tool `pvr-model-convert` before cooking. The packer
groups smooth opaque strips with identical state and joins them only when
the oriented skin indices and UVs match. Every animation range on every
alias splits the run. Inline and paged recipes use the resulting strip
numbers and decoded lengths. Ordered and flat faces stay in place relative
to their neighbours. The original stream wins if repacking would add a
sector or would not reduce the decoded size, except for the board tier below.

For distant board models, install the host-only meshoptimizer v1.0 source:

```sh
git clone --depth 1 --branch v1.0 https://github.com/zeux/meshoptimizer.git build/dreamcast/tools/meshoptimizer
```

`--compact-monsters` uses this checkout if present. Set `DOTR_MESHOPTIMIZER`
to another checkout or to an empty string for the full-detail control.
The cooker checks the source digest before compiling the helper. Check
`native_scene.board_lod_members` in the compile report (626 for NTSC-U).
No meshoptimizer code runs on the console.

At least 25% fewer corners are required for a second tier. Its compressed
member must fit the **original** sector count, not the smaller prior cook.
After the ordinary Chunk terminator come one little-endian uint16 count
per original strip, uint16 corner references, a uint32 prefix byte length
and `BLOD`. Empty strips preserve animation numbering. Physical 0 shares
its raw polygon with the viewer, so its two board plans instead point to
one generated resident table. Recook the recipes and relink with the archive.
See [board packet tests](../GRAPHICS_AUDIT.md#distant-board-models).

The AFS binder also derives a conservative clip-zero reach from the original
skeletons, motion keys and node spheres before compression. The 683 uint16
values live in the generated actor header (1,366 bytes), not in a new disc
member. A zero entry keeps the original node tests.

Whole CPU members in both field pages and inline plans can use LZ4. Keep
viewer members, slices and texture aliases raw. In the recipe's stored length,
bit 31 marks LZ4, bit 30 marks shuffled motion, and the low 30 bits give
the exact encoded length. Read and verify those bytes via the ordinary sector
reader, then release the read before expanding in place.

Shuffled clips start with a little-endian 32-bit track count outside the LZ4
block. The block expands to the original byte length: all 32-bit track counts
first, followed by tiles of up to 512 consecutive keys across tracks. Each tile
stores the 16 byte lanes of its keys in order, without padding the final tile.
Restore the original interleaved counts and keys with 12 KiB of scratch
at load time. Keep ordinary LZ4 on sector ties. No per-frame decode.
With the shared executor the slot releases its verified file lease and
queues an in-place decode. A full queue retains the same input for retry.
Motion restoration runs in that decoder's reusable VMU workspace. Never
publish a slot or free its staging until the job retires, even on cancel.

Textures never use LZ4. Static 1555 surfaces
can instead use a 256-entry hardware VQ book when alpha is identical, RGB
RMS is at most one 5-bit step and no channel differs by more than six steps.
If the libVQ fit misses a rare edge, the offline cooker tries up to 32
replacement vectors in the least-used slots. It remaps displaced blocks
and checks every texel again, including transparent RGB. A failed repair
keeps the original surface. The book, DMA and sampling formats do not change.
The archive pass leaves animated actors' textures unchanged. Both routes must save a whole sector.

The board pass then selects full-resolution 1555 views, including animated
pairs and sheets, by physical ID and surface number. Each surface must save a
whole sector after padding; there is no per-actor cutoff. Existing VQ and graded alpha
are excluded. Each new VQ book preserves binary alpha, **not** the archive's
strict RGB error cap. `board_vq.inc` pins each sector range to its digest;
the board reads directly into final VRAM. Other scenes retain their sources.
Rebuild rather than mixing generations. Verify the additional pack with
`python3 -B dreamcast/tests/check_full_board.py COMPACT_BUILD` using KOS_BASE
and the SH-4 toolchain on PATH. See [board budget](../GRAPHICS_AUDIT.md).

Run `sh dreamcast/tests/check_compact_monsters.sh BASE_BUILD ORIGINAL_AFS COMPACT_BUILD`
with the matching SDK environment. This checks archive and page contents and
exercises representative in-place blocks in the SH-4 simulator, not gameplay.
It also reports a stress sample of the ten largest static actors by texture
storage, counting sector padding and shared extents. This excludes animated
images, leaders, cards, the rest of the scene and allocator overhead.
Compare actor work against the original build using
`sh dreamcast/tests/check_actor_work.sh COMPACT_BUILD/afs-recipes COMPACT_BUILD/files/DATA/MONSTER.AFS COMPACT_BUILD/files/DATA/ACTORS.BIN`.

## Data packer

```sh
python3 -B dreamcast/storage/tools/pack_data_afs.py /local/assets/cooked.json /local/staged/data-afs
python3 -B dreamcast/storage/tests/check_data_afs.py
```

The input schema is `dotrdc-data-afs-input-v1`. It contains an `archives`
array, with `source` (original path relative to the disc root) and `members`
per archive. Member array order defines the data AFS ordinal. Each row has
`kind`, `file` (relative to the manifest), `bytes`, `sha256` for the cooked
output, plus `source_offset`, `source_bytes` and `source_sha256` for its
provenance. The cooker must authenticate the original ranges; the packer
bounds them against the disc inventory and checks actual cooked bytes. A
cooked manifest may deliberately reuse one source range for multiple outputs.
The output records exact physical offsets, unpadded lengths, original ranges
and digests. The default requires all fourteen data archive names;
`--allow-partial` is development only. Full name coverage doesn't by itself
prove every game request has been converted.

## Runtime cutover

SzFile checks the occupied portion of the request ring, including holes left
by priority completion. The scene barrier waits on groups 0–4. Owner lookups
still return the first matching physical slot, even across wraparound.
Run `sh dreamcast/tests/check_file_request_kind.sh SH_CC` to compare with
the original full scan.

With `--sectl-afs`, the fixed layout selects one 2 KiB record by card ID
after the four directory sectors of `SOUND/CARD/SECTL.AFS`. The host verifies
all 1,000 records. There is no MRG fallback or overlay-ordinal conversion.

The shared window uses same-link package ranges (683 B, 78 C, one M).
A cache miss queues the sector span through SzFile. On completion, validate
and retain the package before releasing its input. Only common effects
without resident cues chain a separate SECTL request. Clear discards late
callbacks without reusing a pending slot. Loading does not invoke a body.

The selected campaign/Practice build mounts seven more archives:
`MODEL`, `MONSTER`, `CAMSTONE`, `CAMDIAL`, `POSTDIAL`, `CAMSTAT` and `STAGECAM`.
The build authenticates the cooker headers and matches each extent to its
AFS ordinal and sector within that member. Release builds initialize the compact
index from these final directories at build time. A diagnostic build with
`DOTR_TEST_ASSET_HASHES` instead reads the directories through libAFS. The existing CPU and
direct-to-VRAM readers take the resulting ranges; no directory I/O is needed
on a draw, even when two texture bands belong to one member. Loose textures
retain their original file-relative reads.

The build repacks the ten NTSC-U battle camera tracks unchanged into
`files/DATA/STAGECAM.AFS` (26 KiB). Stage IDs 0–9 select whole members.
The camera queue reads one or two sectors, retains priority 1 and discards
obsolete completions. The extra light preset has no camera.

The battle field recipes reuse the same `MODEL.AFS`. The generator checks
the two merge groups, keeps slot 7 and the 74 selected field bodies, and
skips the unbooked final grass body. Read the selected build's `data_afs`
report for the retained rows. Multiple recipes can share a row. Each
compact row costs five bytes (20-bit sector and 20-bit length minus one);
an archive with larger members uses eight-byte rows. This trades executable
bytes for fewer startup reads, not a second in-memory index. The diagnostic
path still needs up to 90,112 temporary bytes for the MONSTER directory.

### Shared music input

At executor attachment, resolve the current disc's ACX extents through
ISO9660. Never bake physical disc addresses into the cue table. The owner
requests aligned sectors directly into the 32 KiB cache. Only retired bytes
inside the selected member reach ADX. STOP drains both producer and read;
do not swap media under an attached executor.

With `--compact-monsters`, build the SDK host tool first
(`gmake -C "$KOS_BASE/utils/pvr-model-convert"`). Stage **both** generated
`files/DATA/MODEL.AFS` and `files/DATA/MONSTER.AFS` with that executable.
The original MODEL pack stays a cooker input. The new pack keeps all 837
ordinals but changes offsets, lengths and the directory hash.

Only smooth opaque arena runs use the converter's strip planner. References
include exact UVs and the original vertex index. Accept fewer strips only
after matching every oriented triangle, including duplicates. Compatible
strips share Chunk state records even when no join wins. Cutouts, blends,
animated actor strip ordinals and campaign geometry are unchanged.
`check_battle_fields.py` compares the two archives and tests the new one;
add `--original` for the unoptimized simulator control.

Stage the generated `files/UI/BATPAL.PVR` alongside `MODEL.AFS`. Stages 0
and 3 each share one palette between two small surfaces. The cooker checks
every remapped ARGB8888 value, preserving twiddled order and alpha. This
44 KiB loose file supplies four direct-to-VRAM index ranges and two palette
sectors. With `--campaign-map-models` the same file grows to 108 KiB:
the second late Stonehenge shadow mask uses two more 32 KiB ranges,
indexed against the first mask's palette. Use the file from the same
build as the generated headers. No field needs more than two of the four PAL8 banks. See the
[battle renderer](../graphics/battle_sea.md) for frame ownership.

That is eleven staged AFS archives, including four supplemental scene archives.
When the release renderer includes campaign opening, map, Practice and effect
media, `native_scene.native_textures` selects the scene-owned textures and VQ
card pages. The original eight texture file numbers stay reserved but have no
disc extents. Only the eight borrowed category-5 effect pointers remain in
`SzText`; the model resets still run before campaign and deck initialization.
Partial profiles retain the legacy loader.

For staging, use `python3 dreamcast/disc_map.py REPORT.json SEED/inputs.json`
for the relative path → SHA-256 list. Do not append the old DATA directory.
Use the current build's files first, then matching supplemental media. Add the
three matching MODULE.AFS packages and boot separately. Pass
`--compile-report REPORT.json` to `verify_disc_layout.py` to catch restored
texture merges or wrong scene digests. Replaying the previous 135 media inputs
kept 129 (including PCMLIST) and omitted 13,178 sectors of texture merges;
this is a payload comparison, not a measured CDI size.

With `DOTR_DC_SFX_BANKS`, `sfx_author.py` converts SEGRP into named
`SFX/M000.SFB`–`SFX/M682.SFB` banks. The game queues the physical monster
ordinal for the bank and checks the active XAX group before playing a cue.
The optional `--shared-monster-sfx` profile packs these into one
`SFX/MONSTER.SFA`. Sector N holds physical monster N's directory (SFA1,
archive length, cue count, sample count and N as little-endian words).
Cue indices, playback policy and loop metadata stay local. Each sample
offset addresses a sector-aligned Yamaha stream in the same file; identical
payloads share storage. Read whole sectors but transfer only the original
32-byte-rounded span to AICA. Neither side needs a resident archive index.

These are distinct from the per-card SECTL schedules. The field actor cook
also generates `actor_cues.inc` for the viewer and battle motion clocks.
Rebuild the model object with this header; do not stage it on disc.

Slot 32 uses XAX 737, physical monster 671, independently of the two battle
actors. Its camera 19 is generated in the actor plan, not held by a reusable
mesh page. Regenerate the field descriptions and AFS recipes together.

To exercise the archive readers and battle field bindings:

```sh
python3 -B dreamcast/storage/tests/check_sectl_archive.py "$KOS_BASE" /local/staged/SOUND/CARD/SECTL.AFS
python3 -B dreamcast/storage/tests/check_data_afs_runtime.py "$KOS_BASE" /local/staged /local/sealed-build-headers
python3 -B dreamcast/tests/check_stage_camera.py "$DOTR_ISO" "$KOS_BASE" sh-elf-gcc
python3 -B dreamcast/tests/check_battle_fields.py "$KOS_BASE" /local/sealed-build-headers "$DOTR_ISO" /local/staged/DATA/MODEL.AFS sh-elf-gcc
```

The field test uses SH simulation with the archive embedded as a disc fixture.
The field owner needs a contiguous reservation of 0–3 PAL8 banks, a matching
media generation, and one lease per replayable bank. Activate the colors only
when the palette is safe to replace; release after the final render completion.
The field binding test does not install a mode or simulate PVR scanout.

Generate bindings from verified manifests: original request identity to the
new named AFS and exact member/range. Do not reuse an original MRG byte offset
as an AFS offset or mechanically rename a legacy read. Load only the selected
range with the current named-file/media ownership. Read GPU-ready texture
sectors directly into their final unsampled VRAM allocation, including ranges
inside cooked archives. Keep CPU staging for data that needs decoding or
composition, not merely because the texture lives in an archive. The boot
card-frame atlas uses direct DMA by default; its staged comparison is explicit.
Publish assets only after transfer and validation; retain PVR backing until
matching render completion. Preserve the authored loading screen, fade and
independent incoming-scene readiness. A release image must reject all original
MRG names and cover every live caller, not merely contain the expected AFS
filenames. Existing loose-asset and legacy controls are not release images.

During an active retained duel, group reservations and Compact actor
claims are exclusive. A declined booking cannot fall through to an
MRG, PCK or RH0 read. [Board and arena selection](../graphics/battle_sea.md)
is separate from the available monster plans. The separate viewer recipe covers physical model 0 only: seven
CPU members and four direct 64 KiB VRAM reads from MONSTER.AFS. Run
`python3 -B dreamcast/tests/check_viewer_direct.py "$KOS_BASE" <practice-bundle>`
with SH GCC/GDB on PATH. The simulator controls the drive and PVR; it
does not prove mode-7 rendering or hardware transfer speed.
