#!/usr/bin/env python3
"""Original lesson messages and font glyphs from the pinned retail ELF."""
import argparse,hashlib,json,re,struct,zlib
from pathlib import Path
from extract_data import ELF_SHA
import maple_controls
from build_pvr_assets import spread,write_changed,twiddle,dotr_rh2
from pvr_vq_palette import encode as vq_encode,decode as vq_decode
from extract_resident import function

def build(repo,disc,out):
 elf=(repo/'assets/SLUS_205.15').read_bytes();assert hashlib.sha256(elf).hexdigest()==ELF_SHA
 ph=struct.unpack_from('<I',elf,28)[0];size,n=struct.unpack_from('<HH',elf,42);segments=[struct.unpack_from('<8I',elf,ph+i*size) for i in range(n)]
 def read(a,n):
  s=next(s for s in segments if s[0]==1 and s[2]<=a and a+n<=s[2]+s[4]);p=s[1]+a-s[2];return elf[p:p+n]
 def word(p):
  assert 0<=p<(0x2f8dec-0x2d49d4)//2;return struct.unpack('<H',read(0x2d49d4+2*p,2))[0]
 def off(i):
  assert 0<=i<(0x2d49d4-0x2d19d0)//4;return struct.unpack('<I',read(0x2d19d0+4*i,4))[0]
 newline=word(off(0))&8191
 def trace(p,chars,depth=0):
  assert depth<32 and len(chars)<2048
  v=word(p);c=v&8191
  if v&0x4000:
   ref=word(p+1)&0x3fff;q=off(ref)+((c>>6)&127);remaining=c&63
   while remaining:
    n=trace(q,chars,depth+1)
    if word(q+n-1)&0x8000:break
    remaining-=n;assert remaining>=0;q+=n
   return 2
  chars.append((c,12 if v&0x2000 else 22));return 1
 def message(i):
  p=off(i);chars=[]
  for _ in range(2048):
   n=trace(p,chars)
   if word(p+n-1)&0x8000:return chars
   p+=n
  raise ValueError(i)
 code='\n'.join(function((repo/('src/tutorial/'+file)).read_text(),name) for file,name in [('lessons_1_2.c','TaTuto_Lesson1'),('lessons_1_2.c','TaTuto_Lesson2'),('lessons_3_5.c','TaTuto_Lesson3')])
 control_guide=maple_controls.guide(read)
 maple_guide=maple_controls.guide_for_maple(control_guide)
 ids={e["text"] for row in maple_guide for e in row if e["text"]!=65535}
 for a,b in re.findall(r'func_0027FC20\((0x[0-9A-Fa-f]+|\d+), (0x[0-9A-Fa-f]+|\d+),',code):ids.update(range(int(a,0),int(b,0)+1))
 # Lessons 3–5 call the helper with offsets produced by switch tables.
 # Take every page in each source range, including the Lesson 3 opening.
 later=(repo/'src/tutorial/lessons_3_5.c').read_text()
 offsets=re.findall(r'\bfirst\s*=\s*(0x[0-9A-Fa-f]+|\d+);\s*last\s*=\s*(0x[0-9A-Fa-f]+|\d+);',later)
 assert len(offsets)==len(re.findall(r'\bfirst\s*=',later)) and offsets
 for first,last in offsets:
  ids.update(range(0x9dc+int(first,0),0x9dc+int(last,0)+1))
 # Button-option variants selected by the recovered message-ID mapper.
 ids.update(range(3054,3073))
 ids.update((0xa3,0xa4,0xa5,0xa6,683+0x496))
 ids.update(range(0x9a,0xa1)) # source card-detail labels
 ids.update(range(0x1c,0x65)) # card type, terrain, hidden-card and rank banner labels
 ids.add(0x7b) # Original surrender dialog body.
 ids.update((0x103,0x105,0x106,0x107,0x108,0x10b,0x10e,0x114,0x115,0x116,0x117,0x118))
 ids.update((0x73,0x74,0x77,0x78,0x79,0x7a)) # Options dialog, GS window type 7.
 ids.update((0x15,0xa1,0xa2)) # original card digits and ATK/DEF labels
 cards=set()
 for d in range(17,27):cards.update(v&4095 for v in struct.unpack('<41H',read(0x2d0970+82*d,82)))
 for c in re.findall(r'SzDuel_AddUnit\([^,]+,[^,]+,[^,]+, (0x[0-9A-Fa-f]+|\d+),',code):cards.add(int(c,0))
 cards.update(struct.unpack('<3H',read(0x2b8700+2*6,6))) # Lesson 3 sets Destiny_Tab row 2.
 ids.update(c+0x140 for c in cards)
 ids.update(c+0x140 for c in range(854) if c!=0x29f)
 ids.update(c+0x496 for c in range(854) if c!=0x29f)
 ids.update(range(0x65,0x72))
 for card in cards:
  if card>=683:continue
  flags=read(0x29d580+card*7,7);enchants=[]
  for bit in range(49):
   equip=752+bit
   if flags[bit//8]&(1<<(bit%8)) and equip not in (789,780,796):enchants.append(equip)
  ids.update(c+0x140 for c in enchants[:12])
 ids=sorted(ids);control_audit=[]
 messages=[maple_controls.encode('Exit') if i==maple_controls.PRACTICE_EXIT_TEXT else
           maple_controls.adapt(i,message(i),control_audit) for i in ids]
 glyphs=sorted({c for m in messages for c,w in m if c!=newline}|set(maple_controls.GLYPHS));assert len(glyphs)<=441
 width=512;height=128
 while (width//24)*(height//24)<len(glyphs):height*=2
 raster=bytearray(width*height)
 for i,c in enumerate(glyphs):
  raw=maple_controls.glyph(c,read);x0=i%(width//24)*24;y0=i//(width//24)*24
  for y in range(22):
   for x in range(22):raster[(y0+y)*width+x0+x]=(raw[y*11+x//2]>>(4*(x%2)))&15
 payload=bytearray(width*height//2);side=min(width,height)
 for y in range(height):
  for x in range(width):
   a=(x//side)*side*side|spread(y%side)|(spread(x%side)<<1);payload[a//2]|=raster[y*width+x]<<(a%2*4)
 write_changed(out/'disc/ASSETS/TUTOFONT.PVR',payload)
 palette=[(min(255,a*255//128)<<24)|(c<<16)|(c<<8)|c for a,c in zip(read(0x2cfc70,16),read(0x2cfca0,16))]
 quads=[];rows=[]
 for id,chars in zip(ids,messages):
  start=len(quads);x=y=0;mw=0
  for c,w in chars:
   if c==newline:x=0;y+=22;continue
   quads.append((x,y,glyphs.index(c),w));x+=w;mw=max(x,mw)
  rows.append((id,start,len(quads)-start,mw,y+22))
 title_address=struct.unpack('<I',read(0x291130+15*4,4))[0]
 title=read(title_address,32).split(b'\0')[0].decode('ascii');assert title=='TUTORIAL'
 title_height=read(0x2be950+2*2+1,1)[0]
 assert struct.unpack('<Q',read(0x2d0830+2*8,8))[0]==0x8000000042 # (0-Cs)*As+Cd: subtractive, despite the recovered additive label
 write_changed(out/'generated/maple_button_assets.h',maple_controls.palette_header().encode())
 header='#pragma once\n#include <stdint.h>\n#include "maple_button_assets.h"\n'
 header+=f'#define TUTORIAL_POPUP_TITLE "{title}"\n#define TUTORIAL_POPUP_TITLE_HEIGHT {title_height}\n'
 header+=f'#define TUTORIAL_FONT_WIDTH {width}\n#define TUTORIAL_FONT_HEIGHT {height}\n#define TUTORIAL_FONT_BYTES {len(payload)}\n#define TUTORIAL_FONT_CRC {zlib.crc32(payload)}u\n#define TUTORIAL_MESSAGE_COUNT {len(rows)}\n'
 assert all(x<2048 and y<512 and g<128 and w<32 for x,y,g,w in quads),tuple(max(q[i] for q in quads) for i in range(4))
 header+='typedef struct {uint16_t id,count,width,height;uint32_t start;} tutorial_message_t;\n'
 header+='typedef struct {uint32_t x:11,y:9,glyph:7,width:5;} tutorial_glyph_t;\n'
 header+='_Static_assert(sizeof(tutorial_glyph_t)==4,"packed tutorial glyph");\n'
 for name,typ,data in [('tutorial_messages','tutorial_message_t',[(id,n,w,h,start) for id,start,n,w,h in rows]),('tutorial_glyphs','tutorial_glyph_t',quads)]:header+='static const '+typ+' '+name+'[]={'+','.join('{'+','.join(map(str,row))+'}' for row in data)+'};\n'
 grave_title=read(struct.unpack('<I',read(0x291130+14*4,4))[0],16).split(b'\0')[0].decode('ascii');assert grave_title=='GRAVEYARD'
 header+=f'#define GRAVEYARD_POPUP_TITLE "{grave_title}"\n'
 options_title=read(struct.unpack('<I',read(0x291130+7*4,4))[0],16).split(b'\0')[0].decode('ascii');assert options_title=='OPTION'
 header+=f'#define DUEL_OPTIONS_TITLE "{options_title}"\n'
 for name in ('A','BATTLE','FACING','GRAVE','OPTIONS','PREVIOUS','NEXT'):
  header+=f'#define MAPLE_GLYPH_{name} {glyphs.index(getattr(maple_controls,name))}\n'
 header+='static const uint8_t tutorial_maple_glyph[]={'+','.join(str(int(c in maple_controls.GLYPHS)) for c in glyphs)+'};\n'
 header+='typedef struct {int16_t glyph;uint16_t text;uint8_t x,y;} maple_guide_entry_t;\n'
 header+='static const maple_guide_entry_t maple_guide[21][4]={'+','.join(
  '{'+','.join('{'+','.join(map(str,(glyphs.index(e['glyph']) if e['glyph'] is not None else -1,
      e['text'],e['x'],e['y'])))+'}' for e in row)+'}' for row in maple_guide)+'};\n'
 header+='static const uint32_t tutorial_palette[16]={'+','.join(str(x)+'u' for x in palette)+'};\n'
 pictures=[]
 # Admitted hands and combat demonstrators; deterministic bounded residency.
 picture_cards={60,0,156,21,5,22,169,100,631,626,3,160,130,157,683}
 picture_cards.update(cards)
 picture_cards.update(c for c in range(854) if c!=0x29f)
 for card in sorted(picture_cards):
  card&=4095
  with (disc/'DATA/PICTURE.MRG').open('rb') as f:f.seek(card*0x4800);block=f.read(0x4800)
  recs=dotr_rh2.records(block);assert len(recs)==1 and recs[0].width==recs[0].height==128
  rgba=dotr_rh2.rgba_pixels(block,recs[0],True,True,False)
  words=[((a>=128)<<15)|((r*31+127)//255<<10)|((g*31+127)//255<<5)|((b*31+127)//255) for r,g,b,a in zip(*[iter(rgba)]*4)]
  unpacked=twiddle(words,128,128);raw=vq_encode(unpacked);assert vq_decode(raw)==unpacked;path=f'/cd/ASSETS/TUPC{card:03d}.PVR';write_changed(out/'disc'/path[4:],raw)
  pictures.append(dict(card=card,path=path,bytes=len(raw),vq_palette=True,hardware_width=256,hardware_height=256,unpacked_sha256=hashlib.sha256(unpacked).hexdigest(),crc=zlib.crc32(raw),source_sha256=hashlib.sha256(block).hexdigest()))
 header+='typedef struct {unsigned card,crc;const char *path;} tutorial_picture_t;\n'
 header+=f'#define TUTORIAL_PICTURE_COUNT {len(pictures)}\n'
 header+='static const tutorial_picture_t tutorial_pictures[]={'+','.join('{'+str(p['card'])+','+str(p['crc'])+'u,"'+p['path']+'"}' for p in pictures)+'};\n'
 write_changed(out/'generated/tutorial_assets.h',header.encode())
 report=dict(control_edits=control_audit,command_guide=control_guide,maple_guide=maple_guide,elf_sha256=ELF_SHA,messages=ids,glyph_codes=glyphs,rows=rows,bytes=len(payload),crc=zlib.crc32(payload),width=width,height=height,pictures=pictures)
 write_changed(out/'tutorial-text-provenance.json',(json.dumps(report,indent=2)+'\n').encode());print('TUTORIAL TEXT',len(rows),'messages',len(glyphs),'glyphs',len(payload),'texture bytes','max size',max(r[3] for r in rows),max(r[4] for r in rows))
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('disc',type=Path);p.add_argument('out',type=Path);a=p.parse_args();build(a.repo,a.disc,a.out)
