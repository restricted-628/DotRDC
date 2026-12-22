"""SH-4 title admission with verified private packages and controlled I/O."""
from pathlib import Path
from pvr_sources import overlay_dir
import hashlib
import shutil
import subprocess
import sys
import tempfile

sdk, headers, files = (Path(p).resolve() for p in sys.argv[1:4])
cc = shutil.which(sys.argv[4] if len(sys.argv) > 4 else "sh-elf-gcc")
out = Path(tempfile.mkdtemp(prefix="title-direct-", dir="build/dreamcast"))
print(out, flush=True)
title, roses = files/"UI/TITLE.PVR", files/"MODEL/TROSES.BIN"
for path, digest in (
    (title, "b26c3f03a87a8af445e13bd373137478087fd2997b38d6bcf2c946050ed92aad"),
    (roses, "c3d71bc749c007dfd819a49228a3ea4b125211476e4df551ae6cec247a9ac788"),
    (headers/"title_chunks.h", "e448c8473210de53c72c5f12b91c469c95dc3d38d75dab8f53c3eb28331004d4"),
    (headers/"title_rose_ranges.generated.h", "fe0bb629f8aab8e421967940a09321695654be02914446888fa158c28dd39c29"),
):
    if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        raise ValueError(f"unexpected {path.name}")
data = out / "data.S"
data.write_text(f'.section .rodata\n.balign 32\n.global _title\n_title:\n.incbin "{title}"\n'
                f'.global _roses\n_roses:\n.incbin "{roses}"\n')
guest = out / "test.elf"
overlay = overlay_dir(sdk)
subprocess.run([cc, "-ml", "-m4-single", "-ffreestanding", "-std=gnu17", "-Os",
                "-fdata-sections", "-ffunction-sections", "-fno-strict-aliasing",
                "-Wall", "-Wextra", "-Werror", "-D_arch_dreamcast", "-DDOTR_DREAMCAST",
                "-Iinclude", "-Idreamcast/graphics", "-Idreamcast/storage", "-I", headers,
                "-I", sdk/"include", "-I", sdk/"kernel/arch/dreamcast/include", "-I", sdk/"addons/include",
                "-I", overlay, overlay/"sha256.c", "dreamcast/tests/title_direct.c",
                "dreamcast/graphics/title_media.c", "dreamcast/graphics/title_assets.c",
                "dreamcast/storage/model_range.c", data, "-nostdlib",
                "-Wl,-e,_main,-Ttext,0x1000,--gc-sections", "-lc", "-lgcc", "-o", guest], check=True)
log = subprocess.check_output([cc[:-3]+"gdb", "-nx", "-q", "-batch", guest,
    "-ex", "set endian little", "-ex", "target sim", "-ex", "load",
    "-ex", "break *main", "-ex", "break *title_result", "-ex", "run",
    "-ex", "set $r15=0x700000", "-ex", "continue",
    "-ex", r'printf "checks=%u failures=%u first=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first'],
    text=True)
(out/"check.log").write_text(log)
print(log.splitlines()[-1])
if "in title_result" not in log or " failures=0 " not in log or "checks=0 " in log:
    raise SystemExit("title direct test failed")
