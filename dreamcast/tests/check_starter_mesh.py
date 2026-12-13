"""SH-4 starter mesh test. Usage: check_starter_mesh.py sdk first_practice disc sh-elf-gcc"""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "dreamcast"))
sys.path.insert(0, str(ROOT / "dreamcast/graphics/tools"))
from prepare_duel_actors import generate
from storage.tools.bind_afs_recipes import EXTENT


def run(sdk, practice, disc, cc):
    out = Path(tempfile.mkdtemp(prefix="starter-mesh-", dir=ROOT/"build/dreamcast"))
    print(out, flush=True)
    probe = out/"actor_probe.inc"
    generate(disc, practice/"files/DATA/MONSTER.AFS", practice/"headers/practice_actor_plan.inc",
             probe, practice.parent/"campaign_opening/files/UI/DUELHUD.PVR")
    plan = probe.read_text()
    rows = list(EXTENT.finditer(plan.split("dotr_actor_extents[] = {")[1].split("};")[0]))
    starters = plan.split("dotr_actor_plans[] = {")[1].split(".physical_id = ")[-17:]
    parts = ["static const unsigned body_offsets[][5] = {"]
    asm = [".section .data", ".balign 32", ".global _bodies", "_bodies:"]
    pos = 0
    with (practice/"files/DATA/MONSTER.AFS").open("rb") as stream:
        for model in starters:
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
    (out/"body_offsets.inc").write_text("\n".join(parts)+"\n")
    (out/"bodies.S").write_text("\n".join(asm)+"\n")
    dc = sdk/"kernel/arch/dreamcast"
    includes = [out, "include", "dreamcast/storage", "dreamcast/graphics",
                practice/"headers", "dreamcast/math", sdk/"addons/libsh4zam/upstream/include",
                sdk/"include", sdk/"addons/include", dc/"include", sdk/"addons/libkosoverlay"]
    elf = out/"test.elf"
    cmd = [cc, "-ml", "-m4-single", "-Os", "-std=gnu17", "-ffreestanding", "-ffp-contract=off",
           "-fno-strict-aliasing", "-ffunction-sections", "-fdata-sections", "-D_arch_dreamcast",
           "-DNDEBUG", "-Wa,-I"+str(practice/"files"), *["-I"+str(d) for d in includes],
           "-nostdlib", "-Wl,-e,_main,-Ttext,0x1000,--gc-sections",
           "-Wl,--wrap=aligned_alloc,--wrap=malloc,--wrap=calloc,--wrap=free",
           out/"bodies.S", "dreamcast/tests/starter_mesh.c",
           *[f"dreamcast/graphics/{x}.c" for x in ("practice_actor_mesh", "practice_actor_binding",
               "practice_assets", "retained_field", "practice_model_draw")],
           *[dc/f"hardware/pvr/pvr_{x}.c" for x in ("texture", "texture_layout", "chunk_model",
               "chunk_cache", "chunk_render", "chunk_binding", "chunk_texture_binding", "chunk_route",
               "material", "prim")],
           "-lm", "-lc", "-lgcc", "-o", elf]
    subprocess.run(cmd, cwd=ROOT, check=True)
    result = subprocess.run([cc[:-3]+"gdb", "-nx", "-q", "-batch", elf, "-ex", "set endian little",
        "-ex", "target sim", "-ex", "load", "-ex", "break *main", "-ex", "break *mesh_result",
        "-ex", "run", "-ex", "set $r15=0x7f0000", "-ex", "continue",
        "-ex", "x/85uw &results", "-ex",
        r'printf "checks=%u errors=%u line=%u\n",*(unsigned*)&checks,*(unsigned*)&errors,*(unsigned*)&line'],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=True)
    (out/"check.log").write_text(result.stdout)
    print("Physical ID, strip count, opaque bytes, punch-through bytes, translucent bytes")
    values = [int(n) for line in result.stdout.splitlines() if "<results" in line
              for n in line.split(":",1)[1].split()]
    for i in range(0, len(values), 5):
        print(*values[i:i+5])
    print(result.stdout.splitlines()[-1])
    if "in mesh_result" not in result.stdout or " errors=0 line=0" not in result.stdout:
        raise SystemExit("mesh check failed")


if __name__ == "__main__":
    run(*(Path(a).resolve() for a in sys.argv[1:4]), sys.argv[4])
