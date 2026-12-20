#include "practice_placement.h"
#include "model_io.inc"
/* Checked compact streams, prepared indices, SH4ZAM projection and direct
 * texture DMA. All allocations happen at the fenced scene transition. */
static pvr_mem_reservation_t *practice_reservations;
static bool practice_texture_live[PRACTICE_TEXTURE_COUNT];
#include "practice_catalog.h"
#include "practice_shadow.h"
#include "practice_shadow_assets.h"
_Static_assert(sizeof(practice_shadows)/sizeof(*practice_shadows)==PRACTICE_MODEL_COUNT,
               "regenerate shadow descriptors for the current model catalog");
static pvr_mod_hdr_t practice_shadow_header;
#include "practice_clip.h"
#include "practice_field.h"
static practice_field_state_t practice_field_state;
#include <dc/pvr_chunk_cache.h>
#include "practice_batch.h"
#include "render_cache.h"
#include "practice_motion.h"
#include "renderer_effects.h"
#include "practice_motion_assets.h"
#include "practice_light_workspace.inc"
static unsigned practice_model_id(unsigned card) {unsigned i=0;while(i<PRACTICE_MODEL_COUNT&&practice_cards[i]!=card)++i;assert(i<PRACTICE_MODEL_COUNT);return i;}
static pvr_txr_surface_t *practice_surfaces;
static pvr_poly_hdr_t (*practice_headers)[PRACTICE_TEXTURE_COUNT];
static pvr_poly_hdr_t *practice_field_headers;
static pvr_mem_reservation_t tutorial_reservation;
static pvr_txr_surface_t tutorial_surfaces[1];
static pvr_poly_hdr_t tutorial_font_header,maple_header,practice_range_header,practice_field_inverse_header;
#include "practice_picture.inc"
#include "practice_field_cards.inc"
static bool abbreviated_live_init(void);
static void abbreviated_live_release(void);
static void abbreviated_live_prepare(void);
static bool duel_ui_renderer_init(void);
static void duel_ui_renderer_release(void);
static void practice_draw_board_card(const tutorial_unit_t *u,unsigned side,unsigned slot,bool ghost);
static struct {
    void *bytes,*cache_storage;
    pvr_chunk_cache_draw_t cached_draw;
    practice_batch_t batch;
    practice_batch_span_t *batch_spans;
    pvr_chunk_model_plan_t plan;
    pvr_chunk_vertex_index_entry_t *index;
    size_t index_bytes,cache_bytes;
    void *motion_data;
    practice_motion_t motion;
    dotrdc_model_effects_t effects;
    void *lighting_data;
    practice_lighting_t lighting;
    void *shadow_data;
    practice_shadow_t shadow;
} *practice_meshes;
static unsigned practice_pose_age;
static unsigned practice_stage_brightness=128;
static const uint32_t *practice_active_colors;
static const uint8_t *practice_active_shade;
static pvr_vertex_t *practice_batch_packets;
static size_t practice_batch_capacity;
static practice_projection_workspace_t practice_projection;
static unsigned practice_projection_transforms,practice_projection_reuses;
static unsigned practice_batch_draws;
static pvr_vertex_t practice_workspace[PRACTICE_STRIP_MAX] __attribute__((aligned(32)));
static pvr_vertex_t practice_clip[PVR_FRUSTUM_CLIP_MAX_VERTICES] __attribute__((aligned(32)));
static unsigned practice_material_current;
static unsigned practice_pass;
static pvr_geometry_sink_t practice_board_sink;
static pvr_vertex_t *practice_board_packets;
static bool practice_board_recording,practice_board_failed,practice_board_key_live,practice_board_ready;
static bool practice_board_entry_pending;
static bool practice_campaign_unit_mesh[2][6];
static matrix_t practice_board_matrix;
static u8 practice_board_terrain[49];
static unsigned practice_texture_generation,practice_board_generation;
static size_t practice_board_start[3],practice_board_count[3];
static unsigned practice_board_vertices[3],practice_board_strips[3];
static int practice_board_error;
/* Grow only when SDK clipping admission needs more room. The ceiling retains
 * the previous bound; allocation/admission failure uses direct rendering. */
