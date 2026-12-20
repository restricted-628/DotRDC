"""Prepared Dreamcast button images and bounded edits to retail control text.
Synthetic buttons share each PAL4 font atlas; palette bank 35 supplies their
colors. Original font/name glyphs and their grayscale palette are unchanged.
"""
A,B,X,Y,L,R,START=range(0x1800,0x1807)
GLYPHS=range(A,START+1)
BATTLE, FACING, GRAVE, OPTIONS, PREVIOUS, NEXT = L,R,R,L,L,R
FACE={365:X,366:Y,367:A}
ASCII={**{chr(65+i):86+i for i in range(26)},**{chr(97+i):115+i for i in range(26)},' ':112,',':2,'.':164,"'":159,'-':162,'/':165,'\n':0}
TEXT={
2608:'Select the card with {A}, then press {L} to\ntoggle between Attack Position and\nDefense Position.',
2613:'Select the card for a move, then press\n{R} to toggle the card face-up or face-down.',
2628:'Hold {L} and {R}, then press {START}\nto surrender.',
0xbc7:'To open the Graveyard, press {R} when the\ncursor is mobile on the Field.',
0xbcb:'Move the cursor with the UP/DOWN\ndirectional buttons. Press {L} or {R}\nto move between pages.',
0xbce:'To open the duel settings, press {L} when\nthe cursor is mobile on the Field.',
0xbdb:'Watch what happens to the Field when the\ninfo windows are hidden.',
0xbdc:'Now the info windows are shown again.',
0xbdf:'Watch the view rotate around the Field.',
0xbe0:'The view rotates left and right while its\nheight stays the same.',
0xbe1:'The camera tilts to change the angle\nfrom which you see the Field.',
0xbe2:'The camera can also change its distance\nfrom the Field.',
0xbe3:'Moving closer gives a better view of the\narea around the cursor.',
0xbe4:'Moving away gives a broader view of\nthe Field.',
0xbe5:'The demonstration now restores the default\nangle and distance.',
}
SYMBOLS=dict(A=A,B=B,X=X,Y=Y,L=L,R=R,START=START)
PRACTICE_EXIT_TEXT=0x8000
def encode(text):
 import re
 out=[]
 for part in re.split(r'(\{[A-Z]+\})',text):
  if part.startswith('{'):out.append((SYMBOLS[part[1:-1]],22))
  else:out.extend((ASCII[c],22 if c=='\n' else 12) for c in part)
 return out

def adapt(message_id,chars,audit):
 original=list(chars)
 if message_id in TEXT:chars=encode(TEXT[message_id])
 else:
  # Glyph 1 is also the runtime-name filler. Only replace a control phrase.
  button=encode(' button')
  chars=[(B if c==1 and original[i+1:i+1+len(button)]==button else FACE.get(c,c),w) for i,(c,w) in enumerate(original)]
 if chars!=original:audit.append(dict(message=message_id,original=original,maple=chars))
 return chars

def guide_for_maple(rows):
 # Keep original row spacing and the authored positions of button sprites.
 # During a lesson Start leaves practice, and B leaves the hand.
 guides=[]
 for variant,row in enumerate(rows):
  native=[]
  for e in row:
   icon=GUIDE_ICONS.get(e['icon'])
   text=e['text'] if icon is not None or e['icon']==1023 and e['text']!=190 else 65535
   if icon==START:text=PRACTICE_EXIT_TEXT
   native.append(dict(glyph=icon,text=text,x=e['x'],y=e['y']))
  if variant==8:native[3]=dict(glyph=B,text=185,x=0,y=0)
  guides.append(native)
 return guides

PALETTE=[0x00000000,0xff25313e,0xfff0f3f6,0xffa4afb9,0xffffffff,0x9010171e,
         0xffd7333c,0xffff8077,0xff266dcb,0xff7bbcff,0xffdcae16,0xffffdf72,
         0xff249d51,0xff78db99,0xffd6dee5,0xff16222e]
BIG={
'A':['01110','10001','10001','11111','10001','10001','10001'],
'B':['11110','10001','10001','11110','10001','10001','11110'],
'X':['10001','10001','01010','00100','01010','10001','10001'],
'Y':['10001','10001','01010','00100','00100','00100','00100'],
'L':['10000','10000','10000','10000','10000','10000','11111'],
'R':['11110','10001','10001','11110','10100','10010','10001']}
SMALL={'S':['011','100','010','001','110'],'T':['111','010','010','010','010'],
       'A':['010','101','111','101','101'],'R':['110','101','110','101','101']}
def glyph(code,read):
 if code not in GLYPHS:return read(0x2f8dec+code*242,242)
 pixels=bytearray(22*22)
 def point(x,y,color):
  if 0<=x<22 and 0<=y<22:pixels[y*22+x]=color
 def label(text,x,y,scale,color,font):
  for c in text:
   for yy,row in enumerate(font[c]):
    for xx,value in enumerate(row):
     if value=='1':
      for dy in range(scale):
       for dx in range(scale):point(x+xx*scale+dx,y+yy*scale+dy,color)
   x+=(len(font[c][0])+1)*scale
 if code in (A,B,X,Y):
  base=6+(code-A)*2
  for y in range(22):
   for x in range(22):
    d=(x-10.5)**2+(y-10.5)**2
    if d<=110:point(x,y,1 if d>=88 else base+1 if y<8 else base)
  label('ABXY'[code-A],7,5,2,1,BIG);label('ABXY'[code-A],6,4,2,4,BIG)
 elif code in (L,R):
  for y in range(2,20):
   for x in range(1,21):
    if x in (1,20) and y in (2,19):continue
    point(x,y,1 if x in (1,20) or y in (2,19) else 2 if y<7 else 14 if y<13 else 3)
  label('L' if code==L else 'R',6,4,2,15,BIG)
 else:
  for y in range(2,13):
   for x in range(3,19):
    if abs(x-10.5)<=(12-y)*.75:point(x,y,1 if y==2 else 2 if y<6 else 3)
  label('START',1,15,1,4,SMALL)
 packed=bytearray(242)
 for i,p in enumerate(pixels):packed[i//2]|=p<<(4*(i%2))
 return packed

def palette_header():
 return ('#pragma once\n#include <stdint.h>\n#define MAPLE_BUTTON_PALETTE_BANK 35\n'
         f'#define MAPLE_BUTTON_CODE_FIRST {A}\n#define MAPLE_BUTTON_CODE_LAST {START}\n'+
         'static const uint32_t maple_button_palette[16]={'+','.join(hex(c)+'u' for c in PALETTE)+'};\n')

# Original guide labels keep their source meaning; buttons depend on context.
# Duel options and hand ordering are not advertised in these guide rows.
GUIDE_ICONS={247:Y,248:X,249:A,250:B,255:START,258:L,259:R,261:R}
def guide(read):
 import struct
 return [[dict(icon=a&1023,x=(a>>10)&7,y=a>>13,text=t) for a,t in
          [struct.unpack('<HH',read(0x291180+(i*4+j)*4,4)) for j in range(4)]] for i in range(21)]
