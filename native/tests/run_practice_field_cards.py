#!/usr/bin/env python3
"""Field-card residency against the fork implementation, with DMA/fence mocks."""
from math_provider import host_math_flags
from pathlib import Path
import subprocess,sys
sdk,out=(Path(x).resolve() for x in sys.argv[1:]);native=Path(__file__).resolve().parents[1]
s=(native/'tests/practice_picture_test.c').read_text().split('int main(void) {')[0]
s=s.replace('#include "tutorial_assets.h"','#include "field_card_assets.h"')
s=s.replace('5*18432','10*65536').replace('18432','65536').replace('slot<5','slot<10').replace('s->width==256','s->width==128').replace('w==256&&h==256','w==128&&h==256')
s=s.replace('#include "../src/renderer/practice_picture.inc"','''bool tutorial_has_model(unsigned card) { return card<683; }
static void texture_header(pvr_poly_hdr_t *h,int list,void *vram,int format,int w,int height) {
 (void)format;assert((list==PVR_LIST_PT_POLY||list==PVR_LIST_TR_POLY)&&w==128&&height==256);memset(h,0,sizeof(*h));memcpy(h,&vram,sizeof(vram));
}
#include "'''+str(native/'src/renderer/practice_field_cards.inc')+'"')
s=s.replace('TUTORIAL_PICTURE_COUNT','FIELD_CARD_COUNT').replace('tutorial_pictures','field_cards').replace('practice_picture_header(i)','&practice_field_card_headers[practice_picture_handles[i].slot]')
s=s.replace('practice_pictures','practice_field_cards').replace('practice_picture','practice_field_card')
s=s.replace('static unsigned allocations,frees,waits,uploads;',
 '''static unsigned allocations,frees,waits,uploads,current_bytes,peak_bytes;static bool alloc_fails;''')
s=s.replace('assert(bytes==10*65536);++allocations;',
 '''assert(retired&&!current_bytes&&bytes>=65536&&bytes<=10*65536&&bytes%65536==0);
 if(alloc_fails){errno=ENOMEM;return NULL;}current_bytes=bytes;if(bytes>peak_bytes)peak_bytes=bytes;++allocations;''')
s=s.replace('++frees;}', 'assert(current_bytes);current_bytes=0;++frees;}')
s=s.replace('static void validate(void) {', '''static void validate(void) {
 if(!practice_field_card_capacity){for(unsigned i=0;i<FIELD_CARD_COUNT;++i)assert(!practice_field_card_live[i]);assert(!current_bytes);return;}
 assert(current_bytes==practice_field_card_capacity*65536);''')
