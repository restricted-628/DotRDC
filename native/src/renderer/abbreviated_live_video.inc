/* Live native C604/C605 layers. All texture work is fenced before submission;
 * simulation snapshots advance only when tutorial_tick accepts a frame. */
#include "abbreviated_catalog.h"
#include "abbreviated_video.inc"
#include "abbreviated_impact_video.inc"
#include "abbreviated_destruction_video.inc"
#define ABBREVIATED_CARD_SINCOS abbreviated_sh4_sincos
#include "abbreviated_card_matrix.h"
#undef ABBREVIATED_CARD_SINCOS
static pvr_mem_reservation_t abbreviated_reservation;
static pvr_txr_surface_t abbreviated_surfaces[ABBREVIATED_TEXTURE_COUNT];
static pvr_poly_hdr_t crush_emitter_header,ritual_ring_header;
static bool fusion_particles_open(void);
static void fusion_particles_close(void);
typedef struct {
 unsigned revision,remaining[2];bool started,returning;
 matrix_t view;
 abbreviated_card_pose_t board[2],large[2],pose[2];
 abbreviated_particles_t particles;
 abbreviated_impact_frame_t impact;
 abbreviated_destruction_t destruction;
 abbreviated_destruction_frame_t destroyed;
} abbreviated_live_t;
static abbreviated_live_t *abbreviated_live;
static bool abbreviated_live_init(void) {
 size_t offsets[ABBREVIATED_TEXTURE_COUNT],bytes;
 texture_read_t jobs[ABBREVIATED_TEXTURE_COUNT];pvr_ptr_t textures[ABBREVIATED_TEXTURE_COUNT];
 for(unsigned i=0;i<ABBREVIATED_TEXTURE_COUNT;++i) {
  const __typeof__(abbreviated_textures[0]) *a=&abbreviated_textures[i];
  if(pvr_txr_surface_init(&abbreviated_surfaces[i],a->width,a->height,
   a->indexed?PVR_TXR_SURFACE_PAL8BPP:PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false)<0)return false;
 }
 if(pvr_txr_surface_plan_reservation(abbreviated_surfaces,ABBREVIATED_TEXTURE_COUNT,32,offsets,&bytes)<0)return false;
 /* The SDK planner admits texture metadata and absolute 32-byte alignment.
  * Reserve the larger sector spans separately; GD DMA needs only a 32-byte
  * aligned destination, not an absolute 2048-byte-aligned VRAM address. */
 bytes=0;
 for(unsigned i=0;i<ABBREVIATED_TEXTURE_COUNT;++i) {
  size_t span=abbreviated_textures[i].dma_bytes;
  if(!span||span%2048||span>8u*1024u*1024u-bytes)return false;
  offsets[i]=bytes;bytes+=span;
 }
 if(pvr_mem_reservation_alloc(&abbreviated_reservation,bytes)<0)return false;
 for(unsigned i=0;i<ABBREVIATED_TEXTURE_COUNT;++i) {
  const __typeof__(abbreviated_textures[0]) *a=&abbreviated_textures[i];pvr_txr_surface_t *s=&abbreviated_surfaces[i];
  if(s->byte_size!=a->bytes||a->dma_bytes!=((a->bytes+2047u)&~2047u)||
     offsets[i]+a->dma_bytes>bytes||
     (i+1<ABBREVIATED_TEXTURE_COUNT&&offsets[i]+a->dma_bytes>offsets[i+1])||
     pvr_txr_surface_bind_reservation(s,&abbreviated_reservation,offsets[i])<0)return false;
  jobs[i]=(texture_read_t){.path=a->path,.bytes=a->dma_bytes,.crc=a->crc,.destination=s->vram};textures[i]=s->vram;
 }
 if(!load_direct_batch(jobs,ABBREVIATED_TEXTURE_COUNT)||pvr_set_pal_entries(ABBREVIATED_PALETTE_START,abbreviated_palette,33)<0||
    pvr_set_pal_entries(609,fusion_palette_0,sizeof(fusion_palette_0)/sizeof(*fusion_palette_0))<0||
    pvr_set_pal_entries(514,fusion_palette_1,sizeof(fusion_palette_1)/sizeof(*fusion_palette_1))<0||
    pvr_set_pal_entries(544,fusion_palette_2,sizeof(fusion_palette_2)/sizeof(*fusion_palette_2))<0)return false;
 abbreviated_impact_headers_init(textures);abbreviated_destruction_headers_init(textures+5);
 pvr_poly_cxt_t emitter;
 pvr_poly_cxt_txr(&emitter,PVR_LIST_TR_POLY,PVR_TXRFMT_PAL8BPP|PVR_TXRFMT_8BPP_PAL(2)|PVR_TXRFMT_TWIDDLED,
                 128,64,textures[ABBREVIATED_CRUSH_TEXTURE],PVR_FILTER_BILINEAR);
 emitter.gen.culling=PVR_CULLING_NONE;
 emitter.depth.write=PVR_DEPTHWRITE_DISABLE;
 emitter.blend.src=PVR_BLEND_SRCALPHA;emitter.blend.dst=PVR_BLEND_ONE;
 pvr_poly_compile(&crush_emitter_header,&emitter);
 pvr_poly_cxt_txr(&emitter,PVR_LIST_TR_POLY,PVR_TXRFMT_PAL8BPP|PVR_TXRFMT_8BPP_PAL(2)|PVR_TXRFMT_TWIDDLED,
                 64,128,textures[ABBREVIATED_RITUAL_TEXTURE],PVR_FILTER_BILINEAR);
 emitter.gen.culling=PVR_CULLING_NONE;emitter.depth.write=PVR_DEPTHWRITE_DISABLE;
 emitter.txr.uv_clamp=PVR_UVCLAMP_UV;emitter.blend.src=PVR_BLEND_SRCALPHA;emitter.blend.dst=PVR_BLEND_ONE;
 pvr_poly_compile(&ritual_ring_header,&emitter);
 pvr_poly_cxt_txr(&emitter,PVR_LIST_TR_POLY,PVR_TXRFMT_PAL8BPP|PVR_TXRFMT_8BPP_PAL(2)|PVR_TXRFMT_TWIDDLED,
                 128,64,textures[FUSION_SPARK_TEXTURE],PVR_FILTER_BILINEAR);
 emitter.gen.culling=PVR_CULLING_NONE;
 emitter.depth.write=PVR_DEPTHWRITE_DISABLE;
 emitter.txr.uv_clamp=PVR_UVCLAMP_UV;emitter.blend.src=PVR_BLEND_SRCALPHA;emitter.blend.dst=PVR_BLEND_ONE;
 pvr_poly_compile(&fusion_spark_header,&emitter);
 printf("DOTR ABBREVIATED READY bytes=%lu palette=%u..%u\n",(unsigned long)bytes,ABBREVIATED_PALETTE_START,ABBREVIATED_PALETTE_START+32);
 abbreviated_live=calloc(1,sizeof(*abbreviated_live));
 if(!abbreviated_live)return false;
 if(fusion_particles_open())return true;
 free(abbreviated_live);abbreviated_live=NULL;
 return false;
}
static void abbreviated_live_release(void) {
 fusion_particles_close();
 release_surfaces("abbreviated",abbreviated_surfaces,ABBREVIATED_TEXTURE_COUNT,&abbreviated_reservation);
 free(abbreviated_live);abbreviated_live=NULL;
}
/* Native equivalent of Ex3d_GetPointOnScreen, using our prepared camera.
 * Screen offsets retain the source640x448 aspect and card distance800. */
