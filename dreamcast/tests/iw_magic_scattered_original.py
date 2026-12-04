"""Identify the exact magic-ring group and check its original mode-bearing callers."""
import csv
import hashlib
import struct
import sys
from pathlib import Path

raw = (Path(sys.argv[1])/"b193.mwo").read_bytes()
with open("config/modules.tsv") as manifest:
    registry = {r["name"]: r for r in csv.DictReader(manifest, delimiter="\t")}
record = registry["b193"]
assert hashlib.sha1(raw).hexdigest() == record["sha1"]
body = raw[0x1d70:0x2290]
assert len(body) == 328*4 and hashlib.sha256(body).hexdigest() == "8ee874b74a7e1f22b14d30834ec245e835fa3848164126c3c1084ef767a1b15f"
assert body[-12:] == bytes(12)  # alignment after the return delay slot
found = []
for name,row in registry.items():
    image = (Path(sys.argv[1])/(name+".mwo")).read_bytes()
    text = image[0x80:0x80+int(row["text"],16)]
    offset = text.find(body[:325*4])
    if offset != -1:
        assert hashlib.sha1(image).hexdigest() == row["sha1"]
        assert text[offset:offset+328*4] == body and text.find(body[:325*4],offset+1) == -1
        offset += 0x80
        opcode = (3<<26) | ((0x1e00000+offset)>>2)
        calls = [0x80+i*4 for i,(w,) in enumerate(struct.iter_unpack("<I",text)) if w==opcode]
        assert len(calls)==1 and struct.unpack_from("<I",image,calls[0]-12)[0]==0x24070020
        found.append((name,offset,calls[0]))
assert found == [("b193",0x1d70,0x3884),("b749",0x1420,0x3574)]
calls = [(w & 0x3ffffff)*4 for w, in struct.iter_unpack("<I",body) if w >> 26 == 3]
assert calls == ([0x2086d0]*2 + [0x107790]*2 + [0x208700,0x108ef0] + [0x108030]*8 +
                 [0x205440]*4 + [0x208cb0,0x1a23b0,0x2075f0])
def word(offset):
    return struct.unpack_from("<I",raw,offset)[0]
def jal(offset):
    return (3<<26) | ((0x1e00000+offset)>>2)
assert word(0x3878)==0x24070020 and word(0x3884)==jal(0x1d70)  # li a3,0x20
assert word(0x3178)==jal(0x80) and word(0x39ac)==jal(0x3c30)
for pc, fn in ((0x2308,0x2780),(0x231c,0x2910),(0x235c,0x2780),(0x2370,0x2910),
               (0x2428,0x2530),(0x243c,0x2b10),(0x24c0,0x2e50)):
    assert word(pc-12)==0x3c0201e0 and word(pc-8)==0x24450000|fn
    assert word(pc)==jal(0x3a90) and word(pc+4)==0x70003628
print("IWMagicScatteredCircle1: 2 original bodies of 325 instructions + 3 pad words, 2 callers; b193's 7 callback registrations verified")
