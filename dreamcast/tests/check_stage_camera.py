"""Run the battle initializer, queue and mounted libAFS against all ten original tracks."""
from pathlib import Path
from pvr_sources import overlay_dir
import argparse
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "dreamcast"))
from disc_map import Iso
from resident_names import emit
from storage.tools import cook_stage_camera as camera
from storage.tools.bind_afs_recipes import generate


def check(disc, sdk, cc):
    build = ROOT / "build/dreamcast"
    build.mkdir(parents=True, exist_ok=True)
    out = Path(tempfile.mkdtemp(prefix="stage-camera-", dir=build))
    print(out, flush=True)
    pack = camera.cook(disc, out)
    _, stats = generate(ROOT, out, {camera.PATH: pack})
    assert stats[camera.PATH]["retained"] == 10
    with disc.open("rb") as f:
        iso = Iso(f)
        (out/"SLUS").write_bytes(iso.read(*iso.find("SLUS_205.15")))
        (out/"tracks").write_bytes(iso.read(*iso.find("DATA/STAGECAM.MRG")))
    emit(ROOT, out/"dotr_resident_aliases.generated.h")
    subprocess.run([sys.executable, "-B", "dreamcast/resident_data.py", out/"SLUS", out/"resident.S"],
                   cwd=ROOT, check=True)
    (out/"samples.S").write_text(
        '.section .rodata\n.balign 32\n.global _archive\n_archive:\n.incbin "files/DATA/STAGECAM.AFS"\n'
        '.global _tracks\n_tracks:\n.incbin "tracks"\n')
    afs, sha = sdk/"addons/libkosdec/libAFS", overlay_dir(sdk)
    flags = [cc, "-ml", "-m4-single", "-std=gnu17", "-Os", "-ffreestanding",
            "-fno-strict-aliasing", "-ffunction-sections", "-fdata-sections",
            "-Iinclude", "-Isrc", "-I"+str(out), "-I"+str(out/"afs-recipes"),
            "-I"+str(afs/"include"), "-I"+str(sha)]
    args = [*flags, "-Wa,-I"+str(out), "-nostdlib", "-Wl,-e,_main,-Ttext,0x1000,--gc-sections",
            "-Wl,--wrap=aligned_alloc,--wrap=free", out/"resident.S", out/"samples.S",
            "dreamcast/storage/data_afs.c", "dreamcast/storage/archive_directory.c",
            "-DDOTR_TEST_ASSET_HASHES", "-Idreamcast/tests/asset_checks", "dreamcast/tests/asset_checks/sha256.c", afs/"src/afs.c"]
    for stem in ("src/battle/szbattle", "src/system/szfile", "dreamcast/tests/stage_camera"):
        obj = out/(Path(stem).name+".o")
        subprocess.run([*flags, "-DDOTR_DREAMCAST", "-DDOTR_DREAMCAST_GAME",
                        "-DDOTR_DATA_AFS", "-DDOTR_SECTL_AFS", "-c", stem+".c", "-o", obj],
                       cwd=ROOT, check=True)
        args.append(obj)
    subprocess.run([*args, "-lc", "-lgcc", "-o", out/"test.elf"], cwd=ROOT, check=True)
    result = subprocess.run([cc[:-3]+"gdb", "-nx", "-q", "-batch", out/"test.elf",
        "-ex", "set endian little", "-ex", "target sim", "-ex", "load",
        "-ex", "break *main", "-ex", "break *camera_result", "-ex", "run",
        "-ex", "set $r15=0x3f0000", "-ex", "continue",
        "-ex", r'printf "checks=%u errors=%u first=%u\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&first'],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=True)
    (out/"check.log").write_text(result.stdout)
    print(result.stdout.splitlines()[-1])
    if "in camera_result" not in result.stdout or " errors=0 first=0" not in result.stdout or "checks=0 " in result.stdout:
        raise SystemExit(1)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("disc", type=Path)
    p.add_argument("sdk", type=Path)
    p.add_argument("cc")
    a = p.parse_args()
    check(a.disc.resolve(), a.sdk.resolve(), a.cc)
