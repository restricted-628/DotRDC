# Dreamcast disc archive migration

The NTSC-U disc inventory (`disc_files.txt`) contains 17 MRG files.
The Dreamcast release uses an AFS of the same stem in the same directory
for each of them. Original files remain PC-side cooker inputs only. An
AFS is not the original MRG renamed or nested as a single payload.

| Original path family | Dreamcast contents |
| --- | --- |
| `DATA/{B,C,M}MODULE.AFS` | Fixed P1 DCo@ members and original physical ordinal holes. Verify canonical packages with `dreamcast/effects/overlay_afs.py`; match group and active slot, never pre-load an archive. |
| `DATA/{ICON,TEXSYS,TEXEFF,TEXANM,TEXEVE,TEXETC,PICMINI,PICPACK,PICTURE}.AFS` | Bounded cooked UI, texture, animation, and portrait ranges. Prefer verified indexed/VQ layouts when they save bytes without changing the presentation. |
| `DATA/{STAGECAM,MODEL,MONSTER}.AFS` | Camera and model inputs selected by authored IDs; prepared Compact geometry, motion and native textures in independently loadable ranges. |
| `SOUND/CARD/SECTL.AFS`, `SOUND/MONSTER/SEGRP.AFS` | Authored controls and native sound bank ranges. Preserve cue, timing, loop and voice ownership; separate from executable overlays. |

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
generated sector table or MRG fallback in this profile. Other archives are
not implicitly converted by this switch.

To verify all 1,000 cue IDs and the failure paths against the selected archive:

```sh
python3 -B dreamcast/storage/tests/check_sectl_archive.py "$KOS_BASE" /local/staged/SOUND/CARD/SECTL.AFS
```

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
