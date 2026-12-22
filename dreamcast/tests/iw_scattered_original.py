"""Check the retarget against the provided unmodified module bundle."""
import csv
import hashlib
import struct
import sys
from pathlib import Path

records = {r["name"]: r for r in csv.DictReader(open("config/modules.tsv"), delimiter="\t")}
bodies = {"b046": 0x1520, "b148": 0x2790, "b357": 0x1790,
          "b417": 0x2790, "b527": 0x1520, "b850": 0x6e0}
expected_calls = ([0x2086d0, 0x107790, 0x107790, 0x208700, 0x108ef0] +
                  [0x108030] * 8 + [0x205440] * 4 + [0x208cb0, 0x1a23b0, 0x2075f0])
for name, offset in bodies.items():
    raw = (Path(sys.argv[1]) / (name + ".mwo")).read_bytes()
    rec = records[name]
    assert hashlib.sha1(raw).hexdigest() == rec["sha1"], name
    body = raw[offset:offset+335*4]
    assert hashlib.sha256(body).hexdigest() == "43f82c47692ee2218864370204806e1e4934e5dc7462692c83d46070b5673f75", name
    assert [(w & 0x3ffffff) * 4 for w, in struct.iter_unpack("<I", body) if w >> 26 == 3] == expected_calls
    target = (3 << 26) | ((0x1e00000 + offset) >> 2)
    text = raw[0x80:0x80+int(rec["text"], 16)]
    assert sum(w == target for w, in struct.iter_unpack("<I", text)) == (2 if name == "b357" else 1), name
print("IWScatteredCircle4: six original bodies, 7 caller sites, 20 ordered resident calls")
