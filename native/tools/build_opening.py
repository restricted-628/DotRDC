#!/usr/bin/env python3
"""Prepare scene 10020's narration and images from the user's local retail data."""
import argparse, hashlib, json, struct, zlib
from pathlib import Path
from build_pvr_assets import spread, twiddle, write_changed, dotr_rh2
from extract_data import ELF_SHA


SOURCE_PINS = {'src/campaign/taku_camp.c': 'b00ef2bef25dd73ff9ebc67b054be0da82e8dc13f177e816601dfd0230b28a97', 'src/campaign/tkcamp.c': '65255fe77c4c6baf2a053f0584768e950bd66e3e28bf759570352498615e537e', 'src/campaign/taku_camp_act.c': '9ef5ea947b0da072829abbf67d6e392b52b35359b4fc44005acc2ed1c5a1efde', 'src/campaign/taku_camp_cinema.c': '1ee180957f63d3cc2047ed21a7b56d76d9bf43a229000f63237cfba19fabd600', 'src/game/szmsg.c': '4d7e1f0923665cc97688c6d1c94fc0238f5e2dd3e73571cd0bfcc98d7816b42c'}
TEXEVE_SHA = 'dff07c9e66f0665e2b451c816a43bfab74d77f5427ce76af947e26c14825b20e'

