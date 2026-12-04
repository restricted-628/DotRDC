"""Audit the retail module calls and resident arithmetic behind native projection."""
import csv
import hashlib
from pathlib import Path
import struct
import sys

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'dreamcast'))
from effect_entries import image_reader


def check(elf,modules):
    read=image_reader(elf.read_bytes())
    def word(addr):
        return struct.unpack('<I',read(addr,4))[0]
    def jal(w):
        assert w>>26==3
        return (w&0x03ffffff)<<2
    # Original unsigned wrapper: blez, two signed-helper paths, jam the
    # low bit in the half case and double the returned single there.
    assert word(0x17b344)==0x18800005
    assert jal(word(0x17b34c))==jal(word(0x17b364))==0x1a1f18
    assert [word(a) for a in (0x17b35c,0x17b360,0x17b368,0x17b36c)]==[
        0x0004187a,0x30820001,0x00622025,0x46000000]
    # Signed helper ORs bit 11 in, builds a scaled binary64 high word,
    # adds the low word in binary64, then rounds the sum to single.
    assert [word(a) for a in (0x1a1f40,0x1a1f58,0x1a1f5c)]==[
        0x322207ff,0x24020800,0x02228825]
    assert [jal(word(a)) for a in (0x1a1f6c,0x1a1f7c,0x1a1f94,0x1a1fa8,0x1a1fc4,0x1a1fd4,0x1a1fe0)]==[
        0x1a2eb0,0x1a2918,0x1a2918,0x1a2eb0,0x1a2858,0x1a2858,0x1a3038]
    assert jal(word(0x1037a4))==0x1a22c0
    assert [word(a) for a in (0x1037ac,0x1037b0,0x1037b4)]==[0x7bbf0000,0x03e00008,0x27bd0010]

    depth_calls=depth_modules=0
    with (ROOT/'config/modules.tsv').open() as f:
        for row in csv.DictReader(f,delimiter='\t'):
            name=row['name']
            raw=(modules/(name+'.mwo')).read_bytes()
            assert hashlib.sha1(raw).hexdigest()==row['sha1'],name
            base=int(row['entry'],0)
            words=struct.iter_unpack('<I',raw[128:128+int(row['text'],0)])
            calls=[base+128+4*i for i,(w,) in enumerate(words) if w==(0x0c000000|(0x17b340>>2))]
            depth_calls+=len(calls)
            depth_modules+=bool(calls)
            if name=='c525':
                at=lambda a:struct.unpack_from('<I',raw,a-base)[0]
                for addr in (0x1e03728,0x1e03b70):
                    assert jal(at(addr))==0x103760 and at(addr+8)==0xae02044c
                for addr in (0x1e03524,0x1e0358c): assert jal(at(addr))==0x1e013f0
                assert jal(at(0x1e02070))==0x1e00280
    return depth_calls,depth_modules


if __name__=='__main__':
    calls,owners=check(Path(sys.argv[1]),Path(sys.argv[2]))
    print(f"Retail projection verified: {calls} direct unsigned-conversion calls across {owners} modules; C525 angle stores and ring/emitter calls match.")
