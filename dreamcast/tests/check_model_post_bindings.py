"""Check converted post hooks against the owner's original US overlay files."""
import argparse
import csv
import hashlib
import re
import struct
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("modules", type=Path, help="directory containing the original .mwo files")
assets = parser.parse_args().modules
with (root / "config/modules.tsv").open() as f:
    registry = {row["name"]: row for row in csv.DictReader(f, delimiter="\t")}

checked = set()
count = 0
for path in sorted((root / "src/mod").glob("*.c")):
    sites = re.findall(r"^\s*(dotr_(?:unit_)?model_(?:post_shot|hooks))\(([^;\n]*)\);$",
                       path.read_text(), re.M)
    if not sites:
        continue
    row = registry[path.stem]
    data = (assets / (path.stem + ".mwo")).read_bytes()
    assert hashlib.sha1(data).hexdigest() == row["sha1"], path
    code = struct.unpack_from("<%dI" % (int(row["text"], 0) // 4), data, 128)
    base = int(row["entry"], 0) + 128
    # These two context variables share a retail address with trailing EE
    # instructions. Verify the recovered SW/LW sites and their high halves;
    # the native private variable must not replace the pending code marker.
    context = {"b296": (0x2900, 0x01e01cd0, 0x01e0200c),
               "b723": (0x5c80, 0x01e01c98, 0x01e0541c)}.get(path.stem)
    if context:
        lo, store, load = context
        for pc, instruction in [(store, 0xac220000 | lo), (load, 0x8c220000 | lo)]:
            at = (pc-base) // 4
            assert code[at] == instruction and 0x3c0101e0 in code[at-3:at]
        assert base + len(code)*4 > 0x01e00000 + lo
        assert 0x03e00008 in code[(0x01e00000+lo-base)//4:]
    hooks = []
    for form, args in sites:
        names = re.findall(r"func_([0-9A-F]{8})_(\w+)", args)
        paired = form == "dotr_unit_model_hooks"
        assert len(names) == (2 if paired else 1)
        selected = form != "dotr_model_post_shot"
        for index, (addr, module) in enumerate(names):
            assert module == path.stem
            register = 8 + (index if paired else int(selected))
            hooks.append((addr, selected, register, 0x20ec60 if paired else 0x209f70))
    for addr, selected, register, writer in hooks:
        address = int(addr, 16)
        jal = 0x0c000000 | ((0x1f70a0 if selected else 0x1f7070) >> 2)
        matches = []
        for i, word in enumerate(code):
            if word != jal:
                continue
            window = code[max(0, i-12):i+2]  # includes the call's delay slot
            for j, w in enumerate(window):
                if (w >> 26 != 9 or (w >> 16) & 31 != register
                        or w & 0xffff != address & 0xffff):
                    continue
                if any(v >> 26 == 15 and (v >> 16) & 31 == (w >> 21) & 31
                       and v & 0xffff == (address + 0x8000) >> 16 for v in window[:j]):
                    matches.append(i)
        assert len(matches) == 1, (path, addr, matches)
        start = (address-base) // 4
        end = code.index(0x03e00008, start)  # jr ra
        call = max(i for i in range(start, end) if code[i] >> 26 == 3)
        assert code[call] == 0x0c000000 | (writer >> 2), (path, addr)
        # After the packet writer, restore saved registers without touching v0.
        for w in code[call+2:end]:
            op = w >> 26
            assert (op in (0x1e, 0x23, 0x31, 0x37) and (w >> 21) & 31 == 29
                    and (op == 0x31 or (w >> 16) & 31 != 2)), (path, addr, hex(w))
        assert code[end+1] >> 16 == 0x27bd, (path, addr)
        checked.add(path)
        count += 1
assert (count, len(checked)) == (39, 30)
print(f"Verified {count} packet hooks in {len(checked)} original overlays.")
