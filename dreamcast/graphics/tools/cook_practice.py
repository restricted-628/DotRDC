"""Generate native MODEL/ MONSTER.AFS authoring inputs from an NTSC-U disc.

Write to a new, private directory. Payloads are content addressed. A group
keeps its original archive ordinal and each contained RH0 keeps its subindex.
"""
import argparse
import json
import hashlib
from pathlib import Path
import struct
import tempfile

from monster_inventory import Iso, digest, extent, geometry, image_reader, motions, texture_table, words
from rh0_compact import mesh
from prepare_texture_motion import prepare
from practice_afs import emit
from rh0_pose import Skeleton, read_motions
from rh2_surface import raster, representation

ELF = '1df7759b68e6aee73d8deab2efd2e556ec553d952af00fe8bf0f499a57298719'
MODEL = 'a3b31c2db9a96ddf1c3e49faa8060eebb32094e7164930eac249fc6400721441'
MONSTER = '8ebb66818adc50cbba1bd833d00c46ed4e899e28fa8eebedbe284fa1ae12e8c4'
# Lesson 1's literal model-bearing unit calls. ID 683 has no monster slot.
LESSON_ONE = (0,3,5,21,22,100,130,156,157,160,169,626,631)


class Payloads:
    def __init__(self, output):
        self.path = output / 'payload'
        self.path.mkdir()
        self.sizes = {}

    def put(self, data):
        sha = digest(data)
        if sha not in self.sizes:
            (self.path / sha).write_bytes(data)
            self.sizes[sha] = len(data)
        return dict(sha256=sha, bytes=len(data))


def bindings(body, h, texture):
    states = []
    for address in texture['bindings']:
        section = address >> 28
        offset = (address & 0xfffffff) - 0x70
        stream = extent(body, h[2*section+2], h[2*section+3])
        tag, = words(stream, offset, 1)
        if tag != 0x10000008:
            raise ValueError("texture binding does not name a material packet")
        regs = dict((reg, value) for value,reg in struct.iter_unpack('<QQ', extent(stream, offset+32, 112)))
        states.append(dict(address=address, clamp=regs[8], tex1=regs[0x14],
                           alpha=regs[0x42], test=regs[0x47]))
    return states


def encode_tracks(clip):
    data = bytearray()
    for tracks in clip.tracks:
        for channel, track in enumerate(tracks):
            if track is None:
                data.extend(bytes(4))
                continue
            times, values = track
            data.extend(struct.pack('<I', len(times)))
            for tick, value in zip(times, values, strict=True):
                data.extend(struct.pack('<I3i' if channel == 1 else '<I3f', tick, *value))
    return data


