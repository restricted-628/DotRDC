"""Compare emitted SFB cue identities/geometry with the original ISO, independently
of the cooker's sample traversal. No disc assets or audio bytes are written."""
import argparse
import bisect
import hashlib
import json
from pathlib import Path
import struct
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from disc_map import Iso


def verify(raw, image):
    count, size = struct.unpack_from("<II",raw)
    assert image[:4] in (b"SFB1",b"SFB2") and struct.unpack_from("<II",image,4) == (len(image),count)
    align=2048 if image[:4]==b"SFB2" else 32
    body = raw[2048:2048+size]
    flags = body[1::16]
    ends = [n for n,flag in enumerate(flags) if flag & 1]
    marks = [n for n,flag in enumerate(flags) if flag & 4]
    firsts, records = {}, {}
    for cue in range(count):
        original = raw[8+8*cue:16+8*cue]
        policy, sample = struct.unpack_from("<6sH",image,32+8*cue)
        assert policy == original[:6]
        start = int.from_bytes(original[6:],"little")
        if start in firsts:
            assert firsts[start] == sample
            continue
        assert sample not in records
        end = ends[bisect.bisect_left(ends,start)]
        loop = 0xffffffff
        if flags[end]&2:
            m = marks[bisect.bisect_right(marks,end)-1]
            assert m>=start
            loop=(m-start)*28
        frames = (end-start+1)*28
        off, n, got, ls = struct.unpack_from("<4I",image,32+8*count+16*sample)
        assert (got,ls,n)==(frames,loop,frames//2) and not off%32
        firsts[start] = sample
        records[sample] = (off,n,frames,loop,end)
    ns=len(records)
    assert struct.unpack_from("<I",image,12)[0] == ns
    cursor=(32+8*count+16*ns+align-1)&-align
    payload=cursor
    for i in range(ns):
        off,n,_,_,_ = records[i]
        assert off==cursor
        cursor=(off+n+31)&~31
        assert cursor<=len(image) and not any(image[off+n:cursor])
    assert ((cursor+align-1)&-align)==len(image) and not any(image[cursor:])
    starts=sorted(firsts)
    return (count,ns,sum(r[2]>65535 for r in records.values()),
            sum(r[3]!=0xffffffff for r in records.values()),
            sum(records[firsts[a]][4]>=b for a,b in zip(starts,starts[1:])),cursor-payload)


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("iso",type=Path)
    ap.add_argument("banks",type=Path)
    args=ap.parse_args()
    rows=json.loads((args.banks/"manifest.json").read_text())
    with args.iso.open("rb") as f:
        disc=Iso(f)
        mlba,_=disc.find("SOUND/MONSTER/SEGRP.MRG")
        counts=[0]*5
        payloads={}
        for item in rows:
            name=item["bank"]
            assert name not in payloads
            where= (disc.find("SOUND/SYSTEM/SYSTEM0.GRP") if name=="SYSTEM0" else
                    disc.find("SOUND/CARD/CARD00.GRP") if name=="CARD00" else
                    (mlba+int(name[1:])*257,0x80800))
            raw=disc.read(*where)
            bank=(args.banks/(name+".SFB")).read_bytes()
            assert hashlib.sha256(raw).hexdigest()==item["source_sha256"]
            assert hashlib.sha256(bank).hexdigest()==item["sha256"]
            *n,payloads[name]=verify(raw,bank)
            counts=[x+y for x,y in zip(counts,n)]
        print("banks, cues, distinct starts, long, repeat, overlapping:",len(rows),*counts)
        if len(rows)==685:
            assert counts==[8106,7696,179,2,8]
            m=sorted((v,k) for k,v in payloads.items() if k.startswith("M"))
            print("sample payload (aligned): SYSTEM0",payloads["SYSTEM0"],"CARD00",payloads["CARD00"],
                  "largest monster banks",m[-2:],"four-bank max (same member twice)",
                  payloads["SYSTEM0"]+payloads["CARD00"]+2*m[-1][0])


if __name__=="__main__": main()
