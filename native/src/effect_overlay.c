/* Resident outer wrappers own every entry, context and lifetime token.
 * Effects run synchronously on the game thread. A token stays held through
 * every module call, resident service callback and suspension until retirement.
 * PVR receives copied vertices; it never holds module code/data pointers. */
#include <kos/overlay.h>
#include <kos/linker.h>
#include <arch/arch.h>
#include <arch/stack.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "effect_overlay.h"
#include "effect_module.h"
#include "dco_project.h"
typedef struct {
    ovl_slot_t *slot;
    ovl_token_t token;
    ovl_view_t view;
    effect_context_t context;
    bool loaded,active;
} effect_t;
static effect_t effects[2];
static bool initialized;
static const unsigned members[]={DCO_MEMBER_C400,DCO_MEMBER_C401};
static const char *paths[]={"/cd/C400.DCO","/cd/C401.DCO"};
static void fatal(unsigned index,const char *operation) {
    fprintf(stderr,"DOTR OVERLAY FAIL effect=%u operation=%s errno=%d\n",400+index,operation,errno);
    fflush(stderr);abort();
}
bool effect_overlays_init(void) {
    if(initialized)return true;
    for(unsigned i=0;i<2;++i) {
        const dco_project_member_t *m=&dco_project_members[members[i]];
        const ovl_slot_options_t *o=&dco_project_slots[m->slot];
        if((uintptr_t)o->base+o->bytes>(uintptr_t)end ||
           (uintptr_t)end>=_arch_mem_top-THD_KERNEL_STACK_SIZE) {
            errno=ENOMEM;fatal(i,"reservation");
        }
        if(ovl_slot_create(&dco_project_slots[m->slot],&effects[i].slot)<0) {
            int error=errno;
            for(unsigned j=0;j<i;++j) {
                if(ovl_slot_destroy(effects[j].slot)<0)fatal(j,"create unwind");
                effects[j].slot=NULL;
            }
            errno=error;return false;
        }
    }
    initialized=true;return true;
}
static int call(unsigned index,unsigned operation,unsigned argument) {
    effect_t *e=&effects[index];
    e->context.operation=operation;e->context.argument=argument;
    int result=e->view.entry(&e->context);
    if(result<0) {errno=ENOEXEC;fatal(index,"entry");}
    return result;
}
static void retire(unsigned index) {
    effect_t *e=&effects[index];
    if(!e->loaded)return;
    /* Only reachable after the last entry has returned into resident code. */
    if(ovl_release(e->slot,&e->token)<0)fatal(index,"release");
    if(ovl_unload(e->slot)<0)fatal(index,"unload");
    e->loaded=false;e->active=false;
    memset(&e->view,0,sizeof(e->view));
    memset(&e->context,0,sizeof(e->context));
    platform_event("OVERLAY_UNLOADED",400+index);
}
static void prepare(unsigned index) {
    effect_t *e=&effects[index];
    if(!initialized) {errno=EINVAL;fatal(index,"not initialized");}
    if(e->loaded)return;
    ovl_load_result_t result={0};
    const dco_project_member_t *m=&dco_project_members[members[index]];
    int rc=ovl_load(e->slot,paths[index],&m->expected,&result);
    if(rc<0 || !result.image_admitted || result.error || result.source_close_error) {
        fprintf(stderr,"DOTR OVERLAY LOAD ERROR admitted=%d error=%d close=%d\n",
                result.image_admitted,result.error,result.source_close_error);
        fatal(index,"load");
    }
    if(ovl_acquire(e->slot,&e->token,&e->view)<0)fatal(index,"acquire");
    e->loaded=true;
    e->context=(effect_context_t){.cookie=EFFECT_COOKIE,.abi=EFFECT_ABI,
        .event=platform_event};
    if(call(index,EFFECT_ID,0)!=(int)(400+index) || call(index,EFFECT_VISITS,0)!=0) {
        errno=ENOEXEC;fatal(index,"identity or BSS");
    }
    platform_event("OVERLAY_LOADED",400+index);
    if(effects[0].loaded && effects[1].loaded)platform_event("OVERLAY_OVERLAP",2);
}
static void start(unsigned index,unsigned seed) {
    effect_t *e=&effects[index];
    if(e->active)retire(index);
    prepare(index);
    call(index,EFFECT_INIT,seed);e->active=true;
}
static void tick(unsigned index,unsigned argument) {
    if(!effects[index].active)return;
    call(index,EFFECT_TICK,argument);
    if(!call(index,EFFECT_ACTIVE,0))retire(index);
}
static bool quad(unsigned index,unsigned number,void *out) {
    effect_t *e=&effects[index];
    if(!e->active || !out)return false;
    e->context.quad=out;
    bool result=call(index,EFFECT_QUAD,number)!=0;
    e->context.quad=NULL;
    return result;
}
void c400_init(unsigned seed) {start(0,seed);}
void c400_reset(void) {retire(0);}
bool c400_active(void) {return effects[0].active;}
void c400_tick(bool descending) {tick(0,descending);}
bool c400_quad(unsigned i,c400_quad_t *out) {return quad(0,i,out);}
void c401_init(unsigned seed) {start(1,seed);}
void c401_prepare(void) {prepare(1);}
void c401_reset(void) {retire(1);}
void c401_tick(void) {tick(1,0);}
bool c401_active(void) {return effects[1].active;}
bool c401_quad(unsigned i,c401_quad_t *out) {return quad(1,i,out);}
unsigned c401_flash_alpha(void) {return effects[1].active?call(1,EFFECT_FLASH,0):0;}
float c401_light_intensity(void) {
    if(!effects[1].active)return 0;
    call(1,EFFECT_LIGHT,0);return effects[1].context.light;
}
int effect_overlays_selftest(void) {
#define CHECK(x) do {if(!(x)) {printf("DOTR OVERLAY LIFETIME FAIL line=%d: %s\n",__LINE__,#x);return 1;}}while(0)
    for(unsigned pass=0;pass<2;++pass) {
        c400_init(1);c401_prepare();
        CHECK(effects[1].loaded&&!c401_active());
        c401_tick();CHECK(call(1,EFFECT_VISITS,0)==0);
        c401_quad_t pending;CHECK(!c401_quad(0,&pending)&&!c401_flash_alpha());
        c401_init(401);CHECK(call(1,EFFECT_VISITS,0)==1);
        CHECK(effects[0].view.base!=effects[1].view.base);
        for(unsigned i=0;i<2;++i) {
            CHECK(ovl_unload(effects[i].slot)==-1 && errno==EBUSY);
            CHECK(ovl_slot_destroy(effects[i].slot)==-1 && errno==EBUSY);
        }
        for(unsigned f=1;f<=32;++f) {c400_tick(true);c401_tick();}
        CHECK(c400_active() && c401_active());
        c401_quad_t q;CHECK(c401_quad(0,&q));
        CHECK(c401_flash_alpha()==255);
        CHECK(ovl_unload(effects[1].slot)==-1 && errno==EBUSY);
        for(unsigned f=33;f<=113;++f)c401_tick();
        CHECK(!c401_active());
        for(unsigned f=33;f<=160;++f)c400_tick(true);
        CHECK(!c400_active());
        ovl_token_t token={0};ovl_view_t view;
        for(unsigned i=0;i<2;++i)CHECK(ovl_acquire(effects[i].slot,&token,&view)==-1 && errno==ENOENT);
        c401_prepare();c401_reset();
        CHECK(!effects[1].loaded&&!c401_active());
        /* Simulate an early campaign exit with both still active. */
        c400_init(1);c401_init(401);campaign_scene_shutdown();
        CHECK(!c400_active() && !c401_active());
        for(unsigned i=0;i<2;++i)CHECK(ovl_acquire(effects[i].slot,&token,&view)==-1 && errno==ENOENT);
    }
    puts("DOTR OVERLAY LIFETIME PASS: prepared inactive module, guarded lifetime, independent retirement, early exit and reload/BSS");
    return 0;
#undef CHECK
}
