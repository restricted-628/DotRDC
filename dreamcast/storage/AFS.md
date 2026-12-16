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

### Compact monster build

Add `--compact-monsters` to a first-practice build with the SDK's liblz4 archive.
Use the resulting `files/DATA/{MONSTER.AFS,ACTORS.BIN,BOARDVQ.BIN}`, generated recipes and
resident together. The original manifests are cooker inputs, not the repacked
disc. No ordinals move. Never mix the repacked archive with older recipes,
even if the member count matches.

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
pairs and sheets, by physical ID and surface number. It stops at 64 KiB per
actor or when no whole-sector saving remains. Existing VQ and graded alpha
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

With `--sectl-afs`, startup authenticates the four directory sectors of
`SOUND/CARD/SECTL.AFS` before starting sound. libAFS opens that directory
and resolves each card ID; the existing named-sector queue reads the selected
2 KiB record and checks its per-card digest before publication. There is no
generated sector table or MRG fallback in this profile.

The shared-window profile mounts the three module directories through libAFS.
It admits exactly the original occupied slots (683 B, 78 C, one M), checks the
same-link package sizes and rejects duplicate, missing or unexpected slots.
The one 56 KiB execution window, package digest check and render loans are
unchanged. Directory lookup does not load or execute a module.

The selected campaign/Practice build mounts seven more archives:
`MODEL`, `MONSTER`, `CAMSTONE`, `CAMDIAL`, `POSTDIAL`, `CAMSTAT` and `STAGECAM`.
The build authenticates the cooker headers and matches each extent to its
AFS ordinal and sector within that member. On boot libAFS resolves only the
needed ordinals from the authenticated directories. The existing CPU and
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
report for the retained rows (8 bytes per offset/length pair). Additional
recipes can reuse a row. Overlays retain 762 offsets (3,048 bytes). The
largest temporary directory prefix is 90,112 bytes for MONSTER and is freed
at mount. These are source allocation sizes, not measured game peaks.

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
The retained title, campaign, deck, gallery and duel scenes use scene-specific
textures and card pages. A remaining `SzText_LoadMerge` in a debug mode or
partial profile does not establish that the full renderer needs that MRG.
Overlay materials must be accounted for at each effect's own draw boundary.

With `DOTR_DC_SFX_BANKS`, `sfx_author.py` converts SEGRP into named
`SFX/M000.SFB`–`SFX/M682.SFB` banks. The game queues the physical monster
ordinal for the bank and checks the active XAX group before playing a cue.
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
