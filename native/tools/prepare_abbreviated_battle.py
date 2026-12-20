#!/usr/bin/env python3
"""Prepare the C604/C605 battle atlases, C612 emitter and C059 ritual ring."""
import argparse
import hashlib
import json
import math
import struct
import zlib
import shutil
from pathlib import Path
from build_pvr_assets import dotr_rh2, spread, twiddle, write_changed
from extract_data import ELF_SHA


def prepare(repo, disc, out):
    elf = (repo / 'assets/SLUS_205.15').read_bytes()
    assert hashlib.sha256(elf).hexdigest() == ELF_SHA
    ph = struct.unpack_from('<I', elf, 28)[0]
    size, count = struct.unpack_from('<HH', elf, 42)
    segments = [struct.unpack_from('<8I', elf, ph + i * size) for i in range(count)]

    def read(address, length):
        s = next(s for s in segments if s[0] == 1 and s[2] <= address and address + length <= s[2] + s[4])
        offset = s[1] + address - s[2]
        return elf[offset:offset + length]

    modules = {}
    for name, sha in [('c604', '0a4de3fda8e20d435fbcfd4035c38240955c1dd0'),
                      ('c605', 'd438cbc6ff9c2e82d4a4dd8dd07236483541b362'),
                      ('c612', '9433bcec3b4b5b2af6df7a9f22db6f3977952f66')]:
        data = (repo / f'assets/modules/{name}.mwo').read_bytes()
        assert hashlib.sha1(data).hexdigest() == sha
        modules[name] = dict(sha1=sha, bytes=len(data))
        if name in ('c604','c612'):
            # R5900 JAL LkInitTex2; delay slot ADDIU a1,zero,15.
            if name=='c604':
                assert struct.unpack_from('<II', data, 0x3acc) == (0x0c040c98, 0x2405000f)
            else:
                words=struct.unpack('<'+str(len(data)//4)+'I',data)
                assert any(words[i:i+2] in ((0x0c040c98,0x2405000f),(0x2405000f,0x0c040c98)) for i in range(len(words)-1))
        else:
            # C605 has its own atlas: ADDIU a1,zero,1; JAL LkInitTex2.
            assert struct.unpack_from('<II', data, 0x318c) == (0x24050001, 0x0c040c98)
    # SzText_LoadMerge(12) selects TexEff. lSzText_LoadFileCB registers
    # its sequential RH2 records under category 4, consumed by LkInitTex2.
    address = struct.unpack('<I', read(0x293ce0, 4))[0]
    assert read(address, 7) == b'TexEff\0'
    raw = (disc / 'DATA/TEXEFF.MRG').read_bytes()
    assert hashlib.sha256(raw).hexdigest() == '3500384a115f8f7207b5ffdf9b793f3798363b4c7dcd40689d29a271a53b5209'
    records = dotr_rh2.records(raw)
    # Verify sequential indexing rather than trusting a magic-word scan.
    offset = 0
    for record in records[:16]:
        assert record.offset == offset
        offset += record.size
    record = records[15]
    assert (record.width, record.height, record.offset) == (256, 256, 211344)
    rgba = dotr_rh2.rgba_pixels(raw, record, True, True, False)
    colors = sorted(set(zip(*[iter(rgba)] * 4)))
    assert len(colors) == 33
    # Bank2 PAL4 banks32..35 hold BIOS/tutorial/dialogue/Maple glyphs.
    # Keep all64 entries intact; impact colors occupy576..608.
    first = 64
    lookup = {c: first + i for i, c in enumerate(colors)}
    payload = bytearray(256 * 256)
    for y in range(256):
        for x in range(256):
            at = (y * 256 + x) * 4
            payload[spread(y) | (spread(x) << 1)] = lookup[tuple(rgba[at:at + 4])]
    # Every texel must round-trip with all four channels intact.
    for y in range(256):
        for x in range(256):
            c = colors[payload[spread(y) | (spread(x) << 1)] - first]
            assert bytes(c) == rgba[(y * 256 + x) * 4:(y * 256 + x + 1) * 4]
    palette = [(a << 24) | (r << 16) | (g << 8) | b for r, g, b, a in colors]
    write_changed(out / 'C604FX.PVR', payload)
    write_changed(out / 'C604FX.PAL', struct.pack('<33I', *palette))
    dotr_rh2.write_png(out / 'c604-atlas.png', 256, 256, rgba)
    # Separate source regions give PVR hardware edge clamping the same
    # bounds as GS region clamp, without sampling neighbouring atlas cells.
    # Keep C604FX above solely as the full-atlas source/preview reference.
    compact = []
    for name, x, y, width, height, tw, th in [
            ('LP', 0, 0, 16, 256, 16, 256),
            ('RAY', 142, 0, 34, 64, 64, 64),
            ('RNG', 142, 0, 32, 64, 32, 64),
            ('BRST', 176, 32, 32, 32, 32, 32),
            ('SPRK', 176, 64, 32, 32, 32, 32)]:
        cooked = bytearray(tw*th)
        side = min(tw, th)
        for v in range(th):
            for u in range(tw):
                source = ((y+min(v,height-1))*256+x+min(u,width-1))*4
                index = (u//side if tw>=th else v//side)*side*side+spread(v%side)+2*spread(u%side)
                cooked[index] = lookup[tuple(rgba[source:source+4])]
                assert bytes(colors[cooked[index]-first]) == rgba[source:source+4]
        filename = f'C604{name}.PVR'
        write_changed(out/filename,cooked)
        compact.append(dict(name=name,file=filename,source=[x,y,width,height],
                            width=tw,height=th,bytes=len(cooked),crc=zlib.crc32(cooked),
                            padding='repeat source edge',palette_bank=2))
    # C612 animates eight 32x32 frames starting at (128,192), four across.
    # Crop that sheet as one surface and reuse the slot15 palette and spark.
    emitter=bytearray(128*64)
    for y in range(64):
        for x in range(128):
            addr=(x//64)*4096+spread(y)+2*spread(x%64)
            src=((y+192)*256+x+128)*4
            emitter[addr]=lookup[tuple(rgba[src:src+4])]
            assert bytes(colors[emitter[addr]-first])==rgba[src:src+4]
    write_changed(out/'C612EMIT.PVR',emitter)
    crush=dict(file='C612EMIT.PVR',source=[128,192,128,64],width=128,height=64,
               bytes=len(emitter),crc=zlib.crc32(emitter),palette_bank=2)
    ritual_module=(repo/'assets/modules/c059.mwo').read_bytes()
    assert hashlib.sha1(ritual_module).hexdigest()=='9f892ac092a3a081d3c3101aa67f4c3f271e1711'
    # C059's ring packet asks RH2_DATA_IN2 for kind 0x96 at index 0 and
    # selects TexEff slot 15. Repeat the right edge to fill the PVR extent.
    assert struct.unpack_from('<III',ritual_module,0x40fc)==(0x24050096,0x70003628,0x0c041820)
    ritual=bytearray(64*128)
    for y in range(128):
        for x in range(64):
            source=(256*y+10+min(x,43))*4
            texel=tuple(rgba[source:source+4])
            index=(y//64)*4096+spread(y%64)+2*spread(x)
            ritual[index]=lookup[texel]
            assert colors[ritual[index]-first]==texel
    write_changed(out/'C059RING.PVR',ritual)
    ritual_ring=dict(file='C059RING.PVR',source=[10,0,44,128],width=64,height=128,
                     bytes=len(ritual),crc=zlib.crc32(ritual),palette_bank=2)
    fusion_module = (repo/'assets/modules/c600.mwo').read_bytes()
    assert hashlib.sha1(fusion_module).hexdigest() == '70f31a06bde84511f603868b4161bb05a39d8945'
    # C600 uses the entire TexEff record 12 for its rotating sparks.
    assert struct.unpack_from('<II',fusion_module,0x4728)==(0x2405000c,0x0c040c98)
    spark_record=records[12]
    assert (spark_record.width,spark_record.height)==(128,64)
    spark_rgba=dotr_rh2.rgba_pixels(raw,spark_record,True,True,False)
    spark_colors=sorted(set(zip(*[iter(spark_rgba)]*4))-set(colors))
    # During a duel, indices 2..15 are outside the two-entry BIOS palette
    # and 32..47 are released with the preceding dialogue scene.
    spark_slots=list(range(609-512,256))+list(range(2,16))+list(range(32,48))
    assert len(spark_colors)==174 and len(spark_slots)>=len(spark_colors)
    spark_lookup=lookup|dict(zip(spark_colors,spark_slots))
    spark_payload=bytearray(128*64)
    for y in range(64):
        for x in range(128):
            offset=(x//64)*4096+spread(y)+2*spread(x%64)
            at=(y*128+x)*4
            spark_payload[offset]=spark_lookup[tuple(spark_rgba[at:at+4])]
    write_changed(out/'C600SPIN.PVR',spark_payload)
    spark_palette=[dict(slot=512+slot,value=(a<<24)|(r<<16)|(g<<8)|b)
                   for (r,g,b,a),slot in zip(spark_colors,spark_slots)]
    fusion_spark=dict(file='C600SPIN.PVR',source=[0,0,128,64],width=128,height=64,
                      bytes=len(spark_payload),crc=zlib.crc32(spark_payload),palette_bank=2)
    destruction = records[1]
    pixels = dotr_rh2.rgba_pixels(raw, destruction, True, True, False)
    words = []
    for r, g, b, a in zip(*[iter(pixels)] * 4):
        channels = [(c * 31 + 127) // 255 for c in (r, g, b)]
        assert tuple(c * 255 // 31 for c in channels) == (r, g, b)
        assert a in (0, 255)
        words.append(((a == 255) << 15) | (channels[0] << 10) | (channels[1] << 5) | channels[2])
    destruction_payload = twiddle(words, destruction.width, destruction.height)
    write_changed(out / 'C605FX.PVR', destruction_payload)
    dotr_rh2.write_png(out / 'c605-atlas.png', destruction.width, destruction.height, pixels)
    destruction_surfaces=[]
    # Each source animation cell has its own region clamp. Independent
    # 32x32 surfaces preserve bilinear edges on PVR, including the 24px
    # large flames' repeated right edge. No runtime repacking is needed.
    for kind,frames,width in [('F',10,24),('P',8,32)]:
        for frame in range(frames):
            x,y=(24*(frame//2),32*(frame%2)) if kind=='F' else (32*(frame%4),32*(frame//4))
            cropped=[words[(y+v)*destruction.width+x+min(u,width-1)] for v in range(32) for u in range(32)]
            cooked=twiddle(cropped,32,32);filename=f'C605{kind}{frame:02}.PVR'
            for v in range(32):
                for u in range(32):
                    assert struct.unpack_from('<H',cooked,2*(spread(v)+2*spread(u)))[0]==cropped[v*32+u]
            write_changed(out/filename,cooked)
            destruction_surfaces.append(dict(file=filename,source=[x,y,width,32],width=32,height=32,
                bytes=len(cooked),crc=zlib.crc32(cooked),padding='repeat source edge'))
    def f32(v): return struct.unpack('<f',struct.pack('<f',v))[0]
    def literal(v): return float(f32(v)).hex()+'f'
    circle=[(1,0)]
    for i in range(1,30):
        angle=f32(f32(.20943952)*i)
        circle.append((f32(math.cos(angle)),f32(math.sin(angle))))
    circle.append((1,0))
    header=['#ifndef DOTR_ABBREVIATED_ASSETS_H','#define DOTR_ABBREVIATED_ASSETS_H',
            '/* Offline ring preparation; trig is a host provider, not original PS2 lookup-table parity. */',
            'static const float abbreviated_circle[31][2]={']
    header+=['{'+','.join(literal(v) for v in p)+'},' for p in circle]
    header+=['};']
    header+=['static const float abbreviated_flame_corners[4][2]={']
    for angle in (135,45,225,315):
        radians=f32(f32(.017453292)*angle)
        header+=['{'+literal(f32(.75*f32(100*f32(math.cos(radians)))))+','+
                 literal(f32(100*f32(math.sin(radians))))+'},']
    header+=['};']
    data=(repo/'assets/modules/c604.mwo').read_bytes()
    for name,offset,scale in [('ray',0x4600,15),('slash',0x4640,20)]:
        header+=['static const float abbreviated_'+name+'_shape[4][3]={']
        for i in range(4):
            header+=['{'+','.join(literal(f32(v*scale)) for v in struct.unpack_from('<3f',data,offset+i*16))+'},']
        header+=['};']
    header+=['#endif']
    write_changed(out/'abbreviated_assets.h',('\n'.join(header)+'\n').encode())
    report = dict(elf_sha256=ELF_SHA, modules=modules, source_file='DATA/TEXEFF.MRG',
                  source_sha256=hashlib.sha256(raw).hexdigest(), record=15,
                  source_offset=record.offset, source_bytes=record.size,
                  format='PAL8 twiddled', width=256, height=256,
                  texture_bytes=len(payload), palette_entries=len(palette),
                  palette_bank=2, first_palette_index=first,
                  hardware_palette_start=2*256+first, exact_rgba_texels=65536,
                  payload_sha256=hashlib.sha256(payload).hexdigest(),
                  destruction_texture=dict(record=1, source_offset=destruction.offset,
                                           source_bytes=destruction.size, format='ARGB1555 twiddled',
                                           width=destruction.width, height=destruction.height,
                                           texture_bytes=len(destruction_payload), exact_rgba_texels=8192,
                                           payload_sha256=hashlib.sha256(destruction_payload).hexdigest(),
                                           palette_reason='205 colors would collide with the shared font/impact palette'),
                  total_texture_bytes=len(payload)+len(destruction_payload),
                  compact_surfaces=compact,
                  destruction_surfaces=destruction_surfaces,
                  crush_emitter=crush, ritual_ring=ritual_ring, fusion_spark=fusion_spark, fusion_palette=spark_palette,
                  compact_total_texture_bytes=sum(s['bytes'] for s in compact+destruction_surfaces+[ritual_ring,fusion_spark]),
                  caller_evidence=['ta_endphase.c: effect 604 followed by sleeping effect 605',
                                   'ta_endphase.c: TaTuto_IsTuto prevents the 3D-battle diversion',
                                   'c604 0x01e03acc: LkInitTex2(15)',
                                   'sztext.c: category 4 selects sequential TexEff records'],
                  status='Prepared only; not loaded, not included in the disc, not a completed battle effect',
                  remaining=['Live asset loading and render-ticket retirement',
                             'Native card transit, return and source camera/draw ordering',
                             'Caller status events and rule-resolution timing',
                             'PVR list and runtime visual validation'])
    write_changed(out / 'provenance.json', (json.dumps(report, indent=2) + '\n').encode())
    print('C604/C605 ATLAS PASS exact_rgba_texels=73728 reference_texture_bytes=81920 compact_texture_bytes='+str(report['compact_total_texture_bytes'])+' palette_entries=33 prepared_only=1')


def install(prepared,out):
    report=json.loads((prepared/'provenance.json').read_text())
    assets=report['compact_surfaces']+report['destruction_surfaces']+[report['crush_emitter'],report['ritual_ring'],report['fusion_spark']]
    header=['#pragma once','#include <stdint.h>',
        '#define ABBREVIATED_TEXTURE_COUNT '+str(len(assets)),
        '#define ABBREVIATED_CRUSH_TEXTURE '+str(len(assets)-3),
        '#define ABBREVIATED_RITUAL_TEXTURE '+str(len(assets)-2),
        '#define FUSION_SPARK_TEXTURE '+str(len(assets)-1),
        '#define ABBREVIATED_PALETTE_START '+str(report['hardware_palette_start']),
        'static const struct {const char *path;unsigned width,height,bytes;uint32_t crc;unsigned indexed,dma_bytes;} abbreviated_textures[]={']
    for i,a in enumerate(assets):
        payload=(prepared/a['file']).read_bytes()
        assert len(payload)==a['bytes'] and zlib.crc32(payload)==a['crc']
        # Direct GD-ROM DMA consumes whole sectors. Keep logical texture
        # dimensions separate from the padded transfer/reservation span.
        padded=payload+bytes((-len(payload))%2048)
        write_changed(out/'disc/ASSETS'/a['file'],padded)
        header.append('{"/cd/ASSETS/'+a['file']+'",'+','.join(str(a[k]) for k in ('width','height','bytes'))+','+str(zlib.crc32(padded))+','+str(int('palette_bank' in a))+','+str(len(padded))+'},')
    palette=struct.unpack('<33I',(prepared/'C604FX.PAL').read_bytes())
    header+=['};','static const uint32_t abbreviated_palette[]={'+','.join(hex(x) for x in palette)+'};']
    extra={p['slot']:p['value'] for p in report['fusion_palette']}
    for i,(base,count) in enumerate([(609,159),(514,14),(544,1)]):
        header+=['static const uint32_t fusion_palette_%d[]={%s};'%(i,','.join(hex(extra[s]) for s in range(base,base+count)))]
    write_changed(out/'generated/abbreviated_catalog.h',('\n'.join(header)+'\n').encode())
    write_changed(out/'generated/abbreviated_assets.h',(prepared/'abbreviated_assets.h').read_bytes())


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('repo', type=Path)
    parser.add_argument('disc', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--install',type=Path)
    args = parser.parse_args()
    prepare(args.repo, args.disc, args.out)
    if args.install:
        install(args.out,args.install)
