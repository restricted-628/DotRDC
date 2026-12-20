#!/usr/bin/env python3
"""Actual field world draw, including card planes and source leader roses."""
from math_provider import math_sdk, host_math_flags
from pathlib import Path
import re,subprocess,sys
sdk,out=(Path(x).resolve() for x in sys.argv[1:]);native=Path(__file__).resolve().parents[1]
subprocess.run([sys.executable,str(native/'tests/capture_practice_camera.py'),str(sdk),str(out)],check=True)
def function(text,name):
 m=re.search(r'^(?:static )?[^\n(]*\b'+name+r'\([^;]*?\)\s*\{',text,re.M);assert m,name
 end=text.index('{',m.start())+1;depth=1
 while depth:depth+=(text[end]=='{')-(text[end]=='}');end+=1
 return text[m.start():end]+'\n'
s=(out/'camera-capture.c').read_text().replace('#include "practice_view.h"','#include "practice_view.h"\n#include "tutorial.h"\n#include "practice_placement.h"\n#include "field_card_assets.h"\n#include "duel_ui_assets.h"\n#include "tutorial_assets.h"')
s=s.replace('int pvr_prim(const void *p,size_t n) {','''static bool card_check;
int pvr_prim(const void *p,size_t n) {
    const pvr_vertex_t *v=p;
    if(card_check&&(v[0].flags==PVR_CMD_VERTEX||v[0].flags==PVR_CMD_VERTEX_EOL)) {
        assert(n%32==0);
        for(unsigned i=0;i<n/32;++i)assert(isfinite(v[i].x)&&isfinite(v[i].y)&&isfinite(v[i].z)&&v[i].z>=1.0f/1600-.000001f&&v[i].z<=.100001f&&v[i].x>=-.001f&&v[i].x<=640.001f&&v[i].y>=-.001f&&v[i].y<=480.001f);
    }''')
extra='''static pvr_poly_hdr_t practice_field_card_headers[FIELD_CARD_COUNT],practice_field_card_ghost_headers[FIELD_CARD_COUNT],duel_leader_ghost_header,duel_back_header,duel_back_fade_header,duel_spell_board_header,duel_spell_fade_header,duel_leader_header;
static bool practice_field_card_live[FIELD_CARD_COUNT];
static struct {unsigned slot;} practice_field_card_handles[FIELD_CARD_COUNT];
static pvr_poly_hdr_t duel_ui_headers[DUEL_UI_ASSET_COUNT],tutorial_headers[1+TUTORIAL_PICTURE_COUNT];
static uint64_t timer_us_gettime64(void){return 0;}
const abbreviated_player_t *tutorial_battle_presentation(void){static abbreviated_player_t p;return &p;}
CardConstInfo *SzDuel_GetCardConstInfo(s32 card){assert(card==156);static CardConstInfo info={.apWithFlags=1400,.dpWithFlags=1200,.effectId=0xffff};return &info;}
int duel_terrain_bonus(unsigned card,unsigned field){return card==156&&field==2?500:0;}
'''
extra+=function((native/'src/renderer/practice_video.inc').read_text(),'tutorial_message')
extra+=function((native/'src/duel_rules.c').read_text(),'duel_field_stat')
for name in ('practice_card_header','practice_card_quad','practice_card_detail_quad','practice_card_live_stats','practice_draw_board_card'):
    extra+=function((native/'src/renderer/duel_video.inc').read_text(),name)
for name in ('practice_draw_crush_terrain','practice_draw_world'):
    extra+=function((native/'src/renderer/practice_video.inc').read_text(),name)
