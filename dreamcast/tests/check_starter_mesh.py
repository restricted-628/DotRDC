"""SH-4 duel mesh test. Usage: check_starter_mesh.py sdk first_practice disc sh-elf-gcc"""
from hashlib import sha256
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

from pvr_sources import overlay_dir, pvr_source

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "dreamcast"))
sys.path.insert(0, str(ROOT / "dreamcast/graphics/tools"))
from prepare_duel_actors import generate, STARTERS, OPPONENTS
from monster_inventory import Iso, image_reader
from storage.tools.bind_afs_recipes import EXTENT


def check_leaders(disc, plan):
    with disc.open("rb") as f:
        iso = Iso(f)
        read = image_reader(iso.read(*iso.find("SLUS_205.15")))
    ids = struct.unpack("<854H", read(0x2cd8a0, 1708))
    decks = list(struct.iter_unpack("<41H", read(0x2d0970, 51*82)))[26:]
    leaders = {deck[0] & 4095 for deck in decks}
    units = {card & 4095 for deck in decks for card in deck[1:] if (card & 4095) < 683}
    pairs = {(int(xax), int(model)) for xax, model in
             re.findall(r"\.xax = (\d+),\s*\.physical_id = (\d+)", plan)}
    models = {model for _, model in pairs}
    if len(leaders) != 23 or leaders - models or any(ids[xax] != model for xax, model in pairs):
        raise ValueError("missing opposing leader or incorrect card-to-model binding")
    print(f"{len(models)}/683 models; rows 26-50: {len(leaders)} leaders, "
          f"{len(units & models)}/{len(units)} nonleader monster IDs")


def run(sdk, practice, disc, cc):
    out = Path(tempfile.mkdtemp(prefix="starter-mesh-", dir=ROOT/"build/dreamcast"))
    print(out, flush=True)
    probe = out/"practice_actor_plan.inc"
    generate(disc, practice/"files/DATA/MONSTER.AFS", practice/"headers/practice_actor_plan.inc",
             probe, practice.parent/"campaign_opening/files/UI/DUELHUD.PVR")
    plan = probe.read_text()
    check_leaders(disc, plan)
    rows = list(EXTENT.finditer(plan.split("dotr_actor_extents[] = {")[1].split("};")[0]))
    expected = STARTERS + OPPONENTS
    models = plan.split("dotr_actor_plans[] = {")[1].split(".physical_id = ")[-len(expected):]
    if tuple(int(m.split(",")[0]) for m in models) != expected:
        raise ValueError("wrong appended roster or order")
    # Fit the real AFS bodies, work arrays and stack in simulator RAM.
    for start in range(0, len(models), 12):
        batch = out / f"batch-{start}"
        batch.mkdir()
        check_batch(sdk, practice, cc, batch, rows, models[start:start+12], start)


def check_batch(sdk, practice, cc, out, rows, models, start):
    parts = ["static const unsigned body_offsets[][5] = {"]
    asm = [".section .data", ".balign 32", ".global _bodies", "_bodies:"]
    pos = 0
    with (practice/"files/DATA/MONSTER.AFS").open("rb") as stream:
        for model in models:
            offsets = []
            fields = model.split(".body = {")[1].split("}")[0].split(",")
            for ordinal in map(int, fields[:5]):
                row = rows[ordinal]
                off, size, stored = map(int, row.groups()[:3])
                stream.seek(off)
                data = stream.read(size)
                if sha256(data).digest() != bytes(int(v,16) for v in row[4].split(",")):
                    raise ValueError("wrong actor member")
                asm.append(f'.incbin "DATA/MONSTER.AFS", {off}, {stored}')
                offsets.append(pos)
                pos += stored
            parts.append("    {" + ",".join(map(str,offsets)) + "},")
    parts.append("};")
    run_mesh(sdk, practice, cc, out, parts, asm, start, len(models))


def run_mesh(sdk, practice, cc, out, parts, asm, start, count):
    (out/"body_offsets.inc").write_text("\n".join(parts)+"\n")
    (out/"bodies.S").write_text("\n".join(asm)+"\n")
    dc = sdk/"kernel/arch/dreamcast"
    includes = [out, out.parent, "include", "dreamcast/storage", "dreamcast/graphics",
                practice/"headers", "dreamcast/math", sdk/"addons/libsh4zam/upstream/include",
                sdk/"include", sdk/"addons/include", dc/"include", overlay_dir(sdk)]
    elf = out/"test.elf"
    cmd = [cc, "-ml", "-m4-single", "-Os", "-std=gnu17", "-ffreestanding", "-ffp-contract=off",
           "-fno-strict-aliasing", "-ffunction-sections", "-fdata-sections", "-D_arch_dreamcast",
           "-DNDEBUG", f"-DPROBE_OFFSET={start}", "-Wa,-I"+str(practice/"files"), *["-I"+str(d) for d in includes],
           "-nostdlib", "-Wl,-e,_main,-Ttext,0x1000,--gc-sections",
           "-Wl,--wrap=aligned_alloc,--wrap=malloc,--wrap=calloc,--wrap=free",
           out/"bodies.S", "dreamcast/tests/starter_mesh.c",
           *[f"dreamcast/graphics/{x}.c" for x in ("practice_actor_mesh", "practice_actor_binding",
               "practice_assets", "retained_field", "practice_model_draw", "model_texture_motion")],
           *[pvr_source(sdk, x) for x in ("texture", "texture_layout", "chunk_model",
               "chunk_cache", "chunk_render", "chunk_binding", "chunk_texture_binding", "chunk_route",
               "material", "prim")],
           "-lm", "-lc", "-lgcc", "-o", elf]
    subprocess.run(cmd, cwd=ROOT, check=True)
    width = 6 if "BOARD_LOD_PROBE" in parts[0] else 5
    result = subprocess.run([cc[:-3]+"gdb", "-nx", "-q", "-batch", elf, "-ex", "set endian little",
        "-ex", "target sim", "-ex", "sim set-memory-size 24", "-ex", "load",
        "-ex", "break *main", "-ex", "break *mesh_result",
        "-ex", "run", "-ex", "set $r15=0xff0000", "-ex", "continue",
        "-ex", f"x/{width*count}uw &results", "-ex",
        r'printf "checks=%u errors=%u line=%u\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&line'],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=True)
    (out/"check.log").write_text(result.stdout)
    column = "full bytes" if width == 6 else "strip count"
    print(f"Physical ID, {column}, opaque bytes, punch-through bytes, translucent bytes" +
          (", tier RAM" if width == 6 else ""))
    values = [int(n) for line in result.stdout.splitlines() if "<results" in line
              for n in line.split(":",1)[1].split()]
    for i in range(0, len(values), width):
        print(*values[i:i+width])
    print(result.stdout.splitlines()[-1])
    if "in mesh_result" not in result.stdout or " errors=0 line=0" not in result.stdout:
        raise SystemExit("mesh check failed")
    return [values[i:i+width] for i in range(0, len(values), width)]


if __name__ == "__main__":
    run(*(Path(a).resolve() for a in sys.argv[1:4]), sys.argv[4])