#define PRACTICE_BOARD_PACKET_INITIAL (512u*1024u/sizeof(pvr_vertex_t))
#define PRACTICE_BOARD_PACKET_CAPACITY (2048u*1024u/sizeof(pvr_vertex_t))
static uint64_t practice_cpu_us,practice_terrain_us,practice_light_us,practice_effects_us;
static unsigned practice_draw_vertices,practice_draw_strips,practice_cached_draws,practice_clipped_draws;
static uint64_t practice_report_time;
static bool practice_geometry_open(bool install_palettes) {
    practice_meshes=calloc(PRACTICE_MODEL_COUNT,sizeof(*practice_meshes));
    practice_reservations=calloc(PRACTICE_TEXTURE_COUNT,sizeof(*practice_reservations));
    practice_surfaces=calloc(PRACTICE_TEXTURE_COUNT,sizeof(*practice_surfaces));
    practice_headers=memalign(32,3*sizeof(*practice_headers));
    practice_field_headers=memalign(32,PRACTICE_TEXTURE_COUNT*sizeof(*practice_field_headers));
    if(!practice_meshes||!practice_reservations||!practice_surfaces||!practice_headers||!practice_field_headers)return false;
#ifdef PRACTICE_NORMAL_LIGHTING
    if(!practice_light_workspace_open())return false;
#endif
    memset(practice_texture_live,0,sizeof(practice_texture_live));
    practice_board_key_live=practice_board_ready=false;
    const unsigned banks[]={0,1,3};
    if(install_palettes)for(unsigned i=0;i<3;++i)
        if(pvr_set_pal_entries(256*banks[i],practice_palettes[i],256)<0)return false;
    return true;
}
static bool practice_renderer_init(void) {
    if(!practice_geometry_open(true))return false;
    memset(&practice_shadow_header,0,sizeof(practice_shadow_header));
    pvr_mod_compile(&practice_shadow_header,PVR_LIST_OP_MOD,PVR_MODIFIER_INCLUDE_LAST_POLY,PVR_CULLING_NONE);
    pvr_set_shadow_scale(true,.65f);
    memset(&practice_field_state,0,sizeof(practice_field_state));
    /* ExGetAlphaVal(1)=0x48: Cs*As + Cd. Premultiply the source's
     * 0..128 alpha into untextured RGB, preserving values above 128. */
    pvr_poly_cxt_t range;pvr_poly_cxt_col(&range,PVR_LIST_TR_POLY);
    range.gen.culling=PVR_CULLING_NONE;range.depth.write=PVR_DEPTHWRITE_DISABLE;
    range.blend.src=PVR_BLEND_ONE;range.blend.dst=PVR_BLEND_ONE;
    pvr_poly_compile(&practice_range_header,&range);
    range.blend.src=PVR_BLEND_INVDESTCOLOR;range.blend.dst=PVR_BLEND_ZERO;
    pvr_poly_compile(&practice_field_inverse_header,&range);
    practice_report_time=0;
    pvr_txr_surface_t *font=&tutorial_surfaces[0];
    if(pvr_txr_surface_init(font,TUTORIAL_FONT_WIDTH,TUTORIAL_FONT_HEIGHT,PVR_TXR_SURFACE_PAL4BPP,PVR_TXR_SURFACE_TWIDDLED,false)<0||
       pvr_mem_reservation_alloc(&tutorial_reservation,font->byte_size)<0||
       pvr_txr_surface_bind_reservation(font,&tutorial_reservation,0)<0)return false;
    if(!load_direct("/cd/ASSETS/TUTOFONT.PVR",font->byte_size,TUTORIAL_FONT_CRC,font->vram))return false;
    texture_header(&tutorial_font_header,PVR_LIST_TR_POLY,font->vram,pvr_txr_surface_pvr_format(font)|PVR_TXRFMT_4BPP_PAL(33),TUTORIAL_FONT_WIDTH,TUTORIAL_FONT_HEIGHT);
    texture_header(&maple_header,PVR_LIST_TR_POLY,font->vram,pvr_txr_surface_pvr_format(font)|PVR_TXRFMT_4BPP_PAL(MAPLE_BUTTON_PALETTE_BANK),TUTORIAL_FONT_WIDTH,TUTORIAL_FONT_HEIGHT);
    if(pvr_set_pal_entries(MAPLE_BUTTON_PALETTE_BANK*16,maple_button_palette,16)<0)return false;
    if(pvr_set_pal_entries(33*16,tutorial_palette,16)<0||!practice_pictures_init()||!practice_field_cards_init()||!duel_ui_renderer_init()||!abbreviated_live_init())return false;
    practice_resident=true;
    printf("DOTR PRACTICE READY picture_slots=%u tutorial_ui_bytes=%lu free_vram=%lu\n",PRACTICE_PICTURE_SLOTS,(unsigned long)(font->byte_size+practice_pictures.reservation.capacity),(unsigned long)pvr_mem_available());fflush(stdout);
    return true;
}
static void practice_mesh_release(unsigned i) {
    dotrdc_model_effects_close(&practice_meshes[i].effects);
    free(practice_meshes[i].shadow_data);
    free(practice_meshes[i].lighting.colors);free(practice_meshes[i].lighting_data);
    free(practice_meshes[i].motion.vertices);free(practice_meshes[i].motion_data);
    free(practice_meshes[i].batch_spans);
    free(practice_meshes[i].cache_storage);free(practice_meshes[i].index);free(practice_meshes[i].bytes);
    memset(&practice_meshes[i],0,sizeof(practice_meshes[i]));
}
static bool practice_mesh_load(unsigned i) {
    renderer_loading_begin();
    const practice_model_t *a=&practice_models[i];
    void *b=malloc(a->bytes);if(!b)return false;practice_meshes[i].bytes=b;
    if(a->bytes<8||!practice_read_asset(a->path,b,a->bytes,a->crc)||
       ((uint32_t *)b)[0]!=a->vwords||((uint32_t *)b)[1]!=a->pwords||8+4*a->vwords+2*a->pwords!=a->bytes)return false;
    pvr_chunk_model_t model={.vertex_words=(uint32_t *)b+2,.vertex_word_count=a->vwords,
        .polygon_words=(uint16_t *)((uint32_t *)b+2+a->vwords),.polygon_word_count=a->pwords,
        .center={a->center[0],a->center[1],a->center[2]},.radius=a->radius};
    pvr_chunk_model_view_t view;pvr_chunk_model_plan_requirements_t req;
    if(pvr_chunk_model_open(&model,&view)<0 || pvr_chunk_model_plan_query(&view,&req)<0)return false;
    practice_meshes[i].index=calloc(req.vertex_index_entries,sizeof(*practice_meshes[i].index));
    if(!practice_meshes[i].index || pvr_chunk_model_plan_build(&view,practice_meshes[i].index,req.vertex_index_entries,&practice_meshes[i].plan)<0)return false;
    if(view.info.maximum_strip_vertices>PRACTICE_STRIP_MAX)return false;
    pvr_chunk_cache_requirements_t cr;pvr_chunk_model_cache_t cache;
    if(pvr_chunk_model_cache_query(&practice_meshes[i].plan,&cr)<0)return false;
    practice_meshes[i].cache_storage=memalign(cr.alignment,cr.bytes);
    if(!practice_meshes[i].cache_storage||pvr_chunk_model_cache_build(&practice_meshes[i].plan,practice_meshes[i].cache_storage,cr.bytes,NULL,NULL,&cache)<0||pvr_chunk_model_cache_draw_prepare(&cache,&practice_meshes[i].cached_draw)<0)return false;
    practice_meshes[i].batch_spans=calloc(cr.strip_count,sizeof(practice_batch_span_t));
    if(practice_meshes[i].batch_spans && practice_batch_prepare(&practice_meshes[i].batch,&practice_meshes[i].cached_draw,
        practice_meshes[i].batch_spans,cr.strip_count,PRACTICE_TEXTURE_COUNT)<0) {
        free(practice_meshes[i].batch_spans);practice_meshes[i].batch_spans=NULL;
    }
    practice_meshes[i].index_bytes=req.vertex_index_entries*sizeof(*practice_meshes[i].index);
    practice_meshes[i].cache_bytes=cr.bytes;
    if(practice_animations[i].path) {
        const __typeof__(practice_animations[0]) *animation=&practice_animations[i];
        void *data=memalign(32,animation->bytes);if(!data)return false;
        practice_meshes[i].motion_data=data;
        if(!practice_read_asset(animation->path,data,animation->bytes,animation->crc)||
           !practice_motion_open(&practice_meshes[i].motion,data,animation->bytes,animation->vertices))return false;
#if DOTR_RENDER_EFFECTS
        if(practice_cards[i]<683&&!dotrdc_model_effects_open(&practice_meshes[i].effects,&practice_meshes[i].motion))return false;
#endif
        for(size_t vertex=0;vertex<cache.vertex_count;++vertex)
            if(cache.source_indices[vertex]>=animation->vertices)return false;
        printf("DOTR IDLE READY model=%u frames=%u bytes=%u joints=%u\n",i,animation->frames,animation->bytes,practice_meshes[i].motion.joint_count);
        if(practice_cards[i]<683) {
#ifdef PRACTICE_NORMAL_LIGHTING
        const __typeof__(practice_normal_assets[0]) *normal=&practice_normal_assets[i];
        if(!normal->path)return false;
        void *normal_data=memalign(32,normal->bytes);if(!normal_data)return false;
        practice_meshes[i].lighting_data=normal_data;
        if(!practice_read_asset(normal->path,normal_data,normal->bytes,normal->crc)||
           !practice_lighting_open(&practice_meshes[i].lighting,normal_data,normal->bytes,
                                  &practice_meshes[i].motion,animation->crc))return false;
#endif
        const __typeof__(practice_shadows[0]) *asset=&practice_shadows[i];
        if(asset->path) {
            void *shadow=malloc(asset->bytes);if(!shadow)return false;
            practice_meshes[i].shadow_data=shadow;
            if(!practice_read_asset(asset->path,shadow,asset->bytes,asset->crc)||
               !practice_shadow_open(&practice_meshes[i].shadow,shadow,asset->bytes,animation->frames))return false;
        }
        }
    }
    printf("DOTR PRACTICE DRAW CACHE model=%u bytes=%lu strips=%lu vertices=%lu\n",i,(unsigned long)cr.bytes,(unsigned long)cr.strip_count,(unsigned long)cr.vertex_count);
    return true;
}
/* Retire every view before releasing its backing reservation. Compact VQ
 * siblings share a reservation; the owner index is kept needed with them. */
static void practice_textures_release_unused(const bool *needed) {
    for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)if((practice_texture_live[i]||practice_surfaces[i].vram)&&(!needed||!needed[i])) {
        pvr_txr_surface_release(&practice_surfaces[i]);practice_texture_live[i]=false;
    }
    for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)if(practice_reservations[i].capacity&&(!needed||!needed[i]))
        release_surfaces("practice-texture",NULL,0,&practice_reservations[i]);
}
static void practice_geometry_close(void) {
    if(practice_surfaces&&practice_reservations)practice_textures_release_unused(NULL);
    memset(practice_texture_live,0,sizeof(practice_texture_live));
    free(practice_board_packets);practice_board_packets=NULL;practice_board_key_live=practice_board_ready=false;
    free(practice_batch_packets);practice_batch_packets=NULL;practice_batch_capacity=0;
    if(!practice_projection.bounded)free(practice_projection.vertices);
    memset(&practice_projection,0,sizeof(practice_projection));
    practice_frame_drawn=0;
    if(practice_meshes)for(unsigned i=0;i<PRACTICE_MODEL_COUNT;++i)practice_mesh_release(i);
    practice_active_colors=NULL;practice_light_workspace_close();
    free(practice_meshes);practice_meshes=NULL;
    free(practice_reservations);practice_reservations=NULL;
    free(practice_surfaces);practice_surfaces=NULL;
    free(practice_headers);practice_headers=NULL;
    free(practice_field_headers);practice_field_headers=NULL;
}
static void practice_renderer_release(void) {
    practice_field_cards_release();
    practice_pictures_release();
    release_surfaces("tutorial-font",tutorial_surfaces,1,&tutorial_reservation);
    abbreviated_live_release();
    duel_ui_renderer_release();
    practice_geometry_close();
    practice_resident=false;
}
/* Only textures referenced by this submitted board remain in VRAM. Changes
 * are prepared after the previous render ticket has fully retired. */
static bool practice_model_uses_texture(unsigned model,unsigned texture) {
 for(unsigned i=practice_model_texture_row[model];i<practice_model_texture_row[model+1];++i)
  if(practice_model_texture_index[i]==texture)return true;
 return false;
}
static bool practice_is_board_texture(unsigned texture) {
 for(unsigned field=0;field<10;++field)
  if(practice_model_uses_texture(practice_terrain_models[field],texture))return true;
 for(unsigned i=0;i<PRACTICE_STAGE_COUNT;++i)
  if(practice_model_uses_texture(PRACTICE_STAGE_FIRST+i,texture))return true;
 return false;
}
static void practice_note_board_texture_changes(const bool *needed) {
 for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)
  if(needed[i]!=practice_texture_live[i]&&practice_is_board_texture(i)) {
   ++practice_texture_generation;return;
  }
}
/* These buffers are synchronous CPU staging: pvr_prim copies the packets.
 * At a retired residency transition, release the old allocation before the
 * replacement so growing does not briefly retain two maximum-sized buffers.
 * Allocation failure leaves the checked per-strip emitter available. */
