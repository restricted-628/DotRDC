"""Check old blur calls against US overlay files; run with the modules directory."""
import csv
import hashlib
from pathlib import Path
import re
import struct
import sys

root = Path(__file__).resolve().parents[2]
with (root / "config/modules.tsv").open() as f:
    modules = {r["name"]: r for r in csv.DictReader(f, delimiter="\t")}


def stack_offset(words, call, register):
    # Start with the call's delay slot. Work back only over the instruction
    # forms observed before both arguments have been established.
    for pc in [call + 1, *range(call - 1, max(-1, call - 33), -1)]:
        x = words[pc]
        op, rs, rt = x >> 26, (x >> 21) & 31, (x >> 16) & 31
        if op in (0x28, 0x31, 0x39):  # sb, lwc1, swc1: no GPR destination
            continue
        if op == 0x1c and (x & 0x7ff) == 0x628:  # POR: rd
            assert (x >> 11) & 31 != register
        elif op in (9, 15, 0x24):  # addiu, lui, lbu: rt
            if rt == register:
                assert op == 9 and rs == 29
                return x & 0xffff
        elif x == 0:  # nop
            continue
        else:
            raise ValueError(f"unclassified instruction {x:08x}")
    raise ValueError("no stack address")


total = count = 0
for path in sorted((root / "src/mod").glob("*.c")):
    calls = re.findall(r"^\s*func_001F7170\(([^;\n]+)\);$", path.read_text(), re.M)
    if not calls:
        continue
    row = modules[path.stem]
    data = (Path(sys.argv[1]) / (path.stem + ".mwo")).read_bytes()
    assert hashlib.sha1(data).hexdigest() == row["sha1"]
    words = struct.unpack_from("<%dI" % (int(row["text"], 0) // 4), data, 128)
    sites = [i for i, word in enumerate(words) if word == (0x0c000000 | (0x1f7170 >> 2))]
    assert len(sites) == len(calls), path
    for i in sites:
        assert stack_offset(words, i, 6) != stack_offset(words, i, 7), (path, i)
    total += len(calls)
    count += 1
assert (total, count) == (138, 76)
print(f"Verified both colour addresses at {total} calls in {count} overlays.")
