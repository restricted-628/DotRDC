"""Check the linked SH-4 views that cross original campaign object boundaries."""
import argparse
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import mkdtemp

sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from effect_entries import image_reader


def check(elf, obj, cc):
    span = image_reader(elf.read_bytes())
    tool = lambda name: str(cc.with_name(cc.name.removesuffix('gcc') + name))
    out = Path(mkdtemp(prefix='campaign-bindings-',dir=obj.parent))
    image = out / 'linked.elf'
    roots = ('campaignPlayerWindow','campaignPlaces','campaignCoord','iconName',
             'D_0029AEF0','campaignState','anOfs_ICON','D_0034F720','slotReels',
             'debugMenuItems','D_0029B000','D_0029B010','D_0029B2B0',
             'D_002B86E8','D_002BC2A0','D_0030F1F6','D_0030F213','D_0030F227','D_0030F244')
    subprocess.run([tool('ld'),'-EL','--gc-sections','-e','_campaignState',
                    *['-u_'+name for name in roots],'-o',image,obj],check=True)
    symbols = {}
    for line in subprocess.check_output([tool('nm'),'-n',image],text=True).splitlines():
        parts = line.split()
        if len(parts) == 3:
            symbols[parts[2]] = int(parts[0],16)
    address = lambda name: symbols['_'+name]
    # Map the linked load segments, not assembler expressions or source constants.
    payload = image.read_bytes()
    phoff, = struct.unpack_from('<I',payload,28)
    stride,count = struct.unpack_from('<HH',payload,42)
    def at(addr,size):
        for i in range(count):
            tag,off,va,_,n,_,_,_ = struct.unpack_from('<8I',payload,phoff+i*stride)
            if tag==1 and va<=addr<=va+n-size:
                return payload[off+addr-va:off+addr-va+size]
        raise ValueError('unbacked linked data')
    for name,va,size in (('campaignPlayerWindow',0x297b20,0xb4),
                         ('campaignPlaces',0x298ba0,22*52),('campaignCoord',0x299f60,0x82c),
                         ('campaignState',0x299e10,0x14c),('anOfs_ICON',0x29b050,20),
                         ('debugMenuItems',0x2be660,29),('D_0029B000',0x29b000,16),
                         ('D_0029B010',0x29b010,16),('D_0029B2B0',0x29b2b0,3)):
        assert at(address(name),size)==span(va,size),name
    for name in roots[-6:]:
        va=int(name[2:],16)
        size=span(va,128).index(0)+1
        assert at(address(name),size)==span(va,size),name
    for root,views in (
        ('campaignPlayerWindow',(('campaignEnemyWindow',0x20),('campaignMapWindow',0x70),
                                 ('camp_deppari_window_data',16*10),('D_00297BCA',17*10))),
        ('campaignState',(('winCount',0x3e),('D_00299EDA',0xca))),
        ('campaignPlaces',(('D_00298BA0',0),)),
        ('debugMenuItems',(('D_002BE660_1a6ff0',0),)),
        ('campaignCoord',(('D_0029A000',0xa0),('D_0029A44C',0x4ec))),
        ('slotReels',(('D_00351292',0x3a+0x18),)),
        ('D_0034F720',(('D_0034F824',0x104),('D_0034F8A4',0x184))),
        ('iconName',(('D_0029B06C',4),('D_0029B070',8)))):
        for label,offset in views:
            assert address(label)==address(root)+offset,label
    for name,va,n in (('iconName',0x29b068,3),('D_0029AEF0',0x29aef0,22)):
        native = struct.unpack(f'<{n}I',at(address(name),4*n))
        orig = struct.unpack(f'<{n}I',span(va,4*n))
        for target,ee in zip(native,orig,strict=True):
            size = span(ee,64).index(0)+1
            assert target!=ee and at(target,size)==span(ee,size)
    print('PASS: nine regions, six format literals, shared campaign/menu views, 25 relocated strings',out)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('elf',type=Path); p.add_argument('resident_object',type=Path); p.add_argument('cc',type=Path)
    a=p.parse_args()
    check(a.elf,a.resident_object,a.cc)

