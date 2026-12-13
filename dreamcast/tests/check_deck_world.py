"""SH-4 Deck Edit replay, portrait generation and cold close test."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sdk, headers, assets = map(Path, sys.argv[1:4])
cc = shutil.which(sys.argv[4] if len(sys.argv) > 4 else "sh-elf-gcc")
out = Path(tempfile.mkdtemp(prefix="deck-world-", dir="build/dreamcast"))
print(out, flush=True)
pack = (assets / "UI/DECKFACE.PVR").resolve()
assert pack.stat().st_size == 350 * 8192
data = out / "pairs.S"
data.write_text(f'.section .rodata\n.global _pairs\n_pairs:\n.incbin "{pack}",8192,8192\n'
                f'.incbin "{pack}",2859008,8192\n')
guest = out / "test.elf"
overlay = sdk / "addons/libkosoverlay"
subprocess.run([cc, "-ml", "-m4-single", "-ffreestanding", "-std=gnu17", "-Os",
                "-fdata-sections", "-ffunction-sections", "-fno-strict-aliasing",
                "-Wall", "-Wextra", "-Werror", "-D_arch_dreamcast", "-DDOTR_DREAMCAST",
                "-Iinclude", "-Idreamcast/graphics", "-Idreamcast/storage", "-Idreamcast/math",
                "-I", assets, "-I", headers, "-I", overlay, "-I", sdk/"include",
                "-I", sdk/"kernel/arch/dreamcast/include", "-I", sdk/"addons/include",
                "-isystem", sdk/"addons/libsh4zam/upstream/include",
                "dreamcast/tests/deck_world.c", "dreamcast/storage/gallery_window.c",
                "dreamcast/graphics/editor_board.c",
                "-Wl,--wrap=dotr_practice_preview_capture,--wrap=dotr_practice_preview_render",
                overlay/"sha256.c", data, "-nostdlib", "-Wl,-e,_main,-Ttext,0x1000,--gc-sections",
                "-Wl,--wrap=aligned_alloc,--wrap=free", "-lc", "-lgcc", "-o", guest], check=True)
log = subprocess.check_output([cc[:-3]+"gdb", "-nx", "-q", "-batch", guest,
    "-ex", "set endian little", "-ex", "target sim", "-ex", "load",
    "-ex", "break *main", "-ex", "break *deck_result", "-ex", "run",
    "-ex", "set $r15=0x700000", "-ex", "continue",
    "-ex", r'printf "checks=%u line=%u errors=%u\n",*(unsigned*)&checks,*(unsigned*)&line,*(unsigned*)&errors'],
    text=True)
(out/"check.log").write_text(log)
print(log.splitlines()[-1])
if "in deck_result" not in log or " errors=0\n" not in log or "checks=0 " in log:
    raise SystemExit("deck owner test failed")
