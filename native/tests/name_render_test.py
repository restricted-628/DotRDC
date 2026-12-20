#!/usr/bin/env python3
"""Execute the application's name-entry rendering branch under sanitizers."""
from math_provider import host_math_flags
import re
import subprocess
import sys
from pathlib import Path
out = Path(sys.argv[1]).resolve()
native = Path(__file__).resolve().parents[1]
source = (native/'src/renderer/dialogue_video.inc').read_text()
def block(start):
    end=source.index('{',start)+1
    depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]
code=r'''
#include "dialogue.h"
#include "dialogue_assets.h"
#include "duel_ui_assets.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
typedef struct {int id;} pvr_poly_hdr_t;
typedef struct {unsigned flags;float x,y,z,u,v;unsigned argb,oargb;} pvr_vertex_t;
#define PVR_CMD_VERTEX 1
#define PVR_CMD_VERTEX_EOL 2
static pvr_poly_hdr_t dialogue_headers[DIALOGUE_TEXTURE_COUNT],solid_header,dialogue_maple_header;
static unsigned layer,quads,start_glyphs,enter_labels;
static void quad(const pvr_poly_hdr_t *p,float x,float y,float w,float h,float u,float v,float u1,float v1,unsigned color) {
    (void)p;(void)color;assert(isfinite(x)&&isfinite(y)&&w>=0&&h>=0);
    assert(u>=0&&v>=0&&u1<=1.01f&&v1<=1.01f);++quads;
}
static int pvr_prim(const void *p,size_t size) {
    if(size==sizeof(pvr_poly_hdr_t))return 0;
    assert(size==4*sizeof(pvr_vertex_t));const pvr_vertex_t *v=p;
    for(unsigned i=0;i<4;++i)assert(isfinite(v[i].x)&&isfinite(v[i].y)&&v[i].u>=0&&v[i].u<=1.01f&&v[i].v>=0&&v[i].v<=1.01f);
    ++quads;return 0;
}
static void rect(float x,float y,float w,float h,unsigned color) {quad(&solid_header,x,y,w,h,0,0,1,1,color);}
static void dialogue_message(unsigned a,float b,float c,bool d,float e) {(void)a;(void)b;(void)c;(void)d;(void)e;}
'''
for name in ('ui_sprite','ui_name_label','ui_gradient','ui_window','dialogue_glyph_index','dialogue_window_text','dialogue_name_glyph'):
    match=re.search(r'^static [^\n(]*\b'+name+r'\([^;]*?\)\s*\{',source,re.M)
    assert match,name
    fn=block(match.start())
    if name=='dialogue_name_glyph':fn=fn.replace('{','{ if(code==MAPLE_BUTTON_CODE_LAST)++start_glyphs;',1)
    if name=='dialogue_window_text':fn=fn.replace('{','{ if(!strcmp(text,"ENTER"))++enter_labels;',1)
    code+=fn+'\n'
start=source.index('{',source.index('else if(w->phase==DIALOGUE_NAME'))
code+='static void draw(const dialogue_state_t *w) {const float scale=480.0f/448;\n'+block(start)[1:-1]+'}\n'
code+='static void dialogue_message_tinted(unsigned a,float b,float c,bool d,float e,unsigned f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;}\n'
start=source.index('{',source.index('else if(w->phase==DIALOGUE_PRACTICE)'))
code+='static void selector(const dialogue_state_t *w) '+block(start)+'\n'
code+=r'''
int main(void) {
    dialogue_state_t state={.phase=DIALOGUE_NAME,.window_open=100};
    unsigned frames=0;
    for(unsigned open=0;open<=100;++open)for(unsigned choice=0;choice<2;++choice) {
        state.window_open=open;state.choice=choice;selector(&state);
    }
    assert(start_glyphs==202&&enter_labels==202);state.window_open=100;
    for(unsigned table=0;table<3;++table)for(unsigned row=0;row<6;++row)for(unsigned col=0;col<15;++col) {
        state.table=table;state.row=row;state.column=col;state.length=0;draw(&state);++frames;
        state.name[0]=dialogue_grid_display[table][row*15+col];state.length=1;
        state.picked_table=table;state.picked_cell=row*15+col;
        for(unsigned typing=0;typing<=5;++typing) {state.typing=typing;draw(&state);++frames;}
    }
    for(unsigned open=1;open<=100;++open) {
        state.window_open=open;state.phase=DIALOGUE_OPEN_NAME;draw(&state);++frames;
        state.phase=DIALOGUE_CLOSE_NAME;draw(&state);++frames;
    }
    assert(quads>50000);printf("DOTR NAME RENDER PASS frames=%u quads=%u all_cells=270 typing_states=6\n",frames,quads);
}
'''
(out/'name-render-test.c').write_text(code)
subprocess.run(['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-I'+str(native/'include'),'-I'+str(out/'generated'),str(out/'name-render-test.c'),'-lm','-o',str(out/'name-render-test')],check=True)
subprocess.run([str(out/'name-render-test')],check=True)
