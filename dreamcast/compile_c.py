"""Compile every game C unit separately; this is not a link or runtime test."""
import argparse
import collections
import concurrent.futures
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
from resident_names import emit
from core_sources import (PS2_BOOT_SOURCES, PS2_DEVICE_SOURCES, PS2_LIBC_SOURCES,
                          PS2_VU_SOURCES, ps2_movie_sources, ps2_sources, pvr_archive)
from native_components import build as build_native_components, renderer_flags

ROOT = Path(__file__).resolve().parents[1]
FLAGS = ["-ml", "-m4-single", "-Wa,--isa=sh4", "-std=gnu17", "-O0",
         "-ffreestanding", "-fno-strict-aliasing", "-fkeep-static-functions",
         "-fdiagnostics-color=never", "-Werror=return-local-addr",
         "-Werror=overflow", "-DDOTR_DREAMCAST",
         "-Iinclude", "-Isrc"]


def resident_flags(flags, shared_window):
    """Optimize the executable, not the standalone recovery diagnostics."""
    result = flags.copy()
    if shared_window:
        # Recovered counters wrap; preserve signed arithmetic and the
        # established FP operation order used by SH4ZAM and game logic.
        i = result.index("-O0")
        result[i:i + 1] = ["-Os", "-ffp-contract=off", "-fwrapv"]
    return result


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default="sh-elf-gcc")
    parser.add_argument("--jobs", type=int, default=3)
    parser.add_argument("--pvr-trace", action="store_true",
                        help="log per-scene display timing and VRAM pressure (diagnostic only)")
    parser.add_argument("--tm2x-port",type=Path,
                        help="matched KOSdec bundle (stage/ and link-support/dreamcast/)")
    parser.add_argument("--movie-assets",type=Path,
                        help="full output directory from prepare_movies.py")
    parser.add_argument("--native-movies", action="store_true",
                        help="use 640x448 movies with the KOSdec X32-stride player")
    parser.add_argument("--sections", action="store_true",
                        help="split game functions and data for a reachability or executable link")
    parser.add_argument("--stock-overlay-pilot", action="store_true",
                        help="experimental non-playable C400/C401 split build; never retain module bodies in the resident")
    parser.add_argument("--shared-overlay-window", action="store_true",
                        help="compile the split resident for the full shared-window catalogue")
    parser.add_argument("--sectl-afs", type=Path,
                        help="select the verified private SECTL.AFS instead of the legacy cue archive")
    parser.add_argument("--kos-base", type=Path, help="compile the live KOS disc backend against this checkout")
    parser.add_argument("--development-services", action="store_true",
                        help="keep KOS default peripherals, filesystems and dcload for development")
    parser.add_argument("--renderer-asserts", action="store_true",
                        help="retain SH4ZAM assertions in the optimized disc renderer")
    parser.add_argument("--sh4zam-headers", type=Path,
                        help="include root of the pinned SH4ZAM used by the native math providers")
    parser.add_argument("--native-assets", nargs=3, type=Path,
                        metavar=("CARD_TEXT_DIR", "FRAME_ATLAS", "TITLE_CHUNKS"),
                        help="explicit approved private asset inputs for the native scene objects")
    parser.add_argument("--campaign-opening-assets", type=Path,
                        help="select the native campaign opening with the verified private bundle")
    parser.add_argument("--board-shadows", action="store_true",
                        help="Compare opaque terrain contact shadows using the pass-zero modifier list")
    parser.add_argument("--first-practice-assets", type=Path,
                        help="select the authored first Practice Duel owner's private asset bundle")
    parser.add_argument("--scene-banks", action="store_true",
                        help="use libOVL for narration, title, Stonehenge, portraits and shared UI")
    parser.add_argument("--narration-bank", action="store_true",
                        help="use libOVL direct texture reads for the five opening plates")
    parser.add_argument("--compact-monsters", action="store_true",
                        help="cook actor LZ4, board VQ and arena strips; uses meshoptimizer v1.0 for board LOD "
                             "when installed (set DOTR_MESHOPTIMIZER to the source directory)")
    parser.add_argument("--campaign-map-models", action="store_true",
                        help="enter the retained campaign map after departure or on a saved campaign return")
    parser.add_argument("--practice-effect-assets", type=Path,
                        help="select typed Practice effects, retained campaign/custom duel boards and arena callbacks")
    parser.add_argument("--vmu-file-picker", action=argparse.BooleanOptionalAction,
                        help="three-file Save/Continue picker (default for native builds)")
    atlas = parser.add_mutually_exclusive_group()
    atlas.add_argument("--compare-direct-card-atlas", action="store_true",
                       help="use direct GD→VRAM for the card atlas (now the default)")
    atlas.add_argument("--compare-staged-card-atlas", action="store_true",
                       help="diagnostic: stage the card atlas in RAM instead of direct GD→VRAM")
    parser.add_argument("--rose-assets", nargs=2, type=Path, metavar=("ROSE_LAYOUT", "TROSES_BIN"),
                        help="approved rose manifest or title_roses.generated.h, and matching mesh pack")
    parser.add_argument("--title-scene", nargs=4, type=Path,
                        metavar=("TITLE_PVR", "ROSE_RANGES", "LOADING_LAYOUT", "LOADING_PVR"),
                        help="verified title and loading inputs; loading layout is the approved manifest or loading.generated.h")
    parser.add_argument("--adx-bgm",nargs=3,type=Path,metavar=("ACX_SOURCE","ADX_ARCHIVE","ACX_ARCHIVE"),
                        help="use the native music backend with these explicit SH-4 addon inputs")
    parser.add_argument("--bgm-volumes", type=Path, help="staged BGM directory for native cue admission")
    parser.add_argument("--sfx-banks", type=Path,
                        help="SFB2 cooker output (defaults to SFX beside BGM for shared-window builds)")
    parser.add_argument("--shared-monster-sfx", action="store_true",
                        help="replace 683 monster banks with files/SFX/MONSTER.SFA")
    parser.add_argument("--partial-audio", action="store_true",
                        help="explicitly allow a reduced music and bank set for focused tests")
    parser.add_argument("--checked-bgm-restart",action="store_true",
                        help="select checked BGM restart from the matched private media bundle")
    parser.add_argument("--shared-media-executor", action="store_true",
                        help="share the game executor between ADX and LZ4 jobs (implied by --tm2x-port)")
    parser.add_argument("--flycast-bank-reuse",action="store_true",
                        help="enable same-owner monster SFB reload on the qualified Flycast mixer")
    parser.add_argument("--flycast-monster-pool",action="store_true",
                        help="enable checked full-length monster and stage-7 SYSTEM0 cues on the qualified Flycast mixer")
    parser.add_argument("--flycast-cloud-sfx",action="store_true",
                        help="enable the checked cloud-pair provider on the qualified Flycast mixer")
    parser.add_argument("--original-disc", type=Path, help="original cooked US ISO for the retail LBA namespace")
    parser.add_argument("--effect-elf", type=Path,
                        help="bind manifest overlay entries using your original NTSC-U ELF")
    parser.add_argument("--effect-modules", type=Path,
                        help="bind verified numeric overlay tables from your original modules")
    args = parser.parse_args()
    release_renderer = args.shared_overlay_window and not (
        args.development_services or args.renderer_asserts)
    if args.pvr_trace and not args.kos_base:
        parser.error("--pvr-trace requires --kos-base")
    if args.development_services and not args.kos_base:
        parser.error("--development-services requires --kos-base")
    if bool(args.tm2x_port) != bool(args.movie_assets):
        parser.error("--tm2x-port and --movie-assets must be selected together")
    if args.native_movies and not args.tm2x_port:
        parser.error("--native-movies requires --tm2x-port and --movie-assets")
    if args.tm2x_port:
        args.shared_media_executor = True
        args.checked_bgm_restart = True
    if bool(args.adx_bgm) != bool(args.bgm_volumes):
        parser.error("--adx-bgm and --bgm-volumes must be selected together")
    if args.adx_bgm and args.shared_overlay_window and not args.sfx_banks:
        args.sfx_banks = args.bgm_volumes.parent / "SFX"
    if args.partial_audio and not args.sfx_banks:
        parser.error("--partial-audio requires a bank directory")
    full_audio = bool(args.sfx_banks and not args.partial_audio)
    if args.shared_monster_sfx and not full_audio:
        parser.error("--shared-monster-sfx requires the complete SFB2 catalogue")
    if args.sfx_banks and not (args.kos_base and args.adx_bgm):
        parser.error("--sfx-banks requires --kos-base and --adx-bgm")
    if full_audio and not (args.sectl_afs and args.shared_media_executor and
                           args.flycast_monster_pool and args.flycast_cloud_sfx):
        parser.error("full audio requires --sectl-afs, --shared-media-executor, "
                     "--flycast-monster-pool and --flycast-cloud-sfx")
    if args.stock_overlay_pilot and not (args.sections and args.kos_base and args.effect_modules):
        parser.error("--stock-overlay-pilot requires --sections, --kos-base and --effect-modules")
    if args.shared_overlay_window and not (args.stock_overlay_pilot and args.sectl_afs):
        parser.error("--shared-overlay-window requires --stock-overlay-pilot and --sectl-afs")
    if args.first_practice_assets and not args.campaign_opening_assets:
        parser.error("--first-practice-assets requires the native opening profile")
    if args.board_shadows and not args.first_practice_assets:
        parser.error("--board-shadows requires --first-practice-assets")
    if args.scene_banks and not args.campaign_opening_assets:
        parser.error("--scene-banks requires --campaign-opening-assets")
    if args.narration_bank and not args.campaign_opening_assets:
        parser.error("--narration-bank requires --campaign-opening-assets")
    if args.compact_monsters and not args.first_practice_assets:
        parser.error("--compact-monsters requires --first-practice-assets")
    if args.campaign_map_models and not args.first_practice_assets:
        parser.error("--campaign-map-models requires --first-practice-assets")
    if args.practice_effect_assets and not args.first_practice_assets:
        parser.error("--practice-effect-assets requires --first-practice-assets")
    if args.campaign_opening_assets and not args.shared_overlay_window:
        parser.error("--campaign-opening-assets requires the full shared overlay window")
    if args.sectl_afs and not args.kos_base:
        parser.error("--sectl-afs requires the Dreamcast --kos-base file queue")
    if args.vmu_file_picker is None:
        args.vmu_file_picker = bool(args.kos_base and args.native_assets)
    if args.vmu_file_picker and not (args.kos_base and args.native_assets):
        parser.error("--vmu-file-picker requires --kos-base and --native-assets with the VMU text pack")
    if args.checked_bgm_restart and not (args.adx_bgm and args.tm2x_port):
        parser.error("--checked-bgm-restart requires --adx-bgm and --tm2x-port")
    if args.shared_media_executor and not (args.kos_base and args.checked_bgm_restart):
        parser.error("--shared-media-executor requires --kos-base and --checked-bgm-restart")
    media_workers = ("media_executor", "adx_buffered_input") if args.shared_media_executor else ()
    compile_flags = FLAGS + (["-ffunction-sections","-fdata-sections"] if args.sections else [])
    if args.flycast_cloud_sfx:
        compile_flags.append("-DDOTR_DC_FLYCAST_CLOUD_SFX")
    monster_flags = []
    if args.flycast_monster_pool:
        if not (args.kos_base and args.flycast_bank_reuse):
            parser.error("--flycast-monster-pool requires --kos-base and --flycast-bank-reuse")
        monster_flags = ["-DDOTR_DC_FLYCAST_BANK_REUSE",
                         "-DDOTR_DC_FLYCAST_MONSTER_SFX",
                         "-DDOTR_DC_FLYCAST_MONSTER_SOURCE_CACHE",
                         "-DDOTR_DC_FLYCAST_MONSTER_POOL"]
        compile_flags.extend(monster_flags)
    cc = shutil.which(args.cc)
    if not cc or args.jobs < 1:
        parser.error("supply an SH-4 GCC and a positive job count")
    if args.kos_base and not (args.original_disc and args.effect_elf):
        parser.error("--kos-base requires --original-disc and --effect-elf")
    sh4zam_headers = args.sh4zam_headers
    if sh4zam_headers is None and args.kos_base is not None:
        default_headers = args.kos_base / "addons/libsh4zam/upstream/include"
        if (default_headers / "sh4zam/shz_vector.h").is_file():
            sh4zam_headers = default_headers
    if args.kos_base and sh4zam_headers is None:
        parser.error("supply the pinned SH4ZAM include root with --sh4zam-headers")
    if bool(args.kos_base) != bool(args.native_assets):
        parser.error("--kos-base requires --native-assets, and vice versa")
    if (args.compare_direct_card_atlas or args.compare_staged_card_atlas) and not args.native_assets:
        parser.error("card atlas comparisons require --native-assets")
    if args.kos_base and not (args.rose_assets and args.title_scene):
        parser.error("--kos-base requires --rose-assets and --title-scene")
    if (args.rose_assets or args.title_scene) and not args.native_assets:
        parser.error("--rose-assets and --title-scene require --native-assets")
    if args.flycast_bank_reuse and not args.kos_base:
        parser.error("--flycast-bank-reuse requires --kos-base")
    if args.flycast_cloud_sfx and not args.kos_base:
        parser.error("--flycast-cloud-sfx requires --kos-base with the checked restart archive")
    music=None
    if args.adx_bgm:
        if not args.kos_base:
            parser.error("--adx-bgm requires --kos-base")
        acx,adxlib,acxlib=(p.resolve() for p in args.adx_bgm)
        adx=args.kos_base/"addons/libkosdec/libADX"
        headers=[p for base in (adx,acx) for p in sorted((base/"include/kosdec").glob("*.h"))]
        if not all(p.is_file() for p in (acx/"include/kosdec/acx.h",adx/"include/kosdec/adx_player.h",adxlib,acxlib)):
            parser.error("missing ADX/ACX headers or archives")
        music=dict(object="kos_bgm.o",checked_restart=args.checked_bgm_restart,
                   archives={str(p):hashlib.sha256(p.read_bytes()).hexdigest()
                   for p in (adxlib,acxlib)},headers={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in headers})
    movie=None
    if args.tm2x_port:
        if not music: parser.error("--tm2x-port requires --kos-base and --adx-bgm")
        port=args.tm2x_port.resolve()
        from prepare_movies import disc_assets
        movie_assets = disc_assets(args.movie_assets, native=args.native_movies)
        stage=port/"stage"
        libs=stage/"lib/dreamcast"
        support=port/"link-support/dreamcast"
        digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
        if digest(libs/"libADX.a")!=digest(adxlib) or digest(libs/"libACX.a")!=digest(acxlib):
            parser.error("game music and movie must use the same ADX and ACX archives")
        if digest(support/"libkallisti.a")!=digest(args.kos_base/"lib/dreamcast/libkallisti.a"):
            parser.error("movie kernel must match the selected KOS build")
        if digest(support/"libsh4zam.a")!=digest(args.kos_base/"addons/lib/dreamcast/libsh4zam.a"):
            parser.error("movie memory backend must match the selected SH4ZAM build")
        if args.checked_bgm_restart:
            checked_headers = ["adx_stream.h", "adx_player.h", "adx_compat_service.h"]
            if args.shared_media_executor:
                checked_headers.append("adx_borrowed_producer.h")
            for name in checked_headers:
                bundled=stage/"include/kosdec"/name
                selected=adx/"include/kosdec"/name
                if not bundled.is_file() or not selected.is_file() or digest(bundled)!=digest(selected):
                    parser.error(f"checked BGM requires the selected KOS ADX header: {name}")
        movie_headers = {}
        for lib in ("libTM2X", "libDuck"):
            base = args.kos_base.resolve()/"addons/libkosdec"/lib/"include/kosdec"
            for header in sorted(base.glob("*.h")):
                bundled = stage/"include/kosdec"/header.name
                if not bundled.is_file() or digest(bundled) != digest(header):
                    parser.error(f"movie bundle does not match {lib}: {header.name}")
                movie_headers[str(bundled)] = digest(bundled)
        if args.native_movies:
            stride_header = stage/"include/kosdec/tm2x_stride.h"
            if not stride_header.is_file():
                parser.error("--native-movies requires libTM2X with tm2x_stride.h")
            movie_headers[str(stride_header)] = digest(stride_header)
        movie=dict(object="kos_tm2x.o",native=args.native_movies,archives={str(p):digest(p) for p in
                   (libs/"libTM2X.a",libs/"libDuck.a",support/"libsh4zam.a",support/"libkallisti.a")},
                   headers=movie_headers)
    all_sources = {p.relative_to(ROOT) for p in (ROOT / "src").rglob("*.c")}
    excluded_ps2_vu = sorted(all_sources & PS2_VU_SOURCES)
    # The Sony player contains direct EE DMAC/IPU register accesses even in
    # units which compile successfully as SH-4 C. Never offer it as a provider.
    excluded_ps2_movie = ps2_movie_sources(all_sources)
    sources = sorted(all_sources - ps2_sources(all_sources))
    if args.shared_overlay_window:
        sources = [p for p in sources if p.parts[1] != "mod"]
    elif args.stock_overlay_pilot:
        from effects.build_pilot_members import PAIR
        sources = [p for p in sources if p.parts[1] != "mod" or p.stem in PAIR]
    if not sources:
        raise SystemExit("no game source found")
    out = ROOT / "build" / "dreamcast"
    out.mkdir(parents=True, exist_ok=True)
    dest = Path(tempfile.mkdtemp(prefix="compile-", dir=out))
    print(dest, flush=True)
    imported = emit(ROOT, dest / "dotr_resident_aliases.generated.h")
    native_scene = None
    native_sources = []
    sectl = None
    if args.kos_base:
        # Reject incomplete media before building the scene and game objects.
        if music:
            from bgm_volumes import emit as index_bgm
            profiles = set()
            audio = index_bgm(acx, args.bgm_volumes, dest, full=full_audio, profiles=profiles)
            music["fixed_adx_24000_500"] = full_audio and profiles == {(24000, 500)}
            if args.sfx_banks:
                from audio_inputs import sound_banks
                audio.update(sound_banks(args.sfx_banks, partial=args.partial_audio))
                if args.shared_monster_sfx:
                    import monster_sfx
                    monster_sfx.select(args.sfx_banks, dest/"files", audio)
        native_scene, native_sources = build_native_components(
            ROOT, args.kos_base, cc, dest, args.native_assets, not args.compare_staged_card_atlas,
            args.rose_assets, args.title_scene, sh4zam_headers, args.original_disc,
            vmu_picker=args.vmu_file_picker, campaign_opening=args.campaign_opening_assets,
            first_practice=args.first_practice_assets, practice_effect_assets=args.practice_effect_assets,
            retail_elf=args.effect_elf, campaign_map=args.campaign_map_models,
            compact_monsters=args.compact_monsters, shared_media_executor=args.shared_media_executor,
            narration_bank=args.narration_bank or args.scene_banks, scene_banks=args.scene_banks,
            release_renderer=release_renderer, replay_trace=args.pvr_trace, board_shadows=args.board_shadows)
        native_scene["board_shadows"] = args.board_shadows
        graphics = pvr_archive(args.kos_base)
        if graphics:
            native_scene["archives"][str(graphics)] = hashlib.sha256(graphics.read_bytes()).hexdigest()
        if movie:
            native_scene["disc_asset_sha256"].update(movie_assets)
            native_sources.append(ROOT / "dreamcast/prepare_movies.py")
        if args.sectl_afs:
            from effects.sectl_afs import emit as emit_sectl, build_reader
            generated_sectl = dest / "sectl_afs.generated.h"
            sectl = emit_sectl(args.sectl_afs, generated_sectl)
            reader, libafs = build_reader(ROOT, args.kos_base, cc, dest)
            native_scene["objects"].extend((reader.name, "archive_directory.o"))
            native_scene["archives"][str(libafs)] = hashlib.sha256(libafs.read_bytes()).hexdigest()
            for name in ("Makefile", "src/afs.c", "include/kosdec/afs.h"):
                rel = "addons/libkosdec/libAFS/" + name
                native_scene["sdk_sha256"][rel] = hashlib.sha256((args.kos_base / rel).read_bytes()).hexdigest()
            native_scene["disc_asset_sha256"][sectl["path"]] = sectl["sha256"]
            native_sources.extend((ROOT / "dreamcast/effects/sectl_afs.py", generated_sectl,
                                   ROOT / "dreamcast/storage/sectl_archive.c", reader,
                                   ROOT / "dreamcast/storage/archive_directory.c", dest / "archive_directory.o"))
        if music:
            native_scene["disc_asset_sha256"].update(audio)
            if args.shared_monster_sfx:
                native_sources.extend((ROOT/"dreamcast/monster_sfx.py", dest/"files"/monster_sfx.PATH))
            if args.sfx_banks:
                native_scene["audio_profile"] = "partial" if args.partial_audio else "full"
            native_sources.extend((ROOT/"dreamcast/audio_inputs.py", ROOT/"dreamcast/bgm_volumes.py", dest/"bgm_volumes.generated.h",
                                   ROOT/"dreamcast/platform/bgm_member.h", ROOT/"dreamcast/platform/bgm_disc.inc"))
        backends = ("kos_disc", "kos_hsync", "kos_display", "kos_boot_services", "kos_pad", "kos_sfx", "kos_voice")
        backends += (("kos_bgm",) if music else ()) + (("kos_tm2x",) if movie else ()) + media_workers
        for backend in backends:
            media_backend = backend in (*media_workers, "kos_bgm", "kos_tm2x")
            boot_flags = ["-DDOTR_DC_DEVELOPMENT_SERVICES"] if args.development_services else ["-fdata-sections"]
            subprocess.run([cc, "-ml", "-m4-single", "-std=gnu17", "-O2", "-ffunction-sections",
                            *(boot_flags if backend == "kos_boot_services" else []),
                            *(["-DDOTR_BOARD_SHADOWS"] if args.board_shadows and backend=="kos_display" else []),
                            *(["-DDOTR_DC_TM2X"] if movie and backend=="kos_display" else []),
                            *(["-DDOTR_DC_TM2X_NATIVE"] if args.native_movies and backend=="kos_tm2x" else []),
                            *(["-DDOTR_DC_BGM_CHECKPOINT"] if args.shared_media_executor and backend=="kos_display" else []),
                            *(["-DDOTR_DC_PVR_TRACE", "-isystem", str(sh4zam_headers.resolve()),
                               *(["-DNDEBUG"] if release_renderer else [])]
                              if args.pvr_trace and backend=="kos_display" else []),
                            *(["-I"+str(dest), "-DDOTR_DC_ADX_BGM", "-DDOTR_DC_SFX_BANKS",
                               "-DDOTR_DC_SFX_VOICES"] if backend=="kos_bgm" else []),
                            *(["-DDOTR_DC_FIXED_ADX_24000_500"]
                              if backend=="kos_bgm" and music["fixed_adx_24000_500"] else []),
                            *(["-DDOTR_DC_VMU_FILE_PICKER"]
                              if args.vmu_file_picker and backend == "kos_display" else []),
                            *((monster_flags or ["-DDOTR_DC_FLYCAST_BANK_REUSE"])
                              if args.flycast_bank_reuse and backend in ("kos_sfx","kos_voice") else []),
                            *(["-I"+str(args.kos_base/"kernel/arch/dreamcast/sound/arm")]
                              if args.flycast_monster_pool and backend=="kos_sfx" else []),
                            *(["-DDOTR_DC_FLYCAST_CLOUD_SFX",
                               "-I"+str(args.kos_base/"kernel/arch/dreamcast/sound")]
                              if args.flycast_cloud_sfx and backend=="kos_sfx" else []),
                            *(["-DDOTR_DC_BGM_CHECKED_RESTART","-matomic-model=soft-gusa",
                               "-ffreestanding","-fdata-sections","-fno-strict-aliasing","-Isrc",
                               "-D_arch_sub_pristine","-D__DREAMCAST__"]
                              if args.checked_bgm_restart and backend=="kos_bgm" else []),
                            *(["-DDOTR_DC_SHARED_MEDIA_EXECUTOR", "-Iinclude/dreamcast",
                               "-matomic-model=soft-gusa", "-D_arch_sub_pristine", "-D__DREAMCAST__"]
                              if args.shared_media_executor and (media_backend or backend=="kos_boot_services") else []),
                            *(["-I"+str(stage/"include")] if movie and media_backend else
                              ["-I"+str(adx/"include"),"-I"+str(acx/"include")] if backend=="kos_bgm" else []),
                            "-Iinclude", "-I"+str(args.kos_base/"include"), "-I"+str(args.kos_base/"addons/include"),
                            "-I"+str(args.kos_base/"kernel/arch/dreamcast/include"), "-D_arch_dreamcast",
                            "-c", "dreamcast/platform/"+backend+".c", "-o", str(dest/(backend+".o"))],
                           cwd=ROOT, check=True)

    module_tables = None
    if args.effect_modules:
        from effect_tables import TABLE_SOURCES, emit_tables
        table_inputs = {name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in TABLE_SOURCES}
        asm = dest / "effect_tables.S"
        table_obj = dest / "effect_tables.o"
        identities = emit_tables(args.effect_modules, asm)
        subprocess.run([cc, "-ml", "-m4-single", "-Wa,--isa=sh4", "-c", str(asm),
                        "-o", str(table_obj)], check=True)
        module_tables = dict(object=table_obj.name, modules=identities)
    entries = None
    native_textures = bool(native_scene and native_scene["native_textures"])
    if args.effect_elf:
        from effect_entries import generate
        from disc_map import Iso, emit as emit_disc_map
        if args.original_disc:
            with args.original_disc.open("rb") as f:
                emit_disc_map(args.effect_elf, dest / "disc_map.c", Iso(f), native_textures=native_textures)
        else:
            emit_disc_map(args.effect_elf, dest / "disc_map.c", native_textures=native_textures)
        subprocess.run([cc, *compile_flags, "-c", str(dest/"disc_map.c"), "-o", str(dest/"disc_map.o")],
                       cwd=ROOT, check=True)
        from screen_data import emit as screen_data
        screen_data(args.effect_elf, dest / "screen_data.S", native=True)
        subprocess.run([cc, "-ml", "-m4-single", "-c", str(dest/"screen_data.S"), "-o", str(dest/"screen_data.o")], check=True)
        from resident_data import RESIDENT_SOURCES, emit as resident_data
        resident_data(args.effect_elf, dest / "resident_data.S", native=True)
        subprocess.run([cc, "-ml", "-m4-single", "-c", str(dest/"resident_data.S"), "-o", str(dest/"resident_data.o")], check=True)
        entry_dir = dest / "entries"
        generate(args.effect_elf, entry_dir, [])
        entries = json.loads((entry_dir / "inventory.json").read_text())

    def compile_one(path):
        obj = dest / path.with_suffix(".o")
        obj.parent.mkdir(parents=True, exist_ok=True)
        flags = resident_flags(compile_flags, args.shared_overlay_window)
        flags.extend(renderer_flags(path, release_renderer))
        if sh4zam_headers and path.as_posix() in (
                "src/render/rhgeom.c", "src/sdk/dreamcast/vu0_vectors.c", "src/render/dotr_model_pose.c",
                "src/render/ex3d_clip.c", "src/render/dotr_model_alpha.c", "src/render/rhmath.c",
                "src/render/dotr_model_placement.c", "src/battle/szmodel.c", "src/render/rhmodelcpu.c"):
            flags.append("-DDOTR_DC_SHZ_GEOMETRY")
            if path.name == "dotr_model_pose.c":
                flags.extend(("-isystem", str(sh4zam_headers.resolve())))
                if release_renderer:
                    flags.append("-DNDEBUG")
        if native_textures and path.as_posix() in (
                "src/system/sztext.c", "src/game/szgame.c", "src/campaign/tkcamp.c"):
            flags.append("-DDOTR_NATIVE_TEXTURES")
        if sh4zam_headers and path.as_posix() == "src/sdk/dreamcast/numeric.c":
            flags.extend(("-DDOTR_DC_SHZ_TRIG", "-isystem", str(sh4zam_headers.resolve())))
            if release_renderer:
                flags.append("-DNDEBUG")
        if sh4zam_headers and path.as_posix() in (
                "src/render/dotr_model_placement.c", "src/effect_lib/objlib.c",
                "src/effect_lib/lk.c"):
            flags.append("-DDOTR_DC_FUSED_TRS")
            if path.name == "dotr_model_placement.c":
                flags.extend(("-isystem", str(sh4zam_headers.resolve())))
        if args.shared_media_executor and path.as_posix() == "src/campaign/taku_camp.c":
            flags.append("-DDOTR_DC_BGM_CHECKPOINT")
        if args.shared_media_executor and path.as_posix() == "src/core/main.c":
            flags.extend(("-DDOTR_DC_SHARED_MEDIA_EXECUTOR", "-Iinclude/dreamcast",
                          "-I"+str(args.kos_base/"include"), "-I"+str(args.kos_base/"addons/include"),
                          "-I"+str(args.kos_base/"kernel/arch/dreamcast/include"),
                          "-D_arch_dreamcast", "-D_arch_sub_pristine", "-D__DREAMCAST__"))
        if path.as_posix() in (
                "src/sdk/dreamcast/vu0_vectors.c", "src/render/dotr_model_alpha.c"):
            if sh4zam_headers is not None:
                flags.extend(("-isystem", str(sh4zam_headers.resolve())))
        if args.stock_overlay_pilot and path.as_posix() in (
                "src/battle/szeffect.c", "src/campaign/tkcamp.c"):
            flags.extend(("-DDOTR_DCO_STOCK_PILOT", "-Idreamcast/effects"))
        if args.shared_overlay_window and path.as_posix() in (
                "src/battle/szeffect.c", "src/core/main.c"):
            flags.extend(("-DDOTR_DCO_SHARED_WINDOW", "-Idreamcast/effects"))
        if args.campaign_opening_assets and path.as_posix() in (
                "src/core/main.c", "src/game/szgame.c", "src/render/rhbase.c",
                "src/campaign/tkcamp.c"):
            flags.append("-DDOTR_DREAMCAST_CAMPAIGN_OPENING")
            if args.practice_effect_assets:
                flags.append("-DDOTR_DREAMCAST_CAMPAIGN_STARTER")
        if args.campaign_opening_assets and path.as_posix() in (
                "src/core/main.c", "src/system/szfile.c", "src/battle/szbattle.c"):
            flags.append("-DDOTR_DATA_AFS")
            if native_textures and args.sfx_banks and not args.partial_audio and path.as_posix()=="src/system/szfile.c":
                flags.append("-DDOTR_NATIVE_PATHS")
        if args.campaign_opening_assets and args.practice_effect_assets and path.as_posix() in (
                "src/campaign/taku_camp.c", "src/campaign/taku_camp_act.c"):
            flags.append("-DDOTR_DREAMCAST_CAMPAIGN_STARTER")
        if args.first_practice_assets and path.as_posix() in (
                "src/game/szgame.c", "src/duel/szduel_act.c",
                "src/duel/szduel_window.c", "src/duel/szduel_builddeck.c"):
            flags.append("-DDOTR_DREAMCAST_FIRST_PRACTICE")
            if path.as_posix() in ("src/game/szgame.c", "src/duel/szduel_builddeck.c"):
                flags.append("-DDOTR_DREAMCAST_DECK_EDIT")
            if args.scene_banks and path.as_posix() == "src/game/szgame.c":
                flags.append("-DDOTR_SCENE_BANKS")
        if args.first_practice_assets and path.as_posix() == "src/duel/szduel_customduel.c":
            flags.append("-DDOTR_DREAMCAST_DECK_EDIT")
        if args.first_practice_assets and path.as_posix() in (
                "src/core/main.c", "src/battle/szmodel.c", "src/rules/ta_effects_3.c",
                "src/tutorial/lessons_1_2.c", "src/tutorial/lessons_3_5.c"):
            flags.append("-DDOTR_DREAMCAST_PRACTICE_ACTORS")
            if path.as_posix() == "src/battle/szmodel.c":
                flags.append("-DDOTR_DREAMCAST_ACTOR_CUES")
        if args.campaign_map_models and path.as_posix() in (
                "src/battle/szeffect.c",
                "src/core/main.c", "src/duel/szduel_window.c",
                "src/campaign/tkcamp.c", "src/campaign/taku_camp_act.c", "src/campaign/taku_camp.c",
                "src/campaign/taku_camp_cinema.c", "src/campaign/taku_ui.c", "src/game/szgame.c"):
            flags.append("-DDOTR_DREAMCAST_CAMPAIGN_MAP")
        if args.practice_effect_assets and path.as_posix() in (
                "src/game/szgame.c", "src/campaign/taku_camp_cinema.c",
                "src/campaign/taku_camp_act.c", "src/duel/szduel_customduel.c"):
            flags.append("-DDOTR_DREAMCAST_BATTLE_WORLD")
        if args.practice_effect_assets and path.as_posix() in (
                "src/core/main.c", "src/battle/szeffect.c", "src/game/szgame.c"):
            from effects.practice_profile import RESIDENT_FLAGS
            flags.extend(RESIDENT_FLAGS)
        if args.vmu_file_picker and path.as_posix() in (
                "src/game/szgame.c", "src/campaign/taku_camp_act.c", "src/core/main.c"):
            flags.append("-DDOTR_DC_VMU_FILE_PICKER")
        if args.pvr_trace and path.as_posix()=="src/system/szfile.c":
            flags.append("-DDOTR_DC_PVR_TRACE")
        if sectl and path.as_posix() in ("src/battle/szeffect.c", "src/system/szfile.c", "src/core/main.c"):
            flags.append("-DDOTR_SECTL_AFS")
        sound_unit = path.parts[1] == "sound" or path.as_posix() == "src/sdk/dreamcast/sound_work.c"
        if args.shared_monster_sfx and path.as_posix() == "src/sdk/dreamcast/sfx_read.c":
            flags.append("-DDOTR_DC_SHARED_MONSTER_SFX")
        if args.kos_base and sound_unit:
            flags.extend(("-DDOTR_DC_SFX_BANKS","-DDOTR_DC_SFX_VOICES"))
        if path.as_posix() in ("src/battle/szmodel.c", "src/battle/szbattle.c",
                              "src/duel/szduel_act.c", "src/duel/szduel_window.c"):
            flags.append("-I" + str(dest))
        if movie and path.as_posix() == "src/sound/sdrpc.c":
            flags.append("-DDOTR_DC_WIDE_SOUND_STREAM")
        if music and sound_unit:
            flags.append("-DDOTR_DC_ADX_BGM")
        if path.parts[1] != "sdk":
            flags.append("-DDOTR_DREAMCAST_GAME")
        if path.parts[1] == "mod":
            flags.extend(["-DDOTR_DREAMCAST_MODULE",
                          "-I" + str(dest)])
        source = path
        entry = None
        if entries is not None and path.parts[1] == "mod":
            wrapper = entry_dir / path.name
            if wrapper.is_file():
                source = wrapper
                entry = "dotr_play_" + path.stem
                # Entry-rooted battle members share one fixed window. Keep
                # the diagnostic compile of unwrapped sources unchanged.
                if path.stem.startswith("b"):
                    flags.extend(["-Os", "-ffp-contract=off"])
            else:
                entry = entries["pending"][path.stem]
        proc = subprocess.run([cc, *flags, "-c", str(source), "-o", str(obj)],
                              cwd=ROOT, capture_output=True)
        log = obj.with_suffix(".log")
        if proc.stderr:
            log.write_bytes(proc.stderr)
        errors = [s for s in proc.stderr.decode(errors="replace").splitlines()
                  if "error:" in s.lower()]
        state = "rejected"
        if proc.returncode == 0:
            data = obj.read_bytes()
            if not (data[:7] == b"\x7fELF\x01\x01\x01" and
                    struct.unpack_from("<HH", data, 16) == (1, 42) and
                    struct.unpack_from("<I", data, 36)[0] & 0x1f == 9):
                raise ValueError(f"not a little-endian SH-4 relocatable: {path}")
            state = "object"
        return dict(source=str(path), state=state, errors=errors, flags=flags, entry=entry,
                    source_sha256=hashlib.sha256((ROOT/path).read_bytes()).hexdigest())

    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        rows = list(pool.map(compile_one, sources))
    totals = dict(collections.Counter(row["state"] for row in rows))
    inputs = [p for p in (ROOT/"include").rglob("*") if p.is_file() and p.suffix in (".h", ".inc")]
    inputs += [ROOT/"config"/name for name in ("old_names.txt", "symbol_addrs.txt")]
    inputs += [Path(__file__).resolve(), ROOT/"dreamcast/resident_names.py", ROOT/"dreamcast/core_sources.py"]
    if native_scene:
        inputs.extend(ROOT/p for p in native_sources)
        inputs.extend((ROOT/"dreamcast/native_components.py", ROOT/"dreamcast/effects/overlay_sdk.py",
                       dest/"card_assets.generated.h",
                       dest/"title_chunks.h"))
        inputs.extend(dest/name for name in ("title_roses.generated.h", "title_draw.generated.h",
                                               "title_rose_ranges.generated.h", "loading.generated.h",
                                               "duel_panel_layout.inc", "duel_guide_assets.inc",
                                               "duel_guide_extent.inc", "duel_guide_layout.inc",
                                               "duel_banner_font.inc", "duel_banner_layout.inc",
                                               "duel_base_ranges.inc"))
        for component in ("graphics", "storage", "math"):
            inputs.extend(p for p in (ROOT/"dreamcast"/component).glob("*")
                          if p.suffix in (".h", ".inc"))
    inputs += list((ROOT/"dreamcast/effects").glob("*.h"))
    if args.shared_overlay_window and native_scene:
        inputs.append(ROOT/"dreamcast/startup_link.py")
        for name in ("sh4/shz_mem_sh4.c", "shz_mem.inc.c"):
            rel = "addons/libsh4zam/upstream/source/" + name
            native_scene["sdk_sha256"][rel] = hashlib.sha256((args.kos_base/rel).read_bytes()).hexdigest()
    inputs += list((ROOT/"src").rglob("*.inc"))
    inputs += list((ROOT/"src").rglob("*.h"))
    if module_tables is not None:
        if any(hashlib.sha256((ROOT/name).read_bytes()).hexdigest()!=h for name,h in table_inputs.items()):
            raise ValueError("effect table generator changed during full build")
        inputs.extend([*(ROOT/name for name in TABLE_SOURCES), ROOT / "config/modules.tsv",
                       ROOT / "config/module_names.tsv"])
    if entries is not None:
        inputs.extend(ROOT/name for name in RESIDENT_SOURCES)
        inputs.append(ROOT/"config/linker_syms.txt")
        inputs.extend([ROOT / "dreamcast/effect_entries.py", ROOT / "dreamcast/disc_map.py", ROOT / "dreamcast/screen_data.py", ROOT / "config/modules.tsv"])
        print("Callable overlay objects:", sum(row["state"] == "object" and
              (row["entry"] or "").startswith("dotr_play_") for row in rows), flush=True)
    if args.kos_base:
        inputs.extend(ROOT/"dreamcast/platform"/(worker+".c") for worker in media_workers)
        if movie: inputs.append(ROOT/"dreamcast/platform/kos_tm2x.c")
        if music: inputs.append(ROOT/"dreamcast/platform/kos_bgm.c")
        if music and music["fixed_adx_24000_500"]:
            inputs.append(ROOT/"dreamcast/platform/bgm_fixed_setup.inc")
        if args.pvr_trace: inputs.append(ROOT/"dreamcast/platform/pvr_trace.h")
        inputs.append(ROOT/"dreamcast/platform/kos_pad.c")
        inputs.append(ROOT/"dreamcast/platform/kos_sfx.c")
        inputs.append(ROOT/"dreamcast/platform/kos_voice.c")
        if args.flycast_cloud_sfx:
            inputs.append(ROOT/"dreamcast/platform/kos_sfx_cloud.inc")
        if args.flycast_monster_pool:
            inputs.extend(ROOT/"dreamcast/platform"/name for name in (
                "kos_sfx_long_sources.inc", "kos_sfx_ring_rate.h",
                "kos_sfx_stage.h", "kos_sfx_stage.inc"))
        inputs.extend([ROOT / "dreamcast/platform/kos_disc.c", ROOT / "dreamcast/platform/kos_hsync.c", ROOT / "dreamcast/platform/kos_display.c", ROOT / "dreamcast/platform/kos_boot_services.c"])
    report = dict(head=subprocess.check_output(["git","rev-parse","HEAD"], cwd=ROOT,
                  text=True).strip(), compiler=subprocess.check_output([cc,"--version"],
                  text=True).splitlines()[0], flags=compile_flags, resident_names=imported,
                  input_sha256={str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
                                for p in sorted(inputs)},
                  disc_map="disc_map.o" if args.effect_elf else None,
                  screen_data="screen_data.o" if args.effect_elf else None,
                  resident_data="resident_data.o" if args.effect_elf else None,
                  kos_boot_services="kos_boot_services.o" if args.kos_base else None,
                  release_renderer=release_renderer,
                  kos_boot_profile=("development" if args.development_services else "disc")
                                   if args.kos_base else None,
                  kos_boot_sha256=hashlib.sha256((dest/"kos_boot_services.o").read_bytes()).hexdigest()
                                  if args.kos_base else None,
                  kos_pad="kos_pad.o" if args.kos_base else None, adx_bgm=music,tm2x_movie=movie,
                  shared_media_executor={worker+".o": hashlib.sha256(
                      (dest/(worker+".o")).read_bytes()).hexdigest() for worker in media_workers},
                  kos_sfx="kos_sfx.o" if args.kos_base else None,
                  kos_voice="kos_voice.o" if args.kos_base else None,
                  flycast_bank_reuse=args.flycast_bank_reuse,
                  flycast_monster_pool=args.flycast_monster_pool,
                  flycast_cloud_sfx=args.flycast_cloud_sfx,
                  kos_display="kos_display.o" if args.kos_base else None,
                  pvr_trace=args.pvr_trace,
                  native_scene=native_scene,
                  kos_hsync="kos_hsync.o" if args.kos_base else None,
                  kos_disc="kos_disc.o" if args.kos_base else None,
                  kos_head=subprocess.check_output(["git","-C",args.kos_base,"rev-parse","HEAD"],
                                                   text=True).strip() if args.kos_base else None,
                  disc_map_sha256=hashlib.sha256((dest/"disc_map.c").read_bytes()).hexdigest()
                                  if entries is not None else None,
                  stock_overlay_pilot=args.stock_overlay_pilot,
                  shared_overlay_window=args.shared_overlay_window,
                  sectl_afs=sectl,
                  ps2_boot_excluded=sorted(p.as_posix() for p in all_sources & PS2_BOOT_SOURCES),
                  ps2_libc_excluded=sorted(p.as_posix() for p in all_sources & PS2_LIBC_SOURCES),
                  ps2_vu_excluded=[p.as_posix() for p in excluded_ps2_vu],
                  ps2_movie_excluded=sorted(p.as_posix() for p in excluded_ps2_movie),
                  ps2_devices_excluded=sorted(p.as_posix() for p in all_sources & PS2_DEVICE_SOURCES),
                  module_tables=module_tables, totals=totals, units=rows)
    (dest / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    print(totals, flush=True)
    return int(bool(totals.get("rejected")))


if __name__ == "__main__":
    raise SystemExit(run())
