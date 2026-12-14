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
The current SDK base is `49b428cd3d51ea6246eeafabcb218f10bcdde3d5`
(SH4ZAM `a17a33e8`, SH4DER `2e128b0a`, KOSMOS Maths `3e2b2d96`).
Practice checks the exact SH4DER archive. With the fork's GCC 16.2
Dreamcast environment (`-O2 -m4-single`), normalize paths and use a
deterministic archive (some toolchains embed timestamps by default):

```sh
gmake -B -C "$KOS_BASE/addons/libsh4der" CFLAGS="-g0 -ffile-prefix-map=$KOS_BASE=/kos"
(
    set -e
    cd "$KOS_BASE/addons/libsh4der"
    lib=../lib/dreamcast/libsh4der.a
    sh-elf-ar t "$lib" | sed 's|^|.build/|' | xargs sh-elf-ar rcsD "$lib"
)
```

The opening and endings use TrueMotion 2X video and Duck DK4 stereo audio
in AVI. Build the SDK player with
`gmake -C "$KOS_BASE/addons/libkosdec" tm2x-install`. With FFmpeg and the
SDK's `tm2xenc` and `dk4enc` tools available, prepare a fresh private directory:

```sh
python3 -B dreamcast/prepare_movies.py "$ORIGINAL_ISO" "$MOVIES" \
    --tools "$KOS_BASE/addons/libkosdec/tools/.build"
```

Pass `--tm2x-port "$PORT" --movie-assets "$MOVIES"` with the checked ADX/ACX
music options. Stage the three files under `$MOVIES/files/MOVIE/` using
`$MOVIES/inputs.json` in place of the old SFD rows. A fresh game link and
matching fixed overlay packages are required before building a disc.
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

Add `--campaign-map-models` to that profile for the retained campaign
map, leader, rival preview and late Stonehenge events. Use the matching
generated `UI/BATPAL.PVR` and model tables together. The map and late
stones take turns using one PAL8 bank. A mixed-material fade resolves a
cropped map and leader before blending it over the map once.

Campaign Help uses the native duel board with the selected lesson's decks.
Regenerate `UI/LESSON.PVR` with `practice_lesson_pages.inc` as a pair.
The five lessons share one 32 KiB atlas; the header holds the message
tokens, including alternate card names and the Maple button positions.

Run `sh dreamcast/tests/check_campaign_map.sh "$ORIGINAL_ELF"` for the
placement comparison and `sh dreamcast/tests/check_campaign_map_world.sh
"$COMPILE_DIR"` for frame ownership with controlled rendering endpoints.

Check the source pixels and the SH-4 window owner independently:

```sh
python3 -B dreamcast/tests/check_practice_palette.py <practice-bundle> <opening-bundle>
KOS_BASE=<sdk> sh dreamcast/tests/check_practice_palette.sh <compile-dir>
```

For native music, pass `--bgm-volumes <stage>/BGM` with `--adx-bgm`.
The build indexes and hashes the actual ACX volumes. At runtime libACX
resolves the requested member and libADX supplies the rate, inserted frames
and loop points. The original PCM list is an **offline cooker input**, not a
sound startup file. ADX stays on the game-owned music service. During a
movie, the game suspends BGM and polls libTM2X on one thread. It retires
the player's AICA stream, PVR work and asynchronous ISO reads before
releasing the game file and sound barriers, including on skip.

See [Dreamcast archive migration](dreamcast/storage/AFS.md) for the
17-archive design, separation of native data from fixed DCo@ members, and
the data-packer test. `src/` and `include/` retain the compatible PS2
paths; only Integration lands shared changes in this port repository.
