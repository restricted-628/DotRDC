"""Test the fixed battle catalogue in the SH simulator. No proprietary inputs in git."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/"dreamcast"))
from storage.tools.bind_afs_recipes import generate


def run(sdk, headers, disc, archive, cc):
    build = ROOT/"build/dreamcast"
    build.mkdir(parents=True, exist_ok=True)
    out = Path(tempfile.mkdtemp(prefix="battle-bind-", dir=build))
    print(out, flush=True)
    for h in ("practice_assets_ranges.inc", "campaign_stone_scene.inc"):
        shutil.copyfile(headers/h, out/h)
    subprocess.run([sys.executable, "-B", "dreamcast/graphics/tools/prepare_battle_fields.py",
                    disc, archive, out/"battle_fields.inc"], cwd=ROOT, check=True)
    _, stats = generate(ROOT, out, {"DATA/MODEL.AFS": archive})
    print(stats, flush=True)
    (out/"samples.S").write_text('.section .rodata\n.balign 32\n.global _samples\n_samples:\n.incbin "MODEL.AFS"\n')
    dc = sdk/"kernel/arch/dreamcast"
    afs = sdk/"addons/libkosdec/libAFS"
    sha = sdk/"addons/libkosoverlay"
    includes = [out/"afs-recipes", out, "include", "dreamcast/storage", "dreamcast/graphics",
                "dreamcast/math", sdk/"addons/libsh4zam/upstream/include", sdk/"include",
                sdk/"addons/include", dc/"include", afs/"include", sha]
    cmd = [cc, "-ml", "-m4-single", "-std=gnu17", "-Os", "-ffreestanding",
           "-ffunction-sections", "-fdata-sections", "-fno-strict-aliasing",
           "-D_arch_dreamcast", "-DDOTR_DATA_AFS", "-DNDEBUG", "-ffp-contract=off",
           "-Wa,-I"+str(archive.parent), *["-I"+str(i) for i in includes],
           "-nostdlib", "-Wl,-e,_main,-Ttext,0x1000,--gc-sections",
           "-Wl,--wrap=aligned_alloc,--wrap=malloc,--wrap=calloc,--wrap=free",
           out/"samples.S", "dreamcast/tests/battle_fields.c",
           *[f"dreamcast/storage/{x}.c" for x in ("model_range","data_afs","archive_directory")],
           *[f"dreamcast/graphics/{x}.c" for x in ("practice_assets","battle_fields","retained_field","practice_model_draw")],
           sha/"sha256.c", afs/"src/afs.c",
           *[dc/f"hardware/pvr/pvr_{x}.c" for x in ("texture","texture_layout","chunk_model",
               "chunk_cache","chunk_render","chunk_binding","chunk_texture_binding","chunk_route",
               "material","prim")], "-lm", "-lc", "-lgcc", "-o", out/"test.elf"]
    subprocess.run(cmd, cwd=ROOT, check=True)
    # 25 address bits include the entire 20 MiB disc fixture, not a game memory profile.
    result = subprocess.run([cc[:-3]+"gdb", "-nx", "-q", "-batch", out/"test.elf",
        "-ex", "set endian little", "-ex", "target sim", "-ex", "sim set-memory-size 25", "-ex", "load",
        "-ex", "break *main", "-ex", "break *field_result", "-ex", "run",
        "-ex", "set $r15=0x1ff0000", "-ex", "continue",
        "-ex", r'printf "checks=%u errors=%u first=%u stage=%u rc=%d draws=%u strips=%u\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&first,*(unsigned*)&stage,*(int*)&status,*(unsigned*)&draws,*(unsigned*)&strips'],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=True)
    (out/"check.log").write_text(result.stdout)
    print(result.stdout.splitlines()[-1])
    if "in field_result" not in result.stdout or " errors=0 first=0 stage=10 rc=0 draws=84 " not in result.stdout:
        raise SystemExit(1)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("sdk","headers","disc","archive"):
        p.add_argument(name, type=Path)
    p.add_argument("cc")
    a = p.parse_args()
    run(a.sdk.resolve(), a.headers.resolve(), a.disc.resolve(), a.archive.resolve(), a.cc)