static abbreviated_card_pose_t duel_card_screen_pose(const matrix_t *view,
 const practice_camera_pose_t *camera,float x,float y,float sx,float sy) {
 abbreviated_card_pose_t pose={.scale={sx,sy},.rotation={0,65536,65536},
  .look={-(int)(camera->polar[2]/PRACTICE_ANGLE),0x4000-(int)(camera->polar[1]/PRACTICE_ANGLE),0}};
 float depth=(*view)[3][3];
 float tx=((*view)[3][0]-320*depth)/800;
 float ty=(240*depth-(*view)[3][1])/(800*.94f*480/448);
 for(unsigned j=0;j<3;++j) {
  float forward=(*view)[j][3];
  float right=((*view)[j][0]-320*forward)/800;
  float up=(240*forward-(*view)[j][1])/(800*.94f*480/448);
  pose.position[j]=right*(x-tx)+up*(-y-ty)+forward*(800-depth);
 }
 return pose;
}
static void duel_card_pose_draw_style(const matrix_t *view,const abbreviated_card_pose_t *pose,
 unsigned card,unsigned owner,float height,uint32_t color,bool large,int bonus) {
 matrix_t model __attribute__((aligned(32))),matrix __attribute__((aligned(32)));
 abbreviated_card_model(model,pose);abbreviated_card_matrix_multiply(matrix,*view,model);
 const pvr_vertex_t in[3] __attribute__((aligned(32)))={{.flags=PVR_CMD_VERTEX,.x=-128,.y=184},{.flags=PVR_CMD_VERTEX,.x=128,.y=184},{.flags=PVR_CMD_VERTEX_EOL,.x=-128,.y=-184}};
 pvr_vertex_t out[3] __attribute__((aligned(32)));pvr_geometry_stream_t stream={.vertices=in,.vertex_count=3,.stride=sizeof(*in)};
 if(pvr_geometry_project(out,3,&stream,&matrix,NULL)<0)return;
 bool back=(out[1].x-out[0].x)*(out[2].y-out[0].y)-(out[1].y-out[0].y)*(out[2].x-out[0].x)<0;
 if(back)for(unsigned row=0;row<4;++row)matrix[0][row]=-matrix[0][row];
 if(!card_projection_begin(&matrix,height))return;
 if(card==CARD_NONE) {
  if(back)duel_card_tinted(0,owner,true,false,0,0,0,256,368,color);
  else duel_sprite(1,owner*128,256,120,180,0,0,256,368,color);
 }
 else duel_card_with_bonus(card,owner,back,large,0,0,0,256,368,color,bonus);
 card_projection_end();
}
static void duel_card_pose_draw(const matrix_t *view,const abbreviated_card_pose_t *pose,
 unsigned card,unsigned owner,float height,uint32_t color) {
 duel_card_pose_draw_style(view,pose,card,owner,height,color,true,0);
}
static void abbreviated_live_prepare(void) {
 const tutorial_state_t *t=tutorial_state();const abbreviated_player_t *p=tutorial_battle_presentation();
 if(t->control!=TUTORIAL_BATTLE||t->battle_resolved) {abbreviated_live->started=false;abbreviated_live->revision=0;return;}
 if(abbreviated_live->revision==t->revision)return;
 abbreviated_live->revision=t->revision;
 if(!p->impact_visible&&!p->return_visible)return;
 if(!abbreviated_live->started) {
  abbreviated_live->started=true;abbreviated_live->returning=false;
  abbreviated_live->particles=(abbreviated_particles_t){.seed=1+t->battles};
  abbreviated_destruction_begin(&abbreviated_live->destruction,1+t->battles);
  practice_matrix(&abbreviated_live->view,0,0,0,1,1);
  for(unsigned i=0;i<(p->sequence.config.leader?1u:2u);++i) {
   unsigned side=t->battle_side^i,slot=i?t->battle_defender:t->battle_attacker;
   const tutorial_unit_t *u=&t->units[side][slot];
   abbreviated_live->board[i]=(abbreviated_card_pose_t){.position={((int)u->x-3)*50.0f,5.01f+tutorial_unit_elevation(t,u),((int)u->z-3)*50.0f},
    .scale={.1f,.1f},.rotation={-16384,(side?32768:0)+((u->flags&8)?16384:0),0}};
   abbreviated_live->large[i]=duel_card_screen_pose(&abbreviated_live->view,&t->camera.current,i?150:-150,0,1,1);
   abbreviated_live->pose[i]=abbreviated_live->board[i];abbreviated_live->remaining[i]=20;
  }
 }
 if(p->impact_visible) {
  for(unsigned i=0;i<(p->sequence.config.leader?1u:2u);++i)while(abbreviated_live->remaining[i]>p->impact.remaining[i])
   abbreviated_live->remaining[i]=abbreviated_card_step(&abbreviated_live->pose[i],&abbreviated_live->large[i],abbreviated_live->remaining[i]);
  abbreviated_live->impact=abbreviated_impact_prepare(&abbreviated_live->particles,&p->impact_frame);
 }
 if(p->return_visible) {
  if(!abbreviated_live->returning) {
   abbreviated_live->returning=true;
   for(unsigned i=0;i<(p->sequence.config.leader?1u:2u);++i)abbreviated_live->remaining[i]=20;
  }
  for(unsigned i=0;i<(p->sequence.config.leader?1u:2u);++i)while(abbreviated_live->remaining[i]>p->returning.remaining[i])
   abbreviated_live->remaining[i]=abbreviated_card_step(&abbreviated_live->pose[i],&abbreviated_live->board[i],abbreviated_live->remaining[i]);
  abbreviated_destruction_prepare(&abbreviated_live->destruction,&p->return_frame,&abbreviated_live->destroyed);
 }
}
static void abbreviated_live_draw(void) {
 const tutorial_state_t *t=tutorial_state();const abbreviated_player_t *p=tutorial_battle_presentation();
 if(t->control!=TUTORIAL_BATTLE||t->battle_resolved||(!p->impact_visible&&!p->return_visible))return;
 assert(abbreviated_live->started&&abbreviated_live->revision==t->revision);
 for(unsigned i=0;i<(p->sequence.config.leader?1u:2u);++i) {
  float height=p->return_visible?p->return_frame.height[i]:368;
  duel_card_pose_draw(&abbreviated_live->view,&abbreviated_live->pose[i],t->battle_cards[i],t->battle_side^i,height,0xffffffff);
 }
 if(p->impact_visible)abbreviated_draw_impact(&abbreviated_live->particles,&abbreviated_live->impact,t->battle.damage);
 if(p->return_visible)abbreviated_draw_destruction(&abbreviated_live->destroyed);
}