static void practice_scratch_prepare(const bool *models) {
 size_t packets=0,projected=0;
 for(unsigned m=0;m<PRACTICE_MODEL_COUNT;++m)if(models[m]&&practice_meshes[m].batch_spans) {
  if(practice_meshes[m].batch.capacity>packets)packets=practice_meshes[m].batch.capacity;
  if(practice_meshes[m].batch.projection_capacity>projected)projected=practice_meshes[m].batch.projection_capacity;
 }
 if(packets!=practice_batch_capacity) {
  free(practice_batch_packets);practice_batch_packets=NULL;practice_batch_capacity=0;
  if(packets)practice_batch_packets=memalign(32,packets*sizeof(*practice_batch_packets));
  if(practice_batch_packets)practice_batch_capacity=packets;
 }
#if DOTR_RENDER_CACHE_OCRAM
 (void)projected;
 if(!practice_projection.vertices) {
  _Static_assert(sizeof(practice_projected_t)*DOTR_RENDER_CACHE_ENTRIES==DOTR_RENDER_CACHE_BYTES,"OCRAM layout");
  practice_projection=(practice_projection_workspace_t){
   .vertices=(practice_projected_t *)dotr_render_cache_address(DOTR_RENDER_CACHE_MODE),
   .capacity=DOTR_RENDER_CACHE_ENTRIES,.bounded=true};
  practice_projection_clear(&practice_projection);
 }
#else
 if(projected!=practice_projection.capacity) {
  free(practice_projection.vertices);memset(&practice_projection,0,sizeof(practice_projection));
  if(projected)practice_projection.vertices=calloc(projected,sizeof(*practice_projection.vertices));
  if(practice_projection.vertices)practice_projection.capacity=projected;
 }
#endif
 printf("DOTR DRAW SCRATCH packets_bytes=%lu projection_bytes=%lu\n",
  (unsigned long)(practice_batch_capacity*sizeof(*practice_batch_packets)),
  (unsigned long)(practice_projection.capacity*sizeof(*practice_projection.vertices)));
}
typedef struct {
 size_t vram,ram,packets;
} practice_model_budget_t;
static unsigned practice_texture_owner(unsigned id) {
#ifdef PRACTICE_COMPACT_VQ
 if(practice_vq_owner[id])return practice_vq_owner[id]-1;
#endif
 return id;
}
static size_t practice_texture_cost(unsigned owner) {
#ifdef PRACTICE_COMPACT_VQ
 if(practice_vq_owner[owner])return practice_vq_bundles[owner].bytes;
#endif
 return practice_textures[owner].bytes;
}
static bool practice_admit_model(unsigned model,bool *models,bool *needed,practice_model_budget_t *budget,bool required) {
 const practice_model_t *asset=&practice_models[model];
 size_t packets=required?0:8u*asset->pwords;
 if(packets>budget->packets)return false;
 if(models[model]) {
  budget->packets-=packets;
  return true;
 }
 unsigned first=practice_model_texture_row[model],last=practice_model_texture_row[model+1];
 size_t bytes=0;
 for(unsigned i=first;i<last;++i) {
  unsigned owner=practice_texture_owner(practice_model_texture_index[i]);
  if(needed[owner])continue;
  bool counted=false;
  for(unsigned k=first;k<i;++k)if(practice_texture_owner(practice_model_texture_index[k])==owner)counted=true;
  if(!counted)bytes+=practice_texture_cost(owner);
 }
 size_t ram=asset->bytes+2u*asset->vwords+12u*asset->pwords+
     practice_animations[model].bytes+practice_normal_assets[model].bytes+practice_shadows[model].bytes;
 /* Geometry storage and TA packet estimates are charged before adding
  * each distinct monster. Field tiles and their repeated strips are
  * covered by the separate allowance in the scene's TA buffer. */
 if(!required&&(bytes>budget->vram||ram>budget->ram))return false;
 budget->vram-=bytes<budget->vram?bytes:budget->vram;
 budget->ram-=ram<budget->ram?ram:budget->ram;
 budget->packets-=packets;
 models[model]=true;
 for(unsigned i=first;i<last;++i) {
  unsigned texture=practice_model_texture_index[i];
  needed[texture]=needed[practice_texture_owner(texture)]=true;
 }
 return true;
}
static void practice_campaign_models(bool *models,bool *needed) {
 const tutorial_state_t *t=tutorial_state();
 memset(practice_campaign_unit_mesh,0,sizeof(practice_campaign_unit_mesh));
 size_t available=pvr_mem_available();
 for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)available+=practice_reservations[i].capacity;
 practice_model_budget_t budget={.vram=available>65536?available-65536:0,
     .ram=8u*1024*1024,.packets=640u*1024};
 /* Draw the full board and both leaders first. Pay for the current
  * battle participants before ordinary face-up and concealed monsters. */
 for(unsigned i=0;i<PRACTICE_STAGE_COUNT;++i)
  practice_admit_model(PRACTICE_STAGE_FIRST+i,models,needed,&budget,true);
 for(unsigned i=0;i<DUEL_BOARD_CELLS;++i)
  practice_admit_model(practice_terrain_models[t->terrain[i]],models,needed,&budget,true);
 for(unsigned side=0;side<2;++side) {
  unsigned card=t->units[side][0].card;
  if(tutorial_has_model(card))
   practice_campaign_unit_mesh[side][0]=practice_admit_model(practice_model_id(card),models,needed,&budget,true);
 }
 for(unsigned priority=0;priority<3;++priority)for(unsigned side=0;side<2;++side)for(unsigned slot=1;slot<6;++slot) {
  const tutorial_unit_t *u=&t->units[side][slot];
  if(!u->active||!u->visible||!tutorial_has_model(u->card))continue;
  bool in_battle=t->control==TUTORIAL_BATTLE&&slot==(side==t->battle_side?t->battle_attacker:t->battle_defender);
  unsigned rank=in_battle?0:(u->flags&4)?1:2;
  if(rank==priority)
   practice_campaign_unit_mesh[side][slot]=practice_admit_model(practice_model_id(u->card),models,needed,&budget,false);
 }
}
static bool practice_model_set_prepare(const bool *models,bool *needed) {
 bool changed=false;
 for(unsigned m=0;m<PRACTICE_MODEL_COUNT;++m) {
  changed|=models[m]!=(practice_meshes[m].bytes!=NULL);
  if(models[m])for(unsigned i=practice_model_texture_row[m];i<practice_model_texture_row[m+1];++i)
   needed[practice_model_texture_index[i]]=true;
 }
#ifdef PRACTICE_COMPACT_VQ
 /* A bundled model's textures share DMA and residency, never palette RAM. */
 bool bundles[PRACTICE_TEXTURE_COUNT]={0};
 for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)if(needed[i]&&practice_vq_owner[i])bundles[practice_vq_owner[i]-1]=true;
 for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)if(practice_vq_owner[i]&&bundles[practice_vq_owner[i]-1])needed[i]=true;