s+=r'''
int main(void) {
 assert(practice_field_cards_init());
 assert(!allocations&&practice_field_cards_prepare(NULL));validate();practice_field_cards_release();
 assert(practice_field_cards_init());
 state.units[0][1]=(tutorial_unit_t){.active=true,.visible=true,.flags=4,.card=field_cards[0].card};
 state.units[0][1].flags=0;
 assert(practice_field_cards_prepare(NULL));assert(practice_field_card_capacity==1&&current_bytes==65536);submit();
 unsigned reveal_uploads=uploads,reveal_waits=waits;
 state.units[0][1].flags=4;assert(practice_field_cards_prepare(NULL));
 assert(uploads==reveal_uploads&&waits==reveal_waits);
 state.units[0][2]=(tutorial_unit_t){.active=true,.visible=true,.flags=4,.card=field_cards[1].card};
 wait_fails=true;assert(!practice_field_cards_prepare(NULL));assert(practice_field_card_capacity==1);validate();wait_fails=false;
 alloc_fails=true;assert(!practice_field_cards_prepare(NULL));assert(!practice_field_card_capacity);validate();alloc_fails=false;
 assert(practice_field_cards_prepare(NULL));assert(practice_field_card_capacity==2);submit();
 unsigned upload_start=uploads;
 state.units[0][0]=(tutorial_unit_t){.active=true,.visible=true,.flags=4,.card=999};
 for(unsigned i=0;i<10;++i)state.units[i/5][1+i%5]=(tutorial_unit_t){.active=true,.visible=true,.flags=4,.card=field_cards[i].card};
 state.units[0][2].card=field_cards[0].card;
 assert(practice_field_cards_prepare(NULL));validate();assert(uploads==upload_start+9);submit();
 unsigned old_waits=waits;assert(practice_field_cards_prepare(NULL));assert(waits==old_waits&&uploads==upload_start+9);validate();
 state.units[0][2].card=field_cards[12].card;wait_fails=true;
 assert(!practice_field_cards_prepare(NULL));assert(uploads==upload_start+9);validate();wait_fails=false;
 assert(practice_field_cards_prepare(NULL));validate();submit();
 for(unsigned i=0;i<FIELD_CARD_COUNT;++i) {
  state.units[0][1].card=field_cards[i].card;assert(practice_field_cards_prepare(NULL));submit();
 }
 state.units[0][2].flags=0;state.units[0][3].visible=false;
 assert(practice_field_cards_prepare(NULL));validate();submit();
 unsigned missing=0;for(;missing<FIELD_CARD_COUNT;++missing) {
  bool ready=false;for(unsigned j=0;j<10;++j)ready|=practice_field_card_slots[j].state==PVR_TXR_RESIDENCY_READY&&practice_field_card_slots[j].identifier==missing;
  if(!ready)break;
 }
 assert(missing<FIELD_CARD_COUNT);state.units[0][1].card=field_cards[missing].card;
 load_fails=true;assert(!practice_field_cards_prepare(NULL));validate();load_fails=false;
 assert(practice_field_cards_prepare(NULL));submit();
 assert(pvr_render_ticket_wait(&last_render,PVR_RENDER_STAGE_COMPLETE,5000)==0);
 practice_field_cards_release();assert(allocations==frees&&!current_bytes&&peak_bytes==655360);
 memset(state.units,0,sizeof(state.units));
 assert(practice_field_cards_init());
 unsigned warm[5]={field_cards[0].card,field_cards[1].card,field_cards[0].card,CARD_NONE,CARD_NONE};
 upload_start=uploads;
 assert(practice_field_cards_prepare(warm));validate();assert(uploads==upload_start+2);submit();
 assert(practice_field_cards_prepare(NULL));validate();submit();
 state.units[0][1]=(tutorial_unit_t){.active=true,.visible=true,.card=warm[0]};
 assert(practice_field_cards_prepare(NULL));validate();assert(uploads==upload_start+2);
 practice_field_cards_release();assert(allocations==frees&&!current_bytes);
 puts("FIELD CARD CACHE PASS lazy0=1 grow1_2_9_10=1 no_overlapping_pools=1 allocation_failure_retry=1 concealed_reveal_resident=1 leaders_excluded=1 duplicates=1 full10=1 fence_failure=1 LRU=1 failed_upload_retry=1 retired_release=1 GPU=0");
}
'''
s=s.replace('655360','(10u*FIELD_CARD_BYTES)').replace('65536','FIELD_CARD_BYTES')
s=s.replace('s->width==128&&s->height==256','s->width==FIELD_CARD_WIDTH&&s->height==FIELD_CARD_HEIGHT')
s=s.replace('w==128&&height==256','w==FIELD_CARD_WIDTH&&height==FIELD_CARD_HEIGHT')
s=s.replace('#include "field_card_assets.h"','#include "field_card_assets.h"\n#define FIELD_CARD_BYTES (2u*FIELD_CARD_WIDTH*FIELD_CARD_HEIGHT)')
p=out/'field-card-cache-test.c';p.write_text(s)
hw=sdk/'kernel/arch/dreamcast/hardware/pvr'
cmd=['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-I'+str(sdk/'utils/pvr-residency-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),'-I'+str(native/'include'),'-I'+str(out/'generated'),str(p),*[str(hw/(x+'.c')) for x in ('pvr_mem_reservation','pvr_texture_layout','pvr_texture_reservation','pvr_texture_residency')],'-o',str(out/'field-card-cache-test')]
subprocess.run(cmd,check=True);subprocess.run([str(out/'field-card-cache-test')],check=True)
