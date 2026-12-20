#!/usr/bin/env python3
"""Prepare vertical contact-shadow masks from native CHK/ANM poses.

64-square binary coverage becomes disjoint rectangles for cheap-shadow modifier
geometry. This is a native field effect, not recovered PS2 shadow parity.
"""
from pathlib import Path
import argparse, json, struct, zlib
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from PIL import Image, ImageDraw
from restrip_practice import decode, triangles

def rectangles(mask):
    result=[];live={}
    for y,row in enumerate(mask):
        padded=np.r_[False,row,False].astype(np.int8)
        starts=np.flatnonzero(np.diff(padded)==1);ends=np.flatnonzero(np.diff(padded)==-1)
        current={}
        for x,end in zip(starts,ends):
            key=(int(x),int(end-x))
            if key in live:
                r=live.pop(key);r[3]+=1
            else:r=[key[0],y,key[1],1]
            current[key]=r
        result.extend(live.values());live=current
    result.extend(live.values())
    restored=np.zeros_like(mask,dtype=np.uint8)
    for x,y,w,h in result:restored[y:y+h,x:x+w]+=1
    assert np.array_equal(restored,mask), 'coverage changed or rectangles overlap'
    return result

def poses(data):
    _,nv,nw,nj,nf,wo,mo,_=struct.unpack_from('<8I',data)
    joints=np.frombuffer(data,dtype='<u4',count=nj*2,offset=32).reshape(-1,2)
    weights=np.frombuffer(data,dtype=np.dtype([('v','<u2'),('pad','<u2'),('weight','<f4'),('xyz','<f4',(3,))]),count=nw,offset=wo)
    matrices=np.frombuffer(data,dtype='<f4',count=nf*nj*16,offset=mo).reshape(nf,nj,4,4).transpose(0,1,3,2)
    for frame in matrices:
        p=np.zeros((nv,3),np.float32)
        for matrix,(first,count) in zip(frame,joints):
            w=weights[first:first+count]
            transformed=w['xyz']@matrix[:3,:3].T+matrix[:3,3]
            np.add.at(p,w['v'],transformed*w['weight'][:,None])
        yield p

def prepare(job):
    out,model=job
    animation=model.get('animation')
    if not animation:return None
    data=(out/'disc'/model['path'][4:]).read_bytes();_,records=decode(data)
    indices=np.array([tuple(c[0] for c in t) for key,s in records if key[0]>>8==8 for t in triangles(s)],np.int32)
    if not len(indices):return None
    motion=(out/'disc'/animation['path'][4:]).read_bytes()
    allposes=list(poses(motion));assert len(allposes)==animation['frames']
    lo=np.min([p[:,(0,2)].min(axis=0) for p in allposes],axis=0)-.01
    hi=np.max([p[:,(0,2)].max(axis=0) for p in allposes],axis=0)+.01
    step=(hi-lo)/64;assert np.all(step>0)
    offsets=[0];rects=[];peak=0
    for p in allposes:
        xy=(p[:,(0,2)]-lo)/step
        mask=Image.new('1',(64,64));draw=ImageDraw.Draw(mask)
        for t in xy[indices]:draw.polygon([tuple(v) for v in t],fill=1)
        rs=rectangles(np.asarray(mask,dtype=np.uint8));peak=max(peak,len(rs));rects.extend(rs);offsets.append(len(rects))
    blob=struct.pack('<4I4f',0x31444853,len(allposes),len(rects),64,*lo,*step)
    blob+=struct.pack('<'+'I'*len(offsets),*offsets)+bytes(v for r in rects for v in r)
    path=Path(model['path']).with_suffix('.SHD');(out/'disc'/str(path)[4:]).write_bytes(blob)
    print('SHADOW PREPARED',path,len(blob),'bytes peak_rectangles',peak,flush=True)
    return dict(path=str(path),bytes=len(blob),crc=zlib.crc32(blob),frames=len(allposes),rectangles=len(rects),peak_rectangles=peak)

def build(out,workers):
    provenance=json.loads((out/'practice-provenance.json').read_text())
    jobs=[(out,model) for model in provenance['models']]
    if workers==1:
        entries=list(map(prepare,jobs))
    else:
        with ProcessPoolExecutor(max_workers=workers) as pool:
            entries=list(pool.map(prepare,jobs))
    header='/* Generated native shadow footprints; no textures. */\n'
    header+='static const struct {const char *path;unsigned bytes,crc;} practice_shadows[]={\n'
    header+=''.join('{"%s",%u,0x%08xu},\n'%(e['path'],e['bytes'],e['crc']) if e else '{0,0,0},\n' for e in entries)+'};\n'
    (out/'generated/practice_shadow_assets.h').write_text(header)
    (out/'shadow-assets.json').write_text(json.dumps(dict(models=entries,grid=64,light='vertical contact shadow',receiver='horizontal terrain',texture_bytes=0,mask_rectangle_coverage_exact=True),indent=2)+'\n')

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('out',type=Path)
    parser.add_argument('--workers',type=int,default=1)
    args=parser.parse_args()
    build(args.out,args.workers)
