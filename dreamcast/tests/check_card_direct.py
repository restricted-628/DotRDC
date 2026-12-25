"""SH-4 card text admission with verified private packages and controlled I/O."""
from pathlib import Path
from pvr_sources import overlay_dir
import hashlib
import shutil
import subprocess
import sys
import tempfile

sdk, headers, pack = (Path(p).resolve() for p in sys.argv[1:4])
cc = shutil.which(sys.argv[4] if len(sys.argv) > 4 else "sh-elf-gcc")
out = Path(tempfile.mkdtemp(prefix="card-direct-", dir="build/dreamcast"))
print(out, flush=True)
if hashlib.sha256(pack.read_bytes()).hexdigest() not in (
    "9511c06a8ef6ad99bc21fc9e06520f123dec975624c412e95de20463f338d611",
    "b5731314a051806931a4a155c5476aaf9029786bc4b9ff525d549d64b22ab4d8",
):
    raise ValueError("unexpected CARDTEXT.PVR")
if f"card_text_package_bytes = {pack.stat().st_size} " not in (headers / "card_assets.generated.h").read_text():
    raise ValueError("CARDTEXT.PVR size does not match generated headers")
data = out / "data.S"
data.write_text(f'.section .rodata\n.balign 32\n.global _package\n_package:\n.incbin "{pack}"\n')
guest = out / "test.elf"
overlay = overlay_dir(sdk)
subprocess.run([cc, "-ml", "-m4-single", "-ffreestanding", "-std=gnu17", "-Os", "-DNDEBUG",
                "-fdata-sections", "-ffunction-sections", "-fno-strict-aliasing",
                "-Wall", "-Wextra", "-Werror", "-D_arch_dreamcast", "-DDOTR_DREAMCAST",
                "-Iinclude", "-Idreamcast/graphics", "-Idreamcast/storage", "-I", headers,
                "-I", sdk/"include", "-I", sdk/"kernel/arch/dreamcast/include", "-I", sdk/"addons/include",
                "-I", overlay, "-DDOTR_TEST_ASSET_HASHES", "-Idreamcast/tests/asset_checks", "dreamcast/tests/asset_checks/sha256.c", "dreamcast/tests/card_direct.c",
                "-isystem", sdk/"addons/libsh4zam/upstream/include",
                "dreamcast/graphics/card_frame.c", "dreamcast/graphics/card_commands.c",
                "dreamcast/graphics/card_text.c", "dreamcast/storage/card_text_io.c",
                sdk/"kernel/arch/dreamcast/hardware/pvr/pvr_texture_layout.c", data, "-nostdlib",
                "-Wl,-e,_main,-Ttext,0x1000,--gc-sections", "-lc", "-lgcc", "-o", guest], check=True)
log = subprocess.check_output([cc[:-3]+"gdb", "-nx", "-q", "-batch", guest,
    "-ex", "set endian little", "-ex", "target sim", "-ex", "load",
    "-ex", "break *main", "-ex", "break *card_result", "-ex", "run",
    "-ex", "set $r15=0x700000", "-ex", "continue",
    "-ex", r'printf "checks=%u failures=%u first=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first'],
    text=True)
(out/"check.log").write_text(log)
print(log.splitlines()[-1])
if "in card_result" not in log or " failures=0 " not in log or "checks=0 " in log:
    raise SystemExit("card direct test failed")
