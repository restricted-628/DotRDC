"""Cook indexed US gameplay music into ordinal ACX families; no media in source."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile

from disc_map import Iso


def encode(ffmpeg, directory, pcm, frames, start, end):
    # Shift the codec block grid, not the game's loop. The consumer must
    # skip this prefix once before key-on; it is outside the repeat range.
    prefix = -start % 32 if end else 0
    total = prefix + frames
    with tempfile.TemporaryDirectory(dir=directory) as temp:
        raw = Path(temp)/"compressed.adx"
        subprocess.run([ffmpeg,"-nostdin","-v","error","-f","s16le","-ar","24000",
                        "-ac","2","-i","pipe:0","-c:a","adpcm_adx","-f","adx",raw],
                       input=bytes(prefix*4)+pcm,check=True)
        data = raw.read_bytes()
    tag,off,enc,block,bits,ch,hz,count,cut,version,flags = struct.unpack_from(">HH4BIIHBB",data)
    body, groups = off+4, (total+31)//32
    if ((tag,enc,block,bits,ch,hz,cut,version,flags)!=(0x8000,3,18,4,2,24000,500,3,0) or
        not total<=count<=groups*32 or data[body-6:body]!=b"(c)CRI" or
        len(data)!=body+groups*36+18 or data[-18:]!=bytes.fromhex("8001000e")+bytes(14)):
        raise ValueError("unexpected encoder geometry or footer")
    header=bytearray(64)
    struct.pack_into(">HH4BIIHBB",header,0,tag,60,enc,block,bits,ch,hz,total,cut,version,flags)
    if end:
        first,last=start+prefix,end+prefix
        struct.pack_into(">HHIIIII",header,20,prefix,1,1,first,64+36*(first//32),
                         last,64+36*((last+31)//32))
    header[-6:]=data[body-6:body]
    return bytes(header)+data[body:],prefix


def build(iso, out, ffmpeg, acx, wanted):
    with iso.open("rb") as f:
        disc=Iso(f)
        table=disc.read(*disc.find("SOUND/BGM/PCMLIST.BIN"))
        if hashlib.sha256(table).hexdigest()!="8c2d4bcd06f5b74a6095bbf8632dcb7f5957ca936a42bd7d6a6c3c57565dd18a":
            raise ValueError("not the indexed US music table")
        families={}
        for size,ident,start,end in struct.iter_unpack("<4I",table):
            if not size: continue
            base=ident%1000
            families.setdefault(base,[]).append((ident,size,start,end))
        if wanted-set(families): raise ValueError("unknown base family")
        out.mkdir(parents=True,exist_ok=False)
        manifest=[]
        for base,rows in sorted(families.items()):
            if wanted and base not in wanted: continue
            payloads=[]
            with tempfile.TemporaryDirectory(dir=out) as td:
                for ordinal,(ident,size,start,end) in enumerate(sorted(rows)):
                    if ident!=base+1000*ordinal: raise ValueError("noncontiguous family")
                    path=f"SOUND/BGM/{base//10:02d}/{ident:04d}.PCM"
                    b=disc.read(*disc.find(path))
                    _,frames,_,_=struct.unpack_from("<4I",b)
                    if (struct.unpack_from("<4I",b)!=(size,frames,start,end) or
                        size!=4*frames or not 0<=start<=end<=frames or len(b)<2048+size):
                        raise ValueError(path)
                    adx,prefix=encode(ffmpeg,td,b[2048:2048+size],frames,start,end)
                    m=Path(td)/f"{ident}.adx"; m.write_bytes(adx); payloads.append(m)
                    manifest.append(dict(id=ident,base=base,member=ordinal,frames=frames,
                                         loop=[start,end],prefix=prefix,source=path,
                                         source_sha256=hashlib.sha256(b).hexdigest(),
                                         adx_sha256=hashlib.sha256(adx).hexdigest()))
                subprocess.run([acx,"pack",out/f"F{base:04d}.ACX",*payloads],check=True)
        (out/"manifest.json").write_text(json.dumps(manifest,indent=2)+"\n")


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso",type=Path)
    parser.add_argument("fresh_output",type=Path)
    parser.add_argument("--ffmpeg",default="ffmpeg")
    parser.add_argument("--acx",default="acx")
    parser.add_argument("--family",type=int,action="append",default=[])
    a=parser.parse_args()
    build(a.iso,a.fresh_output,a.ffmpeg,a.acx,set(a.family))
