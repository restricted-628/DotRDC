"""Run SH simulator controls against selected (not baseline) rooted objects."""
import argparse
from pathlib import Path
from pvr_sources import overlay_dir
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "dreamcast"))
from effects.practice_profile import ARC, SHOWERS, BEAMS, BURSTS, DRIFTS, EMITTERS, FOUNTAINS, JITTER, ORBITS, RIPPLES

STREAKS = (*[m for m in FOUNTAINS if m != "b545"], *DRIFTS, "b545", *BEAMS, *SHOWERS)


def arc_tables(iso_path, group, originals, flags, out):
    """Bind only the member-local tables named by the comparison roots."""
    import csv
    import hashlib
    import re
    sys.path.insert(0, str(ROOT / "dreamcast/graphics/tools"))
    from monster_inventory import Iso

    with iso_path.open("rb") as disc:
        iso = Iso(disc)
        archive = iso.read(*iso.find("DATA/BMODULE.MRG"))
    if hashlib.sha256(archive).hexdigest() != "e92abee90a5c48d5213f5a6089998db373d14f922dfd42a450228eb216fda9d6":
        raise ValueError("expected the reviewed NTSC-U BMODULE archive")
    with (ROOT / "config/modules.tsv").open() as f:
        offsets = {row["name"]: int(row["offset"], 0) for row in csv.DictReader(f, delimiter="\t")
                   if row["mrg"] == "BMODULE.MRG"}
    declarations = []
    nm = flags[0].removesuffix("gcc") + "nm"
    for m, obj in zip(group, originals, strict=True):
        symbols = subprocess.check_output([nm, "-u", obj], text=True)
        for name, address in re.findall(r"_(D_01E([0-9A-F]{5})_" + m + r")\b", symbols):
            # The largest lookup is an array of four 24-byte rectangles.
            pos = int(address, 16)
            if pos >= 32768:
                raise ValueError(name)
            start = offsets[m] + pos
            data = archive[start:start+min(96, 32768-pos)]
            values = ",".join(map(str, data))
            declarations.append(f"unsigned char {name}[] __attribute__((aligned(16)))={{{values}}};")
    tables = Path(out) / "arc-tables.o"
    subprocess.run([*flags, "-x", "c", "-c", "-", "-o", tables],
                   input="\n".join(declarations), cwd=ROOT, text=True, check=True)
    return tables


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("objects", type=Path)
    parser.add_argument("--cc", default="sh-elf-gcc")
    parser.add_argument("--baseline", type=Path, help="also compare the 11 original ripple entry objects")
    parser.add_argument("--emitter-baseline", type=Path, help="also compare the three original populations")
    parser.add_argument("--emitters-only", action="store_true")
    parser.add_argument("--burst-baseline", type=Path, help="compare the six two-corner controllers")
    parser.add_argument("--burst-first", type=int, choices=range(6), default=0,
                        help="resume the two-corner comparison at a controller index")
    parser.add_argument("--bursts-only", action="store_true")
    parser.add_argument("--orbit-baseline", type=Path, help="compare the orbit entry objects")
    parser.add_argument("--orbits-only", action="store_true")
    parser.add_argument("--orbit-member", choices=ORBITS, action="append",
                        help="compare selected controllers only; repeat for a batch")
    parser.add_argument("--arc-baseline", type=Path, help="original radial-effect objects")
    parser.add_argument("--arc-disc", type=Path, help="NTSC-U ISO containing member-local tables")
    parser.add_argument("--arc-only", action="store_true")
    parser.add_argument("--arc-member", choices=ARC, action="append")
    parser.add_argument("--fountain-baseline", type=Path, help="compare streak and drifting populations")
    parser.add_argument("--fountains-only", action="store_true")
    parser.add_argument("--fountain-member", choices=STREAKS, action="append")
    parser.add_argument("--order-only", action="store_true", help="compare both TA packet sorters")
    parser.add_argument("--projection-only", action="store_true", help="exercise native ripple and burst coordinates")
    parser.add_argument("--c-scenes-only", action="store_true", help="exercise the shared C scene renderer")
    parser.add_argument("--rain-only", action="store_true", help="exercise textured weather controllers")
    parser.add_argument("--weather-only", action="store_true", help="exercise C020 and C034")
    parser.add_argument("--map-effects-only", action="store_true", help="exercise C402 through C404")
    args = parser.parse_args()
    if bool(args.arc_baseline) != bool(args.arc_disc) or ((args.arc_only or args.arc_member) and not args.arc_baseline):
        parser.error("arc comparison needs both --arc-baseline and --arc-disc")
    if (args.fountains_only or args.fountain_member) and not args.fountain_baseline:
        parser.error("fountain comparison needs --fountain-baseline")
    if (args.orbits_only or args.orbit_member) and not args.orbit_baseline:
        parser.error("orbit comparison needs --orbit-baseline")
    if (args.bursts_only or args.burst_first) and not args.burst_baseline:
        parser.error("burst comparison needs --burst-baseline")
    if args.emitters_only and not args.emitter_baseline:
        parser.error("--emitters-only requires --emitter-baseline")
    sdk = args.sdk.resolve(strict=True)
    cc = shutil.which(args.cc)
    flags = [cc, "-ml", "-m4-single", "-std=gnu17", "-Os", "-ffreestanding",
             "-fno-strict-aliasing", "-ffunction-sections", "-fdata-sections", "-ffp-contract=off",
             "-D_arch_dreamcast", "-DDOTR_DREAMCAST", "-DDOTR_DREAMCAST_GAME",
             "-DDOTR_DREAMCAST_BATTLE_POOL", "-Iinclude", "-Idreamcast/graphics",
             "-Idreamcast/math", "-Idreamcast/storage", "-I" + str(sdk / "include"),
             "-I" + str(sdk / "kernel/arch/dreamcast/include"), "-I" + str(sdk / "addons/include"),
             "-I" + str(overlay_dir(sdk)), "-isystem", sdk / "addons/libsh4zam/upstream/include",
             "-nostdlib", "-Wl,-e,_main,-Ttext,0x1000,--gc-sections"]
    objects = [] if args.projection_only or args.order_only or args.c_scenes_only or args.arc_only or args.weather_only or args.rain_only or args.map_effects_only else [(args.objects / (m + ".o")).resolve(strict=True) for m in JITTER]
    with tempfile.TemporaryDirectory() as out:
        from resident_names import emit
        emit(ROOT, Path(out) / "dotr_resident_aliases.generated.h")
        flags.extend(["-Isrc", "-I" + out])
        tests = [
            ("battle_billboard", ["src/sdk/dreamcast/vu0_vectors.c"], "billboard_result", ["x/1ud &cases"]),
            ("battle_burst", ["src/sdk/dreamcast/vu0_vectors.c"], "burst_packet_result",
             ["x/1ud &cases", "x/1ud &first"]),
            ("battle_pool_slots", ["-Idreamcast/effects", "-DDOTR_DCO_STOCK_PILOT",
                                   "-DDOTR_DCO_SHARED_WINDOW", "-DDOTR_DREAMCAST_PRACTICE_CLASH",
                                   "-DDOTR_DREAMCAST_PRACTICE_C612", "-DDOTR_DREAMCAST_PRACTICE_C500",
                                   "-DDOTR_DREAMCAST_PRACTICE_C523", "-DDOTR_DREAMCAST_PRACTICE_HOMING",
                                   "-DDOTR_DREAMCAST_PRACTICE_SEALS",
                                   "src/battle/szeffect.c"], "pool_slots_result", ["x/1ud &cases"]),
            ("battle_cells", [], "cell_result", ["x/1ud &cases"]),
            ("battle_ripple", ["src/sdk/dreamcast/vu0_vectors.c"], "ripple_result", ["x/1ud &cases"]),
            ("battle_jitter", ["src/sdk/dreamcast/vu0_vectors.c"], "jitter_result", ["x/1ud &cases"]),
            ("battle_jitter_nodes", objects, "node_result",
             [f"x/{len(objects)}ud &{v}" for v in ("frames", "draws", "peaks")]),
        ]
        if args.emitters_only:
            tests.clear()
        if args.emitter_baseline:
            prefix = cc.removesuffix("gcc")
            oracle = Path(out) / "emitter-original.o"
            originals = [(args.emitter_baseline / (m + ".o")).resolve(strict=True) for m in EMITTERS]
            selected = [(args.objects / (m + ".o")).resolve(strict=True) for m in EMITTERS]
            subprocess.run([prefix + "ld", "-EL", "-r", *originals, "-o", oracle], check=True)
            rename = [s for m in EMITTERS for s in ("--redefine-sym", f"_dotr_play_{m}=_baseline_{m}")]
            subprocess.run([prefix + "objcopy", *rename, oracle], check=True)
            tests.append(("battle_emitter_nodes", [oracle, *selected, "src/sdk/dreamcast/vu0_vectors.c"],
                          "emitter_result", ["x/1ud &" + name for name in
                          ("cases", "ticks", "quads", "peak", "bad_line", "bad_tick",
                           "actual_kind","original_kind","actual_key","original_key")]))
        if args.baseline and not args.emitters_only:
            prefix = cc.removesuffix("gcc")
            original = [(args.baseline / (m + ".o")).resolve(strict=True) for m in RIPPLES]
            selected = [(args.objects / (m + ".o")).resolve(strict=True) for m in RIPPLES]
            old = Path(out) / "old.o"
            oracle = Path(out) / "oracle.o"
            subprocess.run([prefix + "ld", "-EL", "-r", *original, "-o", old], check=True)
            rename = [s for m in RIPPLES for s in ("--redefine-sym", f"_dotr_play_{m}=_baseline_{m}")]
            subprocess.run([prefix + "objcopy", *rename, old, oracle], check=True)
            tests.append(("battle_ripple_nodes", [oracle, *selected, "-lm"], "burst_result",
                          ["x/1ud &" + name for name in ("frames", "grids", "sprites", "peak",
                                                        "first_member", "first_tick")]))
        if args.burst_baseline:
            prefix = cc.removesuffix("gcc")
            oracle = Path(out) / "burst-original.o"
            originals = [(args.burst_baseline / (m + ".o")).resolve(strict=True) for m in BURSTS]
            selected = [(args.objects / (m + ".o")).resolve(strict=True) for m in BURSTS]
            subprocess.run([prefix + "ld", "-EL", "-r", *originals, "-o", oracle], check=True)
            rename = [s for m in BURSTS for s in ("--redefine-sym", f"_dotr_play_{m}=_baseline_{m}")]
            rename += ["--redefine-sym", "_dotr_vec4_add=_baseline_sum"]
            subprocess.run([prefix + "objcopy", *rename, oracle], check=True)
            if args.bursts_only:
                tests = []
            tests.insert(0, ("battle_burst_nodes", [f"-DBURST_FIRST={args.burst_first}", oracle, *selected,
                                                     "src/sdk/dreamcast/vu0_vectors.c"],
                             "burst_node_result", ["x/1ud &" + name for name in
                             ("cases", "frames", "draws", "peak", "first", "member", "tick", "split_pairs")]))
        if args.orbit_baseline:
            prefix = cc.removesuffix("gcc")
            oracle = Path(out) / "orbit-original.o"
            originals = [(args.orbit_baseline / (m + ".o")).resolve(strict=True) for m in ORBITS]
            selected = [(args.objects / (m + ".o")).resolve(strict=True) for m in ORBITS]
            subprocess.run([prefix + "ld", "-EL", "-r", *originals, "-o", oracle], check=True)
            rename = [s for m in ORBITS for s in ("--redefine-sym", f"_dotr_play_{m}=_baseline_{m}")]
            subprocess.run([prefix + "objcopy", *rename, oracle], check=True)
            if args.orbits_only:
                tests.clear()
            tests.append(("battle_orbit_nodes", [oracle, *selected, "src/effect_lib/objlib.c",
                          "src/sdk/dreamcast/vu0_vectors.c"], "orbit_result", ["x/1ud &" + name
                          for name in ("cases", "ticks", "quads", "peak", "bad_line", "bad_tick", "member")]))
        if args.fountain_baseline:
            prefix = cc.removesuffix("gcc")
            oracle = Path(out) / "fountain-original.o"
            originals = [(args.fountain_baseline / (m + ".o")).resolve(strict=True) for m in STREAKS]
            selected = [(args.objects / (m + ".o")).resolve(strict=True) for m in STREAKS]
            subprocess.run([prefix + "ld", "-EL", "-r", *originals, "-o", oracle], check=True)
            rename = [s for m in STREAKS for s in ("--redefine-sym", f"_dotr_play_{m}=_baseline_{m}")]
            subprocess.run([prefix + "objcopy", *rename, oracle], check=True)
            if args.fountains_only:
                tests.clear()
            clocks = Path(out) / "cells.o"
            subprocess.run([*flags, "-c", "src/effect_lib/lk.c", "-o", clocks], cwd=ROOT, check=True)
            subprocess.run([prefix + "objcopy", "-G", "_LkAssignUVST3", "-G", "_LkMulVector",
                            "-G", "_dotr_effect_step_respawn", "-G", "_dotr_effect_step_cell",
                            "-G", "_LkAssignUVST", "-G", "_LkIncrVec", "-G", "_LkGetCenter",
                            "-G", "_LkOBJ_TransitVector", clocks], check=True)
            tests.append(("battle_fountain_nodes", [oracle, *selected, clocks,
                          "src/sdk/dreamcast/vu0_vectors.c", "-lm"], "fountain_result", ["x/1ud &" + name
                          for name in ("cases", "ticks", "quads", "peak", "bad_line", "bad_tick", "member")]))
        if args.arc_baseline:
            prefix = cc.removesuffix("gcc")
            if args.arc_only:
                tests.clear()
            # Link bounded groups: the test also holds both work images,
            # the full packet bank and an independent primitive oracle.
            # Bind IDs, entry pairs and the exact controller work span together.
            # Never derive the simulator case number from texture recipe order.
            import re
            entries = []
            for m in ARC:
                source = (ROOT / "src/mod" / (m + ".c")).read_text()
                spans = re.findall(r"func_00198948\(g, 0, (0x[0-9A-Fa-f]+)\);", source)
                if len(spans) != 1 or not 0 < int(spans[0], 16) <= 0xc320:
                    raise ValueError(f"{m}: review controller work span {spans}")
                entries.append(f"ARC_ENTRY({m},{int(m[1:])},{spans[0]})")
            (Path(out) / "arc_cases.generated.inc").write_text("\n".join(entries) + "\n")
            manager = Path(out) / "shot-manager.o"
            shots = Path(out) / "shot-only.o"
            subprocess.run([*flags, "-Idreamcast/effects", "-DDOTR_DCO_STOCK_PILOT",
                            "-DDOTR_DCO_SHARED_WINDOW", "-DDOTR_DREAMCAST_PRACTICE_CLASH",
                            "-c", "src/battle/szeffect.c", "-o", manager], cwd=ROOT, check=True)
            subprocess.run([prefix+"ld", "-EL", "-r", "--gc-sections",
                            "-u", "_dotr_model_shots_begin", "-u", "_dotr_model_shots_end",
                            "-u", "_SzEffect_ModelShotTexture2", manager, "-o", shots], check=True)
            # Freeze the shared renderer and harness once. Otherwise a
            # later group could silently compile different source mid-run.
            common = []
            for src in ("dreamcast/tests/battle_arc_nodes.c", "dreamcast/graphics/battle_flare.c",
                        "src/effect_lib/shfx.c", "src/sdk/dreamcast/vu0_vectors.c"):
                obj = Path(out) / (Path(src).stem + ".o")
                subprocess.run([*flags, "-c", src, "-o", obj], cwd=ROOT, check=True)
                common.append(obj)
            requested = tuple(dict.fromkeys(args.arc_member or ARC))
            for begin in range(0, len(requested), 8):
                group = requested[begin:begin+8]
                folder = Path(out) / f"arc-{begin}"
                folder.mkdir()
                originals = [(args.arc_baseline / (m + ".o")).resolve(strict=True) for m in group]
                selected = [(args.objects / (m + ".o")).resolve(strict=True) for m in group]
                tables = arc_tables(args.arc_disc, group, originals, flags, folder)
                oracle = folder / "arc-original.o"
                subprocess.run([prefix + "ld", "-EL", "-r", *originals, "-o", oracle], check=True)
                rename = [s for m in group for s in ("--redefine-sym", f"_dotr_play_{m}=_baseline_{m}")]
                subprocess.run([prefix + "objcopy", *rename, oracle], check=True)
                tests.append(("battle_arc_nodes", [oracle, *selected, tables, shots, *common, "-lm"], "arc_result", ["x/1ud &" + name
                              for name in ("cases", "ticks", "quads", "peak", "peak_bytes", "bad_line", "bad_tick", "member")], group))
        if args.c_scenes_only:
            tests = [("battle_c_scene_nodes", ["src/sdk/dreamcast/vu0_vectors.c", "-lm"],
                      "c_scene_result", ["x/1ud &"+v for v in ("cases","reads","allocs","bad_line")]),
                     ("overlay_position", ["src/render/ex3d.c", "src/render/rhgeom.c",
                       "src/sdk/dreamcast/vu0_vectors.c"], "points_result", ["x/1ud &cases"])]
        if args.rain_only:
            prefix = cc.removesuffix("gcc")
            tests = [("battle_rain_nodes", [*(str((args.objects / (m+".o")).resolve(strict=True))
                      for m in ("c006","c015","c022","c026","c027","c030","c031","c051")), "src/effect_lib/objlib.c",
                      "src/sdk/dreamcast/vu0_vectors.c", "-lm"], "rain_result",
                      ["x/1ud &"+v for v in ("cases","ticks","quads","views","peak_bytes","packet_digest","bad_line","member")])]
        if args.weather_only:
            prefix = cc.removesuffix("gcc")
            tests = [("battle_weather_nodes", [*(str((args.objects / (m+".o")).resolve(strict=True))
                      for m in ("c020","c034")), "src/effect_lib/objlib.c",
                      "src/sdk/dreamcast/vu0_vectors.c", "-lm"], "weather_result",
                      ["x/1ud &"+v for v in ("cases","ticks","drops","waves","bands","peak_bytes","bad_line")])]
        if args.map_effects_only:
            prefix = cc.removesuffix("gcc")
            tests = [("map_effect_nodes", ["-DDOTR_DREAMCAST_CAMPAIGN_MAP", "-I" + str(args.objects),
                      *(str((args.objects / (m+".o")).resolve(strict=True)) for m in ("c402","c403","c404")),
                      "src/sdk/dreamcast/vu0_vectors.c", "-lm"], "map_result",
                      ["x/1ud &"+v for v in ("cases","ticks","motes","wakes","glows","peak_bytes","bad_line")])]
        if args.order_only:
            tests = [("overlay_packet_order", [], "packet_result", ["x/1ud &cases", "x/1ud &bad_line"])]
        if args.projection_only:
            tests = [t for t in tests if t[0] in ("battle_ripple", "battle_burst")]
            assert len(tests)==2
        arc_jobs = []
        for test, sources, result, variables, *groups in tests:
            # The comparison images are bounded by the simulator stack.
            # Keep each one until all its members have been checked.
            folder = sources[0].parent if result == "arc_result" else Path(out)
            elf = folder / (test + ".elf")
            harness = [] if result == "arc_result" else [f"dreamcast/tests/{test}.c"]
            subprocess.run([*flags, *harness, *sources,
                            "dreamcast/graphics/battle_sprite.c", "dreamcast/tests/overlay_sim_assert.c",
                            "-lc", "-lgcc", "-o", elf],
                           cwd=ROOT, check=True)
            # Large comparison fixtures must leave at least 32 KiB below SP.
            large = result in ("fountain_result", "arc_result", "weather_result", "rain_result", "map_result")
            if large:
                report = subprocess.check_output([prefix + "nm", "-nS", elf], text=True)
                for line in report.splitlines():
                    words = line.split()
                    if len(words)==4 and words[2] in ("B", "b"):
                        if int(words[0],16) + int(words[1],16) > 0x200000 - 32768:
                            raise SystemExit("comparison data overlaps simulator stack")
            def simulate(index, elf=elf, result=result, variables=variables, large=large, test=test):
                setup = [] if index is None else [f"set {{unsigned int}}&active_case={index}"]
                commands = ["set endian little", "target sim", "load", "break *main", "break *" + result,
                            "run", "set $r15=0x200000" if large else "set $r15=0xf0000", *setup, "continue", *variables,
                            'printf "failures=%u\\n", *(unsigned int *)&failures']
                log = subprocess.check_output([cc.removesuffix("gcc") + "gdb", "-nx", "-q", "-batch", elf,
                                               *(x for cmd in commands for x in ("-ex", cmd))],
                                               stderr=subprocess.STDOUT, text=True,
                                               timeout=1800 if result == "arc_result" else
                                                       600 if index is not None or result in ("burst_result", "burst_node_result") else 240)
                print(log, flush=True)
                if result + " (" not in log or "failures=0" not in log.splitlines():
                    raise SystemExit(f"{test} case {index} did not pass")

            if result == "arc_result":
                arc_jobs.extend((m, simulate) for m in groups[0])
            elif result in ("orbit_result", "fountain_result"):
                members, subset = ((ORBITS, args.orbit_member) if result == "orbit_result"
                                   else (STREAKS, args.fountain_member))
                from concurrent.futures import ThreadPoolExecutor
                with ThreadPoolExecutor(max_workers=3) as workers:
                    list(workers.map(simulate, [members.index(m) for m in subset or members]))
            else:
                simulate(None)

        if arc_jobs:
            from concurrent.futures import ThreadPoolExecutor, as_completed
            failed = []
            with ThreadPoolExecutor(max_workers=3) as workers:
                runs = {workers.submit(run, tuple(ARC).index(m)): m for m, run in arc_jobs}
                for job in as_completed(runs):
                    try:
                        job.result()
                    except (SystemExit, subprocess.SubprocessError) as exc:
                        failed.append(runs[job])
                        print(f"{runs[job]}: {exc}", flush=True)
            if failed:
                raise SystemExit("Failed arc comparisons: " + ", ".join(sorted(failed)))

if __name__ == "__main__":
    main()
