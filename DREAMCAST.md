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
The release renderer SDK base is `91f36c616788debf08b4de3eb8c5925729c11cfe`
(SH4ZAM `cd3a6f2d`, SH4DER `a2059d3c`, KOSMOS Maths `e119f736`).
Re-source the environment and rebuild the kernel and addons together.
The driver owns submission, tickets and VRAM. High-level graphics, including
Chunk, now link from `libPVR.a`. The native scene records its hash alongside
the other graphics archives. Existing Chunk assets do not need conversion.
Keep the game ADX adapter and native TM2X stride extension. This SDK already
handles odd strip restarts in KOSMOS; do not apply the old Compact workaround.
Rebuild libsh4zam with both the C and assembly memory routines. The previous
`f37e5146`, `f10518f5` and `97a997f6` archive pairs are still accepted.
Practice checks the exact SH4DER archive for each SDK. With the fork's GCC 16.2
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
for SH-4 effect checks. Add `--ftrv` to the latter to check the in-place
matrix array path, non-axis rotations and XMTRX preservation.
This requires a `sh-elf-run` that executes FTRV; stock GNU GDB 17.1 prints
the instruction without applying it. For the combined regression run
`python3 dreamcast/tests/check_ps2_surface.py BUILD MEMBERS --ci` with
the corrected simulator on PATH. This checks both effects cases and
rejects double conversions across the resident, adapters and overlays.
Relink fixed overlays against the new
resident before building a disc.

The optimized shared-window disc build defines `NDEBUG` for renderer
translation units because SH4ZAM checks FPU mode in its inline functions.
Use `--renderer-asserts` for a checked comparison with the same optimization
settings. Development services, standalone diagnostics, tests and the
Practice replay cache's borrower assertions remain checked. The compile
report records the selection as `release_renderer`.

The opening and endings use TrueMotion 2X video and Duck DK4 stereo audio
in AVI. Build the SDK player with
`gmake -C "$KOS_BASE/addons/libkosdec" tm2x-install`. With FFmpeg and the
SDK's `tm2xenc` and `dk4enc` tools available, prepare a fresh private directory:

```sh
python3 -B dreamcast/prepare_movies.py "$ORIGINAL_ISO" "$MOVIES" \
    --tools "$KOS_BASE/addons/libkosdec/tools/.build"
```

For the 80-minute CD-R profile, add `--target-bytes 20500` to the movie
cooker. This lowers the video encoder's per-picture target (default 33100),
not a hard limit. Resolution, frame rate and interleaved DK4 stay unchanged.
Check the final track end LBA, not the raw CDI file size, for disc fit.
Pass `--mkdcdisc-cdi --cd-r-sectors 359850` to
`dreamcast/storage/tools/verify_disc_layout.py` for a conservative
80-minute check, or substitute the blank's actual writable sector count.

For an experimental native-resolution disc, add `--native-movies` to
**both** `prepare_movies.py` and `compile_c.py`. Use the matched KOSdec
tools with `--detail` support and a port with `kosdec_tm2x_create_strided`.
The cooker keeps the original 640×448 pictures at 30 fps and the same DK4
audio. The player uses 640-pixel PVR stride during movie ownership. This
increases upload size from 352 to 560 KiB per picture. Verify disc fit
and playback separately; 512×352 remains the default.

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

With `--kos-base`, the default **disc** profile keeps IRQs, the console,
controllers, VMUs and the GD-ROM filesystem. It omits dcload (including
`/pc`), networking, extra Maple drivers, RAM/ROM disks and random devices.
Use `--development-services` at compile time for the previous KOS defaults
without the MMU. Recompile and relink the resident and all overlays together
when switching profiles. `startup_link.py` checks the boot object hash and
audits the disc ELF for missing or unwanted providers. Run
`python3 -B dreamcast/tests/check_disc_services.py` in the SDK environment
to cross-link both boot profiles without game assets.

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

For CD-R, add `--shared-monster-sfx` to `compile_c.py`. Supply all 685
original cooked banks as above. Stage only `SYSTEM0.SFB`, `CARD00.SFB`
and the compile output `files/SFX/MONSTER.SFA` under `SFX/`. Use the
matching executable and disc hashes. This changes disc access patterns;
compare cold battle load times on hardware before making it the default.

With `KOS_BASE` set to the game SDK, check the selected catalogue and banks:

```sh
sh dreamcast/tests/check_bgm_routes.sh <compile-dir> <sh-elf-gcc>
python3 -B dreamcast/tests/check_sfx_banks.py <original-iso> <absolute-SFX-dir>
sh dreamcast/tests/check_sfx_wave_dma.sh <absolute-SFX-dir> <sh-elf-gcc> --full
sh dreamcast/tests/check_sfx_wave_dma.sh <absolute-SFX-dir> <sh-elf-gcc> --full --shared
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
