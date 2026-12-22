"""Compare the changed resident imports with retail call sites and SH-4 objects."""
import csv
import hashlib
import re
import struct
import subprocess
import sys
from pathlib import Path

build,modules,nm=map(Path,sys.argv[1:])
root=Path(__file__).resolve().parents[2]
registry={r['name']:r for r in csv.DictReader((root/'config/modules.tsv').read_text().splitlines(),delimiter='\t')}
aliases={name:int(addr,16) for name,addr in re.findall(r'^(\w+) = 0x([0-9a-fA-F]+);',
    (root/'config/symbol_addrs.txt').read_text(),re.M)}
counts={
 'b062':{'ExGetAlphaVal':1,'ExSortDispBlur':1}, 'b081':{'Ex3d_RotTransPers':2},
 'b083':{'SzEffect_SetAnimDir2':2,'ExGetAlphaVal':1,'ExSortDispBlur':1},
 'b289':{'LkDecrSHORT':1},'b423':{'SzEffect_SetModelRotC':1,'SzEffect_GetModelRotC':1},
 'b454':{'SzEffect_ModelShotTextureWithFunc':0},'b535':{'ExGetAlphaVal':1,'ExSortDispBlur':1},
 'b551':{'SzEffect_SetModelRotC':1,'SzEffect_GetModelRotC':1},
 'b717':{'SzEffect_ModelShotTextureWithFunc':0},'c603':{'SzEffect_GetCardRequest2':1}}
for name,targets in counts.items():
    b=(modules/(name+'.mwo')).read_bytes();r=registry[name]
    assert hashlib.sha1(b).hexdigest()==r['sha1']
    words=struct.unpack_from('<%dI'%(int(r['text'],0)//4),b,128)
    obj=build/'src/mod'/(name+'.o')
    syms=subprocess.check_output([nm,'-g',obj],text=True).splitlines()
    assert any(s.endswith(' T _dotr_play_'+name) for s in syms)
    for sym,count in targets.items():
        assert words.count(0x0c000000 | (aliases[sym]>>2))==count,(name,sym)
        assert any(s.endswith(' U _'+sym) for s in syms)==bool(count),(name,sym)
print('10 entry objects; 16 retail call sites; two unused declarations')
