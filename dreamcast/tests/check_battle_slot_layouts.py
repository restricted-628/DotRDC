"""Compare compiled SH-4 scene offsets with the original overlay call instructions."""
import csv
import hashlib
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'dreamcast'))
from resident_names import emit

modules,cc=map(Path,sys.argv[1:])
out=Path(tempfile.mkdtemp(prefix="battle-layout-",dir=root/"build/dreamcast"))
emit(root,out/"dotr_resident_aliases.generated.h")
with (root/"config/modules.tsv").open() as f:
    registry={r["name"]:r for r in csv.DictReader(f,delimiter="\t")}
total=0
for name in "b005 b126 b155 b160 b181 b197 b368 b381 b404 b473 b510 b596".split():
    row=registry[name]; image=(modules/(name+".mwo")).read_bytes()
    assert hashlib.sha1(image).hexdigest()==row["sha1"]
    code=struct.unpack_from("<%dI"%(int(row["text"],0)//4),image,128)
    c=(root/"src/mod"/(name+".c")).read_text()
    scene=re.findall(r"(Scene_"+name+r"_\w+) \*g\b",c)[-1]
    checks=[]
    for address in re.findall(r"DOTR_PS2_IMPORT\(extern void func_(\w+)_"+name+r"\(\);\)",c):
        op=0x0c000000|(int(address,16)>>2)
        sites=[i for i,w in enumerate(code) if w==op]
        calls=re.findall(r"^\s*func_"+address+"_"+name+r"\((.+)\);$",c,re.M)
        # Both preprocessor arms of the fade/camera calls name the same fields.
        fields=list(dict.fromkeys(tuple(re.findall(r"g->(\w+)",args)[:2 if name=="b197" else 1])
                                  for args in calls))
        assert len(fields)==len(sites)>0,(name,address)
        for i,members in zip(sites,fields):
            for reg,member in enumerate(members,5 if name=="b197" else 4):
                # ADDIU arg, saved scene register, offset, including delay slot.
                matches=[w for w in code[i-4:i+2] if w>>26==9 and
                         16 <= (w>>21&31) <= 23 and w>>16&31==reg]
                assert matches,(name,address,member)
                checks.append(f'_Static_assert(__builtin_offsetof({scene},{member})'
                              f'=={matches[-1]&65535}, "{name} {address} {member}");')
    subprocess.run([cc,"-ml","-m4-single","-std=gnu17","-ffreestanding","-fsyntax-only",
                    "-DDOTR_DREAMCAST","-DDOTR_DREAMCAST_GAME","-DDOTR_DREAMCAST_MODULE",
                    "-Iinclude","-Isrc","-I"+str(out),"-xc","-"],cwd=root,check=True,text=True,
                   input=f'#include "mod/{name}.c"\n'+'\n'.join(checks)+'\n')
    total+=len(checks)
print(f"Original scene member offsets matched: {total} in 12 overlays")
