# DotRDC Dreamcast source

This is the Dreamcast retarget of the recovered NTSC-U game source
(`SLUS_205.15`), not a playable release. The shared game code, platform
changes, cookers and validation tools are versioned together. The reference
upstream decompilation is [kira-502/dotr-decomp](https://github.com/kira-502/dotr-decomp)
at `03cd12eb3a78228b10277a1fdb161998e1c37778`. See
`LICENSE.decomp` and `THIRD_PARTY_NOTICES.md` for provenance; the
project's original license file does not replace those notices.

Game models, textures, audio, movies, disc images and SDK binaries are not
included. Supply a locally owned NTSC-U disc. Generate all derived asset
packs and generated game tables in a local build or staging directory.

Use an SH-4 GCC toolchain and a matching build of the
[experimental KallistiOS fork](https://github.com/restricted-628/KallistiOS).
The selected game experiments were built with a previously pinned SDK;
changing that pin requires a rebuild of the game and its addon consumers.
`python3 -B dreamcast/compile_c.py --help` lists the compiler, SDK, original
disc and cooked-input options. A per-unit compile or the split-overlay pilot
does not establish a playable, stock-memory link.

With `--first-practice-assets`, also stage the generated
`<compile-dir>/files/UI/PRACPAL.PVR` at `/cd/UI/PRACPAL.PVR`. Keep the
campaign HUD and monster archive. The two point-sampled practice HUDs use
private ARGB1555 VQ codebooks, leaving PAL8 banks 0 and 1 for selected
static actor surfaces. The leader pair selects the palette; animated
surfaces retain their original format. This does not require PAL8+VQ
hardware support.

Check the source pixels and the SH-4 window owner independently:

```sh
python3 -B dreamcast/tests/check_practice_palette.py <practice-bundle> <opening-bundle>
KOS_BASE=<sdk> sh dreamcast/tests/check_practice_palette.sh <compile-dir>
```

For native music, pass `--bgm-volumes <stage>/BGM` with `--adx-bgm`.
The build indexes and hashes the actual ACX volumes. At runtime libACX
resolves the requested member and libADX supplies the rate, inserted frames
and loop points. The original PCM list is an **offline cooker input**, not a
sound startup file. The opening and both endings use the same libSFD player
with native SFD paths. File ownership, PVR display retirement and checked
AICA stop still apply across transitions.

See [Dreamcast archive migration](dreamcast/storage/AFS.md) for the
17-archive design, separation of native data from fixed DCo@ members, and
the data-packer test. `src/` and `include/` retain the compatible PS2
paths; only Integration lands shared changes in this port repository.
