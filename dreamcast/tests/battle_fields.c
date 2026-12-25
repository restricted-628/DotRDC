/* Actual MODEL.AFS, directory, SHA, Compact caches and material compiler.
 * Simulate only storage completion, allocation, and hardware endpoints. */
#include "battle_fields.h"
#include "dreamcast/practice_model_groups.h"
#include "dreamcast/data_afs.h"
#include "dreamcast/file_disc.h"
#include "vram_read.h"
#ifdef DOTR_SCENE_BANKS
#undef DOTR_SHARED_PACKET_HELPERS
#define dotr_ready_texture_verify verify_mapped
#include "ready_texture_read.h"
#undef dotr_ready_texture_verify
#endif
#include "sha256.h"
#include <kos/regfield.h>
#include <errno.h>
#include <string.h>

extern const unsigned char samples[];
extern const unsigned char arena_pack[];
static volatile unsigned checks, errors, first, stage, draws, strips;
static volatile int status;
#define CHECK(x) do { ++checks; if(!(x)) { if(!errors) first=__LINE__; ++errors; } } while(0)
static _Alignas(32) unsigned char pool[6*1024*1024];
static unsigned cursor, live, vram, allocated, pending, colors, hold, outstanding;
static dotr_file_exact_complete_t callback;
static void *context;
extern int battleLoadedStage;
static dotr_battle_field_view_t view;
static const void *publisher;
static unsigned clips,bindings;
int dotr_szmodel_publish_battle(const void *owner,unsigned selected,
                                const dotr_battle_slot_t slots[DOTR_BATTLE_COUNT]) {
    CHECK(!publisher && owner && selected==stage);
    for(unsigned i=0;i<DOTR_BATTLE_COUNT;++i) {
        const dotr_battle_slot_t *s=slots+i;
        CHECK(s->number==view.numbers[i]);
        if(!view.slots[i]) {
            CHECK(s->number==999 && !s->nodes && !s->root && !s->frames);
            continue;
        }
        const dotr_practice_model_asset_t *a=view.slots[i]->asset;
        CHECK(s->root==a->root && s->nodes==a->node_count && s->frames==a->motion[0].frames);
        CHECK(s->root->radius>0 && s->nodes>0);
        ++bindings;
        clips+=!!s->frames;
    }
    publisher=owner;
    return 0;
}
int dotr_szmodel_retire_battle(const void *owner) {
    CHECK(publisher && publisher==owner && allocated && !outstanding);
    publisher=NULL;
    return 0;
}
static const void *map_owner;
static int stale;
static unsigned field_set;
int dotr_szmodel_event_reserve(const void *owner, unsigned set) {
    CHECK(owner && !map_owner && !publisher);
    CHECK(set==0 || set==2);
    field_set=set;
    map_owner=owner;
    return 0;
}
int dotr_szmodel_map_publish(const void *owner,const dotr_battle_slot_t slots[DOTR_MAP_COUNT]) {
    CHECK(map_owner==owner && !publisher && !outstanding && !callback);
    for(unsigned i=0;i<(field_set?DOTR_MAP_COUNT:DOTR_LATE_STONE_COUNT);++i) {
        CHECK(slots[i].number==field_set*100+i && slots[i].root && slots[i].root->radius>0);
        CHECK(slots[i].frames==(field_set?(i==6?301:i==7?601:0):(i==3?501:i==4?100:0)));
    }
    publisher=owner;
    return 0;
}
int dotr_szmodel_map_retire(const void *owner) {
    CHECK(owner==map_owner && !outstanding && !callback);
    map_owner=publisher=NULL;
    return 0;
}
int16_t SzModel_GetModelNo(int slot) {
    if(map_owner) return field_set*100+slot-DOTR_MAP_FIRST+(slot==stale);
    return view.numbers[slot-7];
}
#include "battle_sea.inc"
#include "battle_occupancy.inc"
int dotr_scene_capture_battle(dotr_scene_model_frame_t *frame,const dotr_scene_models_t *models) {
    for(unsigned i=0;i<13;++i) CHECK(models->slots[i+7]==view.slots[i]);
    if(models->special) return sea_stage(frame,models);
    return 0;
}

