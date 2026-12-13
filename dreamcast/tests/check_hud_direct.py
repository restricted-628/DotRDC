"""SH-4 HUD read and lifetime check. Supply SDK, generated includes, retail ELF and CC."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sdk, headers, elf = map(Path, sys.argv[1:4])
cc = shutil.which(sys.argv[4] if len(sys.argv) > 4 else "sh-elf-gcc")
sys.path.insert(0, str(Path("dreamcast").resolve()))
from effects.practice_profile import HUD_TEXTURES, hud_inputs, lesson_header
sys.path.insert(0, str(Path("dreamcast/graphics/tools").resolve()))
from cook_duel_banner_font import image_reader
from cook_duel_guide import cook as cook_guide

out = Path(tempfile.mkdtemp(prefix="hud-direct-", dir="build/dreamcast")).resolve()
print(out, flush=True)
subprocess.run([sys.executable, "-B", "dreamcast/graphics/tools/cook_maple_textures.py", out], check=True)
lesson_header(Path.cwd(), out, elf)
cook_guide(image_reader(elf.read_bytes()), out)
disc = {"UI/DUELFONT.PVR": "existing"}
paths = hud_inputs(out, disc)
if disc != {"UI/DUELFONT.PVR": "existing", **HUD_TEXTURES} or set(paths) != {out / p for p in HUD_TEXTURES}:
    raise SystemExit("incomplete HUD selection")
for name in HUD_TEXTURES:
    conflict = {name: "wrong"}
    try:
        hud_inputs(out, conflict)
    except ValueError:
        if conflict != {name: "wrong"}:
            raise SystemExit("partial HUD publication")
    else:
        raise SystemExit(f"conflicting input accepted: {name}")
data = out / "data.S"
data.write_text(".section .rodata\n" + "".join(
    f'.balign 32\n.global _{label}\n_{label}:\n.incbin "{out}/UI/{stem}.PVR"\n'
    for label, stem in (("pad", "MAPLEPAD"), ("pages", "LESSON"))))
guest = out / "hud.elf"
overlay = sdk / "addons/libkosoverlay"
subprocess.run([cc, "-ml", "-m4-single", "-ffreestanding", "-std=gnu17", "-Os",
                "-fdata-sections", "-ffunction-sections", "-fno-strict-aliasing",
                "-Wall", "-Wextra", "-Werror", "-D_arch_dreamcast", "-DDOTR_DREAMCAST",
                "-Iinclude", "-Idreamcast/graphics", "-Idreamcast/storage", "-Idreamcast/math",
                "-I", out, "-I", headers, "-I", sdk/"include", "-I", sdk/"kernel/arch/dreamcast/include",
                "-I", sdk/"addons/include", "-I", overlay, "dreamcast/tests/hud_direct.c",
                "dreamcast/storage/duel_hud_io.c", "dreamcast/storage/model_range.c",
                "dreamcast/graphics/duel_player_panel_draw.c",
                overlay/"sha256.c", data,
                "-nostdlib", "-Wl,-e,_main,-Ttext,0x1000,--gc-sections",
                "-lc", "-lgcc", "-o", guest], check=True)
log = subprocess.check_output([cc[:-3]+"gdb", "-nx", "-q", "-batch", guest,
    "-ex", "set endian little", "-ex", "target sim", "-ex", "load",
    "-ex", "break *main", "-ex", "break *hud_result", "-ex", "run",
    "-ex", "set $r15=0x700000", "-ex", "continue",
    "-ex", r'printf "checks=%u failures=%u first=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first'],
    text=True)
(out/"check.log").write_text(log)
print(log.splitlines()[-1])
if "in hud_result" not in log or " failures=0 " not in log or "checks=0 " in log:
    raise SystemExit("HUD DMA test failed")
