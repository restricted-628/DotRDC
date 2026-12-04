"""Check the original scene/slot call sites and their compiled native draw targets.

Usage: python3 check_overlay_draw_slots.py ORIGINAL_MODULES BUILD SH_ELF_GCC
"""
import csv
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
# Manager, saved scene register, running slot register, pairs of JAL PC and target.
# Offsets are relative to the module load base, not to the start of its text.
SITES = {
    627: (0x28c0,16,18,"2c40:ed0 2cb4:920 2cf0:1190 2d28:1190 2dc0:ed0 2e48:ed0 2e78:1190 2eb0:1190 2f2c:920"),
    641: (0x2510,17,18,"28d0:1230 296c:920 2a4c:14f0 2ac4:1230 2af8:ed0"),
    703: (0x3440,17,18,"382c:9b0 38cc:9b0 39ec:19c0 3a64:12c0 3ad4:19c0 3b70:f60"),
    749: (0x31e0,16,18,"3688:e70 3704:e70 3780:1940 3810:1d40"),
    750: (0x2f60,18,19,"32fc:ed0 339c:920 3424:1230 34dc:14f0 3594:14f0 3604:18f0"),
    751: (0x2240,17,18,"25bc:c80 25f0:920 26bc:f40 2784:f40 2818:f40"),
    757: (0x2f00,17,18,"33b0:920 3518:14f0 3594:1230 3654:920 368c:ed0"),
    759: (0x3020,16,18,"3644:12f0"),
    849: (0x33d0,16,18,"3958:920 3a18:920 3aa0:c80 3b74:1570 3c18:920"),
}


def check(modules, build, cc):
    with (ROOT / "config/modules.tsv").open() as f:
        manifest = {r["name"]: r for r in csv.DictReader(f, delimiter="\t")}
    units = {u["source"]: u for u in json.loads((build/"report.json").read_text())["units"]}
    checked = 0
    for n, (manager, scene, slot, pairs) in SITES.items():
        name = f"b{n}"
        row = manifest[name]
        raw = (modules/(name+".mwo")).read_bytes()
        assert raw[:4] == b"MWo3" and hashlib.sha1(raw).hexdigest() == row["sha1"], name
        base = int(row["entry"], 0)
        words = struct.unpack_from(f"<{len(raw)//4}I", raw)
        path = f"src/mod/{name}.c"
        unit = units[path]
        assert unit["state"] == "object" and unit["source_sha256"] == hashlib.sha256((ROOT/path).read_bytes()).hexdigest(), name
        section = f".text.func_{base+manager:08X}_{name}"
        relocs = subprocess.check_output([cc.removesuffix("gcc")+"objdump", "-r", "-j",
            section, build/Path(path).with_suffix(".o")], text=True)
        dests = {line.split()[-1] for line in relocs.splitlines() if "R_SH_DIR32" in line}
        for pair in pairs.split():
            pc, target = (int(x,16) for x in pair.split(":"))
            i = pc//4
            assert words[i] == 0x0c000000 | ((base+target)//4), (name,pair)
            start = i-24
            for j in range(start,i):
                if words[j] >> 26 == 3:
                    start = j+2
            setup = words[start:i] + (words[i+1],)  # include delay slot, exclude earlier call
            assert (0x70002628 | scene<<21) in setup, (name,pair,"scene")
            assert (0x240502a0 | slot<<21) in setup, (name,pair,"slot")
            assert f".text.func_{base+target:08X}_{name}" in dests, (name,pair,"native draw")
            checked += 1
        assert (0x24000070 | slot<<21 | slot<<16) in words[i+2:i+128], (name,"slot step")
    print(f"{checked} original scene/slot calls checked against {len(SITES)} compiled SH-4 managers")


if __name__ == "__main__":
    check(Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3])
