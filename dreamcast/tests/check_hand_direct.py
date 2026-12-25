"""Exercise the production hand path with actual selected skins and KOS residency."""
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from pvr_sources import overlay_dir, pvr_source

sdk, bundle = map(Path, sys.argv[1:3])
cc = shutil.which(sys.argv[3] if len(sys.argv) > 3 else "sh-elf-gcc")
sys.path.insert(0, str(Path("dreamcast").resolve()))
from native_components import PRACTICE_INPUTS_SHA256, hand_inputs, field_inputs, selected_inputs

out = Path(tempfile.mkdtemp(prefix="hand-direct-", dir="build/dreamcast"))
print(out, flush=True)
def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


disc, _ = selected_inputs(bundle, out, digest, PRACTICE_INPUTS_SHA256, "first_practice")
ui = bundle/"files/UI"
before = disc.copy()
_, pack, _, crops, _, _ = hand_inputs(bundle, out, digest, disc)
del before["UI/CARDSKIN.PVR"]
if disc != {**before, "UI/HANDBASE.PVR": digest(pack), "UI/HANDSKIN.BIN": digest(crops)}:
    raise SystemExit("wrong hand asset selection")
_, faces, _, _ = field_inputs(bundle, out, digest, disc)
if "UI/DUELLARG.PVR" in disc or digest(faces) != disc["UI/FLDFACE.BIN"]:
    raise SystemExit("wrong field asset selection")
parity = out/"field_face_parity"
subprocess.run(["cc", "-O2", "-std=c11", "-Wall", "-Wextra", "-Werror", "-Iinclude",
                "-Idreamcast/graphics", "-Idreamcast/storage", "-I", out,
                "dreamcast/tests/field_face_parity.c", "dreamcast/graphics/duel_large_card_canvas.c",
                "dreamcast/graphics/duel_card_canvas.c",
                "-o", parity], check=True)
subprocess.run([parity, ui/"DUELLARG.PVR", ui/"DUELFLD.PVR",
                bundle/"files/DATA/PICTURE.VQ", faces, ui/"CARDSKIN.PVR", crops], check=True)
data = out/"data.S"
data.write_text(".section .rodata\n" + "".join(
    f'.balign 32\n.global _{name}\n_{name}:\n.incbin "{path.resolve()}"\n'
    for name, path in (("bases", pack), ("backs", ui/"DUELBACK.PVR"), ("skins", ui/"CARDSKIN.PVR"),
                       ("field", ui/"DUELFLD.PVR"), ("details", faces), ("crops", crops))))
guest = out/"test.elf"
pvr = sdk/"kernel/arch/dreamcast/hardware/pvr"
overlay = overlay_dir(sdk)
subprocess.run([cc, "-ml", "-m4-single", "-ffreestanding", "-std=gnu17", "-Os",
                "-fdata-sections", "-ffunction-sections", "-fno-strict-aliasing",
                "-Wall", "-Wextra", "-Werror", "-D_arch_dreamcast", "-DDOTR_DREAMCAST",
                "-DDOTR_SHARED_PACKET_HELPERS", "-DDOTR_SCENE_BANKS", "-DDOTR_NATIVE_TEXTURES",
                "-Iinclude", "-Idreamcast/graphics", "-Idreamcast/storage", "-I", out,
                "-I", sdk/"include", "-I", sdk/"kernel/arch/dreamcast/include", "-I", sdk/"addons/include",
                "-I", overlay, "dreamcast/tests/hand_direct.c", "-DDOTR_TEST_ASSET_HASHES", "-Idreamcast/tests/asset_checks", "dreamcast/tests/asset_checks/sha256.c",
                *(Path("dreamcast/graphics")/(name+".c") for name in (
                    "duel_hand_media", "duel_card_cache", "duel_card_canvas", "duel_card_draw_pvr", "duel_field_card_media",
                    "duel_large_card_canvas", "duel_large_card_io")),
                "dreamcast/storage/model_range.c", "dreamcast/storage/gallery_window.c",
                "dreamcast/storage/gallery_queue.c", pvr/"pvr_texture_layout.c",
                pvr/"pvr_mem_reservation.c", pvr/"pvr_texture_reservation.c", pvr_source(sdk, "texture_residency"),
                data, "-nostdlib", "-Wl,-e,_main,-Ttext,0x1000,--gc-sections,--wrap=dotr_duel_card_append",
                "-lc", "-lgcc", "-o", guest],
               check=True)
log = subprocess.check_output([cc[:-3]+"gdb", "-nx", "-q", "-batch", guest,
    "-ex", "set endian little", "-ex", "target sim", "-ex", "load",
    "-ex", "break *main", "-ex", "break *hand_result", "-ex", "run",
    "-ex", "set $r15=0x700000", "-ex", "continue",
    "-ex", r'printf "checks=%u failures=%u first=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first'],
    text=True)
(out/"check.log").write_text(log)
print(log.splitlines()[-1])
if "in hand_result" not in log or " failures=0 " not in log or "checks=0 " in log:
    raise SystemExit("hand DMA test failed")
