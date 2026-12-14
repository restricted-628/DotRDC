"""Build immutable actor sheets and filter-safe UV windows from Compact strips."""
from hashlib import sha256
from itertools import product
import math
import struct


def footprints(row, surface, poly):
    width, height, _ = row['surfaces'][surface]
    pos = 0
    for strip in range(row['strips']):
        textured = poly[pos+8] == 8
        head = 20 if textured else 16
        n, = struct.unpack_from('<H', poly, pos+head-2)
        end = pos + head + n*(10 if textured else 2)
        if textured and struct.unpack_from('<H', poly, pos+10)[0] & 8191 == row['identifiers'][surface]:
            uv = [(u*width, v*height) for _,u,v in struct.iter_unpack('<Hff', poly[pos+head:end])]
            yield strip, tuple(z for t in zip(*uv) for z in
                               (math.floor(min(t)-.5), math.ceil(max(t)+.5)))
        pos = end
    if pos + 2 != len(poly):
        raise ValueError("bad Compact strip lengths")


def addressing(width, height):
    side = min(width, height)
    def spread(i):
        return (i//side)*side*side, sum(((i>>b)&1) << (2*b) for b in range(side.bit_length()-1))
    x = [p+2*q for p,q in map(spread,range(width))]
    y = [p+q for p,q in map(spread,range(height))]
    return lambda a,b: x[a] + y[b]


def pixels(data, graded):
    if not graded:
        return memoryview(data).cast("H")
    # The HUD and arena can own all four banks. Keep graded alpha without
    # stealing either actor's palette. Quantize once, never per frame.
    colors = [sum(((c*15+127)//255) << (4*k) for k,c in enumerate(bgra))
              for bgra in struct.iter_unpack("4B", data[-1024:])]
    return [colors[i] for i in data[:-1024]]


def place(rects):
    # Deterministic shelf layout; minimize power-of-two area.
    candidates = []
    for width in (32,64,128,256,512,1024):
        x = y = line = 0
        locations = {}
        for k,(w,h) in sorted(rects.items(), key=lambda pair: -pair[1][1]):
            if w > width: break
            if x+w > width:
                x, y, line = 0, y+line, 0
            locations[k] = x,y
            line = max(h,line)
            x += w
        else:
            height = max(32,1 << (y+line-1).bit_length())
            if height <= 1024:
                candidates.append((width*height,max(width,height),width,height,locations))
    if not candidates:
        raise ValueError("actor sheet exceeds PVR dimensions")
    return min(candidates,key=lambda item:item[:3])[2:]


def surface_views(row, motion, data, poly, first):
    i = motion['surface']
    w,h,_ = row['surfaces'][i]
    source = pixels(data, i in row['graded'])
    src = addressing(w,h)
    groups, strips, ranges = {}, [], {}
    tracks = motion['tracks']
    for t in tracks:
        kind, counted, mask, count, period, second, start, tw, th, x, y = t
        if (kind not in (1,3,4,6) or counted > 1 or not mask or not period or
                (kind != 1 and not second) or not count or not tw or not th or
                start+count > len(motion['cells']) or x+tw > w or (y+th > h and not (row["physical"]==185 and y+th==h+1))):
            raise ValueError("unsupported texture track")
        dst = tuple(t[7:])
        cells = motion['cells'][start:start+count]
        choices = ranges.setdefault(dst,[(x,y)])
        for sx,sy in cells:
            if (sx+tw>w and not (row["physical"] in (49,565) and (sx,sy,w,h,tw,th)==(240,0,256,128,32,17))) or sy+th>h:
                raise ValueError("source outside actor sheet")
            if (sx,sy) not in choices:
                choices.append((sx,sy))
    for strip,(a,b,c,d) in footprints(row,i,poly):
        key = tuple(t for t in ranges if a<t[2]+t[0] and b>t[2] and c<t[3]+t[1] and d>t[3])
        # On 676 the upper and lower strips overlap only at the filter
        # edge. Keep those narrow footprints distinct, not one 50-row box.
        key = (key, c >= 31 if len(key) == 2 else False)
        box = groups.setdefault(key,[a,b,c,d])
        box[:] = min(a,box[0]),max(b,box[1]),min(c,box[2]),max(d,box[3])
        strips.append((strip,key))
    # Each run selects at most two independent destinations. Keep ordinary
    # sampling unchanged when every moved footprint fits its source cell.
    rects, options, direct = {}, {}, True
    for key,(a,b,c,d) in groups.items():
        dsts = key[0]
        if len(dsts)>2: raise ValueError("unbounded texture copy combinations")
        options[key] = list(product(*(ranges[t] for t in dsts)))
        if dsts:
            tw,th,x,y = dsts[0]
            direct &= len(dsts)==1 and a>=x and b<=x+tw and c>=y and d<=y+th
        for n in range(len(options[key])):
            rects[key,n] = b-a,d-c
    if direct:
        width,height = w,h
        payload = struct.pack('<%dH'%len(source),*source) if i in row['graded'] else None
    else:
        width,height,locations = place(rects)
        out = bytearray(width*height*2)
        words = memoryview(out).cast("H")
        addr = addressing(width,height)
    views = {}
    for key,variants in options.items():
        a,b,c,d = groups[key]
        dsts = key[0]
        shifts = []
        for n,selected in enumerate(variants):
            if direct:
                shifts.append((selected[0][0]-dsts[0][2],selected[0][1]-dsts[0][3]) if dsts else (0,0))
                continue
            x,y = locations[key,n]
            shifts.append((x-a,y-c))
            for py in range(c,d):
                for px in range(a,b):
                    tx,ty = max(0,min(w-1,px)),max(0,min(h-1,py))
                    for (tw,th,dx,dy),(sx,sy) in zip(dsts,selected):
                        if dx<=tx<dx+tw and dy<=ty<dy+th:
                            tx,ty = tx+sx-dx,ty+sy-dy
                            # PSMT8 is 128x64 per page. The right half of
                            # this blink source lives on the next page row.
                            if tx>=w and row['physical'] in (49,565):
                                tx-=w
                                ty+=64
                            break
                    words[addr(px+x-a,py+y-c)] = source[src(tx,ty)]
        lanes = []
        for dst in dsts:
            mapped = []
            for k,t in enumerate(tracks):
                if tuple(t[7:])!=dst: continue
                indexes = [ranges[dst].index(tuple(p)) for p in motion["cells"][t[6]:t[6]+t[3]]]
                mapped.append((first+k,indexes))
            lanes.append((mapped,len(ranges[dst])))
        views[key] = (lanes,shifts)
    if not direct: payload = bytes(out)
    return width,height,payload,views,strips


def brace(values):
    return '{'+','.join(map(str,values))+'}'


def prepare(row, stream):
    def read(n,ref):
        stream.seek(row["offsets"][n])
        data=stream.read(ref[1])
        if sha256(data).hexdigest()!=ref[0]: raise ValueError("actor source mismatch")
        return data
    poly=read(1,row["body"][1])
    if row["physical"]==53:
        pos=0
        for n in range(row["strips"]):
            textured=poly[pos+8]==8
            head=20 if textured else 16
            if n>=1134 and (textured or poly[pos+7]): raise ValueError("nonzero inherited alpha")
            pos+=head+struct.unpack_from('<H',poly,pos+head-2)[0]*(10 if textured else 2)
    tracks, cells, spans, groups, images = [], [], [], [], []
    for i,(w,h,ref) in enumerate(row["surfaces"]):
        motion=next((m for m in row["program"] if m["surface"]==i),None)
        if not motion and i not in row["graded"]:continue
        data=read(5+len(row["clips"])+i,ref)
        if not motion:
            payload=struct.pack('<%dH'%(w*h),*pixels(data,True))
            images.append((i,w,h,payload))
            continue
        aw,ah,payload,views,strips=surface_views(row,motion,data,poly,len(tracks))
        if payload:images.append((i,aw,ah,payload))
        for t in motion["tracks"]:
            tracks.append(t[:6]+[t[6]+len(cells)]+t[7:])
        cells.extend(motion["cells"])
        indices={}
        for key,(lanes,shifts) in views.items():
            if key[0] or (aw,ah)!=(w,h) or shifts!=[(0,0)]:
                indices[key]=len(groups)
                groups.append((w,h,aw,ah,lanes,shifts))
        for strip,key in strips:
            if key not in indices:continue
            k=indices[key]
            if spans and spans[-1][1:]==[strip,k]:spans[-1][1]+=1
            else:spans.append([strip,strip+1,k])
    if len(tracks)>6 or len(groups)>12:raise ValueError("sheet binding limit")
    row["compiled"]=(tracks,cells,sorted(spans),groups,images)

def write(row,pack,lines):
    tracks,cells,spans,groups,images=row['compiled']
    if not tracks and not images:return 'NULL'
    prefix='field_sheet_'+str(row['physical'])
    def array(kind,tag,values):
        if not values:return 'NULL'
        name=prefix+'_'+tag
        lines.append(f'static const {kind} {name}[] = {{'+','.join(values)+'};')
        return name
    source=[]
    for i,w,h,raw in images:
        size=len(raw)
        if size%2048:raise ValueError("unaligned sheet")
        extent=brace([len(pack),size,size,brace(sha256(raw).digest())])
        source.append(brace([i,int(i in row['graded']),w,h,extent]))
        pack.extend(raw)
    group_rows=[]
    for k,(w,h,aw,ah,lanes,shifts) in enumerate(groups):
        choices=[]
        for j,(mapped,count) in enumerate(lanes):
            for track,indexes in mapped:
                mapping=array('uint8_t',f'map_{k}_{track}',list(map(str,indexes)))
                choices.append(brace([track,j,mapping]))
        ids=array('dotr_sheet_choice_t',f'choices_{k}',choices)
        uv=array('dotr_sheet_shift_t',f'uv_{k}',[brace(pair) for pair in shifts])
        group_rows.append(brace([w,h,aw,ah,len(choices),lanes[1][1] if len(lanes)>1 else 1,ids,uv]))
    params=[len(source),len(tracks),len(spans),len(groups),
            array('dotr_sheet_image_t','images',source),
            array('dotr_texture_track_t','tracks',list(map(brace,tracks))),
            array('dotr_atlas_point_t','cells',list(map(brace,cells))),
            array('dotr_actor_uv_span_t','spans',list(map(brace,spans))),
            array('dotr_sheet_group_t','groups',group_rows)]
    lines.append(f'static const dotr_sheet_program_t {prefix} = '+brace(params)+';')
    return '&'+prefix
