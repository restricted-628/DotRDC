"""Test battle and campaign Compact bindings in the SH simulator."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/"dreamcast"))
from storage.tools.bind_afs_recipes import generate
from resident_data import emit
sys.path.insert(0, str(ROOT/"dreamcast/graphics/tools"))
from monster_inventory import Iso


def run(sdk, headers, disc, archive, cc, map_only=False):
    build = ROOT/"build/dreamcast"
    build.mkdir(parents=True, exist_ok=True)
    out = Path(tempfile.mkdtemp(prefix="battle-bind-", dir=build))
    print(out, flush=True)
    for h in ("practice_assets_ranges.inc", "campaign_stone_scene.inc"):
        shutil.copyfile(headers/h, out/h)
    subprocess.run([sys.executable, "-B", "dreamcast/graphics/tools/prepare_battle_fields.py",
                    disc, archive, out/"battle_fields.inc", "--campaign-map"], cwd=ROOT, check=True)
    _, stats = generate(ROOT, out, {"DATA/MODEL.AFS": archive})
    print(stats, flush=True)
    with disc.open("rb") as f:
        iso = Iso(f)
        (out/"source.elf").write_bytes(iso.read(*iso.find("SLUS_205.15")))
    emit(out/"source.elf", out/"resident.S")
    (out/"samples.S").write_text('.section .rodata\n.balign 32\n.global _samples\n_samples:\n.incbin "MODEL.AFS"\n'
                                 '.global _arena_pack\n_arena_pack:\n.incbin "files/UI/BATPAL.PVR"\n')
    check_prepared(sdk, archive, cc, out, map_only)


def check_prepared(sdk, archive, cc, out, map_only=False):
    game = [cc, "-ml", "-m4-single", "-std=gnu17", "-O0", "-ffreestanding",
            "-ffunction-sections", "-fdata-sections", "-fno-strict-aliasing",
            "-DDOTR_DREAMCAST", "-DDOTR_DREAMCAST_GAME", "-Iinclude", "-Isrc", "-c"]
    subprocess.run([*game, "src/campaign/taku_camp.c", "-o", out/"campaign.obj"], cwd=ROOT, check=True)
    subprocess.run([cc[:-3]+"objcopy", "--weaken-symbol=_Taku_Camp_3D_LeaderModel",
                    out/"campaign.obj", out/"campaign.o"], cwd=ROOT, check=True)
    subprocess.run([*game, "-Dmain=map_control", "-Dchecks=map_checks", "-DDOTR_MAP_BIND_TEST",
                    "dreamcast/tests/campaign_map.c", "-o", out/"map_edges.o"], cwd=ROOT, check=True)
    dc = sdk/"kernel/arch/dreamcast"
    afs = sdk/"addons/libkosdec/libAFS"
    sha = sdk/"addons/libkosoverlay"
    includes = [out/"afs-recipes", out, "include", "dreamcast/storage", "dreamcast/graphics",
                "dreamcast/math", sdk/"addons/libsh4zam/upstream/include", sdk/"include",
                sdk/"addons/include", dc/"include", afs/"include", sha]
    cmd = [cc, "-ml", "-m4-single", "-std=gnu17", "-Os", "-ffreestanding",
           "-ffunction-sections", "-fdata-sections", "-fno-strict-aliasing",
           "-D_arch_dreamcast", "-DDOTR_DATA_AFS", "-DNDEBUG", "-ffp-contract=off",
           "-Wa,-I"+str(out)+",-I"+str(archive.parent), *["-I"+str(i) for i in includes],
           "-nostdlib", "-Wl,-e,_main,-Ttext,0x1000,--gc-sections",
           "-Wl,--wrap=aligned_alloc,--wrap=malloc,--wrap=calloc,--wrap=free",
           "-Wl,--wrap=dotr_practice_model_prepare,--wrap=dotr_practice_model_project",
           out/"samples.S", out/"resident.S", "dreamcast/tests/battle_fields.c",
           out/"campaign.o", out/"map_edges.o", *(["-DDOTR_TEST_MAP_ONLY"] if map_only else []),
           "-Wl,--wrap=pvr_txr_surface_begin_render",
           "dreamcast/graphics/battle_sea.c", "dreamcast/graphics/battle_sea_pass.c",
           sdk/"addons/lib/dreamcast/libsh4der.a",
           *[f"dreamcast/storage/{x}.c" for x in ("model_range","data_afs","archive_directory")],
           *[f"dreamcast/graphics/{x}.c" for x in ("practice_assets","battle_fields","retained_field","practice_model_draw")],
           sha/"sha256.c", afs/"src/afs.c",
           *[dc/f"hardware/pvr/pvr_{x}.c" for x in ("texture","texture_layout","chunk_model",
               "chunk_cache","chunk_render","chunk_binding","chunk_texture_binding","chunk_route",
               "material","prim","frustum")], "-lm", "-lc", "-lgcc", "-o", out/"test.elf"]
    subprocess.run(cmd, cwd=ROOT, check=True)
    # 25 address bits include the entire 20 MiB disc fixture, not a game memory profile.
    summary = (r'printf "checks=%u errors=%u first=%u rc=%d\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&first,*(int*)&status'
               if map_only else
               r'printf "checks=%u errors=%u first=%u stage=%u rc=%d draws=%u strips=%u\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&first,*(unsigned*)&stage,*(int*)&status,*(unsigned*)&draws,*(unsigned*)&strips')
    result = subprocess.run([cc[:-3]+"gdb", "-nx", "-q", "-batch", out/"test.elf",
        "-ex", "set endian little", "-ex", "target sim", "-ex", "sim set-memory-size 25", "-ex", "load",
        "-ex", "break *main", "-ex", "break *field_result", "-ex", "run",
        "-ex", "set $r15=0x1ff0000", "-ex", "continue",
        *[arg for i in range(0 if map_only else 10) for arg in ("-ex",
            f'printf "stage {i}: draws=%u opaque=%u cutout=%u ordered=%u textures=%u\\n",'+
            ",".join(f"((unsigned*)&occupancy)[{5*i+j}]" for j in range(5)))],
        *([] if map_only else ["-ex", r'printf "sea: reference=%u waves=%u\n",*(unsigned*)&sea_reference,*(unsigned*)&sea_waves']),
        "-ex", r'printf "map: placements=%u strips=%u\n",*(unsigned*)&map_placements,*(unsigned*)&map_strips',
        "-ex", summary],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=True)
    (out/"check.log").write_text(result.stdout)
    print(*result.stdout.splitlines()[-(2 if map_only else 13):], sep="\n")
    expected = "rc=0" if map_only else "stage=10 rc=0 draws=84"
    if "in field_result" not in result.stdout or f" errors=0 first=0 {expected}" not in result.stdout:
        raise SystemExit(1)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("sdk","headers","disc","archive"):
        p.add_argument(name, type=Path)
    p.add_argument("cc")
    p.add_argument("--map-only", action="store_true")
    a = p.parse_args()
    run(a.sdk.resolve(), a.headers.resolve(), a.disc.resolve(), a.archive.resolve(), a.cc, a.map_only)
