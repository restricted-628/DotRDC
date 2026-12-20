#!/usr/bin/env python3
"""Actual native range selection, revision gating and clipped PVR geometry."""
from math_provider import math_sdk, host_math_flags
from pathlib import Path
import re,subprocess,sys
sdk,out=(Path(x).resolve() for x in sys.argv[1:]);native=Path(__file__).resolve().parents[1]
subprocess.run([sys.executable,str(native/'tests/capture_practice_field.py'),str(sdk),str(out)],check=True)
def function(text,name):
 m=re.search(r'^(?:static )?[^\n(]*\b'+name+r'\([^;]*?\)\s*\{',text,re.M);assert m,name
 end=text.index('{',m.start())+1;depth=1
 while depth:depth+=(text[end]=='{')-(text[end]=='}');end+=1
 return text[m.start():end]+'\n'
s=(out/'field-capture.c').read_text()
extra='''#include "practice_field.h"
#include "duel_ui_assets.h"
static practice_field_state_t practice_field_state;
static pvr_poly_hdr_t practice_range_header,practice_field_inverse_header;
DuelStateBytes duelState;
s32 SzDuel_GetTurnOwner(void){return duelState.s.turnOwner;}
CardConstInfo *SzDuel_GetCardConstInfo(s32 card){assert(card>=0&&card<683);return (CardConstInfo *)(gSzDuel_CardConstInfo+20*card);}
'''
source=(native/'src/tutorial.c').read_text()
for name in ('coord','at','tutorial_summon_square','tutorial_move_square'):extra+=function(source,name).replace('t.','state.')
extra+=(native/'src/renderer/practice_field_effects.inc').read_text()
s=s.replace('int main(',extra+'int main(')
anchor='    for(unsigned view=0;view<sizeof(poses)/sizeof(*poses);++view) {\n        state.camera.current=poses[view];char path'
assert anchor in s
s=s.replace(anchor,'''    memset(&practice_range_header,254,32);((uint8_t *)&practice_range_header)[1]=253;memset(&practice_field_inverse_header,254,32);((uint8_t *)&practice_field_inverse_header)[1]=252;state.blackout=128;
    /* Source states16/18:13 cross cells, constant side color off-centre,
     * independent centre owner color and no dependence on camera side. */
    tutorial_unit_t original_units[2][11];memcpy(original_units,state.units,sizeof(original_units));
    for(unsigned side=0;side<2;++side) {
      memset(state.units,0,sizeof(state.units));memset(&practice_field_state,0,sizeof(practice_field_state));
      duelState.s.turnOwner=side;state.control=TUTORIAL_BOARD;
      DUEL_PLAYER(side)->cursorX=3;DUEL_PLAYER(side)->cursorZ=3;
      state.units[side^1][1]=(tutorial_unit_t){.active=true,.visible=true,.x=3,.z=3};
      for(unsigned tick=0;tick<64;++tick){++state.revision;practice_field_prepare();}
      unsigned filled=0;
      for(unsigned z=0;z<7;++z)for(unsigned x=0;x<7;++x) {
        const practice_field_cell_t *c=&practice_field_state.cells[z*7+x];
        if(x==3||z==3) {
          ++filled;assert(c->blend==1&&c->fill[3]);
          unsigned owner=x==3&&z==3?(side^1):side;
          assert(c->fill[0]==(owner?96:0)&&c->fill[1]==(owner?96:0)&&c->fill[2]==(owner?96:128));
          if(x!=3||z!=3)assert(c->fill[3]==64);
        } else assert(!c->fill[3]);
      }
      assert(filled==13);
    }
    memcpy(state.units,original_units,sizeof(original_units));
    puts("FIELD CROSS PASS sides=2 row_column=13 BGRA=1 occupied_centre_owner=1 GPU=0");
    size_t effect_peak=0;unsigned effect_checks=0;
    for(unsigned view=0;view<5;++view)for(unsigned side=0;side<2;++side)for(unsigned control=0;control<2;++control) {
      state.camera.current=poses[view];duelState.s.turnOwner=side;
      state.control=control?TUTORIAL_MOVE:TUTORIAL_SUMMON_SQUARE;
      state.selected_unit=1;state.origin_x=3;state.origin_z=side?3:4;
      for(unsigned i=0;i<64;++i){++state.revision;practice_field_prepare();}
      for(unsigned z=0;z<7;++z)for(unsigned x=0;x<7;++x) {
        DUEL_PLAYER(side)->cursorX=x;DUEL_PLAYER(side)->cursorZ=z;
        ++state.revision;captured=0;card_check=true;practice_field_draw();card_check=false;
        size_t bytes=captured;unsigned ticks=practice_field_state.ticks;
        captured=0;practice_field_draw();assert(captured==bytes&&practice_field_state.ticks==ticks);
        if(bytes>effect_peak)effect_peak=bytes;++effect_checks;
      }
    }
    /* General reservation bound: every square filled and22 occupied borders,
     * with21 clipped vertices per triangle and one shared header. */
    size_t reserve=32+49*(4*32+3*2*PVR_FRUSTUM_CLIP_MAX_VERTICES*32)+22*4*2*PVR_FRUSTUM_CLIP_MAX_VERTICES*32;
    assert(effect_peak<=reserve);
    printf("FIELD EFFECT GEOMETRY PASS cases=%u sides=2 summon_move=1 all_cursor_squares=1 near_far_clip=1 repeated_render_stable=1 peak_bytes=%zu reserve_bytes=%zu GPU=0\\n",effect_checks,effect_peak,reserve);
    duelState.s.turnOwner=0;
    size_t bind_peak=0;unsigned bind_checks=0;
    tutorial_unit_t saved[2][11];memcpy(saved,state.units,sizeof(saved));
    for(unsigned view=0;view<5;++view)for(unsigned side=0;side<2;++side)for(unsigned flags=0;flags<4;++flags)for(unsigned z=0;z<7;++z)for(unsigned x=0;x<7;++x) {
        memset(state.units,0,sizeof(state.units));state.camera.current=poses[view];state.control=TUTORIAL_MOVE;
        state.units[side][1]=(tutorial_unit_t){.card=156,.x=x,.z=z,.flags=(flags&1?4:0)|(flags&2?8:0),.curse=2,.active=true,.visible=true};
        captured=0;card_check=true;practice_field_bound_cards();card_check=false;
        if(captured>bind_peak)bind_peak=captured;++bind_checks;
        state.units[side][1].curse=0;captured=0;practice_field_bound_cards();assert(!captured);
        state.units[side][1].curse=2;state.units[side][1].visible=false;practice_field_bound_cards();assert(!captured);
        state.units[side][1].visible=true;state.control=TUTORIAL_OVERRUN;state.overrun_side=side^1;state.overrun_target=1;
        practice_field_bound_cards();assert(!captured);
    }
    memcpy(state.units,saved,sizeof(saved));
    printf("FIELD BIND GEOMETRY PASS cases=%u both_sides=1 faces_backs=1 postures=2 near_far_clip=1 unbound_hidden_overrun_empty=1 peak_bytes=%zu GPU=0\\n",bind_checks,bind_peak);
    for(unsigned view=0;view<5;++view) {
        state.camera.current=poses[view<3?1:view==3?4:2];
        memset(&practice_field_state,0,sizeof(practice_field_state));
        state.control=view==2||view==3?TUTORIAL_MOVE:TUTORIAL_SUMMON_SQUARE;
        state.selected_unit=1;state.origin_x=3;state.origin_z=4;
        state.units[0][1].curse=view==1?2:0;
        DUEL_PLAYER(0)->cursorX=2;DUEL_PLAYER(0)->cursorZ=state.control==TUTORIAL_MOVE?4:5;
        for(unsigned i=0;i<64;++i){++state.revision;practice_field_prepare();}
        char path''')
