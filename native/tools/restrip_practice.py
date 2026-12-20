#!/usr/bin/env python3
"""Offline native CHK restripping experiment; never interprets PS2 packets.
Keeps vertex/deformation IDs and exact UV words. Reorders only ordinary
opaque/cutout material runs; blended strips remain ordered and unchanged.
Candidate output is separate from the application asset directory.
"""
import argparse, collections, hashlib, json, struct
from pathlib import Path

# UV_FLOAT uses five halfwords per corner. A record has two payload header
# words and a 16-bit payload length; strip count itself has a 15-bit bound.
MAX_STRIP = min(0x7fff, (0xffff - 2) // 5)

def triangles(strip):
    for i in range(2, len(strip)):
        a,b,c = strip[i-2:i+1]
        if i & 1: a,b = b,a
        if a != b and b != c and a != c:
            yield a,b,c

def canonical(t):
    return min(t, t[1:]+t[:1], t[2:]+t[:2])

def topology(strips):
    return collections.Counter(canonical(t) for s in strips for t in triangles(s))

def restrip(strips, maximum):
    """Greedy directed-edge walks, three seed rotations, no connector degenerates.
    Exact oriented triangle multiset validation is mandatory, including duplicate
    triangles. No vertex welding, floating-point equality or skinning changes.
    """
    assert 3 <= maximum <= MAX_STRIP
    tris = [t for s in strips for t in triangles(s)]
    edges = collections.defaultdict(list)
    for i,t in enumerate(tris):
        for k in range(3):edges[t[k],t[(k+1)%3]].append((i,t[(k+2)%3]))
    live = set(range(len(tris))); result=[]
    def grow(seed, rotation):
        seq=list(tris[seed][rotation:]+tris[seed][:rotation]);used={seed}
        while len(seq)<maximum:
            edge=(seq[-1],seq[-2]) if len(seq)&1 else (seq[-2],seq[-1])
            choices=[(i,c) for i,c in edges.get(edge,()) if i in live and i not in used]
            if not choices:break
            # Prefer an exit with few remaining neighbours, avoiding isolated
            # triangles. Deterministic ID tie break keeps exports reproducible.
            def rank(choice):
                i,c=choice
                nxt=(seq[-1],c) if len(seq)&1 else (c,seq[-1])
                return sum(j in live and j not in used and j!=i for j,_ in edges.get(nxt,())),i
            i,c=min(choices,key=rank);used.add(i);seq.append(c)
        return seq,used
    for seed in range(len(tris)):
        if seed not in live:continue
        options=[grow(seed,k) for k in range(3)]
        seq,used=max(options,key=lambda v:len(v[1]));live.difference_update(used);result.append(seq)
    assert not live and topology(result)==topology(strips), 'oriented topology changed'
    # Five words per corner, ten state/framing words per output strip. Never
    # accept a local regression in either expanded TA vertices or CHK words.
    cost=lambda ss:sum(10+5*len(s) for s in ss)
    if all(len(s)<=maximum for s in strips) and (sum(map(len,result))>sum(map(len,strips)) or cost(result)>cost(strips)):return strips
    return result

def decode(data):
    nv,np=struct.unpack_from('<II',data)
    assert len(data)==8+nv*4+np*2
    words=struct.unpack_from('<'+'H'*np,data,8+nv*4);i=0;records=[];state=None
    while words[i]!=255:
        # This tool deliberately admits only the current exporter profile.
        if words[i]&255==17:
            assert words[i+1]==2 and words[i+4]==8
            state=tuple(words[i:i+6]);i+=6
        assert state is not None and words[i]&255==84
        length=words[i+1];number=words[i+2];assert 0<number<=0x3fff
        end=i+length+2;key=state+(words[i],);i+=3
        for _ in range(number):
            count=words[i];assert 3<=count<=MAX_STRIP;i+=1
            corners=[tuple(words[j:j+5]) for j in range(i,i+count*5,5)]
            records.append((key,corners));i+=count*5
        assert i==end
    assert i==len(words)-1
    return data[8:8+nv*4],records

def encode(vertex_data,records):
    # Native strip records can contain multiple strips with one shared state.
    # Each still terminates independently when expanded for the TA. Never use
    # degenerate connectors to cross materials, textures or list policies.
    words=[];state=None;payload=[];number=0;record_kind=None
    def flush():
        nonlocal payload,number
        if number:words.extend((record_kind,1+len(payload),number,*payload))
        payload=[];number=0
    for key,strip in records:
        assert 3<=len(strip)<=MAX_STRIP
        if state!=key[:6] or record_kind!=key[6]:
            flush()
            if state!=key[:6]:words.extend(key[:6]);state=key[:6]
            record_kind=key[6]
        if number==0x3fff or 1+len(payload)+1+5*len(strip)>0xffff:flush()
        payload.append(len(strip));payload.extend(v for corner in strip for v in corner);number+=1
    flush();words.append(255)
    return struct.pack('<II',len(vertex_data)//4,len(words))+vertex_data+struct.pack('<'+'H'*len(words),*words)

def optimize(data,maximum):
    vertices,records=decode(data);output=[];pending={}
    def reorderable(key):return key[0]>>8==8 and not key[6]&0x2000
    def flush():
        for key,ss in pending.items():output.extend((key,s) for s in restrip(ss,maximum))
        pending.clear()
    for key,strip in records:
        if reorderable(key):pending.setdefault(key,[]).append(strip)
        else:flush();output.append((key,strip))
    flush()
    def audit(rs):return collections.Counter((key,canonical(t)) for key,s in rs for t in triangles(s))
    assert audit(records)==audit(output)
    # Blended order and flat-shaded provoking vertices are immutable.
    assert [(k,s) for k,s in records if not reorderable(k)]==[(k,s) for k,s in output if not reorderable(k)]
    encoded=encode(vertices,output);v2,r2=decode(encoded);assert v2==vertices and r2==output
    def stats(rs):return dict(strips=len(rs),vertices=sum(len(s) for _,s in rs),max_strip=max(len(s) for _,s in rs),triangles=sum(sum(1 for _ in triangles(s)) for _,s in rs))
    return encoded,dict(before=stats(records),after=stats(output),before_bytes=len(data),after_bytes=len(encoded),vertex_stream_unchanged=True,oriented_triangle_multiset_equal=True,blended_order_unchanged=True)

def main():
    p=argparse.ArgumentParser();p.add_argument('assets',type=Path);p.add_argument('output',type=Path);p.add_argument('--max-strip',type=int,default=256);a=p.parse_args()
    assert 3<=a.max_strip<=MAX_STRIP
    a.output.mkdir(parents=True,exist_ok=True);assert a.assets.resolve()!=a.output.resolve()
    report={'max_strip_policy':a.max_strip,'format_limit':MAX_STRIP,'models':[],'limits':['Offline candidate; not shipped or target executed.','Greedy topology optimization; no claim of globally optimal strips or FPS.','TR strips preserved; opaque/cutout triangles may reorder within compatible material groups.']}
    for path in sorted(a.assets.glob('PR*.CHK')):
        data=path.read_bytes();new,entry=optimize(data,a.max_strip)
        entry.update(name=path.name,source_sha256=hashlib.sha256(data).hexdigest(),candidate_sha256=hashlib.sha256(new).hexdigest())
        (a.output/path.name).write_bytes(new);report['models'].append(entry)
    assert len(report['models'])==43
    report['totals']={phase:{k:sum(m[phase][k] for m in report['models']) for k in ['strips','vertices','triangles']} for phase in ['before','after']}
    report['totals']['bytes']={phase:sum(m[phase+'_bytes'] for m in report['models']) for phase in ['before','after']}
    report['totals']['max_strip']=max(m['after']['max_strip'] for m in report['models'])
    (a.output/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report['totals'],indent=2))
if __name__=='__main__':main()
