"""Exercise production wrapper ownership with a synchronous loader double.
This checks preparation/activation and token lifetimes, not DCo relocation.
"""
from pathlib import Path
import subprocess,sys
native=Path(__file__).resolve().parents[1];out=Path(sys.argv[1]).resolve()
source=(native/'src/effect_overlay.c').read_text()
source='\n'.join(l for l in source.splitlines() if not l.startswith('#include <kos/') and not l.startswith('#include <arch/') and l!='#include "dco_project.h"')
prefix=r'''
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include "effect_module.h"
#define DCO_MEMBER_C400 0
#define DCO_MEMBER_C401 1
#define THD_KERNEL_STACK_SIZE 1024
static char arena[32768];
#define end (arena+24576)
#define _arch_mem_top ((uintptr_t)(arena+32768))
typedef struct {unsigned member;} ovl_token_t;
typedef struct {void *base;int (*entry)(void *);} ovl_view_t;
typedef struct {unsigned id,visits,ticks;bool loaded,held,running;} ovl_slot_t;
typedef struct {void *base;unsigned bytes;} ovl_slot_options_t;
typedef struct {unsigned slot,expected;} dco_project_member_t;
typedef struct {int image_admitted,error,source_close_error;} ovl_load_result_t;
static const ovl_slot_options_t dco_project_slots[]={{arena,16384},{arena+16384,8192}};
static const dco_project_member_t dco_project_members[]={{0,400},{1,401}};
static ovl_slot_t slots[2];static unsigned loads[2];
static int member(unsigned i,void *p) {
 effect_context_t *c=p;ovl_slot_t *s=slots+i;
 switch(c->operation) {
 case EFFECT_ID:return 400+i;
 case EFFECT_VISITS:return s->visits;
 case EFFECT_INIT:++s->visits;s->ticks=0;s->running=true;return 0;
 case EFFECT_TICK:++s->ticks;if(s->ticks==200)s->running=false;return 0;
 case EFFECT_ACTIVE:return s->running;
 case EFFECT_QUAD:return s->running;
 case EFFECT_FLASH:return s->running?128:0;
 case EFFECT_LIGHT:c->light=s->running?1:0;return 0;
 default:assert(0);return -1;
 }
}
static int entry0(void *p){return member(0,p);}
static int entry1(void *p){return member(1,p);}
static int ovl_slot_create(const ovl_slot_options_t *o,ovl_slot_t **s){unsigned i=o-dco_project_slots;slots[i].id=i;*s=slots+i;return 0;}
static int ovl_slot_destroy(ovl_slot_t *s){if(s->held){errno=EBUSY;return -1;}return 0;}
static int ovl_load(ovl_slot_t *s,const char *p,const unsigned *e,ovl_load_result_t *r){(void)p;assert(!s->loaded&&*e==400+s->id);++loads[s->id];s->loaded=true;s->running=false;s->visits=s->ticks=0;r->image_admitted=1;return 0;}
static int ovl_acquire(ovl_slot_t *s,ovl_token_t *t,ovl_view_t *v){if(!s->loaded){errno=ENOENT;return -1;}assert(!s->held);s->held=true;t->member=s->id;*v=(ovl_view_t){dco_project_slots[s->id].base,s->id?entry1:entry0};return 0;}
static int ovl_release(ovl_slot_t *s,ovl_token_t *t){assert(s->held&&t->member==s->id);s->held=false;return 0;}
static int ovl_unload(ovl_slot_t *s){if(s->held){errno=EBUSY;return -1;}s->loaded=false;return 0;}
void platform_event(const char *name,int value){(void)name;(void)value;}
'''
suffix=r'''
void campaign_scene_shutdown(void){c400_reset();c401_reset();}
int main(void) {
 assert(effect_overlays_init());
 for(unsigned repeat=0;repeat<3;++repeat) {
  c400_init(1);c401_prepare();unsigned reads=loads[1];
  assert(!c401_active()&&effects[1].loaded&&slots[1].held);
  c401_prepare();c401_tick();assert(loads[1]==reads&&!slots[1].ticks&&!slots[1].visits);
  c401_quad_t q;assert(!c401_quad(0,&q)&&!c401_flash_alpha()&&c401_light_intensity()==0);
  assert(ovl_unload(effects[1].slot)==-1&&errno==EBUSY);
  c401_init(401);assert(loads[1]==reads&&slots[1].visits==1&&c401_active());
  c401_tick();assert(slots[1].ticks==1);
  campaign_scene_shutdown();assert(!slots[0].loaded&&!slots[1].loaded&&!slots[0].held&&!slots[1].held);
  c401_prepare();c401_reset();assert(!slots[1].loaded&&!slots[1].held);
 }
 puts("OVERLAY PREPARE HOST PASS inactive_prepare=1 no_reveal_read=1 token_held=1 early_exit=1 repeat_reload=1 loader_double=1");
}
'''
p=out/'effect-overlay-lifecycle.c';p.write_text(prefix+source+suffix)
subprocess.run(['cc','-std=gnu17','-Wall','-Wextra','-Werror','-g','-fsanitize=address,undefined','-I'+str(native/'include'),'-I'+str(out/'generated'),str(p),'-o',str(out/'effect-overlay-lifecycle')],check=True)
subprocess.run([str(out/'effect-overlay-lifecycle')],check=True)
