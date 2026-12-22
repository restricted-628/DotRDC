"""Check the release game's three C aliases and run its backend in the SH simulator."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from startup_link import ROOT, check_memory_bindings, memory_link_flags


def check(link):
    sdk = Path(os.environ["KOS_BASE"])
    obj = link / "shz_mem_release.o"
    nm = lambda p: subprocess.check_output(["sh-elf-nm", "--defined-only", p], text=True)
    check_memory_bindings(nm(link / "game.elf"))
    imports = subprocess.check_output(["sh-elf-nm", "-u", obj], text=True)
    if any(not line.split()[-1].startswith("_shz_") for line in imports.splitlines()):
        raise SystemExit("unexpected assertion or recursive libc call: " + imports)
    with tempfile.TemporaryDirectory() as tmp:
        elf = Path(tmp) / "test.elf"
        subprocess.run(["sh-elf-gcc", "-ml", "-m4-single", "-std=gnu17", "-Os", "-DNDEBUG",
                        "-ffreestanding", "-ffunction-sections", "-fdata-sections",
                        "-Idreamcast/graphics", "-isystem", sdk / "addons/libsh4zam/upstream/include",
                        "-nostdlib", "-Wl,-e,_main,-Ttext,0x1000,--gc-sections", *memory_link_flags(),
                        "dreamcast/tests/shz_memory.c", obj, sdk / "addons/lib/dreamcast/libsh4zam.a",
                        "-lgcc", "-o", elf], check=True, cwd=ROOT)
        check_memory_bindings(nm(elf))
        commands = ["set endian little", "target sim", "load", "break *main", "break *memory_result",
                    "run", "set $r15=0xf0000", "continue",
                    'printf "checks=%u failures=%u\\n", *(unsigned *)&checks, *(unsigned *)&failures']
        log = subprocess.check_output(["sh-elf-gdb", "-nx", "-q", "-batch", elf,
                                       *(s for cmd in commands for s in ("-ex", cmd))],
                                      text=True, stderr=subprocess.STDOUT, timeout=120)
        if "checks=3484 failures=0" not in log.splitlines():
            raise SystemExit(log)
        print(log.splitlines()[-1])


if __name__ == "__main__":
    check(Path(sys.argv[1]).resolve())