s=s.replace('pass<3','pass<4')
s=s.replace('practice_draw_world(pass);','if(pass==2)practice_field_draw();else practice_draw_world(pass==3?2:pass);')
s=s.replace('"%s/field-%u.bin"','"%s/range-%u.bin"').replace('puts("FIELD CAPTURE','puts("RANGE CAPTURE')
p=out/'range-capture.c';p.write_text(s)
hw=sdk/'kernel/arch/dreamcast/hardware/pvr';sw=math_sdk()/'addons/libsh4zam/upstream/source/sw'
cmd=['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-DSHZ_TLS_MODEL=SHZ_TLS_PTHREAD','-I'+str(sdk/'utils/pvr-chunk-render-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),'-isystem',str(sdk/'addons/include'),'-I'+str(native/'include'),'-I'+str(out/'generated'),str(p),str(out/'generated/data_tables.c'),*[str(hw/(x+'.c')) for x in ('pvr_chunk_model','pvr_chunk_route','pvr_chunk_render','pvr_chunk_cache','pvr_frustum','pvr_geometry','pvr_deform')],str(sw/'shz_xmtrx_sw.c'),str(sw/'shz_matrix_sw.c'),'-lm','-o',str(out/'range-capture')]
vendor=native.parent/'work/KOS-DotRDC-sh4der-review-20261111/addons/libsh4der/upstream'
cmd+=['-isystem',str(vendor.parent.parent/'include'),'-I'+str(vendor/'include'),'-I'+str(vendor/'sh4dow-dc/include'),str(native/'src/renderer/effects.c'),str(vendor/'src/sh4der_core.c'),str(vendor/'src/sh4der_blade.c'),str(vendor/'sh4dow-dc/src/sh4dow_dc.c')]
subprocess.run(cmd,check=True);subprocess.run([str(out/'range-capture'),str(out/'disc'),str(out)],check=True)