#endif
 if(!changed&&memcmp(needed,practice_texture_live,sizeof(practice_texture_live))==0)return true;
 if(last_render.id!=PVR_RENDER_ID_INVALID&&pvr_render_ticket_wait(&last_render,PVR_RENDER_STAGE_COMPLETE,5000)<0)return false;
 /* Recorded board packets contain only terrain/stage texture addresses.
  * Monster-only residency changes leave those headers and packets valid. */
 practice_note_board_texture_changes(needed);
 /* Readers and GPU sampling have retired. Evict before allocating replacements. */
 for(unsigned m=0;m<PRACTICE_MODEL_COUNT;++m)if(!models[m]&&practice_meshes[m].bytes)practice_mesh_release(m);
 for(unsigned m=0;m<PRACTICE_MODEL_COUNT;++m)if(models[m]&&!practice_meshes[m].bytes&&!practice_mesh_load(m))return false;
 practice_scratch_prepare(models);
 size_t geometry_bytes=0,index_bytes=0,cache_bytes=0,motion_bytes=0,lighting_bytes=0,shadow_bytes=0;unsigned model_count=0;
 for(unsigned m=0;m<PRACTICE_MODEL_COUNT;++m)if(models[m]) {
  ++model_count;geometry_bytes+=practice_models[m].bytes;index_bytes+=practice_meshes[m].index_bytes;cache_bytes+=practice_meshes[m].cache_bytes;
  if(practice_meshes[m].motion_data)motion_bytes+=practice_animations[m].bytes+practice_meshes[m].motion.vertex_count*sizeof(pvr_deform_vertex_t);
  if(practice_meshes[m].lighting_data)lighting_bytes+=practice_normal_assets[m].bytes+practice_meshes[m].motion.vertex_count*sizeof(uint32_t);
  if(practice_meshes[m].shadow_data)shadow_bytes+=practice_shadows[m].bytes;
 }
 printf("DOTR PRACTICE RESIDENT models=%u geometry_bytes=%lu index_bytes=%lu cache_bytes=%lu motion_bytes=%lu\n",model_count,(unsigned long)geometry_bytes,(unsigned long)index_bytes,(unsigned long)cache_bytes,(unsigned long)motion_bytes);
 printf("DOTR LIGHT RESIDENT normals_colors_bytes=%lu shadows_bytes=%lu workspace_bytes=%u cache_mode=%u\n",
  (unsigned long)lighting_bytes,(unsigned long)shadow_bytes,PRACTICE_LIGHT_WORK_BYTES,DOTR_RENDER_CACHE_MODE);
 practice_textures_release_unused(needed);
 size_t capacity=0,job_count=0;
 for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)capacity+=needed[i]&&!practice_texture_live[i];
 texture_read_t jobs[capacity?capacity:1];
 for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)if(needed[i]&&!practice_texture_live[i]) {
  const practice_texture_t *a=&practice_textures[i];pvr_txr_surface_t *s=&practice_surfaces[i];
  unsigned scale=a->vq_palette?2:1;
  int filter=PVR_FILTER_NONE;pvr_ptr_t texture;
#ifdef PRACTICE_COMPACT_VQ
  if(practice_vq_entries[i]) {
   unsigned owner=practice_vq_owner[i]-1;
   const __typeof__(practice_vq_bundles[0]) *b=&practice_vq_bundles[owner];
   if(pvr_txr_surface_init_vq(s,a->width,a->height,PVR_TXR_SURFACE_ARGB1555,practice_vq_entries[i],false)<0||s->byte_size!=a->bytes)return false;
   if(!practice_reservations[owner].capacity) {
    if(pvr_mem_reservation_alloc(&practice_reservations[owner],b->bytes)<0)return false;
    pvr_ptr_t destination;
    if(pvr_mem_reservation_get(&practice_reservations[owner],0,b->bytes,32,&destination)<0)return false;
    jobs[job_count++]=(texture_read_t){.path=b->path,.bytes=b->bytes,.crc=b->crc,.destination=destination};
   }
   if(pvr_txr_surface_bind_reservation(s,&practice_reservations[owner],practice_vq_offset[i])<0||pvr_txr_surface_get_texture_address(s,&texture)<0)return false;
   filter=PVR_FILTER_BILINEAR;
  } else
#endif
  {
  if(pvr_txr_surface_init(s,a->width*scale,a->height*scale,a->format?PVR_TXR_SURFACE_ARGB1555:PVR_TXR_SURFACE_PAL8BPP,a->vq_palette?PVR_TXR_SURFACE_VQ:PVR_TXR_SURFACE_TWIDDLED,false)<0||s->byte_size!=a->bytes)return false;
  if(pvr_mem_reservation_alloc(&practice_reservations[i],a->bytes)<0||pvr_txr_surface_bind_reservation(s,&practice_reservations[i],0)<0)return false;
  jobs[job_count++]=(texture_read_t){.path=a->path,.bytes=a->bytes,.crc=a->crc,.destination=s->vram};
  texture=s->vram;
  }
  unsigned format=pvr_txr_surface_pvr_format(s);if(!a->format)format|=PVR_TXRFMT_8BPP_PAL(a->bank);
  for(unsigned pass=0;pass<PRACTICE_PASS_COUNT;++pass) {
   pvr_poly_cxt_t context;int list=practice_pass_list(pass);
   pvr_poly_cxt_txr(&context,list,format|PVR_TXRFMT_TWIDDLED,s->width,s->height,texture,filter);
   context.gen.culling=PVR_CULLING_NONE;
   if(list==PVR_LIST_TR_POLY)context.depth.write=PVR_DEPTHWRITE_DISABLE;
   pvr_poly_compile(&practice_headers[pass][i],&context);
  }
  if(practice_is_board_texture(i)) {
   pvr_poly_cxt_t receiver;
   pvr_poly_cxt_txr(&receiver,PVR_LIST_OP_POLY,format|PVR_TXRFMT_TWIDDLED,s->width,s->height,texture,filter);
   receiver.gen.culling=PVR_CULLING_NONE;receiver.gen.modifier_mode=PVR_MODIFIER_CHEAP_SHADOW;
   receiver.fmt.modifier=PVR_MODIFIER_ENABLE;pvr_poly_compile(&practice_headers[PRACTICE_OPAQUE][i],&receiver);
  }
  /* Both admitted inset meshes contain only opaque strips. Within the
   * presorted UI pass they need real depth writes for self-occlusion, not
   * the world's blended material or an artificial screen-layer Z. */
  pvr_poly_cxt_t field;
  pvr_poly_cxt_txr(&field,PVR_LIST_TR_POLY,format|PVR_TXRFMT_TWIDDLED,s->width,s->height,texture,filter);
  field.gen.culling=PVR_CULLING_NONE;field.gen.alpha=PVR_ALPHA_DISABLE;
  field.txr.alpha=PVR_TXRALPHA_DISABLE;field.depth.write=PVR_DEPTHWRITE_ENABLE;
  field.blend.src=PVR_BLEND_ONE;field.blend.dst=PVR_BLEND_ZERO;
  pvr_poly_compile(&practice_field_headers[i],&field);
 }
 if(!load_direct_batch(jobs,job_count))return false;
 memcpy(practice_texture_live,needed,sizeof(practice_texture_live));
 return true;
}
static bool practice_textures_prepare(void) {
 const tutorial_state_t *t=tutorial_state();
 unsigned warm_hand[5];
 const unsigned *warm=NULL;
 if(t->entry_pending) {
  /* Warm the first hand while the existing scene load is on screen. */
  unsigned side=SzDuel_GetTurnOwner(),hand=SzDuel_GetHandCount(side);
  for(unsigned i=0;i<5;++i)
   warm_hand[i]=(i<hand?SzDuel_InqHand(side,i):SzDuel_InqDeck(side,i-hand))&4095u;
  warm=warm_hand;
 }
 if(!practice_pictures_prepare(warm)||!practice_field_cards_prepare(warm))return false;
 abbreviated_live_prepare();
 bool needed[PRACTICE_TEXTURE_COUNT]={0},models[PRACTICE_MODEL_COUNT]={0};
 if(t->live)practice_campaign_models(models,needed);
 else {
  for(unsigned i=0;i<PRACTICE_STAGE_COUNT;++i)models[PRACTICE_STAGE_FIRST+i]=true;
  for(unsigned j=0;j<DUEL_BOARD_CELLS;++j)models[practice_terrain_models[t->terrain[j]]]=true;
  for(unsigned side=0;side<2;++side)for(unsigned slot=0;slot<6;++slot) {
   const tutorial_unit_t *u=&t->units[side][slot];
   /* Face-up transitions must not need a new read from disc. */
   if(u->active&&u->visible&&tutorial_has_model(u->card))models[practice_model_id(u->card)]=true;
  }
 }
 return practice_model_set_prepare(models,needed);
}
static bool deck_model_open(unsigned card) {
    if(!tutorial_has_model(card))return false;
    bool needed[PRACTICE_TEXTURE_COUNT]={0},models[PRACTICE_MODEL_COUNT]={0};
    size_t free_vram=pvr_mem_available();
    practice_model_budget_t budget={.vram=free_vram>65536?free_vram-65536:0,.ram=4u*1024*1024,.packets=640u*1024};
    unsigned model=practice_model_id(card);
    if(!practice_admit_model(model,models,needed,&budget,false))return false;
    /* Monster materials must coexist with the map's installed palettes. */
    for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)
        if(needed[i]&&!practice_textures[i].format)return false;
    if(practice_geometry_open(false)&&practice_model_set_prepare(models,needed))return true;
    practice_geometry_close();return false;
}
static int practice_filter_strip(const pvr_chunk_render_state_t *s,const pvr_chunk_strip_view_t *strip,void *data) {
    (void)strip;(void)data;pvr_list_t list;
    if(pvr_chunk_render_state_list(s,&list)<0)return -1;
    return list==practice_pass_list(practice_pass);
}
static int practice_begin_strip(const pvr_chunk_render_state_t *s,const pvr_chunk_strip_view_t *strip,void *data) {
    (void)strip;(void)data;unsigned texture=s->texture.identifier;
    if(!(s->present&PVR_CHUNK_RENDER_TEXTURE) || texture>=PRACTICE_TEXTURE_COUNT||!practice_texture_live[texture])return -1;
    unsigned material=practice_material_key(texture,s->strip_flags);
    if(material!=practice_material_current) {
        pvr_poly_hdr_t header;
        practice_material_header(&header,practice_headers[practice_pass],material);
        if(practice_board_recording) {
            if(practice_board_sink.emitted_vertices==practice_board_sink.destination.memory.capacity) {errno=ENOSPC;return -1;}
            memcpy(practice_board_sink.destination.memory.vertices+practice_board_sink.emitted_vertices++,&header,sizeof(header));
        } else if(pvr_prim(&header,sizeof(header))<0)return -1;
        practice_material_current=material;
    }
    return 0;
}
static int practice_filter_cached_strip(const pvr_chunk_cached_strip_t *strip,void *data) {
    return practice_filter_strip(&strip->state,NULL,data);
}
static int practice_begin_cached_strip(const pvr_chunk_cached_strip_t *strip,void *data) {
    return practice_begin_strip(&strip->state,NULL,data);
}
static void practice_matrix(matrix_t *matrix,float x,float y,float z,float scale,float mirror) {
    static practice_camera_pose_t key;
    static matrix_t view __attribute__((aligned(32)));
    const practice_camera_pose_t *pose=&tutorial_state()->camera.current;
    if(memcmp(&key,pose,sizeof(key))) {key=*pose;practice_camera_matrix(&view,pose);}
    practice_camera_model(matrix,&view,x,y,z,scale,mirror);
}
static int practice_pose_resolve(uint16_t index,pvr_deform_vertex_t *vertex,void *data) {
    const practice_motion_t *motion=data;
    if(index>=motion->vertex_count)return -1;
    *vertex=motion->vertices[index];return 0;
}
static int practice_pose_prepare(const pvr_chunk_render_state_t *state,
    const pvr_chunk_vertex_attributes_t *attributes,const pvr_chunk_strip_attributes_t *strip,
    pvr_vertex_t *vertex,void *data) {
    (void)state;(void)strip;const practice_motion_t *motion=data;
    if(attributes->index>=motion->vertex_count)return -1;
    const point_t *p=&motion->vertices[attributes->index].position;
    vertex->x=p->x;vertex->y=p->y;vertex->z=p->z;
    if(practice_active_colors)vertex->argb=(vertex->argb&0xff000000u)|(practice_active_colors[attributes->index]&0xffffffu);
    if(practice_active_shade)vertex->argb=dotrdc_effect_color(vertex->argb,practice_active_shade[attributes->index]);
    return 0;
}
static int practice_pose_color(const pvr_chunk_render_state_t *state,uint16_t index,
    const pvr_deform_vertex_t *deformation,pvr_vertex_t *vertex,void *data) {
    (void)state;(void)deformation;const practice_motion_t *motion=data;
    if(index>=motion->vertex_count)return -1;
    if(practice_active_colors)vertex->argb=(vertex->argb&0xff000000u)|(practice_active_colors[index]&0xffffffu);
    if(practice_active_shade)vertex->argb=dotrdc_effect_color(vertex->argb,practice_active_shade[index]);
    return 0;
}
/* Project admitted strip vertices together. The SDK clipper is only needed
 * for triangles crossing a plane, even when the enclosing mesh crosses it. */
