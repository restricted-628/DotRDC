#!/usr/bin/env python3
"""Compare native title quads against the recovered PS2 packet builder.
This verifies layout/UV/color/fade semantics, not GPU rasterization or timing.
"""
import argparse,hashlib,struct,subprocess,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from extract_resident import function
from extract_data import ELF_SHA
p=argparse.ArgumentParser();p.add_argument('repo',type=Path);p.add_argument('out',type=Path);a=p.parse_args();a.out.mkdir(parents=True,exist_ok=True)
s=(a.repo/'src/game/szgame.c').read_text();elf=(a.repo/'assets/SLUS_205.15').read_bytes();assert hashlib.sha256(elf).hexdigest()==ELF_SHA
view=(a.repo/'src/game/szview.c').read_text()
assert 'SzView_SetScreenDistance(0, 800.0f);' in function(s,'SzGame_ComInit')
assert 'f[1] = 0.94f;' in function(view.replace('int lSzView_InitVars','s32 lSzView_InitVars'),'lSzView_InitVars')
ph=struct.unpack_from('<I',elf,28)[0];size,n=struct.unpack_from('<HH',elf,42)
segments=[struct.unpack_from('<8I',elf,ph+i*size) for i in range(n)]
t=next(v for v in segments if v[0]==1 and v[2]<=0x28ff28< v[2]+v[4]);offset=t[1]+0x28ff28-t[2];cuts=elf[offset:offset+8];assert list(cuts)==[0,12,20,32,0,12,16,28]
begin=s.index('typedef struct {\n    u16 count;',s.index('void lSzGame_DrawTitle(void)'))
end=s.index('#pragma opt_strength_reduction',begin)
code='''#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "title_presentation.h"
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef uint32_t u32;typedef uint64_t u64;typedef int64_t s64;typedef int32_t s32;typedef float f32;
static unsigned char gameState[0x230];
'''+s[begin:end]+ '\nu8 D_0028FF28[8]={'+','.join(map(str,cuts))+'};\n'+'''
static s32 SzText_DoRequest_Pipe(s32 a,s32 b,s32 c,s32 *d){(void)b;(void)c;*d=0;return a;}
static void SzText_FreeRequest(s32 a,s32 b){(void)a;(void)b;}
static s32 RhText_SetTextureFlush(s32 a){return a;}
static void ExAssignTexture(void *a,void *b,int c){(void)a;(void)b;(void)c;}
static void ExAssignAlpha(void *a,s64 b){(void)a;(void)b;}
static s64 ExGetAlphaVal(int a){return a;}
static s32 lSzGame_DrawTitle_Rose_Pipe(s32 packet,s32 id,s32 x,s32 y,s32 w,s32 h,f32 depth);
'''+function(s,'lSzGame_DrawTitle_Pipe')+'''
static title_quad_t original[32],actual[32];static unsigned count,used,roses,selected;
s32 SzText_InitClutManage(s32 a,s32 b){(void)a;(void)b;return 0;}
s32 SzText_LoadRequest(s32 a,s32 b){(void)a;return b;}
s32 ExSortPrim_Pipe(s32 p,void *v,s32 a,s32 b){
 (void)a;(void)b;Texture_001ACC80 *t=v;
 if(((Tag_001ACC80*)v)->count==5){
  float x=t->vertex[0].xyz.x/16.f-1728,y=t->vertex[0].xyz.y/16.f-1824;
  UV_001ACC80 *uv0=(void*)&t->vertex[0].uv,*uv1=(void*)&t->vertex[1].uv;
  unsigned r=t->color.r*255/128,g=t->color.g*255/128,bb=t->color.b*255/128;
  original[count++]=(title_quad_t){x,y,t->vertex[1].xyz.x/16.f-1728-x,t->vertex[1].xyz.y/16.f-1824-y,
   uv0->u/16.f,uv0->v/16.f,(uv1->u-uv0->u)/16.f,(uv1->v-uv0->v)/16.f,
   (t->color.a*255u/128<<24)|(r<<16)|(g<<8)|bb};
 }
 return p;
}
static s32 lSzGame_DrawTitle_Rose_Pipe(s32 p,s32 id,s32 x,s32 y,s32 w,s32 h,f32 d){
 assert(id==34+(int)roses&&x==(roses?155:-155)&&y==(int)selected*112-168&&w==32&&h==32&&d==50);++roses;return p;
}
static void emit(void *u,title_quad_t q){(void)u;actual[used++]=q;}
int main(void){
 for(selected=0;selected<4;++selected)for(unsigned alpha=0;alpha<=128;alpha+=4){
  memset(gameState,0,sizeof(gameState));State_001ACC80 *s=(void*)gameState;
  s->selected=selected;s->alpha=alpha;s->intensity=128;s->shade=128;count=used=roses=0;
  lSzGame_DrawTitle_Pipe(0);title_menu_quads(selected,alpha,emit,0);assert(roses==2&&used==15);
  for(unsigned i=0;i<used;++i){
   title_quad_t x=actual[i],y=original[count-used+i];
   assert(x.x==y.x&&x.y==y.y&&x.w==y.w&&x.h==y.h&&x.u==y.u&&x.v==y.v&&x.uw==y.uw&&x.vh==y.vh);
   /* 0x40/0x80 rounds to 128 on PVR rather than truncating to 127. */
   if((y.color&0xffffff)==0x7f7f7f)y.color=(y.color&0xff000000)|0x808080;
   assert(x.color==y.color);
  }
  if(alpha<128)assert((original[1].color>>24)==title_prompt_alpha(128,alpha)*255/128);
 }
 for(unsigned side=0;side<2;++side)for(unsigned row=0;row<4;++row) {
  float x,y;
  title_ornament_position(side,row,10.0f,12.0f,1.0f/50.0f,&x,&y);
  float cx=320.0f+(side?155:-155)-.5f;
  float cy=(224.0f-168+row*112-.5f)*480.0f/448;
  assert(x-cx>7.99f&&x-cx<8.01f);
  assert(cy-y>13.80f&&cy-y<13.82f);
 }
 puts("DOTR TITLE PRESENTATION PASS 132 states; 1980 menu quads; prompt fade; ornament anchors; title projection");
}
'''
f=a.out/'title-source-oracle.c';f.write_text(code);exe=a.out/'title-source-oracle'
subprocess.run(['cc','-std=gnu17','-O2','-g','-fsanitize=address,undefined','-Wno-int-to-void-pointer-cast','-Wno-deprecated-non-prototype','-I'+str(Path(__file__).resolve().parents[1]/'include'),str(f),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
