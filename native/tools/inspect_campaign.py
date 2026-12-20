#!/usr/bin/env python3
"""Locate opening assets from pinned executable tables; never execute PS2 code."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
from extract_data import ELF_SHA


def inspect(repo, disc, model_set=4):
    elf=(repo/'assets/SLUS_205.15').read_bytes()
    assert hashlib.sha256(elf).hexdigest()==ELF_SHA
    ph=struct.unpack_from('<I',elf,28)[0]
    size,count=struct.unpack_from('<HH',elf,42)
    segments=[struct.unpack_from('<8I',elf,ph+i*size) for i in range(count)]
    def at(address,length):
        matches=[s for s in segments if s[0]==1 and s[2]<=address and address+length<=s[2]+s[4]]
        assert len(matches)==1
        s=matches[0]; offset=s[1]+address-s[2]
        return elf[offset:offset+length]
    def word(address): return struct.unpack('<I',at(address,4))[0]
    # SzModel_LoadMerge(group=3,set=4), called by TkCamp_Init(mode=0).
    group=3
    assert model_set in (2,4)
    ps2_address,base,mask=struct.unpack('<IHH',at(0x292ba0+group*8,8))
    index=base+model_set
    start,end=struct.unpack('<II',at(0x292a50+index*4,8))
    assert 0<=start<end<=(disc/'DATA/MODEL.MRG').stat().st_size
    with (disc/'DATA/MODEL.MRG').open('rb') as f:
        f.seek(start); data=f.read(end-start)
    assert len(data)==end-start
    first=word(0x292ca0+index*4); slots=word(0x292d40+index*4)
    loaded=word(0x292de0+index*4); offsets_ptr=word(0x292e80+index*4)
    offsets=struct.unpack('<'+'I'*loaded,at(offsets_ptr,loaded*4))
    models=[]
    for i,offset in enumerate(offsets):
        assert offset+16<=len(data) and data[offset:offset+4]==b'RH0\0'
        core,total=struct.unpack_from('<II',data,offset+8)
        limit=offsets[i+1] if i+1<loaded else len(data)
        assert 16<=core<=total<=limit-offset
        models.append(dict(slot=first+i, offset=offset,core_bytes=core,resource_bytes=total,
                           sha256=hashlib.sha256(data[offset:offset+total]).hexdigest()))
    symbol_text=(repo/'config/symbol_addrs.txt').read_text()
    names={int(addr,16):name for name,addr in re.findall(r'^(\w+) = 0x([0-9A-Fa-f]+);',symbol_text,re.M)}
    rows={r[0]:r for line in (repo/'config/modules.tsv').read_text().splitlines()
          if len(r:=line.split('\t'))==11}
    modules=[]
    for number in range(400,405):
        name=f'c{number}'; raw=(repo/f'assets/modules/{name}.mwo').read_bytes(); row=rows[name]
        assert hashlib.sha1(raw).hexdigest()==row[-1]
        assert raw[:4]==b'MWo3'
        text_size,data_size=struct.unpack_from('<II',raw,12)
        assert len(raw)==128+text_size+data_size
        calls={}
        # Exact JAL encoding only. This is a candidate import scan of the text
        # extent, not a generic-MIPS disassembly or complete control-flow proof.
        for offset in range(128,128+text_size,4):
            w=struct.unpack_from('<I',raw,offset)[0]
            if w>>26==3:
                address=(w&0x3ffffff)<<2
                calls[f'0x{address:08x}']=names.get(address,'unresolved')
        source=(repo/f'src/mod/{name}.c').read_text()
        modules.append(dict(name=name,sha1=row[-1],sha256=hashlib.sha256(raw).hexdigest(),
                            file_bytes=len(raw),text_bytes=text_size,
                            still_assembly='INCLUDE_ASM(' in source,
                            source_sha256=hashlib.sha256(source.encode()).hexdigest(),
                            candidate_jal_imports=calls))
    return dict(executable_sha256=ELF_SHA,entry='SzGame_ModeInit(11) -> TkCamp_Init(0)',
                models=dict(file='DATA/MODEL.MRG',group=group,set=model_set,index=index,
                            source_offset=start,bytes=len(data),sha256=hashlib.sha256(data).hexdigest(),
                            ps2_destination_not_used=ps2_address,slot_mask=mask,first_slot=first,
                            reserved_slot_count=slots,records=models),
                overlays=modules,overlay_base=0x1e00000,overlay_code_start=0x1e00080,
                pending=['Native RH0 geometry/material/texture binding and PVR rendering',
                         'Native campaign camera, text, dialogue and input providers',
                         'C400-C404 semantic recovery and SH-4 compilation',
                         'DCo packaging, explicit slot reservation and runtime integration',
                         'Connect recovered campaign event sequencing after those providers exist'],
                execution='Read-only analysis; campaign remains unimplemented in resident build')


if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('repository',type=Path);p.add_argument('disc',type=Path);p.add_argument('output',type=Path)
    a=p.parse_args();a.output.write_text(json.dumps(inspect(a.repository,a.disc),indent=2)+'\n')