static int practice_mesh_emit_clipped(unsigned id,const pvr_frustum_t *frustum,
    pvr_chunk_clip_policy_t policy,pvr_geometry_sink_t *sink,pvr_chunk_render_result_t *result) {
    memset(result,0,sizeof(*result));
    const pvr_chunk_model_cache_t *cache=&practice_meshes[id].cached_draw.cache;
    shz_mat4x4_t saved;
    shz_xmtrx_store_4x4(&saved);
#if SHZ_BACKEND == SHZ_SH4
    shz_xmtrx_load_4x4((const shz_mat4x4_t *)&frustum->object_to_screen);
#else
    shz_xmtrx_load_unaligned_4x4((const float *)&frustum->object_to_screen);
#endif
    int status=-1;
    for(size_t i=0;i<cache->strip_count;++i) {
        const pvr_chunk_cached_strip_t *strip=&cache->strips[i];
        int accepted=practice_filter_cached_strip(strip,NULL);
        if(accepted<0)goto done;
        if(!accepted)continue;
        const pvr_vertex_t *input=cache->vertices+strip->first_vertex;
        pvr_vertex_t object[PRACTICE_STRIP_MAX] __attribute__((aligned(32)));
        uint8_t codes[PRACTICE_STRIP_MAX];
        unsigned any=0,all=63;
        assert(strip->vertex_count<=PRACTICE_STRIP_MAX);
        for(size_t v=0;v<strip->vertex_count;++v) {
            object[v]=input[v];
            if(practice_meshes[id].motion_data) {
                pvr_chunk_vertex_attributes_t attributes={.index=cache->source_indices[strip->first_vertex+v]};
                if(practice_pose_prepare(NULL,&attributes,NULL,object+v,&practice_meshes[id].motion)<0)goto done;
            }
            if(practice_stage_brightness<128)
                object[v].argb=dotrdc_effect_color(object[v].argb,practice_stage_brightness*255/128);
            const pvr_vertex_t *src=object+v;
            shz_vec4_t p=shz_xmtrx_transform_vec4(shz_vec4_init(src->x,src->y,src->z,1));
            unsigned code=(p.x<frustum->left*p.w)|((p.x>frustum->right*p.w)<<1)|
                ((p.y<frustum->top*p.w)<<2)|((p.y>frustum->bottom*p.w)<<3)|
                ((p.w<frustum->w_near)<<4)|((p.w>frustum->w_far)<<5);
            codes[v]=code;any|=code;all&=code;
            if(!code) {
                pvr_vertex_t *out=practice_workspace+v;
                float reciprocal=shz_invf(p.w);
                *out=*src;out->x=p.x*reciprocal;out->y=p.y*reciprocal;out->z=reciprocal;
            }
        }
        if(all)continue;
        if(!any) {
            if(practice_begin_cached_strip(strip,NULL)<0||
               pvr_geometry_sink_emit(sink,practice_workspace,strip->vertex_count)<0)goto done;
            result->emitted_vertices+=strip->vertex_count;++result->emitted_strips;
            continue;
        }
        bool started=false;
        for(size_t v=0;v+2<strip->vertex_count;++v) {
            if(codes[v]&codes[v+1]&codes[v+2])continue;
            pvr_vertex_t triangle[3] __attribute__((aligned(32)));
            bool crossing=(codes[v]|codes[v+1]|codes[v+2])!=0;
            if(crossing&&policy==PVR_CHUNK_CLIP_DROP)continue;
            const pvr_vertex_t *corners=(crossing?object:practice_workspace)+v;
            triangle[0]=corners[v&1];triangle[1]=corners[(v&1)^1];triangle[2]=corners[2];
            triangle[0].flags=triangle[1].flags=PVR_CMD_VERTEX;
            triangle[2].flags=PVR_CMD_VERTEX_EOL;
            const pvr_vertex_t *output=triangle;size_t count=3;
            if(crossing) {
                pvr_frustum_clip_result_t clipped;
                if(pvr_frustum_clip_triangle(practice_clip,PVR_FRUSTUM_CLIP_MAX_VERTICES,triangle,frustum,PVR_FRUSTUM_CLIP_ALL,&clipped)<0)goto done;
                output=practice_clip;count=clipped.output_vertices;
            }
            if(!count)continue;
            if(!started&&practice_begin_cached_strip(strip,NULL)<0)goto done;
            if(pvr_geometry_sink_emit(sink,output,count)<0)goto done;
            started=true;result->emitted_vertices+=count;
        }
        result->emitted_strips+=started;
    }
    status=0;
done:
    shz_xmtrx_load_4x4(&saved);
    return status;
}
static void practice_draw_mesh_at(unsigned id,const matrix_t *world,float x,float y,float z,float scale,float mirror) {
    practice_active_colors=NULL;practice_active_shade=NULL;
    if(practice_board_recording&&practice_board_failed)return;
    if(practice_meshes[id].batch_spans&&!practice_meshes[id].batch.count[practice_pass])return;
    matrix_t matrix __attribute__((aligned(32)));
    if(!world&&deck_model_resident) {
        const float (*bounds)[3]=practice_model_bounds[id];
        float span=0;
        practice_camera_pose_t camera=practice_camera_default();
        for(unsigned i=0;i<3;++i) {
            float extent=bounds[1][i]-bounds[0][i];
            if(extent>span)span=extent;
            camera.target[i]=(bounds[0][i]+bounds[1][i])*.5f;
        }
        camera.polar[0]=span*3.6f+24;
        camera.polar[1]=(0x4000+(campaign_deck_state()->view_angle&0xffff))*PRACTICE_ANGLE;
        camera.polar[2]=.27f;
        practice_camera_matrix(&matrix,&camera);
    } else if(!world)practice_matrix(&matrix,x,y,z,scale,mirror);
    const matrix_t *view=world?world:&matrix;
    pvr_frustum_t frustum;pvr_geometry_sink_t local,*sink=practice_board_recording?&practice_board_sink:&local;pvr_chunk_render_result_t result;
    assert(pvr_frustum_init(&frustum,view,0,0,640,480,10,1600)==0);
    practice_motion_t *motion=practice_meshes[id].motion_data?&practice_meshes[id].motion:NULL;
    pvr_chunk_clip_policy_t policy;
    if(motion) {
        assert(practice_motion_pose(motion,practice_pose_age));
        if(!practice_clip_bounds(&frustum,&motion->bounds.minimum,&motion->bounds.maximum,&policy))return;
#if DOTR_RENDER_EFFECTS
        if(practice_cards[id]<683) {
            uint64_t effects_started=timer_us_gettime64();
            dotrdc_model_effects_prepare(&practice_meshes[id].effects,motion,mirror);
            practice_active_shade=practice_meshes[id].effects.shade;
            practice_effects_us+=timer_us_gettime64()-effects_started;
        }
#endif
#ifdef PRACTICE_NORMAL_LIGHTING
        if(practice_meshes[id].lighting_data) {
#ifdef __DREAMCAST__
        uint64_t light_started=timer_us_gettime64();
#endif
        assert(practice_lighting_render(&practice_meshes[id].lighting,motion,mirror,practice_light_direction,practice_light_work));
#ifdef __DREAMCAST__
        practice_light_us+=timer_us_gettime64()-light_started;
#endif
        practice_active_colors=practice_meshes[id].lighting.colors;
        }
#endif
    } else if(!practice_clip_policy(id,&frustum,&policy))return;
    if(!practice_board_recording)assert(pvr_geometry_sink_init_current(sink)==0);
    /* Per-pose bounds are prepared offline and checked by KOS frustum admission.
     * UV/material topology remains cached; near/far crossings use the same
     * deformed positions through the checked CPU clipping callback. */
    if(practice_stage_brightness==128&&practice_meshes[id].cache_storage&&policy==PVR_CHUNK_CLIP_ASSUME_VISIBLE) {
        ++practice_cached_draws;
        if(!practice_board_recording && practice_meshes[id].batch_spans && practice_batch_packets &&
           practice_batch_capacity>=practice_meshes[id].batch.capacity) {
            size_t packets=0,vertices=0;unsigned pass=practice_pass;
            practice_projection_workspace_t *reuse=practice_projection.vertices&&(practice_projection.bounded||practice_projection.capacity>=practice_meshes[id].batch.projection_capacity)?&practice_projection:NULL;
            assert(practice_batch_project_effects_reuse(&practice_meshes[id].batch,pass,view,practice_headers[pass],
                practice_batch_packets,practice_batch_capacity,&packets,&vertices,motion?motion->vertices:NULL,reuse,practice_active_colors,practice_active_shade)==0);
            practice_projection_transforms+=reuse?reuse->transforms:vertices;
            practice_projection_reuses+=reuse?vertices-reuse->transforms:0;
            if(packets)assert(pvr_prim(practice_batch_packets,packets*sizeof(pvr_vertex_t))==0);
            practice_material_current=~0u;++practice_batch_draws;
            practice_draw_vertices+=vertices;practice_draw_strips+=practice_meshes[id].batch.count[pass];return;
        }
        pvr_chunk_cache_result_t cr;
        int rc=pvr_chunk_model_cache_draw_emit(&practice_meshes[id].cached_draw,view,sink,practice_workspace,PRACTICE_STRIP_MAX,
            practice_filter_cached_strip,practice_begin_cached_strip,motion?practice_pose_resolve:NULL,motion?practice_pose_color:NULL,motion,&cr);
        if(rc<0&&practice_board_recording) {practice_board_error=errno;if(practice_board_error!=ENOSPC)printf("DOTR BOARD EMIT FAIL model=%u pass=%u policy=%u errno=%d\n",id,practice_pass,(unsigned)policy,practice_board_error);practice_board_failed=true;return;}assert(rc==0);
        practice_draw_vertices+=cr.emitted_vertices;practice_draw_strips+=cr.emitted_strips;return;
    }
    ++practice_clipped_draws;
    int rc=practice_mesh_emit_clipped(id,&frustum,policy,sink,&result);
    if(rc<0&&practice_board_recording) {practice_board_error=errno;if(practice_board_error!=ENOSPC)printf("DOTR BOARD EMIT FAIL model=%u pass=%u policy=%u errno=%d\n",id,practice_pass,(unsigned)policy,practice_board_error);practice_board_failed=true;return;}assert(rc==0);
    practice_draw_vertices+=result.emitted_vertices;practice_draw_strips+=result.emitted_strips;
}
static void practice_draw_mesh(unsigned id,float x,float y,float z,float scale,float mirror) {
    practice_draw_mesh_at(id,NULL,x,y,z,scale,mirror);
}
static void deck_model_draw(unsigned pass) {
    practice_pass=pass;practice_material_current=~0u;practice_pose_age=0;
    practice_draw_mesh(practice_model_id(deck_model_card),0,0,0,1,1);
}
static void map_leader_model_draw(unsigned pass) {
    if(!map_leader_model_resident)return;
    const campaign_map_t *m=campaign_map_state();
    const campaign_flow_t *f=&m->flow;
    if(!f->leader_alpha||f->phase==CAMPAIGN_FLOW_BREST_TALK||f->phase==CAMPAIGN_FLOW_BREST_EXIT)return;
    unsigned card=map_leader_model_card;
    float dx=0,dz=96;
    if(f->phase==CAMPAIGN_FLOW_LEADER_TRAVEL) {
        dx=map_places[f->to].position[0]-f->leader.x;
        dz=map_places[f->to].position[2]-f->leader.z;
    }
    stone_camera_t camera;map_camera(&camera);
    shz_mat4x4_t saved,world;
    shz_xmtrx_store_4x4(&saved);shz_xmtrx_load_4x4(&camera.matrix);
    float y=map_places[f->leader_place].position[1]+map_leader_heights[card];
    shz_xmtrx_translate(f->leader.x,y,f->leader.z);
    shz_xmtrx_rotate_xyz(0,(dx||dz?shz_atan2f(dx,dz):0)+3.14159265f,0);
    shz_xmtrx_scale(.5f,.5f,.5f);shz_xmtrx_store_4x4(&world);shz_xmtrx_load_4x4(&saved);
    matrix_t matrix __attribute__((aligned(32)));
    const float sy=480.0f/448;
    for(unsigned i=0;i<4;++i) {
        matrix[i][0]=320*world.col[i].z+800*world.col[i].x;
        matrix[i][1]=240*world.col[i].z-752*sy*world.col[i].y;
        matrix[i][2]=world.col[i].z;
        matrix[i][3]=world.col[i].z;
    }
    practice_pass=pass;practice_material_current=~0u;practice_pose_age=m->frame;
    practice_draw_mesh_at(practice_model_id(card),&matrix,0,0,0,1,1);
}
/* Reuse the completed board command stream while its camera, tile types and
 * texture addresses are unchanged. Each source mesh/texture remains shared.
 * pvr_prim copies these CPU packets; PVR never retains this main-RAM buffer. */