void *__wrap_aligned_alloc(size_t align, size_t n) {
    unsigned end = cursor + ((n+31)&~31u);
    CHECK(align && align<=32 && end<=sizeof pool);
    if(end>sizeof pool) return NULL;
    void *p=pool+cursor;
    cursor=end;
    ++live;
    return p;
}
void *__wrap_malloc(size_t n) { return __wrap_aligned_alloc(32,n); }
void *__wrap_calloc(size_t n,size_t m) {
    void *p=__wrap_malloc(n*m);
    return p ? memset(p,0,n*m) : NULL;
}
void __wrap_free(void *p) {
    if(!p) return;
    CHECK(live && (unsigned char *)p>=pool && (unsigned char *)p<pool+cursor);
    if(!--live) cursor=0;
}
int hardware_sys_mode(int *region) { return HW_TYPE_RETAIL; }
pvr_ptr_t pvr_mem_malloc(size_t bytes) {
    pvr_ptr_t p=(pvr_ptr_t)(0xa4100000u+vram);
    vram+=bytes;
    ++allocated;
    CHECK(vram<=(map_owner && !field_set ? 1114112 : 950272));
    return p;
}
void pvr_mem_free(pvr_ptr_t p) {
    CHECK(allocated && !outstanding);
    if(!--allocated) vram=0;
}
int pvr_set_pal_entries(uint32_t first_bank,const uint32_t *words,size_t n) {
    CHECK(first_bank==256*(2+colors) && words && n==256);
    ++colors;
    return 0;
}
static int verify(const void *p,size_t n,const uint8_t *want) {
    dotr_ram_sha256_t h;
    uint8_t actual[32];
    dotr_ram_sha256_init(&h);
    dotr_ram_sha256_update(&h,p,n);
    dotr_ram_sha256_final(&h,actual);
    return !memcmp(actual,want,32);
}
int dotr_disc_read_prefix(const char *path,unsigned bytes,void *p,unsigned n) {
    CHECK(!strcmp(path,"DATA/MODEL.AFS") && bytes==TEST_MODEL_BYTES);
    memcpy(p,samples,n);
    return 1;
}
int dotr_file_read_exact_sectors(const char *path,unsigned size,unsigned off,void *dst,
        unsigned bytes,dotr_file_exact_complete_t cb,void *ctx,uint32_t *ticket) {
    bool pack=!strcmp(path,"UI/BATPAL.PVR");
    CHECK(!callback && !outstanding && (pack ? size==110592 : !strcmp(path,"DATA/MODEL.AFS") && size==TEST_MODEL_BYTES));
    CHECK(bytes && !(((uintptr_t)dst & 31) | ((off | bytes) & 2047)) && off+bytes<=size);
    memcpy(dst,(pack?arena_pack:samples)+off,bytes);
    callback=cb; context=ctx; pending=bytes; *ticket=1;
    return 0;
}
int dotr_file_cancel_exact(uint32_t ticket) {
    CHECK(ticket==1 && callback);
    pending=0;
    return 0;
}
#ifdef DOTR_SCENE_BANKS
static const unsigned char *source;
static uintptr_t device;
static size_t transfer;
static volatile unsigned reads, bands;
int dotr_ready_texture_verify(const volatile uint32_t *src,size_t n,const dotr_model_extent_t *e) {
    size_t delta=(uintptr_t)src-device;
    CHECK(delta+n<=transfer && n<=32768 && !outstanding);
    ++bands;
    return verify_mapped((const volatile uint32_t *)(source+delta),n,e);
}
#endif
int dotr_vram_read_range_begin(dotr_vram_read_t *r,const char *path,size_t size,size_t off,
                               void *dst,size_t bytes,size_t capacity) {
    bool pack=!strcmp(path,"/cd/UI/BATPAL.PVR");
    CHECK(!callback && !outstanding && (pack ? size==110592 : !strcmp(path,"/cd/DATA/MODEL.AFS") && size==TEST_MODEL_BYTES));
    CHECK(bytes<=capacity && off+bytes<=size && !((uintptr_t)dst&31u));
#ifdef DOTR_SCENE_BANKS
    CHECK(bytes==capacity);
    ++reads;
    source=(pack?arena_pack:samples)+off;
    device=(uintptr_t)dst;
    transfer=bytes;
#else
    CHECK(bytes<=32768);
#endif
    *r=(dotr_vram_read_t){.request=dst,.destination=(void *)((pack?arena_pack:samples)+off),.bytes=bytes};
    ++outstanding;
    return 0;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { r->cancelled=1; }
int dotr_vram_read_poll(dotr_vram_read_t *r,dotr_vram_verify_t v) {
    CHECK(r->request && !v && outstanding==1);
    if(hold) return -EAGAIN;
    int rc=r->cancelled ? -ECANCELED : 0;
    *r=(dotr_vram_read_t){0};
    --outstanding;
    return rc;
}
__attribute__((noinline)) void field_result(void) { __asm__ volatile("nop"); }
static const dotr_scene_models_t *active_map;
static volatile unsigned map_placements, map_strips;
static unsigned map_bytes[3], map_peak[3];
/* Probe the textured layers separately: the black bed in 41 must not
 * count as water. Check inside viewport edges as well as the center. */
static float water_edge(const pvr_vertex_t *a,const pvr_vertex_t *b,float x,float y) {
    return (b->x-a->x)*(y-a->y)-(b->y-a->y)*(x-a->x);
}

static bool water_covers(const pvr_vertex_t *p,unsigned count,float x,float y) {
    unsigned run=0;
    for(unsigned i=0;i<count;++i) {
        if(p[i].flags!=PVR_CMD_VERTEX && p[i].flags!=PVR_CMD_VERTEX_EOL) {
            run=0;
            continue;
        }
        if(++run>=3) {
            const pvr_vertex_t *a=p+i-2,*b=a+1,*c=b+1;
            float ab=water_edge(a,b,x,y),bc=water_edge(b,c,x,y),ca=water_edge(c,a,x,y);
            if(water_edge(a,b,c->x,c->y)!=0 &&
               ((ab>=0 && bc>=0 && ca>=0) || (ab<=0 && bc<=0 && ca<=0))) return true;
        }
        if(p[i].flags==PVR_CMD_VERTEX_EOL) run=0;
    }
    return false;
}

static void check_map_water(const dotr_practice_model_draw_t *model) {
    const pvr_chunk_model_cache_t *mesh=model->mesh.cache;
    CHECK(model->mesh.projected_count<=256);
    if(model->mesh.projected_count>256) return;
    /* Authored 96-up/96-back view with controlled camera and drift.
     * Use the bound map strips, not the Sea arena's reflection mask. */
    dotr_model_view_t v={.width=640,.height=448,.near_depth=1,.far_depth=512};
    retained_model_work_t work={.vertices=projected,.accepted=accepted,.vertex_capacity=256};
    for(int pose=-1;pose<=1;++pose) {
        for(unsigned i=0;i<mesh->vertex_count;++i) {
            const pvr_vertex_t *p=mesh->vertices+i;
            float x=p->x-96*pose,y=p->y-96,z=p->z-96-80*pose;
            float w=-(y+z)*.70710678f;
            unsigned id=mesh->source_indices[i];
            projected[id]=(dotr_model_vertex_t){.screen={320*w+410*x,224*w+410*(z-y)*.70710678f,w}};
            accepted[id]=true;
        }
        dotr_scene_model_frame_t frame={.opaque={low_op,sizeof low_op,0},
            .cutout={low_pt,sizeof low_pt,0},.ordered={packets,sizeof packets,0}};
        CHECK(!dotr_surface_packets(&v,model,&work,&frame,false,0,NULL,0,NULL));
        CHECK(frame.ordered.bytes && !!frame.opaque.bytes==(model->asset->slot==41));
        for(int y=24;y<=456;y+=72)
            for(int x=8;x<=632;x+=78)
                CHECK(water_covers(packets,frame.ordered.bytes/32,x,y));
    }
}

void check_map_placement(unsigned slot) {
    const dotr_practice_model_draw_t *d = slot<84 ? active_map->slots[slot] : NULL;
    CHECK(d && d->asset->slot==slot);
    /* Every authored frame starts with the six terrain models at 34..39.
     * Count repeated placements, not just the unique catalogue. The material
     * counts are checked against actual packet emission by check_arena_policy. */
    if(slot==34) memset(map_bytes,0,sizeof map_bytes);
    const unsigned counts[]={d->opaque_packets,d->cutout_packets,d->blend_packets};
    for(unsigned i=0;i<3;++i) {
        map_bytes[i]+=32u*counts[i];
        if(map_bytes[i]>map_peak[i]) map_peak[i]=map_bytes[i];
    }
    ++map_placements;
}

static void check_map(dotr_battle_fields_t *owner) {
    dotr_scene_models_t scene={0};
    uint32_t loans[4]={0};
    CHECK(dotr_map_fields_begin(owner,4,7,verify)==-EINVAL);
    CHECK(!dotr_map_fields_begin(owner,2,7,verify));
    CHECK(dotr_battle_fields_poll(owner,7)==-EAGAIN && outstanding);
    hold=1;
    CHECK(dotr_battle_fields_close(owner)==-EAGAIN && map_owner && !publisher);
    hold=0;
    CHECK(!dotr_battle_fields_close(owner) && !map_owner && !allocated && !live);
    CHECK(!dotr_campaign_fields_begin(owner,0,2,7,verify));
    for(unsigned i=0;i<3000;++i) {
        status=dotr_battle_fields_poll(owner,7);
        if(callback) {
            dotr_file_exact_complete_t cb=callback;
            callback=NULL;
            cb(context,1,pending);
        }
        if(status!=-EAGAIN) break;
    }
    CHECK(!status && vram==1114112 && allocated==11);
    if(status) return;
    CHECK(!dotr_battle_fields_publish(owner,7));
    CHECK(!dotr_map_fields_acquire(owner,7,loans,&scene));
    for(int i=34;i<74;++i) CHECK((scene.slots[i]!=NULL)==(i<44));
    colors=0;
    CHECK(!dotr_battle_fields_activate(owner,loans[0]) && colors==1);
    CHECK(dotr_battle_fields_close(owner)==-EAGAIN);
    CHECK(!dotr_battle_fields_release(owner,loans[0]));
    loans[0]=0;
    CHECK(!dotr_battle_fields_close(owner) && !map_owner && !allocated && !live);
    CHECK(!dotr_map_fields_begin(owner,2,7,verify));
    CHECK(dotr_map_fields_acquire(owner,7,loans,&scene)==-EAGAIN);
    for(unsigned i=0;i<3000;++i) {
        status=dotr_battle_fields_poll(owner,7);
        if(callback) {
            dotr_file_exact_complete_t cb=callback;
            callback=NULL;
            cb(context,1,pending);
        }
        if(status!=-EAGAIN) break;
    }
    CHECK(!status);
    if(status) return;
    CHECK(vram==915456 && allocated==28);
    CHECK(dotr_battle_fields_acquire(owner,7,&view)==-EINVAL);
    CHECK(dotr_map_fields_acquire(owner,7,loans,&scene)==-ESTALE);
    CHECK(!dotr_battle_fields_publish(owner,7) && publisher);
    stale=65;
    CHECK(dotr_map_fields_acquire(owner,7,loans,&scene)==-ESTALE && !loans[0]);
    stale=0;
    for(unsigned i=0;i<3;++i)
        CHECK(!dotr_map_fields_acquire(owner,7,loans+i,&scene) && loans[i]);
    CHECK(dotr_map_fields_acquire(owner,7,loans+3,&scene)==-ENOSPC);
    for(unsigned i=0;i<84;++i) {
        const dotr_practice_model_draw_t *d=scene.slots[i];
        if(i<34 || i>65) { CHECK(!d); continue; }
        CHECK(d && d->asset->slot==i && d->materials && d->mesh.cache->strip_count);
        if(d) {
            map_strips+=d->mesh.cache->strip_count;
            check_arena_policy(d);
            if(i==40 || i==41) check_map_water(d);
        }
    }
    extern int map_control(void);
    active_map=&scene;
    CHECK(!map_control() && map_placements>=180*33);
    CHECK(map_peak[0]<=DOTR_MAP_OPAQUE_BYTES && map_peak[1]<=DOTR_MAP_CUTOUT_BYTES &&
          map_peak[2]<=DOTR_MAP_ORDERED_BYTES);
    active_map=NULL;
    colors=0;
    CHECK(!dotr_battle_fields_activate(owner,loans[0]) && colors==1);
    for(unsigned i=0;i<3;++i) {
        CHECK(dotr_battle_fields_close(owner)==-EAGAIN && map_owner && publisher);
        CHECK(!dotr_battle_fields_release(owner,loans[i]));
        CHECK(dotr_battle_fields_release(owner,loans[i])==-ESTALE);
    }
    CHECK(!dotr_battle_fields_close(owner) && !map_owner && !allocated && !live);
}
int main(void) {
    dotr_battle_fields_t owner={0};
    dotr_battle_field_view_t replay={0};
    CHECK(!dotr_data_afs_mount());
#ifndef DOTR_TEST_MAP_ONLY
    CHECK(dotr_battle_fields_begin(&owner,0,2,1,7,verify)==-ENOSPC);
    CHECK(!dotr_battle_fields_begin(&owner,0,2,2,7,verify));
    CHECK(dotr_battle_fields_poll(&owner,7)==-EAGAIN && outstanding);
    hold=1;
    CHECK(dotr_battle_fields_close(&owner)==-EAGAIN && allocated);
    hold=0;
    CHECK(!dotr_battle_fields_close(&owner) && !allocated && !live);
    for(stage=0;stage<10;++stage) {
        CHECK(!dotr_battle_fields_begin(&owner,stage,2,2,7,verify));
        CHECK(dotr_battle_fields_poll(&owner,8)==-ESTALE);
        CHECK(dotr_battle_fields_publish(&owner,7)==-EAGAIN && !publisher);
        CHECK(dotr_battle_fields_acquire(&owner,7,&view)==-EAGAIN);
        for(int i=0;i<3000;++i) {
            status=dotr_battle_fields_poll(&owner,7);
            if(callback) {
                dotr_file_exact_complete_t cb=callback;
                callback=NULL;
                cb(context,1,pending);
            }
            if(status!=-EAGAIN) break;
        }
        CHECK(!status);
        if(status) break;
        CHECK(!dotr_battle_fields_acquire(&owner,7,&view) && view.stage==stage);
        if(stage==3) CHECK(!view.slots[12] && view.slots[11]);
        if(stage==7) CHECK(view.numbers[1]==707 && view.numbers[2]==700);
        battleLoadedStage=stage;
        CHECK(dotr_battle_fields_capture(&owner,view.lease,NULL,NULL,NULL,NULL)==-ESTALE);
        CHECK(dotr_battle_fields_publish(&owner,8)==-ESTALE && !publisher);
        CHECK(!dotr_battle_fields_publish(&owner,7) && publisher);
        CHECK(!dotr_battle_fields_publish(&owner,7));
        ++view.numbers[1];
        CHECK(dotr_battle_fields_capture(&owner,view.lease,NULL,NULL,NULL,NULL)==-ESTALE);
        --view.numbers[1];
        CHECK(!dotr_battle_fields_capture(&owner,view.lease,NULL,NULL,NULL,NULL));
        occupancy[stage][TEXTURES]=vram;
        if(stage==4) check_sea(&owner);
        CHECK(!dotr_battle_capture_stage(count_placement,NULL));
        CHECK(occupancy[stage][PLACEMENTS] && occupancy[stage][OP]);
        battleLoadedStage=-1;
        CHECK(dotr_battle_fields_capture(&owner,view.lease,NULL,NULL,NULL,NULL)==-ESTALE);
        CHECK(!dotr_battle_fields_acquire(&owner,7,&replay));
        for(unsigned i=0;i<13;++i) {
            const dotr_practice_model_draw_t *d=view.slots[i];
            if(!d) continue;
            CHECK(d->asset->slot==7+i && d->materials && d->mesh.cache->strip_count);
            check_arena_policy(d);
            ++draws;
            strips+=d->mesh.cache->strip_count;
        }
        CHECK(dotr_battle_fields_close(&owner)==-EAGAIN && allocated && publisher);
        CHECK(!dotr_battle_fields_release(&owner,view.lease));
        CHECK(dotr_battle_fields_release(&owner,view.lease)==-ESTALE);
        colors=0;
        CHECK(!dotr_battle_fields_activate(&owner,replay.lease));
        CHECK(colors==dotr_battle_field_palettes(stage));
        CHECK(!dotr_battle_fields_release(&owner,replay.lease));
        CHECK(!dotr_battle_fields_close(&owner) && !allocated && !live && !callback && !publisher);
    }
    CHECK(clips==37 && bindings==84);
#endif
    check_map(&owner);
    field_result();
    return !!errors;
}
