#!/usr/bin/env python3
"""Check native three-draw subtraction footprints and stable GIF backdrop."""
from pathlib import Path
import hashlib,json,struct,sys
out=Path(sys.argv[1]);pairs=0

def passes(path):
    data=path.read_bytes();offset=0;result=[]
    for _ in range(4):
        count=struct.unpack_from('<I',data,offset)[0];offset+=4
        result.append(data[offset:offset+count*32]);offset+=count*32
    assert offset==len(data)
    return result

for path in list(out.glob('range-[0-4].bin'))+list(out.glob('blueeyes-*.bin')):
    groups=[]
    for packet in struct.iter_unpack('<32s',passes(path)[2]):
        p=packet[0]
        if struct.unpack_from('<I',p)[0] not in (0xe0000000,0xf0000000):
            assert p[:2] in (bytes((254,252)),bytes((254,253)))
            groups.append((p[1],[]))
        else:
            assert groups;groups[-1][1].append(p)
    groups=[g for g in groups if g[1]]
    i=0
    while i<len(groups):
        if groups[i][0]==253 and i+1<len(groups) and groups[i+1][0]==252 and all(struct.unpack_from('<I',p,24)[0]==0xff7f7f7f for p in groups[i][1]):
            add,inverse=groups[i:i+2];assert inverse[0]==252
            assert len(add[1])==len(inverse[1])
            for a,b in zip(add[1],inverse[1]):
                assert a[:24]+a[28:]==b[:24]+b[28:]
                assert struct.unpack_from('<I',b,24)[0]==0xffffffff
            i+=2;continue
        if groups[i][0]!=252:i+=1;continue
        inverse,add,restore=groups[i:i+3];assert (add[0],restore[0])==(253,252)
        assert len(inverse[1])==len(add[1])==len(restore[1])
        for a,b,c in zip(inverse[1],add[1],restore[1]):
            assert a==c and a[:24]+a[28:]==b[:24]+b[28:]
            assert struct.unpack_from('<I',a,24)[0]==0xffffffff
            color=struct.unpack_from('<I',b,24)[0]
            assert all(((color>>shift)&255)<=32 for shift in (0,8,16))
        pairs+=1;i+=3
blue=[passes(out/f'blueeyes-{i}.bin') for i in range(30)]
assert len({hashlib.sha256(p[2]).hexdigest() for p in blue})==1
pose_count=len({hashlib.sha256(p[0]+p[1]+p[3]).hexdigest() for p in blue});assert pose_count>1
result=dict(subtraction_groups=pairs,identical_three_draw_footprints=True,
            white_inverse=True,source_background_max=32,blue_eyes_distinct_native_poses=pose_count,
            fixed_highlight_backdrop=True,GPU=False)
(out/'shading-packet-evidence.json').write_text(json.dumps(result,indent=2)+'\n')
print('SHADING PACKET PASS',json.dumps(result))
