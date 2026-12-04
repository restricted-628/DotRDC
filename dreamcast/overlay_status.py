"""Audit a native build's overlay entries, code placeholders, and actual KOS link errors."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import struct

ROOT=Path(__file__).resolve().parents[1]


def inspect(obj):
    elf=obj.read_bytes()
    if elf[:7]!=b'\x7fELF\x01\x01\x01' or struct.unpack_from('<HH',elf,16)!=(1,42):
        raise ValueError(f'{obj}: not an SH-4 relocatable object')
    offset,=struct.unpack_from('<I',elf,32)
    step,count,strings=struct.unpack_from('<HHH',elf,46)
    table=[struct.unpack_from('<10I',elf,offset+i*step) for i in range(count)]
    def content(row):
        return elf[row[4]:row[4]+row[5]]
    def string(data,idx):
        return data[idx:data.index(0,idx)].decode()
    shstr=content(table[strings]); pending=set(); functions=set()
    for section in table:
        if string(shstr,section[0])=='.dotr.pending.code':
            pending.update(n.decode() for n in content(section).split(b'\0') if n)
        if section[1]==2:  # SHT_SYMTAB, sh_link points to this table's symbol strings.
            names=content(table[section[6]])
            for pos in range(section[4],section[4]+section[5],section[9]):
                idx,_,_,info,_,ndx=struct.unpack_from('<IIIBBH',elf,pos)
                if ndx and info&15==2:  # defined STT_FUNC; ELF symbol has the SH ABI underscore.
                    functions.add(string(names,idx).removeprefix('_'))
    return functions,pending


def audit(build,log):
    report=json.loads((build/'report.json').read_text())
    entries=0; missing=[];pending={};locals_present=set()
    for u in report['units']:
        src=Path(u['source'])
        if hashlib.sha256((ROOT/src).read_bytes()).hexdigest()!=u['source_sha256']:
            raise ValueError(f'{src}: source differs from recorded build')
        if not (u['entry'] or '').startswith('dotr_play_'):
            continue
        if u['state']!='object':
            missing.append(src.stem)
            continue
        defs,markers=inspect(build/src.with_suffix('.o'))
        if u['entry'] not in defs:
            raise ValueError(f'{src}: missing actual native entry {u["entry"]}')
        entries+=1
        if markers-defs:
            pending[src.stem]=sorted(markers-defs)
        locals_present.update(defs)
    classified=Counter()
    for name in set(re.findall(r"undefined reference to .([^'\n]+)'",log.read_text())):
        m=re.fullmatch(r'([bcm][0-9]{3})_(01E[0-9A-F]{5})',name)
        if m:
            target=f'func_{m[2]}_{m[1]}'
            key='alias with native body' if target in locals_present else 'alias without native body in build'
        elif re.fullmatch(r'D_01E[0-9A-F]{5}_[bcm][0-9]{3}',name):
            key='overlay data'
        elif re.fullmatch(r'func_01E[0-9A-F]{5}_[bcm][0-9]{3}',name):
            key='native overlay code symbol'
        else:
            key='other'
        classified[key]+=1
    return dict(entry_objects=entries,rejected_overlays=missing,
                modules_with_pending_code=len(pending),pending_code_names=sum(map(len,pending.values())),
                pending_by_module=pending,link_undefined=dict(classified))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('build',type=Path)
    p.add_argument('log',type=Path)
    p.add_argument('--detail',action='store_true')
    a=p.parse_args()
    result=audit(a.build,a.log)
    if not a.detail:
        result.pop('pending_by_module')
    print(json.dumps(result,indent=2))