static void practice_draw_terrain_tiles(void) {
    /* SzDuel_DrawStage / DrawStageAfter: base slots0..2, then both
     * translated copies of side slots3/4. Cache their native packets along
     * with the terrain; no model re-projection on an unchanged board. */
    for(unsigned slot=0;slot<3;++slot)practice_draw_mesh(PRACTICE_STAGE_FIRST+slot,0,0,0,1,1);
    for(unsigned slot=3;slot<5;++slot)for(unsigned side=0;side<2;++side)
        practice_draw_mesh(PRACTICE_STAGE_FIRST+slot,side?-180:180,0,slot==4?180:-180,1,1);
    const tutorial_state_t *t=tutorial_state();
    /* SzDuel_Init sets the field rate to -128. SzDuel_CalcUnitPos
     * maps that to -35; tutorial state 2 resets every square to zero. */
    float height=tutorial_board_entry_height(t);
    for(unsigned z=0;z<7&&!practice_board_failed;++z)for(unsigned x=0;x<7&&!practice_board_failed;++x) {
        unsigned field=t->terrain[z*7+x];
        if(field!=9)practice_draw_mesh(practice_terrain_models[field],((int)x-3)*50.0f,height,((int)z-3)*50.0f,1,1);
    }
}
static void practice_draw_crush_terrain(void) {
    const tutorial_state_t *t=tutorial_state();
    practice_pose_age=t->frame;
    for(unsigned z=0;z<7;++z)for(unsigned x=0;x<7;++x)
        if(t->terrain[z*7+x]==9)
            practice_draw_mesh(practice_terrain_models[9],((int)x-3)*50.0f,tutorial_board_entry_height(t),((int)z-3)*50.0f,1,1);
}
static void practice_board_prepare(void) {
    /* A moving camera invalidates screen-space packets every update. Emit
     * native mesh batches directly until it settles, without allocating and
     * compacting a recording buffer for every transition frame. */
    const tutorial_state_t *t=tutorial_state();
    if(practice_camera_moving(&t->camera)||(t->entry_tick&&t->entry_tick<DUEL_ENTRY_BOARD_UP)) {
        free(practice_board_packets);practice_board_packets=NULL;
        memset(&practice_board_sink,0,sizeof(practice_board_sink));
        practice_board_ready=false;practice_board_key_live=false;return;
    }

    matrix_t matrix __attribute__((aligned(32)));practice_matrix(&matrix,0,0,0,1,1);
    if(practice_board_key_live&&practice_board_generation==practice_texture_generation&&
       practice_board_entry_pending==tutorial_state()->entry_pending&&
       !memcmp(matrix,practice_board_matrix,sizeof(matrix))&&!memcmp(practice_board_terrain,tutorial_state()->terrain,49))return;
    practice_board_entry_pending=tutorial_state()->entry_pending;
    memcpy(practice_board_matrix,matrix,sizeof(matrix));memcpy(practice_board_terrain,tutorial_state()->terrain,49);
    practice_board_generation=practice_texture_generation;practice_board_key_live=true;practice_board_ready=false;
    free(practice_board_packets);practice_board_packets=NULL;
    unsigned vertices=practice_draw_vertices,strips=practice_draw_strips,cached=practice_cached_draws,clipped=practice_clipped_draws;
    unsigned pass=practice_pass;
    size_t capacity=PRACTICE_BOARD_PACKET_INITIAL;
    if(capacity>PRACTICE_BOARD_PACKET_CAPACITY)capacity=PRACTICE_BOARD_PACKET_CAPACITY;
    practice_board_recording=true;
    for(;;) {
        memset(&practice_board_sink,0,sizeof(practice_board_sink));
        practice_board_packets=memalign(32,capacity*sizeof(pvr_vertex_t));
        practice_board_failed=!practice_board_packets;practice_board_error=0;
        if(practice_board_failed)break;
        assert(pvr_geometry_sink_init_memory(&practice_board_sink,practice_board_packets,capacity)==0);
        for(unsigned p=0;p<PRACTICE_PASS_COUNT&&!practice_board_failed;++p) {
            practice_pass=p;practice_material_current=~0u;
            practice_board_start[p]=practice_board_sink.emitted_vertices;
            unsigned before_v=practice_draw_vertices,before_s=practice_draw_strips;
            practice_draw_terrain_tiles();
            practice_board_count[p]=practice_board_sink.emitted_vertices-practice_board_start[p];
            practice_board_vertices[p]=practice_draw_vertices-before_v;practice_board_strips[p]=practice_draw_strips-before_s;
        }
        if(!practice_board_failed||practice_board_error!=ENOSPC||capacity==PRACTICE_BOARD_PACKET_CAPACITY)break;
        free(practice_board_packets);practice_board_packets=NULL;
        capacity*=2;
        if(capacity>PRACTICE_BOARD_PACKET_CAPACITY)capacity=PRACTICE_BOARD_PACKET_CAPACITY;
        practice_draw_vertices=vertices;practice_draw_strips=strips;practice_cached_draws=cached;practice_clipped_draws=clipped;
    }
    practice_board_ready=!practice_board_failed;practice_board_recording=false;practice_board_failed=false;
    size_t bytes=practice_board_sink.emitted_vertices*sizeof(pvr_vertex_t);
    pvr_vertex_t *compact=practice_board_ready&&bytes?memalign(32,bytes):NULL;
    if(compact)memcpy(compact,practice_board_packets,bytes);
    else practice_board_ready=false;
    free(practice_board_packets);practice_board_packets=compact;
    /* The recording sink must not retain the released scratch allocation. */
    practice_board_sink.destination.memory.vertices=compact;
    practice_board_sink.destination.memory.capacity=compact?bytes/sizeof(pvr_vertex_t):0;
    practice_pass=pass;practice_material_current=~0u;
    practice_draw_vertices=vertices;practice_draw_strips=strips;practice_cached_draws=cached;practice_clipped_draws=clipped;
    printf("DOTR BOARD PACKETS %s bytes=%lu scratch_bytes=%lu lighting=asset_baked\n",practice_board_ready?"READY":"FALLBACK",(unsigned long)(practice_board_sink.emitted_vertices*sizeof(pvr_vertex_t)),(unsigned long)(capacity*sizeof(pvr_vertex_t)));
}
#include "practice_shadows.inc"
static void practice_draw_world(unsigned pass) {
#ifdef __DREAMCAST__
    if(pass==PRACTICE_OPAQUE)practice_normal_profile_us=practice_shade_profile_us=0;
#endif
    if(pass==PRACTICE_OPAQUE)practice_projection_transforms=practice_projection_reuses=0;
    uint64_t start=timer_us_gettime64();practice_pass=pass;
    if(pass==PRACTICE_OPAQUE) {practice_draw_vertices=practice_draw_strips=practice_cached_draws=practice_clipped_draws=practice_batch_draws=0;practice_cpu_us=practice_terrain_us=practice_light_us=practice_effects_us=0;}
    const tutorial_state_t *battle=tutorial_state();
    /* Ta_Eff_114 uses stage intensity, leaving unit models at full light.
     * Keep the immutable normal-lighting packets for the settled board. */
    practice_stage_brightness=battle->control==TUTORIAL_DESTINY?battle->blackout:128;
    practice_material_current=~0u;
    if(practice_stage_brightness==128&&pass==PRACTICE_OPAQUE)practice_board_prepare();
    if(practice_stage_brightness) {
        if(practice_stage_brightness==128&&practice_board_ready) {
            if(practice_board_count[pass])assert(pvr_prim(practice_board_packets+practice_board_start[pass],practice_board_count[pass]*sizeof(pvr_vertex_t))==0);
            practice_draw_vertices+=practice_board_vertices[pass];practice_draw_strips+=practice_board_strips[pass];
            practice_material_current=~0u;
        } else practice_draw_terrain_tiles();
        practice_draw_crush_terrain();
    }
    practice_stage_brightness=128;
    practice_terrain_us+=timer_us_gettime64()-start;
    /* Preserve the authored centre and source board size while animating. */
    unsigned caster_side=0,caster_slot=0;
    bool activation=tutorial_activation_card(battle,&caster_side,&caster_slot);
    for(unsigned side=0;side<2;++side)for(unsigned i=0;i<11;++i) {
        const tutorial_unit_t *u=&battle->units[side][i];if(!u->active||!u->visible)continue;
        if(activation&&side==caster_side&&i==caster_slot)continue;
        if(tutorial_combo_owns_unit(battle,side,i))continue;
        if(battle->control==TUTORIAL_BATTLE&&!battle->battle_resolved) {
            const abbreviated_player_t *p=tutorial_battle_presentation();
            bool participant=(side==battle->battle_side&&i==battle->battle_attacker)||(!battle->battle.leader&&side!=battle->battle_side&&i==battle->battle_defender);
            unsigned mask=side==battle->battle_side?2u:1u;
            if(participant&&p->sequence.phase>=3&&(p->impact_live||p->return_live||p->return_visible||(p->sequence.config.destroy_mask&mask)))continue;
        }
        /* A face-up model does not replace its field card. Leaders have
         * their own source rose base and do not use ordinary card faces. */
        {
            unsigned alpha=tutorial_field_card_alpha(battle,side,i);
            bool live_stats=alpha==255&&pass==PRACTICE_BLEND&&i>0&&i<6&&(u->flags&4)&&tutorial_unit_stat_bonus(battle,u);
            if(alpha&&(pass==(alpha<255?PRACTICE_BLEND:PRACTICE_CUTOUT)||live_stats))practice_draw_board_card(u,side,i,false);
            if(!alpha&&battle->control==TUTORIAL_CRUSH)continue;
        }
        float reveal=i?tutorial_model_reveal(u,i):tutorial_entry_leader_alpha(battle);
        if(i>=6||!reveal)continue;
        float effect_scale=tutorial_reaction_model_scale(battle,side,i)*tutorial_combo_preview_model_scale(battle,side,i);
        if(!effect_scale)continue;
        if(!tutorial_has_model(u->card)||(battle->live&&!practice_campaign_unit_mesh[side][i]))continue;
        unsigned model=practice_model_id(u->card);
        if(!practice_meshes[model].bytes)continue;
        practice_pose_age=u->motion_frame;
        practice_placement_t placement=practice_model_placement(model,side,u->x,u->z);
        placement.x+=u->move_x;placement.z+=u->move_z;
        placement.y-=24*(1-reveal);
        placement.y+=tutorial_unit_elevation(battle,u);
        placement.scale*=effect_scale*(.45f+.55f*reveal);
        if(battle->control==TUTORIAL_REACTION) {
            reaction_unit_pose_t pose=tutorial_reaction_pose(battle,side,i);
            placement.x+=pose.x-(((int)u->x-3)*50.0f+u->move_x);
            placement.y+=pose.y;
            placement.z+=pose.z-(((int)u->z-3)*50.0f+u->move_z);
        }
        practice_draw_mesh(model,placement.x,placement.y,placement.z,placement.scale,practice_model_facing(side));
    }
    practice_cpu_us+=timer_us_gettime64()-start;
}
/* Serial output itself stalls emulation. Sample only after submission, at a
 * wall-clock interval, and capture timing before printing anything. */
