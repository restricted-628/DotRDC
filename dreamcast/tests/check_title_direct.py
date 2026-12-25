"""SH-4 title admission with verified private packages and controlled I/O."""
from pathlib import Path
from pvr_sources import overlay_dir
import argparse
import hashlib
import shutil
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
for name in ("sdk", "headers", "files"):
    parser.add_argument(name, type=Path)
parser.add_argument("compiler", nargs="?", default="sh-elf-gcc")
mode = parser.add_mutually_exclusive_group()
mode.add_argument("--pose", action="store_true", help="run the FTRV rose animation test from source")
mode.add_argument("--build-pose", action="store_true", help="test the built rose and game math objects")
args = parser.parse_args()
sdk, headers, files = (p.resolve() for p in (args.sdk, args.headers, args.files))
pose = args.pose or args.build_pose
cc = shutil.which(args.compiler)
if not cc:
    parser.error(f"compiler not found: {args.compiler}")
out = Path(tempfile.mkdtemp(prefix="title-direct-", dir="build/dreamcast"))
print(out, flush=True)
title, roses = files/"UI/TITLE.PVR", files/"MODEL/TROSES.BIN"
inputs = [
    (title, "b26c3f03a87a8af445e13bd373137478087fd2997b38d6bcf2c946050ed92aad"),
    (roses, "c3d71bc749c007dfd819a49228a3ea4b125211476e4df551ae6cec247a9ac788"),
    (headers/"title_chunks.h", "e448c8473210de53c72c5f12b91c469c95dc3d38d75dab8f53c3eb28331004d4"),
    (headers/"title_rose_ranges.generated.h", "fe0bb629f8aab8e421967940a09321695654be02914446888fa158c28dd39c29"),
]
if pose:
    inputs.append((headers/"title_roses.generated.h", "46344e6ea772688ee652dd87b6ccd3658ed3c11709892cb0b29cca4f382119fa"))
for path, digest in inputs:
    if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        raise ValueError(f"unexpected {path.name}")
data = out / "data.S"
data.write_text(f'.section .rodata\n.balign 32\n.global _title\n_title:\n.incbin "{title}"\n'
                f'.global _roses\n_roses:\n.incbin "{roses}"\n')
guest = out / "test.elf"
overlay = overlay_dir(sdk)
sources = ["-DDOTR_TEST_ASSET_HASHES", "-Idreamcast/tests/asset_checks", "dreamcast/tests/asset_checks/sha256.c", "dreamcast/tests/title_direct.c", "dreamcast/graphics/title_media.c",
           "dreamcast/graphics/title_assets.c", "dreamcast/storage/model_range.c"]
if pose:
    # Use the FTRV-capable simulator, not a build that treats FTRV as a nop.
    providers = ["src/render/rhgeom.c", "src/sdk/dreamcast/vu0_vectors.c", "src/sdk/dreamcast/numeric.c"]
    mesh = "dreamcast/graphics/title_rose_mesh.c"
    if args.build_pose:
        providers = [headers / Path(p).with_suffix(".o") for p in providers]
        mesh = headers / "dotr_native_title_rose_mesh.o"
    sources = ["-DDOTR_DREAMCAST_GAME", "-DDOTR_DC_SHZ_TRIG", "-DDOTR_DC_SHZ_GEOMETRY",
               "-DNDEBUG", "-ffp-contract=off", "-Isrc", "-isystem", sdk/"addons/libsh4zam/upstream/include",
               "dreamcast/tests/title_pose.c", mesh, *providers,
               sdk/"addons/lib/dreamcast/libPVR.a", "-lm"]
subprocess.run([cc, "-ml", "-m4-single", "-ffreestanding", "-std=gnu17", "-Os",
                "-fdata-sections", "-ffunction-sections", "-fno-strict-aliasing",
                *([] if pose else ["-Wall", "-Wextra", "-Werror"]), "-D_arch_dreamcast", "-DDOTR_DREAMCAST",
                "-Iinclude", "-Idreamcast/graphics", "-Idreamcast/storage", "-I", headers,
                "-I", sdk/"include", "-I", sdk/"kernel/arch/dreamcast/include", "-I", sdk/"addons/include",
                "-I", overlay, *sources, data, "-nostdlib",
                "-Wl,-e,_main,-Ttext,0x1000,--gc-sections", "-lc", "-lgcc", "-o", guest], check=True)
gdb = shutil.which("sh-elf-gdb") if pose else cc[:-3]+"gdb"
log = subprocess.check_output([gdb, "-nx", "-q", "-batch", guest,
    "-ex", "set endian little", "-ex", "target sim", "-ex", "load",
    "-ex", "break *main", "-ex", "break *title_result", "-ex", "run",
    "-ex", "set $r15=0x700000", "-ex", "continue",
    "-ex", r'printf "checks=%u failures=%u first=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first'],
    text=True)
(out/"check.log").write_text(log)
print(log.splitlines()[-1])
if "in title_result" not in log or " failures=0 " not in log or "checks=0 " in log:
    raise SystemExit("title direct test failed")
