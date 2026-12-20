#!/usr/bin/env python3
"""Exercise the real tutorial hint clock and SH4ZAM-rendered icon packets."""
import re
import subprocess
import sys
from pathlib import Path

sdk, out = (Path(p).resolve() for p in sys.argv[1:])
native = Path(__file__).resolve().parents[1]


def function(path, name):
    source = path.read_text()
    m = re.search(r'^(?:static )?[^\n(]*\b' + name + r'\([^;]*?\)\s*\{', source, re.M)
    assert m, name
    end = source.index('{', m.start()) + 1
    depth = 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[m.start():end] + '\n'


code = r'''
#include "tutorial.h"
#include "duel_ui_assets.h"
#include <dc/pvr.h>
#include <dc/sh4zam.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static tutorial_state_t t;
static unsigned layer,quads,sounds;
static pvr_vertex_t emitted[2][4];
static pvr_poly_hdr_t duel_ui_headers[DUEL_UI_ASSET_COUNT];
const tutorial_state_t *tutorial_state(void) {return &t;}
void SzSound_PlaySE(s32 bank,s32 id) {assert(bank==0&&id==19);++sounds;}
int pvr_prim(const void *p,size_t size) {
    if(size==sizeof(pvr_poly_hdr_t))return 0;
    assert(size==sizeof(emitted[0])&&quads<2);memcpy(emitted[quads++],p,size);return 0;
}
'''
code += function(native / 'src/tutorial.c', 'func_0027F630')
code += function(native / 'src/tutorial.c', 'SzDuel_OpenMsgPopup')
code += function(native / 'src/renderer/duel_video.inc', 'duel_draw_hint')
code += r'''
int main(void) {
    unsigned char ctl[0x1a6]={0};
    for(unsigned tick=0;tick<33;++tick) {
        unsigned phase=tick%11;
        func_0027F630(ctl,10,0x800,-232,-140);
        u16 wait;memcpy(&wait,ctl+0x1a4,2);
        assert(wait==(phase==10?0:phase+1));
        assert(t.hint_open==(phase%10<5));
        assert(t.hint_rotation==0x800&&t.hint_x==-232&&t.hint_y==-140);
    }
    assert(sounds==6);
    /* A source-script timer reset must restart the sound and visible phase. */
    memset(ctl+0x1a4,0,2);func_0027F630(ctl,10,0x800,300,-156);
    assert(sounds==7&&t.hint_open&&t.hint_ticks==1);
    SzDuel_OpenMsgPopup(0,-120,80,380);
    assert(t.message_x==-120&&t.message_y==80&&t.message_kind==0&&t.message_open);
    const int anchors[4][2]={{-232,-140},{60,75},{300,-156},{30,-180}};
    for(unsigned a=0;a<4;++a)for(unsigned angle=0;angle<65536;angle+=1024) {
        t.hint_open=true;t.hint_x=anchors[a][0];t.hint_y=anchors[a][1];t.hint_rotation=angle;
        layer=100;quads=0;duel_draw_hint();assert(quads==2&&layer==102);
        double r=angle*(6.2831853071795864769/65536),c=cos(r),s=sin(r);
        float hw=abs((int)duel_ui_icons[194].u1-(int)duel_ui_icons[194].u0)/2;
        float hh=abs((int)duel_ui_icons[194].v1-(int)duel_ui_icons[194].v0)/2;
        for(unsigned part=0;part<2;++part)for(unsigned i=0;i<4;++i) {
            const duel_ui_slice_t *slice=&duel_ui_icons[194+part];
            double width=part?abs((int)slice->u1-(int)slice->u0):2*hw;
            double height=part?abs((int)slice->v1-(int)slice->v0):2*hh;
            double x=(i&1?width:0)-hw,y=(i&2?height:0)-hh;
            const pvr_vertex_t *v=&emitted[part][i];
            assert(fabs(v->x-(320+t.hint_x+x*c-y*s))<.001);
            assert(fabs(v->y-(224+t.hint_y+x*s+y*c)*(480.0/448))<.001);
            assert(v->flags==(i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX));
            /* Source quadrant-dependent half-texel correction can extend
             * half a texel outside the atlas, using texture wrapping. */
            double du=(angle>>14)>=2?-.5:.5;
            double dv=(angle>>14)==1||(angle>>14)==2?-.5:.5;
            const duel_ui_asset_t *asset=&duel_ui_assets[slice->texture==6?2:3];
            assert(fabs(v->u-(i&1?slice->u1-du:slice->u0+du)/asset->width)<1e-7);
            assert(fabs(v->v-(i&2?slice->v1-dv:slice->v0+dv)/asset->height)<1e-7);
            assert(v->argb==0xffffffff);
            assert(v->z==100+part);
        }
    }
    quads=0;t.hint_open=false;duel_draw_hint();assert(quads==0);
    puts("DOTR HINT PASS source_timer_reset=1 sound19=1 anchors=4 rotations=64 layers=2 popup_offsets=1");
}
'''
(out / 'hint-render-test.c').write_text(code)
subprocess.run(['cc', '-std=gnu17', '-O1', '-g', '-fsanitize=address,undefined',
                '-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD',
                '-I' + str(sdk / 'utils/pvr-chunk-render-test/include'),
                '-I' + str(sdk / 'kernel/arch/dreamcast/include'),
                '-isystem', str(sdk / 'addons/include'),
                '-I' + str(native / 'include'), '-I' + str(out / 'generated'),
                str(out / 'hint-render-test.c'), '-lm', '-o', str(out / 'hint-render-test')], check=True)
subprocess.run([str(out / 'hint-render-test')], check=True)