def texture_tracks(body, textures):
    header = struct.unpack_from('<28I',body)
    table = header[14]
    out=[]
    begins={len(body)}
    for tex in textures:
        primary,unused,anim,ticks=struct.unpack_from('<4I',body,table+16+16*tex['index'])
        assert [unused,anim,ticks] == tex['aux']
        begins.add(primary)
        if anim: begins.add(anim)
        if unused or ticks: raise ValueError('additional nonzero field')
    for tex in textures:
        offset=tex['aux'][1]
        if not offset: continue
        bound=min(v for v in begins if v>offset)
        entries=[]
        start=offset
        while offset+24<=bound:
            flags,mask,grid,initial,a,b,w,h,sx,sy,dx,dy,counter=struct.unpack_from('<4B8Hi',body,offset)
            last,increment,kind,mode=flags&1,flags>>1&1,flags>>2&7,flags>>5
            cols,rows=grid&15,grid>>4
            if kind>6 or not cols or not rows or not w or not h: raise ValueError('class')
            if (kind in (0,1,2,3,6) and not a) or (kind in (2,3) and not b):
                raise ValueError('unsafe span')
            tw,th=tex['width'],tex['height']
            dest_ok = dx+w<=tw and dy+h<=th
            sources=[]
            for cell in range(cols*rows if kind<=3 else 1):
                sign=-1 if mode in (2,3) else 1
                x=sx+sign*(cell%cols)*w
                y=sy+sign*(cell//cols)*h
                sources.append([x,y])
            outside=sum(x<0 or y<0 or x+w>tw or y+h>th for x,y in sources)
            entries.append(dict(kind=kind,mode=mode,mask=mask,increment=increment,grid=[cols,rows],
                initial=initial,parameters=[a,b],size=[w,h],origin=[sx,sy],destination=[dx,dy],
                initial_counter=counter,cell_origins=sources,outside=outside,dest_ok=dest_ok))
            offset+=24
            if last: break
        else: raise ValueError(f"unterminated animation texture {tex['index']}")
        out.append(dict(texture=tex['index'],offset=start,length=offset-start,
                        sha256=digest(body[start:offset]),entries=entries))
    return out


def convert(source, pool):
    h = words(source, 0, 28)
    if source[:4] != b'RH0\0':
        raise ValueError("expected RH0")
    body = extent(source, 0, h[3])
    textures, addresses = texture_table(body, h) if h[15] else ([], set())
    for section in (6,10):
        geometry(body, h, section, addresses)
    tracks = {}
    for track in texture_tracks(body,textures):
        buffers = prepare(track["entries"])
        tracks[track["texture"]] = dict(source_sha256=track["sha256"], offset=track["offset"],
            **{k:pool.put(v) for k,v in zip(("tracks","cells","cursors"),buffers,strict=True)})
    surfaces = []
    for t in textures:
        at = words(body,h[14]+16+16*t['index'],1)[0]
        record = extent(body, at, t['bytes'])
        states = bindings(body,h,t)
        w,hgt = t['width'],t['height']
        raw = raster(record,w,hgt)
        t['opaque'] = all(raw[i]&128 for i in range(1,len(raw),2))
        point = bool(states) and all((s['tex1'] & 0x1e0) == 0 for s in states)
        data,layout = representation(raw,w,hgt,point)
        surfaces.append(dict(texture=t['index'], source_sha256=t['sha256'],
                             opaque=t['opaque'], bindings=states, motion=tracks.get(t['index']),
                             payload=pool.put(data), layout=layout))
    skeleton = Skeleton(body)
    streams, vertices, skins, groups, inherited, subtract = mesh(body,h,skeleton,textures)
    if not vertices or len(groups) == 0:
        raise ValueError("empty mesh")
    nodes = b''.join(struct.pack('<iHH3f3i3f',parent,flags,joint,*scale,*rot,*pos)
                     for parent,scale,flags,joint,rot,pos in skeleton.nodes)
    ranges = {name:pool.put(data) for name,data in zip(
        ('vertex','polygon','skin','material'),streams,strict=True)}
    blend_variants = None
    if inherited:
        # No default geometry for an ambiguous material. The caller must
        # select the inherited source blend state before opening a view.
        alternative = bytearray(streams[1])
        for at,_ in inherited:
            struct.pack_into('<H',alternative,2*at,17 | (4*8+1)<<8)
        blend_variants = dict(src_alpha_inverse_src_alpha=ranges.pop('polygon'),
                              src_alpha_one=pool.put(alternative),
                              affected_draws=[draw for _,draw in inherited])
    composition = None
    if subtract:
        if inherited:
            raise ValueError("combined scene-inherited blend and destination inversion")
        composition = dict(operation='destination-minus-source-times-alpha',
                           affected_draws=subtract, polygon=ranges.pop('polygon'))
    ranges['skeleton'] = pool.put(nodes)
    # Per-joint local position bounds enclose every influence. At the live
    # pose SH4ZAM can transform these boxes and union them; normalized
    # nonnegative weights keep each skinned position inside that union.
    bounds = {}
    for _, influences in skins:
        for joint,weight,_,_,_,x,y,z in influences:
            if weight == 0:
                continue
            lo, hi = bounds.setdefault(joint, ([x,y,z],[x,y,z]))
            for i,value in enumerate((x,y,z)):
                lo[i] = min(lo[i],value)
                hi[i] = max(hi[i],value)
    clips = []
    parsed = read_motions(source)
    for row in motions(source,h):
        if 'issue' in row:
            raise ValueError(row['issue'])
        clip = parsed[row['index']]
        clips.append(dict(**row,channels=clip.channels, payload=pool.put(encode_tracks(clip))))
    return dict(rh0_sha256=digest(body), rh0_bytes=len(body), vertices=len(vertices),
                strips=len(groups), triangles=sum(g[3]-2 for g in groups),
                joint_position_bounds=bounds, nodes=len(skeleton.nodes),
                inherited_blend=blend_variants, composition=composition,
                bind_bounds=[[op(v[k] for v in vertices) for k in range(3)] for op in (min,max)],
                translation_factor=skeleton.factor, streams=ranges, surfaces=surfaces,
                draws=[dict(texture=s, material=m, section=k, corners=n,
                            weighted=w, binding=a,
                            **({"blend_enabled": b} if b != (k == 4) else {}))
                       for s,m,k,n,w,a,b in groups], motions=clips)


def build(iso_path, out, monster_ids, campaign):
    pool = Payloads(out)
    models = []
    with iso_path.open('rb') as stream:
        iso = Iso(stream)
        elf = iso.read(*iso.find('SLUS_205.15'))
        archive = iso.read(*iso.find('DATA/MODEL.MRG'))
        if digest(elf) != ELF or digest(archive) != MODEL:
            raise ValueError("unexpected retail executable or MODEL archive")
        read = image_reader(elf)
        def u32(address):
            return struct.unpack('<I', read(address,4))[0]
        def group(ordinal):
            a,b = u32(0x292a50+4*ordinal), u32(0x292a54+4*ordinal)
            return a,extent(archive,a,b-a)

        def add(data, path, ordinal, subindex, role, offset, **extra):
            try:
                record = convert(data,pool)
            except Exception as exc:
                raise ValueError(f"{path} ordinal {ordinal} member {subindex}: {exc}") from exc
            models.append(dict(archive=path,ordinal=ordinal,subindex=subindex,role=role,
                               source_offset=offset,source_bytes=len(data),source_sha256=digest(data),
                               **extra,**record))

        groups = [(6,0,'terrain'),(0,0,'stage')]
        if campaign:
            groups.extend(((3,4,'campaign-stones'),(3,2,'campaign-allegiance')))
        for g,s,role in groups:
            ordinal = struct.unpack('<H',read(0x292ba4+8*g,2))[0]+s
            start,data = group(ordinal)
            first,slots,n,ptr = (u32(table+4*ordinal) for table in
                                 (0x292ca0,0x292d40,0x292de0,0x292e80))
            offsets = (*struct.unpack(f'<{n}I',read(ptr,4*n)),len(data))
            for i,(a,b) in enumerate(zip(offsets,offsets[1:])):
                if b <= a or offsets[0] or first+i >= 84:
                    raise ValueError("invalid model group extent")
                extra = dict(group=g, selection=s, slot=first+i)
                if g == 3:
                    number = struct.unpack('<h',read(0x2cecb8+80*s+2*i,2))[0]
                    kind = u32(0x28a880+48*(first+i))
                    limit = struct.unpack('<H',read(0x2cf910+2*kind,2))[0]
                    if not 0 <= number < limit:
                        models.append(dict(archive='MODEL',ordinal=ordinal,subindex=i,role=role,
                                           admitted=False, model=number,source_offset=start+a,
                                           source_bytes=b-a,source_sha256=digest(data[a:b]),**extra))
                        continue
                    extra['model'] = number
                add(data[a:b],'MODEL',ordinal,i,role,start+a,**extra)
        for side,deck in enumerate((17,18)):
            card = struct.unpack('<H',read(0x2d0970+82*deck,2))[0]&4095
            kind = read(0x2bf080+20*card,1)[0]&31
            ordinal = (0x27,0x3c)[side]+kind
            start,data = group(ordinal)
            add(data,'MODEL',ordinal,0,'leader',start,slot=5+side,card=card,deck=deck)
        lba,total = iso.find('DATA/MONSTER.MRG')
        if total != 683 << 20:
            raise ValueError("unexpected monster archive length")
        slot_hashes = []
        archive_digest = hashlib.sha256()
        for ordinal in range(683):
            slot_data = iso.read(lba+ordinal*512,1<<20)
            archive_digest.update(slot_data)
            slot_hashes.append(digest(slot_data))
        monster_sha = archive_digest.hexdigest()
        if monster_sha != MONSTER:
            raise ValueError("unexpected retail MONSTER archive")
        card_numbers = {}
        for old,physical in enumerate(struct.unpack('<854H',read(0x2cd8a0,1708))):
            if old==0x2e1:
                physical=0x29f
            elif physical==0x29f:
                continue
            if physical<683:
                card_numbers.setdefault(physical,[]).append(old)
        for ordinal in monster_ids:
            if not 0 <= ordinal < 683:
                raise ValueError("invalid monster ordinal")
            slot_data = iso.read(lba+ordinal*512,1<<20)
            if digest(slot_data) != slot_hashes[ordinal]:
                raise ValueError("monster changed during cooking")
            add(slot_data,'MONSTER',ordinal,0,'monster',ordinal<<20, card_numbers=card_numbers.get(ordinal,[]))
    emit(out, models)
    result = dict(version=1,source_elf_sha256=ELF,source_model_archive_sha256=MODEL,source_monster_archive_sha256=MONSTER,
                  models=models, payload_count=len(pool.sizes),payload_bytes=sum(pool.sizes.values()))
    (out/'manifest.json').write_text(json.dumps(result,sort_keys=True,separators=(',',':'))+'\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('iso',type=Path)
    parser.add_argument('output',type=Path)
    parser.add_argument('--monster',type=int,action='append',help='physical MONSTER ordinal; repeatable')
    parser.add_argument('--all-monsters',action='store_true')
    parser.add_argument('--campaign',action='store_true')
    args = parser.parse_args()
    if args.output.exists() or (args.monster and args.all_monsters):
        parser.error("choose a new output directory and one monster selection")
    ids = range(683) if args.all_monsters else sorted(set(args.monster or LESSON_ONE))
    with tempfile.TemporaryDirectory(dir=args.output.parent) as tmp:
        dest = Path(tmp)/'batch'
        dest.mkdir()
        build(args.iso,dest,ids,args.campaign)
        dest.rename(args.output)
