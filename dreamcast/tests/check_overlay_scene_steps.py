"""Verify scene-to-scheduler register setup and local native relocations."""
import csv
import hashlib
import re
import struct
import subprocess
import sys
from pathlib import Path

root=Path(__file__).resolve().parents[2]
modules, build, cc=Path(sys.argv[1]),Path(sys.argv[2]),sys.argv[3]
with (root/"config/modules.tsv").open() as f:
    meta={r["name"]:r for r in csv.DictReader(f,delimiter="\t")}
with (root/"config/module_names.tsv").open() as f:
    routines=list(csv.DictReader(f,delimiter="\t"))
checked=0
for r in routines:
    name=r["module"]
    if not name.startswith("b") or not r["name"].endswith("_W_S"):
        continue
    addr=r["address"]
    path=root/f"src/mod/{name}.c"
    src=path.read_text()
    local=f"func_{addr}_{name}"
    if f"DOTR_SCENE_STEP({local}, g);\n#else\n" not in src:
        continue
    row=meta[name]; base=int(row["entry"],0)
    raw=(modules/(name+".mwo")).read_bytes()
    assert hashlib.sha1(raw).hexdigest()==row["sha1"]
    words=struct.unpack_from(f"<{int(row['text'],0)//4}I",raw,128)
    hits=[i for i,w in enumerate(words) if w==0x0c000000 | int(addr,16)//4]
    # Entry wrappers use the verified retail dispatch table; not every
    # manager also has a recovered name in module_names.tsv.
    managers=[int(x,16) for x in re.findall(r"return func_([0-9A-F]{8})_"+name+r"\(",
                                            (build/"entries"/(name+".c")).read_text())]
    assert len(hits)==1 and len(managers)==1,name
    pc=hits[0]; start=(managers[0]-base-128)//4
    reg=(words[pc-1]>>21)&31
    assert start < pc and reg in (16,17,18),name
    # The entry kept the incoming scene in s0/s1/s2. At the call, pass
    # exactly that address in a0 and clear the unused second argument.
    assert (0x70800628 | reg<<11) in words[start:start+40],name
    assert words[pc-1] == 0x70002628 | reg<<21 and words[pc+1]==0x70002e28,name
    assert re.search(r"static void "+local+r"\(\w+ \*\w+\)\s*\{",src),name
    obj=build/f"src/mod/{name}.o"
    rel=subprocess.check_output([cc.removesuffix("gcc")+"objdump","-r",str(obj)],text=True)
    assert re.search(r"R_SH_DIR32\s+\.text\."+local+r"\b",rel),name
    assert not re.search(r"R_SH_DIR32\s+_"+name+"_"+addr+r"\b",rel),name
    checked+=1
assert checked==51, checked
print(f"{checked} original scheduler calls and native local bindings verified")