static void practice_report_frame(uint64_t elapsed_us,uint64_t wait_us) {
    uint64_t now=timer_us_gettime64();
    if(practice_report_time&&now-practice_report_time<10000000)return;
    practice_report_time=now;
    const tutorial_state_t *t=tutorial_state();
    pvr_pipeline_status_t pipeline;
    if(pvr_get_pipeline_status(&pipeline)<0)return;
    pvr_stats_t stats;
    if(!pvr_get_stats(&stats))
        printf("DOTR TA last_measured_bytes=%lu peak_bytes=%lu capacity=1572864 blur_level=%u\n",
            (unsigned long)stats.vtx_buffer_used,(unsigned long)stats.vtx_buffer_used_max,t->blur_level);
    printf("DOTR BATTLE COST camera_moving=%u terrain_us=%llu\n",
        practice_camera_moving(&t->camera),(unsigned long long)practice_terrain_us);
    printf("DOTR EFFECTS enabled=%u self_shadow_us=%llu\n",DOTR_RENDER_EFFECTS,(unsigned long long)practice_effects_us);
    printf("DOTR SHADOW bytes=%lu triangles=%u omitted=%u\n",(unsigned long)practice_shadow_bytes,practice_shadow_triangles,practice_shadow_omitted);
    printf("DOTR FRAME us=%llu wait=%llu world=%llu completed=%llu faults=%lx vertices=%u clipped=%u batch=%u\n",
        (unsigned long long)elapsed_us,(unsigned long long)wait_us,
        (unsigned long long)practice_cpu_us,(unsigned long long)pipeline.completed_render_id,
        (unsigned long)pipeline.faults.mask,practice_draw_vertices,practice_clipped_draws,practice_batch_draws);
    printf("DOTR TUTORIAL lesson=%u step=%x control=%u msg=%u spell=%u:%u blocked=%x done=%u\n",
        t->lesson,tutorial_step(),t->control,t->message,t->spell_phase,t->spell_ticks,t->blocked,t->complete);
    printf("DOTR PROJECTION transformed=%u reused=%u scratch_bytes=%lu\n",practice_projection_transforms,
        practice_projection_reuses,(unsigned long)(practice_projection.capacity*sizeof(practice_projected_t)));
    printf("DOTR LIGHT frame_us=%llu cache_mode=%u batch=%u\n",(unsigned long long)practice_light_us,DOTR_RENDER_CACHE_MODE,PRACTICE_LIGHT_BATCH);
#ifdef __DREAMCAST__
    printf("DOTR LIGHT COST normals_us=%llu shading_us=%llu\n",
        (unsigned long long)practice_normal_profile_us,(unsigned long long)practice_shade_profile_us);
#endif
}
static const tutorial_message_t *tutorial_message(unsigned id) {
    for(unsigned i=0;i<TUTORIAL_MESSAGE_COUNT;++i)if(tutorial_messages[i].id==id)return &tutorial_messages[i];
    return NULL;
}
static void tutorial_text_scaled(unsigned id,float x,float y,float sx,float sy,uint32_t color) {
    const tutorial_message_t *m=tutorial_message(id);assert(m);
    for(unsigned i=0;i<m->count;++i) {
        const tutorial_glyph_t *g=&tutorial_glyphs[m->start+i];
        float u=(g->glyph%(TUTORIAL_FONT_WIDTH/24))*24,v=(g->glyph/(TUTORIAL_FONT_WIDTH/24))*24;
        quad(tutorial_maple_glyph[g->glyph]?&maple_header:&tutorial_font_header,x+g->x*sx,y+g->y*sy,g->width*sx,22*sy,u/TUTORIAL_FONT_WIDTH,v/TUTORIAL_FONT_HEIGHT,
             (u+g->width)/TUTORIAL_FONT_WIDTH,(v+22)/TUTORIAL_FONT_HEIGHT,color);
    }
}
static void practice_field_preview(unsigned field,float x,float y) {
    if (field >= 10) return;
    unsigned id=practice_terrain_models[field];
    const practice_batch_t *batch=&practice_meshes[id].batch;
    if(!practice_meshes[id].batch_spans||!practice_batch_packets||practice_batch_capacity<batch->capacity)return;
    matrix_t matrix __attribute__((aligned(32)));
    practice_field_matrix(&matrix,x,y,tutorial_state()->frame);
    pvr_frustum_t frustum;
    assert(pvr_frustum_init(&frustum,&matrix,x+3,(y+3)*(480.0f/448),x+93,(y+64)*(480.0f/448),10,1000)==0);
    const float (*bounds)[3]=practice_model_bounds[id];
    point_t lo={bounds[0][0],bounds[0][1],bounds[0][2],1};
    point_t hi={bounds[1][0],bounds[1][1],bounds[1][2],1};
    pvr_frustum_classification_t visibility;
    assert(pvr_frustum_classify_aabb(&frustum,&lo,&hi,&visibility)==0);
    if(visibility==PVR_FRUSTUM_OUTSIDE)return;
    /* A HUD viewport cannot use the board's full-screen hardware clip. Keep
     * whole meshes on SH4ZAM's batched path; split crossing triangles with
     * KOS's homogeneous clipper, preserving texture and color attributes. */
    for(unsigned pass=0;pass<PRACTICE_PASS_COUNT;++pass) {
        if(visibility==PVR_FRUSTUM_INSIDE) {
            size_t packets=0,vertices=0;
            assert(practice_batch_project(batch,pass,&matrix,practice_field_headers,
                practice_batch_packets,practice_batch_capacity,&packets,&vertices)==0);
            if(packets)assert(pvr_prim(practice_batch_packets,packets*sizeof(pvr_vertex_t))==0);
            practice_draw_vertices+=vertices;practice_draw_strips+=batch->count[pass];
            continue;
        }
        unsigned material=~0u;
        for(size_t i=0;i<batch->count[pass];++i) {
            const practice_batch_span_t *span=&batch->spans[batch->start[pass]+i];
            for(size_t j=2;j<span->count;++j) {
                pvr_vertex_t triangle[3] __attribute__((aligned(32)));
                for(unsigned k=0;k<3;++k) {
                    size_t index=span->first+j-2+k;
                    /* Preserve triangle-strip winding when expanding. */
                    if((j&1)&&k<2)index=span->first+j-1-k;
                    triangle[k]=batch->cache->vertices[index];
                    const point_t *v=&batch->cache->deform_vertices[index].position;
                    triangle[k].x=v->x;triangle[k].y=v->y;triangle[k].z=v->z;
                }
                pvr_frustum_clip_result_t result;
                assert(pvr_frustum_clip_triangle(practice_clip,PVR_FRUSTUM_CLIP_MAX_VERTICES,
                    triangle,&frustum,PVR_FRUSTUM_CLIP_ALL,&result)==0);
                if(!result.output_vertices)continue;
                if(material!=span->material) {
                    pvr_poly_hdr_t header;
                    material=span->material;
                    practice_material_header(&header,practice_field_headers,material);
                    assert(pvr_prim(&header,sizeof(header))==0);
                }
                assert(pvr_prim(practice_clip,result.output_vertices*sizeof(pvr_vertex_t))==0);
                practice_draw_vertices+=result.output_vertices;
                practice_draw_strips+=result.output_vertices/3;
            }
        }
    }
}
#include "duel_video.inc"
#include "spell_video.inc"
#include "crush_video.inc"
#include "practice_field_effects.inc"
static void practice_draw_world_effects(void) {
    const tutorial_state_t *t=tutorial_state();
    if(t->entry_tick>=DUEL_ENTRY_SUMMON&&t->entry_tick<DUEL_ENTRY_EFFECT_END) {
        unsigned age=t->entry_tick-DUEL_ENTRY_SUMMON;
        unsigned strength=age<18?age*11:(DUEL_ENTRY_EFFECT_END-t->entry_tick)*8;
        for(unsigned side=0;side<2;++side) {
            const tutorial_unit_t *leader=&t->units[side][0];
            matrix_t matrix __attribute__((aligned(32)));pvr_frustum_t frustum;
            practice_matrix(&matrix,((int)leader->x-3)*50.0f,tutorial_unit_elevation(t,leader)+5.2f,
                            ((int)leader->z-3)*50.0f,1,1);
            assert(pvr_frustum_init(&frustum,&matrix,0,0,640,480,10,1600)==0);
            assert(pvr_prim(&duel_additive_header,sizeof(duel_additive_header))==0);
            uint32_t light=side?0x8ab9ff:0xffcc86;
            spell_flare(&matrix,&frustum,9+age*.65f,23+age*1.6f,(strength<<24)|light,0);
            spell_flare(&matrix,&frustum,15+age*.5f,3+age*.48f,0,(strength/2<<24)|light);
        }
    }
    if(t->control==TUTORIAL_MOVE&&t->selected_unit<11) {
        unsigned side=SzDuel_GetTurnOwner();const DuelPlayer *p=DUEL_PLAYER(side);
        const tutorial_unit_t *u=&t->units[side][t->selected_unit];
        if(u->active&&u->visible&&(p->cursorX!=u->x||p->cursorZ!=u->z)&&tutorial_move_square(p->cursorX,p->cursorZ)) {
            /* SzDuel_DrawAllCard_Pipe copies the request at cursor y1 and
             * halves alpha. The committed unit/model never follows it. */
            tutorial_unit_t ghost=*u;ghost.x=p->cursorX;ghost.z=p->cursorZ;
            practice_draw_board_card(&ghost,side,t->selected_unit,true);
        }
    }
    spell_draw();
    if(t->control==TUTORIAL_HAND_DESTROY&&t->hand_destroy_ticks<HAND_DESTROY_TICKS) {
        unsigned side=SzDuel_GetTurnOwner();const DuelPlayer *p=DUEL_PLAYER(side);
        tutorial_unit_t card={.card=t->hand_destroy_card,.x=p->cursorX,.z=p->cursorZ};
        lesson_card_scatter(&card,side,t->hand_destroy_ticks,true);
    }
    if(t->control==TUTORIAL_REACTION&&t->reaction.kind!=TUTORIAL_ULTIMATE_RITUAL)
        lesson_reaction_draw();
}
static void practice_draw_overlay(void) {
    layer=100;const tutorial_state_t *t=tutorial_state();
    const practice_state_t *s=practice_state();
    if(t->blackout<128&&t->control!=TUTORIAL_DESTINY)
        rect(0,0,640,480,((128-t->blackout)*255/128)<<24);
    if(t->control==TUTORIAL_CRUSH)crush_draw();
    if(t->control==TUTORIAL_REVEAL)lesson_reveal_draw(t);
    if(t->control==TUTORIAL_DESTINY)lesson_destiny_draw(t);
    if(t->control==TUTORIAL_REACTION&&t->reaction.kind==TUTORIAL_ULTIMATE_RITUAL)
        lesson_reaction_draw();
    if(t->control==TUTORIAL_SPELL&&t->spell_phase==1&&t->spell_ticks==11)
        rect(0,0,640,480,0x6080c0ff);
    unsigned ritual_flash=lesson_ritual_flash_alpha(t);
    if(ritual_flash)rect(0,0,640,480,(ritual_flash<<24)|0xffffff);
    spell_activation_draw();
    lesson_win_effects(t);
    duel_draw_hud();
    /* SzDuel_DrawJoinFade draws after the windows and before dialogs.
     * The outer mode fade still covers both when resident draws it. */
    if(t->entry_fade)rect(0,0,640,480,(t->entry_fade*255/TUTORIAL_ENTRY_FADE_MAX)<<24);
    if(t->message_open&&!s->inspect&&!s->grave&&(t->control!=TUTORIAL_BATTLE||
       tutorial_battle_presentation()->auxiliary_ticks||t->battle_resolved)) {
        duel_tutorial_popup();
    }
    duel_draw_hint();
    practice_frame_drawn=tutorial_frame_token();
}