# Actual world draw references the catalog lookup used by the native loader.
extra='bool tutorial_has_model(unsigned card){for(unsigned i=0;i<PRACTICE_MODEL_COUNT;++i)if(practice_cards[i]==card)return true;return false;}\nstatic unsigned practice_model_id(unsigned card){unsigned i=0;while(i<PRACTICE_MODEL_COUNT&&practice_cards[i]!=card)++i;assert(i<PRACTICE_MODEL_COUNT);return i;}\n'+extra
s=s.replace('int main(',extra+'int main(')
start=s.index('    for(unsigned view=0;');s=s[:start]+'''
    for(unsigned i=0;i<FIELD_CARD_COUNT;++i){memset(&practice_field_card_headers[i],(PRACTICE_TEXTURE_COUNT*2+i)%255,32);practice_field_card_live[i]=true;practice_field_card_handles[i].slot=i;}
    memset(&duel_back_header,(PRACTICE_TEXTURE_COUNT*2+FIELD_CARD_COUNT)%255,32);
    memset(&duel_spell_board_header,(PRACTICE_TEXTURE_COUNT*2+FIELD_CARD_COUNT+1)%255,32);
    memset(&duel_leader_header,(PRACTICE_TEXTURE_COUNT*2+FIELD_CARD_COUNT+2)%255,32);
    duel_leader_ghost_header=duel_leader_header;memcpy(practice_field_card_ghost_headers,practice_field_card_headers,sizeof(practice_field_card_headers));
    duel_back_fade_header=duel_back_header;duel_spell_fade_header=duel_spell_board_header;
    unsigned checks=0;size_t peak=0;practice_pass=PRACTICE_CUTOUT;
    for(unsigned view=0;view<sizeof(poses)/sizeof(*poses);++view) {
      state.camera.current=poses[view];
      for(unsigned x=0;x<7;++x)for(unsigned z=0;z<7;++z)for(unsigned side=0;side<2;++side)for(unsigned kind=0;kind<4;++kind)for(unsigned posture=0;posture<9;++posture) {
        tutorial_unit_t u={.card=kind==3?683:156,.x=x,.z=z,.flags=(kind?4:0)|(posture?8:0),.open_rate=kind?(posture<8?posture*32:255):0,.defense_rate=posture<8?posture*32:255};
        unsigned slot=kind==2?0:1;
        captured=0;card_check=true;practice_draw_board_card(&u,side,slot,false);practice_draw_board_card(&u,side,slot,true);card_check=false;
        if(captured>peak)peak=captured;++checks;
      }
    }
    assert(peak<=2*(32+2*PVR_FRUSTUM_CLIP_MAX_VERTICES*32));
    printf("FIELD CARD GEOMETRY PASS views=5 squares=49 sides=2 faces_backs_roses_spells=1 movement_ghosts=1 posture_samples=9 near_far_screen_clip=1 checks=%u peak_bytes=%zu GPU=0\\n",checks,peak);
    tutorial_unit_t adjusted={.card=156,.flags=20,.x=3,.z=3,.open_rate=255};
    state.camera.current=practice_camera_default();state.terrain[24]=2;
    captured=0;practice_pass=PRACTICE_BLEND;card_check=true;
    practice_draw_board_card(&adjusted,0,1,false);
    assert(captured==2*sizeof(pvr_poly_hdr_t)+9*4*sizeof(pvr_vertex_t));
    state.terrain[24]=7;card_check=false;
    state.units[0][0]=(tutorial_unit_t){.card=60,.x=3,.z=6,.active=true,.visible=true,.flags=20,.model_rate=128,.open_rate=255};
    state.units[1][0]=(tutorial_unit_t){.card=0,.x=3,.z=0,.active=true,.visible=true,.flags=20,.model_rate=128,.open_rate=255};
    state.units[0][1]=(tutorial_unit_t){.card=156,.x=3,.z=4,.active=true,.visible=true,.flags=20,.model_rate=128,.open_rate=255};
    state.units[1][1]=(tutorial_unit_t){.card=21,.x=3,.z=3,.active=true,.visible=true,.flags=20,.model_rate=128,.open_rate=255};
''' +s[start:]
a=s.index('            practice_draw_terrain_tiles();',s.index('    for(unsigned view=0;',s.index('state.units[0][0]=')));b=s.index('            uint32_t count=captured/32;',a)
s=s[:a]+'            practice_draw_world(pass);\n'+s[b:]
s=s.replace('"%s/camera-%u.bin"','"%s/field-%u.bin"').replace('free(practice_batch_packets);puts("CAMERA CAPTURE','free(practice_batch_packets);free(practice_board_packets);puts("FIELD CAPTURE')
p=out/'field-capture.c';p.write_text(s)
hw=sdk/'kernel/arch/dreamcast/hardware/pvr';sw=math_sdk()/'addons/libsh4zam/upstream/source/sw'
cmd=['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD','-I'+str(sdk/'utils/pvr-chunk-render-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),'-isystem',str(sdk/'addons/include'),'-I'+str(native/'include'),'-I'+str(out/'generated'),str(p),*[str(hw/(x+'.c')) for x in ('pvr_chunk_model','pvr_chunk_route','pvr_chunk_render','pvr_chunk_cache','pvr_frustum','pvr_geometry','pvr_deform')],str(sw/'shz_xmtrx_sw.c'),str(sw/'shz_matrix_sw.c'),'-lm','-o',str(out/'field-capture')]
vendor=native.parent/'work/KOS-DotRDC-sh4der-review-20261111/addons/libsh4der/upstream'
cmd+=['-isystem',str(vendor.parent.parent/'include'),'-I'+str(vendor/'include'),'-I'+str(vendor/'sh4dow-dc/include'),str(native/'src/renderer/effects.c'),str(vendor/'src/sh4der_core.c'),str(vendor/'src/sh4der_blade.c'),str(vendor/'sh4dow-dc/src/sh4dow_dc.c')]
subprocess.run(cmd,check=True);subprocess.run([str(out/'field-capture'),str(out/'disc'),str(out)],check=True)
