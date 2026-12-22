"""Pack C518/C533's two boards, C533 background and 16 clamped glyph views.

Outline, rings and rotated stars already live in the leased DUELGLOW image.
Each glyph remains an independent 16x16 view so bilinear samples cannot
bleed into an adjacent character. No palette RAM is needed for this file.
"""
import argparse
from pathlib import Path
import struct
from cook_duel_panels import twiddled
from cook_practice import ELF
from cook_tutorial_curse import ARCHIVE_SHA
from monster_inventory import Iso, digest, extent, words
from rh2_surface import raster

def cook(path):
    with path.open("rb") as f:
        iso=Iso(f)
        if digest(iso.read(*iso.find("SLUS_205.15")))!=ELF:
            raise ValueError("unexpected executable")
        raw=iso.read(*iso.find("DATA/TEXEFF.MRG"))
    if digest(raw)!=ARCHIVE_SHA: raise ValueError("unexpected TEXEFF")
    sheets={}
    offset=0
    for tex in range(16):
        size,=words(raw,offset+8,1)
        record=bytes(extent(raw,offset,size))
        offset+=size
        if tex in (3,4,5,15):
            tex0,=struct.unpack_from("<Q",record,48)
            w,h=1<<(tex0>>26&15),1<<(tex0>>30&15)
            sheets[tex]=(raster(record,w,h),min(w,h))
    def crop(tex,x0,y0,w,h):
        source,pitch=sheets[tex]
        out=bytearray(2*w*h)
        for y in range(h):
            for x in range(w):
                pos=2*twiddled(x+x0,y+y0,pitch)
                idx=2*twiddled(x,y,min(w,h))
                out[idx:idx+2]=extent(source,pos,2)
        return out
    return b"".join([crop(5,0,0,128,64),crop(4,0,0,128,64),
                     crop(15,128,128,64,64),
                     *(crop(3,16*(n%4),16*(n//4),16,16) for n in range(16))])

if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("disc",type=Path)
    cli.add_argument("output",type=Path)
    args=cli.parse_args()
    data=cook(args.disc)
    args.output.write_bytes(data)
    print("file and two direct extents:",digest(data),digest(data[:32768]),digest(data[32768:]))