def build(repo, executable, texeve, out):
    for path,digest in SOURCE_PINS.items():
        assert hashlib.sha256((repo/path).read_bytes()).hexdigest() == digest, path+" changed"
    elf = executable.read_bytes()
    assert hashlib.sha256(elf).hexdigest() == ELF_SHA
    phoff = struct.unpack_from('<I', elf, 28)[0]
    stride, count = struct.unpack_from('<HH', elf, 42)
    segments = [struct.unpack_from('<8I', elf, phoff+i*stride) for i in range(count)]
    def read(addr, size):
        match = [s for s in segments if s[0] == 1 and s[2] <= addr and addr+size <= s[2]+s[4]]
        assert len(match) == 1, hex(addr)
        s = match[0]; off = s[1]+addr-s[2]
        return elf[off:off+size]
    def word(pos):
        assert 0 <= pos < (0x2f8dec-0x2d49d4)//2
        return struct.unpack('<H', read(0x2d49d4+pos*2, 2))[0]
    def offset(index):
        assert 0 <= index < (0x2d49d4-0x2d19d0)//4
        return struct.unpack('<i', read(0x2d19d0+index*4, 4))[0]
    newline = word(offset(0)) & 0x1fff
    def trace(pos, output, depth=0):
        assert depth < 32 and len(output) < 2048
        v = word(pos); c = v & 0x1fff
        if v & 0x4000:
            q = offset(word(pos+1) & 0x3fff) + ((c >> 6) & 0x7f)
            remaining = c & 0x3f
            while remaining:
                n = trace(q, output, depth+1)
                if word(q+n-1) & 0x8000: break
                remaining -= n; assert remaining >= 0
                q += n
            return 2
        output.append((c, 12 if v & 0x2000 else 22))
        return 1
    pages = []
    for page in list(range(1,10))+list(range(11,16)):
        msg = 0x7ec+page; pos = offset(msg); chars = []
        for _ in range(2048):
            n = trace(pos, chars)
            if word(pos+n-1) & 0x8000: break
            pos += n
        else: raise ValueError('unterminated message')
        pages.append((page,msg,chars))
    glyphs = sorted({c for _,_,chars in pages for c,w in chars if c != newline})
    assert len(glyphs) <= 64
    atlas = bytearray(256*256)
    alpha = list(read(0x2cfc70,16))
    colors = list(read(0x2cfca0,16))
    palette = [(min(255,a*255//128)<<24)|(c<<16)|(c<<8)|c for a,c in zip(alpha,colors)]
    for i,c in enumerate(glyphs):
        data = read(0x2f8dec+c*242,242)
        for y in range(22):
            for x in range(22):
                atlas[((i//8)*32+y)*256+(i%8)*32+x] = (data[y*11+x//2] >> (4*(x%2))) & 15
    packed = bytearray(256*256//2)
    for y in range(256):
        for x in range(256):
            p = spread(y) | spread(x)<<1
            packed[p//2] |= atlas[y*256+x] << ((p%2)*4)
    entries = []; rows = []
    def asset(name, payload, width, height, image, sx):
        assert len(payload)%2048 == 0
        write_changed(out/'disc/ASSETS'/f'{name}.PVR',payload)
        crc = zlib.crc32(payload)
        entries.append(dict(name=name, bytes=len(payload), width=width,height=height,image=image,x=sx,crc32=f'{crc:08x}',sha256=hashlib.sha256(payload).hexdigest()))
        rows.append(f'{{"/cd/ASSETS/{name}.PVR",{len(payload)}u,0x{crc:08x}u,{width},{height},{image},{sx}}}')
    raw = texeve.read_bytes(); assert hashlib.sha256(raw).hexdigest() == TEXEVE_SHA
    records = dotr_rh2.records(raw)
    # The runtime callback advances by each RH2 size and uses sequential IDs.
    assert records[0].offset == 0
    assert all(a.offset+a.size == b.offset for a,b in zip(records,records[1:]))
    for image,index in enumerate([20,22,19,18,21]):
        rec = records[index]; assert rec.height == 256
        rgba = dotr_rh2.rgba_pixels(raw,rec,True,True,False)
        # Round back to source 5-bit components; lossless relative to RH2 CLUT.
        words = [((a>=128)<<15)|((r*31+127)//255<<10)|((g*31+127)//255<<5)|((b*31+127)//255) for r,g,b,a in zip(*[iter(rgba)]*4)]
        widths = [256,128] if rec.width == 384 else [rec.width]
        sx = 0
        for tile,w in enumerate(widths):
            raster = [v for y in range(256) for v in words[y*rec.width+sx:y*rec.width+sx+w]]
            asset(f'OPEN{image}{tile}',twiddle(raster,w,256),w,256,image,sx); sx += w
        dotr_rh2.write_png(out/f'picture{image}.png',rec.width,rec.height,rgba)
    asset('STORYFONT',packed,256,256,5,0)
    quads = []; messages = []
    for page,msg,chars in pages:
        start = len(quads); x=y=width=0
        preview = bytearray(b'\x00\x00\x20\xff'*(640*112))
        for c,w in chars:
            if c == newline: x=0; y+=22; continue
            i=glyphs.index(c); u=(i%8)*32; v=(i//8)*32
            quads.append(f'{{{x},{y},{u},{v},{w}}}')
            for gy in range(22):
                for gx in range(w):
                    a=atlas[(v+gy)*256+u+gx]; col=palette[a]; ca=col>>24; cc=col&255
                    assert x+gx < 640 and y+gy < 112
                    p=((y+gy)*640+x+gx)*4
                    preview[p:p+4]=bytes([cc*ca//255,cc*ca//255,(cc*ca+32*(255-ca))//255,255])
            x+=w; width=max(width,x)
        messages.append(f'{{{page},{msg},{start},{len(quads)-start},{width},{y+22}}}')
        dotr_rh2.write_png(out/f'page{page:02}.png',640,112,preview)
    header = '''/* Generated from the pinned local retail ELF and TEXEVE. */
#pragma once
#define OPENING_TEXTURE_COUNT 7
#define OPENING_FONT_INDEX 6
#define OPENING_PAGE_COUNT 14
typedef struct { const char *path; unsigned bytes,crc,width,height,image,x; } opening_asset_t;
typedef struct { unsigned short x,y,u,v,w; } opening_glyph_t;
typedef struct { unsigned short page,message,start,count,width,height; } opening_message_t;
'''
    header += 'static const opening_asset_t opening_assets[] = {'+','.join(rows)+'};\n'
    header += 'static const uint32_t opening_palette[16] = {'+','.join(f'0x{c:08x}u' for c in palette)+'};\n'
    header += 'static const opening_glyph_t opening_glyphs[] = {'+','.join(quads)+'};\n'
    header += 'static const opening_message_t opening_messages[] = {'+','.join(messages)+'};\n'
    write_changed(out/'generated/opening_assets.h',header.encode())
    source = (repo/'src/campaign/taku_camp.c').read_text()
    start = source.index('            s16 done;',source.index('s32 Taku_Camp_TEXT_SHOW'))
    end = source.index('            for (i = 0; i < 4; i++) {\n                col[i][0]',start)
    logic=source[start:end].replace('*(s16 *)(ctx + 0xC2) == 0x2724','1').replace('Taku_Camp_TEXT_PICK();','opening_pick();')
    write_changed(out/'generated/opening_logic.inc',logic.encode())
    inputs=['src/campaign/taku_camp.c','src/campaign/tkcamp.c','src/campaign/taku_camp_act.c','src/campaign/taku_camp_cinema.c','src/game/szmsg.c']
    provenance=dict(elf_sha256=ELF_SHA,texeve_sha256=hashlib.sha256(raw).hexdigest(),source_hashes={p:hashlib.sha256((repo/p).read_bytes()).hexdigest() for p in inputs},scene=10020,pages=[p for p,_,_ in pages],unique_glyphs=len(glyphs),texture_bytes=sum(e['bytes'] for e in entries),assets=entries,adaptations=['Speaker 1 TEXT_SHOW case extracted with fixed scene 10020 and local field storage','Native PVR packet replacement; original glyph widths, colors, page IDs and picture integer motion','Stops before cloud uncover and C400 model/effect presentation; B returns via resident stack'],bars=read(0x298a80,76).hex(),text_rect=read(0x2cfcd0,16).hex())
    write_changed(out/'opening-provenance.json',(json.dumps(provenance,indent=2)+'\n').encode())
    print(f'Opening: {len(pages)} pages, {len(glyphs)} glyphs, {provenance["texture_bytes"]} VRAM bytes')

if __name__ == '__main__':
    p=argparse.ArgumentParser(); p.add_argument('repo',type=Path); p.add_argument('executable',type=Path); p.add_argument('texeve',type=Path); p.add_argument('out',type=Path)
    a=p.parse_args(); build(a.repo,a.executable,a.texeve,a.out)
