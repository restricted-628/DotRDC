"""Check the direct Deck Edit reader with matched private VQ rows and SH-4 KOS residency."""
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

from pvr_sources import pvr_source
import zlib

sdk, headers, pack = map(Path, sys.argv[1:4])
cc = shutil.which(sys.argv[4] if len(sys.argv) > 4 else "sh-elf-gcc")
out = Path(tempfile.mkdtemp(prefix="deck-vq-", dir="build/dreamcast"))
print(out, flush=True)
table = (headers / "practice_gallery_crc.inc").read_text()
expected = [int(s, 16) for s in re.findall(r"0x([a-fA-F0-9]{8})u", table)]
stride = 18432
if pack.stat().st_size != 871 * stride:
    raise SystemExit("wrong PICTURE.VQ size")
with pack.open("rb") as src:
    if len(expected) != 871 or any(zlib.crc32(src.read(stride)) != crc for crc in expected):
        raise SystemExit("wrong PICTURE.VQ or CRC table")
data = out / "rows.S"
data.write_text(".section .rodata\n.global _rows\n_rows:\n" + "".join(
    f'.incbin "{pack.resolve()}",{i * stride},{stride}\n' for i in (0, 99, 100, 870)))
guest = out / "test.elf"
pvr = sdk / "kernel/arch/dreamcast/hardware/pvr"
subprocess.run([cc, "-ml", "-m4-single", "-ffreestanding", "-std=gnu17", "-Os",
                "-fdata-sections", "-ffunction-sections", "-fno-strict-aliasing",
                "-Wall", "-Wextra", "-Werror", "-D_arch_dreamcast", "-DDOTR_DREAMCAST",
                "-Iinclude", "-Idreamcast/graphics", "-Idreamcast/storage", "-I", headers,
                "-I", sdk/"include", "-I", sdk/"kernel/arch/dreamcast/include", "-I", sdk/"addons/include",
                "dreamcast/tests/deck_vq.c", "dreamcast/storage/gallery_window.c",
                "dreamcast/graphics/gallery_texture.c", pvr/"pvr_texture_layout.c",
                pvr/"pvr_mem_reservation.c", pvr/"pvr_texture_reservation.c", pvr_source(sdk, "texture_residency"),
                data, "-nostdlib", "-Wl,-e,_main,-Ttext,0x1000,--gc-sections", "-lc", "-lgcc", "-o", guest],
               check=True)
log = subprocess.check_output([cc[:-3]+"gdb", "-nx", "-q", "-batch", guest,
    "-ex", "set endian little", "-ex", "target sim", "-ex", "load",
    "-ex", "break *main", "-ex", "break *vq_result", "-ex", "run",
    "-ex", "set $r15=0xf0000", "-ex", "continue",
    "-ex", r'printf "checks=%u failures=%u first=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first'],
    text=True)
(out/"check.log").write_text(log)
print(log.splitlines()[-1])
if "in vq_result" not in log or " failures=0 " not in log or "checks=0 " in log:
    raise SystemExit("deck VQ test failed")
