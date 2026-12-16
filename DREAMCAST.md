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
See the [graphics audit](dreamcast/GRAPHICS_AUDIT.md) for render passes,
replay lifetimes, texture budgets and test coverage.

Use an SH-4 GCC toolchain and a matching build of the
[experimental KallistiOS fork](https://github.com/restricted-628/KallistiOS).
The current SDK base is `97a997f67e49d92a1d8e9a81ea5cdc2061a588bb`
(SH4ZAM `f3c3c017`, SH4DER `7ec21f87`, KOSMOS Maths `c5f875af`).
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

With the SDK's SH4ZAM headers (auto-detected under `--kos-base` or supplied
with `--sh4zam-headers`), model placement and shared effect coordinates use
fused transforms. Joint animation and asset formats are unchanged. With the
SDK environment loaded, run `sh dreamcast/tests/check_fused_trs.sh` for
placement and pose comparisons and `sh dreamcast/tests/check_fused_effects.sh`
for SH-4 effect checks. Relink fixed overlays against the new resident before
building a disc.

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

`--tm2x-port` also selects `--shared-media-executor`. This puts ADX and
the persistent LZ4 encoder/decoder on one carrier. Use `--compact-monsters`
with the matching actor recipes, archive and board-only `DATA/BOARDVQ.BIN`
for queued CPU block decodes and the [full-board VRAM profile](dreamcast/GRAPHICS_AUDIT.md).
Ready textures still load directly to VRAM. VMU saves use the same workers
without a separate switch. See [save memory](dreamcast/tests/save_layout.md)
and [actor storage](dreamcast/storage/AFS.md) for the buffer lifetimes.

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
Shared-window builds expect the full private outputs of `dreamcast/bgm_author.py`
and `dreamcast/sfx_author.py` (including both cooker manifests). Pass
`--sfx-banks <stage>/SFX` if SFX is not next to BGM. Use `--sectl-afs`, the
shared media executor, bank reuse, monster pool and cloud SFX options together.
The build checks 62 music IDs and 685 banks, and records the ACX and SFB2
hashes alongside the card schedules. Stage only the payloads on disc.
Use `--partial-audio` only for a focused test with reduced assets; keep
SYSTEM0 and CARD00. A partial build is not a full audio check.

With `KOS_BASE` set to the game SDK, check the selected catalogue and banks:

```sh
sh dreamcast/tests/check_bgm_routes.sh <compile-dir> <sh-elf-gcc>
python3 -B dreamcast/tests/check_sfx_banks.py <original-iso> <absolute-SFX-dir>
sh dreamcast/tests/check_sfx_wave_dma.sh <absolute-SFX-dir> <sh-elf-gcc> --full
python3 -B dreamcast/storage/tests/check_sectl_archive.py "$KOS_BASE" <SECTL.AFS>
```

The simulator checks requests and transfer plans, not audible output.

The build indexes and hashes the actual ACX volumes. At runtime libACX
resolves the requested member and libADX supplies the rate, inserted frames
and loop points. The original PCM list is an **offline cooker input**, not a
sound startup file. ADX stays on the game-owned music service. During long
draws and asset waits, the game thread calls `kosdec_adx_player_service_output`
between producer jobs. Only the normal BGM update dispatches the full player,
including held starts, end-of-track processing and the watchdog. During a
movie, the game suspends BGM and polls libTM2X on one thread. It retires
the player's AICA stream, PVR work and asynchronous ISO reads before
releasing the game file and sound barriers, including on skip.

See [Dreamcast archive migration](dreamcast/storage/AFS.md) for the
17-archive design, separation of native data from fixed DCo@ members, and
the data-packer test. `src/` and `include/` retain the compatible PS2
paths; only Integration lands shared changes in this port repository.
