"""Verify the private campaign label pack against the selected opening bundle."""
from pathlib import Path
from pvr_sources import overlay_dir
import re
import shutil
import struct
import subprocess
import sys
import tempfile

sdk, bundle, elf = (Path(p).resolve() for p in sys.argv[1:4])
cc = shutil.which(sys.argv[4] if len(sys.argv) > 4 else "sh-elf-gcc")
sys.path.insert(0, str(Path("dreamcast").resolve()))
from effects.practice_profile import digest
from native_components import (OPENING_INPUTS_SHA256, STARTER_INPUTS_SHA256,
                               campaign_label_inputs, selected_inputs)

out = Path(tempfile.mkdtemp(prefix="label-check-", dir="build/dreamcast")).resolve()
print(out, flush=True)
stamp = digest(bundle / "inputs.json")
if stamp not in (OPENING_INPUTS_SHA256, STARTER_INPUTS_SHA256):
    raise ValueError("unknown opening selection")
disc, _ = selected_inputs(bundle, out, digest, stamp, "campaign_opening")
before = disc.copy()
guide = Path(sys.argv[5]) if len(sys.argv) > 5 else bundle.parent / "first_practice/files/UI/DUELGUID.PVR"
_, _, header, pack = campaign_label_inputs(Path.cwd(), bundle, out, digest, disc, elf, guide=guide)
before.pop("UI/CAMSTART.PVR")
assert disc == {**before, "UI/CAMLABEL.PVR": digest(pack)}


def array(text, name):
    return [int(v, 16) for v in re.findall(r"0x[0-9a-f]+", text.split(name, 1)[1].split("};", 1)[0])]


old = (out / "campaign_speaker_names.generated.h").read_text()
new = header.read_text()
start = (bundle / "files/UI/CAMSTART.PVR").read_bytes()
names = bytes(array(old, "speaker_196[]") + array(old, "speaker_197[]"))
sys.path.insert(0, str(Path("dreamcast/graphics/tools").resolve()))
from cook_duel_guide import MAPLE_PALETTE, twiddled
pixels = guide.read_bytes()
expected = bytearray(4096)
for y in range(20):
    for x in range(60):
        pos = twiddled(x+58, y+100, 128)
        argb = MAPLE_PALETTE[(pixels[pos//2] >> (4*(pos%2))) & 15]
        texel = sum(round(v/17) << (4*i) for i, v in enumerate(argb.to_bytes(4, "little")))
        struct.pack_into("<H", expected, 2*twiddled(x, y, 32), texel)
assert pack.read_bytes() == names + start[64:576] + expected + bytes(512)
assert array(old, "speaker_palette[16]") == array(new, "speaker_palette[16]")
dialogue = bundle / "files/UI/CAMDIAL.AFS"
archive = dialogue.read_bytes()
offset, size = struct.unpack_from("<II", archive, 8)
assert archive[offset:offset+size] == struct.pack("<16I", *array(new, "speaker_palette[16]"))
assert struct.pack("<16I", *array(new, "start_palette[16]")) == start[:64]

data = out / "data.S"
data.write_text(f'''.section .data
.balign 32
.global _captions
_captions:
.incbin "{bundle}/files/UI/POSTDIAL.AFS",0,32768
.global _labels
_labels:
.incbin "{pack}"
.global _opening_page
_opening_page:
.incbin "{dialogue}",4096,57344
''')
pvr = sdk / "kernel/arch/dreamcast/hardware/pvr"
overlay = overlay_dir(sdk)
guest = out / "labels.elf"
flags = [cc, "-ml", "-m4-single", "-ffreestanding", "-std=gnu17", "-Os", "-ffunction-sections",
         "-fdata-sections", "-fno-strict-aliasing", "-D_arch_dreamcast", "-DDOTR_DREAMCAST",
         "-DDOTR_DREAMCAST_GAME", "-Iinclude", "-Isrc", "-I", out]
subprocess.run([*flags, "-c", "src/campaign/tkcamp.c", "-o", out / "tkcamp.o"], check=True)
subprocess.run([*flags, "-Wall", "-Wextra", "-Werror", "-Idreamcast/graphics", "-Idreamcast/storage",
                "-Idreamcast/math", "-I", sdk/"include", "-I", sdk/"kernel/arch/dreamcast/include",
                "-I", sdk/"addons/include", "-I", overlay,
                "-isystem", sdk/"addons/libsh4zam/upstream/include",
                "dreamcast/tests/overlay_sim_assert.c", "dreamcast/tests/campaign_labels.c",
                "dreamcast/graphics/campaign_name_media.c", "dreamcast/graphics/duel_window_assets.c",
                "dreamcast/graphics/campaign_choice_media.c", "dreamcast/graphics/campaign_dialogue_media.c",
                "dreamcast/graphics/campaign_opening_effects.c", "dreamcast/graphics/campaign_sparks.c",
                "dreamcast/graphics/campaign_ribbon.c",
                "dreamcast/graphics/campaign_window_draw.c", out / "tkcamp.o", "-DDOTR_TEST_ASSET_HASHES", "-Idreamcast/tests/asset_checks", "dreamcast/tests/asset_checks/sha256.c",
                pvr/"pvr_texture_layout.c", pvr/"pvr_texture.c", data, "-nostdlib",
                "-Wl,-e,_main,-Ttext,0x1000,--gc-sections,--wrap=aligned_alloc,--wrap=free",
                "-Wl,--wrap=pvr_txr_surface_upload_part", "-lc", "-lgcc", "-o", guest], check=True)
log = subprocess.check_output([cc[:-3]+"gdb", "-nx", "-q", "-batch", guest,
    "-ex", "set endian little", "-ex", "target sim", "-ex", "load",
    "-ex", "break *main", "-ex", "break *label_result", "-ex", "run",
    "-ex", "set $r15=0x700000", "-ex", "continue",
    "-ex", r'printf "checks=%u failures=%u first=%u\n",*(unsigned*)&checks,*(unsigned*)&failures,*(unsigned*)&first'],
    text=True)
(out/"check.log").write_text(log)
print(log.splitlines()[-1])
if "in label_result" not in log or " failures=0 " not in log or "checks=0 " in log:
    raise SystemExit("campaign label test failed")
