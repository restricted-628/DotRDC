"""Execute production residency decisions through the opening/reveal boundary."""
from pathlib import Path
import re,subprocess,sys
native=Path(__file__).resolve().parents[1];out=Path(sys.argv[1]).resolve()
s=(native/'src/renderer.c').read_text();start=s.index('static bool renderer_assets_prepare(');end=s.index('\n#include "renderer/card_projection_video.inc"',start)
function=s[start:end]
code=r'''
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#define DOTR_CAMPAIGN 11
#define DOTR_DUEL 1
#define DIALOGUE_WAIT 0
#define CAMPAIGN_FLOW_RESULT 13
#define TITLE_TILE_COUNT 1
#define GAME_TEXTURE_COUNT 1
#define OPENING_TEXTURE_COUNT 1
#define PVR_RENDER_ID_INVALID 0
#define PVR_RENDER_STAGE_COMPLETE 2
typedef unsigned pvr_render_stage_t;
static struct {unsigned id;} last_render={1};
static bool practice_resident,map_resident,map_brest_resident,title_resident,opening_resident,campaign_resident,dialogue_resident,dialogue_ui_palette_resident,dialogue_cards_resident,dialogue_kaiba_resident,dialogue_font_only;
static unsigned settled_frames,loads,dialogue_loads,practice_rendered_lesson;
static char title_ornament_surfaces[2];
static void pvr_txr_surface_release(void *s){(void)s;}
static char surfaces[1],texture_reservation,opening_surfaces[1],opening_reservation,title_headers[1],menu_header,opening_headers[1],dialogue_ui_palette[256];
static struct {bool active;unsigned lesson;} practice;
static struct {bool active;unsigned faction;struct {unsigned scene,phase;} flow;} map;
static struct {bool complete;} opening;
static struct {unsigned phase;} dialogue;
#define practice_state() (&practice)
#define campaign_map_state() (&map)
#define opening_state() (&opening)
#define dialogue_state() (&dialogue)
static bool dialogue_wants_cards(void){return false;}
static bool dialogue_wants_kaiba(void){return false;}
static int pvr_render_ticket_wait(void *ticket,unsigned stage,unsigned timeout){(void)ticket;(void)stage;(void)timeout;return 0;}
static int pvr_render_ticket_get_stage(void *ticket,unsigned *stage){(void)ticket;*stage=2;return 0;}
static void renderer_stats(const char *s){(void)s;}
static void release_surfaces(const char *name,void *s,unsigned n,void *r){(void)name;(void)s;(void)n;(void)r;}
static int pvr_set_pal_entries(unsigned start,void *palette,unsigned n){(void)palette;assert(start==768&&n==256);return 0;}
#define LIFE(name,flag) static bool name##_init(void){flag=true;++loads;return true;} static void name##_release(void){flag=false;}
LIFE(dialogue_cards,dialogue_cards_resident)
LIFE(dialogue_kaiba,dialogue_kaiba_resident)
LIFE(campaign_renderer,campaign_resident)
LIFE(map_renderer,map_resident)
LIFE(practice_renderer,practice_resident)
static void map_brest_release(void){map_brest_resident=false;}
static bool dialogue_renderer_init(bool font_only){dialogue_font_only=font_only;dialogue_resident=true;++loads;++dialogue_loads;return true;}
static void dialogue_renderer_release(void){dialogue_resident=false;dialogue_ui_palette_resident=false;}
static bool title_assets_load(void){title_resident=true;++loads;return true;}
static bool opening_renderer_init(void){opening_resident=true;++loads;return true;}
'''
code+=function+r'''
int main(void) {
 assert(renderer_assets_prepare(DOTR_CAMPAIGN));
 assert(opening_resident&&campaign_resident&&dialogue_resident&&!dialogue_ui_palette_resident&&dialogue_loads==1);
 unsigned entry_loads=loads;
 for(unsigned i=0;i<100;++i)assert(renderer_assets_prepare(DOTR_CAMPAIGN));
 opening.complete=true;
 for(unsigned i=0;i<500;++i)assert(renderer_assets_prepare(DOTR_CAMPAIGN));
 assert(!opening_resident&&dialogue_resident&&loads==entry_loads&&!dialogue_ui_palette_resident);
 dialogue.phase=1;assert(renderer_assets_prepare(DOTR_CAMPAIGN));
 assert(dialogue_ui_palette_resident&&loads==entry_loads);
 practice.active=true;assert(renderer_assets_prepare(DOTR_DUEL));
 assert(!dialogue_resident&&!campaign_resident&&practice_resident);
 map.active=true;map.flow.phase=CAMPAIGN_FLOW_RESULT;map.flow.scene=303;
 assert(renderer_assets_prepare(DOTR_CAMPAIGN));
 assert(map_resident&&dialogue_resident&&dialogue_font_only&&!dialogue_ui_palette_resident);
 assert(!practice_resident);
 map.flow.phase=0;map.flow.scene=103;assert(renderer_assets_prepare(DOTR_CAMPAIGN));
 assert(map_resident&&!dialogue_resident);
 puts("CAMPAIGN RESIDENCY HOST PASS opening dialogue, duel release and font-only map results");
}
'''
p=out/'campaign-residency.c';p.write_text(code)
subprocess.run(['cc','-std=gnu17','-Wall','-Wextra','-Werror','-g','-fsanitize=address,undefined',str(p),'-o',str(out/'campaign-residency')],check=True)
subprocess.run([str(out/'campaign-residency')],check=True)
