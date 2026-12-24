"""Exercise the resident pause menu against a simulated displayed surface and Maple port."""
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
display = (root / "dreamcast/platform/kos_display.c").read_text()
main = (root / "src/core/main.c").read_text()
source = r'''
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include "dreamcast/maple_controls.h"
#include "dreamcast/pad.h"
enum { W=640, H=448, HISTORY_TOP=16, BFONT_THIN_WIDTH=12, BFONT_HEIGHT=24,
       PVR_RENDER_STAGE_DISPLAYED=2, PVR_RAM_SIZE=8388608 };
static uint16_t front[480*W], saved[480*W], capture[H*W];
#define PVR_RAM_BASE ((uintptr_t)front)
#define PVR_GET(reg) 0
static int stage, native_active=1, faulted, waiting_bank=-1;
static struct { int opened; } movie;
static struct { int id, to_texture; } last={1,0};
typedef int pvr_render_stage_t;
static int pvr_render_ticket_get_stage(void *ticket,int *out){ *out=stage; return 0; }
static int pvr_mem_available(void){return 204800;}
static void bfont_draw_str_ex(uint16_t *p,int w,int fg,int bg,int bits,bool opaque,const char *s){
    assert(strlen(s)==30 && w==W && bits==16 && opaque);
    for(int y=0;y<24;y++) for(int x=0;x<360;x++) p[y*w+x]=fg;
}
static int menu[37], request, ticks, audio, files, played, effect, stops;
static struct { struct { int step; } s; } duelState;
int dotr_pad_take_debug(void){int n=request;request=0;return n;}
static int SzGame_GetMenuNum(int n){return menu[n];}
static void SzGame_SetMenuNum(int n,int v){menu[n]=v;}
static int SzGame_GetFrameCount(void){return 456;}
static int dotr_bgm_has_cue(int n){return n==2 || n==4;}
static int dotr_debug_system_cues(void){return 3;}
static void dotr_native_loading_idle_wait(void){assert(++ticks<40);}
static void SzSound_VSync(void){audio++;}
static void SzFile_DoRequest(void){files++;}
static void SzSound_StopBGM(int n){assert(n==0x100);stops++;}
static void SzSound_PlaySE(int bank,int n){assert(!bank);effect=n;}
static void SzSound_PlayBGM(int n,int repeat){assert(repeat && !played);played=n;}
static const int keys[]={DOTR_KEY_UP,0,DOTR_KEY_RIGHT,0,DOTR_KEY_A,DOTR_KEY_A,0,
    DOTR_KEY_Y,0,DOTR_KEY_DOWN,0,DOTR_KEY_LEFT,0,DOTR_KEY_A,0,DOTR_KEY_X,0,
    0,DOTR_KEY_DOWN,0,DOTR_KEY_LEFT,0,DOTR_KEY_DOWN,0,DOTR_KEY_RIGHT,0,
    DOTR_KEY_DOWN,0,DOTR_KEY_RIGHT,0,DOTR_KEY_B,0,-1};
static size_t index_held;
int dotr_pad_sample(int port,struct dotr_pad_sample *pad){
    assert(!port && index_held<sizeof(keys)/sizeof(*keys));
    int k=keys[index_held++];
    pad->buttons=k;
    return k>=0;
}
'''
source += display[display.index("static uint16_t *shown_page"):display.index("int dotr_native_flip(")]
start = main.index("static void debug_menu(int mode)")
source += main[start:main.index("\n#endif", start)]
source += r'''
int main(void){
    for(int i=0;i<480*W;i++) front[i]=i;
    front[HISTORY_TOP*W]=0xf800;
    front[HISTORY_TOP*W+1]=0x07e0;
    front[HISTORY_TOP*W+2]=0x001f;
    memcpy(saved,front,sizeof front);
    request=1;
    debug_menu(1);
    assert(!ticks && !debug_backup);
    stage=PVR_RENDER_STAGE_DISPLAYED;
    assert(dotr_native_copy_shown_frame(capture));
    assert(capture[0]==31 && capture[1]==992 && capture[2]==31744);
    request=1;
    debug_menu(1);
    assert(played==4 && menu[22]==4 && effect==2 && menu[24]==2 && stops==1);
    assert(ticks==17 && !debug_backup && !memcmp(saved,front,sizeof front));
    debug_menu(1);
    assert(menu[28]==3 && menu[29]==1 && menu[30]==1 && ticks==32);
    debug_menu(1);
    assert(ticks==32);
    request=1;
    debug_menu(11);
    assert(ticks==33 && audio==ticks && files==ticks && !debug_backup);
    assert(!memcmp(saved,front,sizeof front));
    puts("PASS displayed panel, restore, sparse audio, step, resume and disconnect");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "debug-menu"
    subprocess.run([os.getenv("CC", "cc"), "-Iinclude", "-std=c11", "-O2",
                    "-x", "c", "-", "-o", exe], input=source, text=True, check=True, cwd=root)
    subprocess.run([exe], check=True)
