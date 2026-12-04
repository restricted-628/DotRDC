"""Verify direct retail call destinations in both families of native ring walkers."""
import argparse
from collections import Counter
import csv
import hashlib
from pathlib import Path
import re
import struct

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("modules", type=Path)
assets = parser.parse_args().modules
with (root / "config/modules.tsv").open() as f:
    manifest = {r["name"]: r for r in csv.DictReader(f, delimiter="\t")}
families = Counter()
for path in sorted((root / "src/mod").glob("*.c")):
    src = path.read_text()
    sites = list(re.finditer(r"DOTR_RING_BURST\(\w+, func_([A-F0-9]{8})_(\w+),\s*(\w+),", src))
    if not sites:
        continue
    assert len(sites) == 1, path
    site, = sites
    addr, name, family = site.groups()
    assert name == path.stem
    functions = list(re.finditer(r"^static [^\n;(]*\bfunc_([0-9A-F]{8})_\w+\([^;]*?\)\s*\{", src, re.M))
    start = [m for m in functions if m.start() < site.start()][-1]
    end = next(m for m in functions if m.start() > site.start())
    raw = (assets / (name + ".mwo")).read_bytes()
    row = manifest[name]
    assert hashlib.sha1(raw).hexdigest() == row["sha1"], path
    base = int(row["entry"], 0)
    a, b = [int(m[1], 16) - base for m in (start, end)]
    assert 128 <= a < b <= 128 + int(row["text"], 0)
    words = struct.unpack_from(f"<{(b-a)//4}I", raw, a)
    assert words.count(0x0c000000 | (int(addr, 16) >> 2)) == 1, (name, addr)
    families[family] += 1
assert families == {"Emit_b010_01E00DC0": 34, "Burst_b029_01E00C20": 11}, families
print("Verified 45 ring walker calls in 45 original overlays (34 + 11).")
