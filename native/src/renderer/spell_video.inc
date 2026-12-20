/* C601 activation shares the source atlas and primitive shapes with C604.
 * Keep particle/pose preparation separate from draws; no new VRAM surfaces. */
#include <sh4der/sh4der_bloom.h>

static struct {
 bool started;unsigned revision,remaining,fx_ticks;
 matrix_t view;
 abbreviated_card_pose_t pose,target;
 abbreviated_particles_t particles;
} spell_live;
typedef struct {abbreviated_pvr_impact_t pvr;unsigned rings;uint32_t ray_rgb;} spell_submit_t;
static void spell_activation_submit(const abbreviated_fx_quad_t *source,void *context) {
 spell_submit_t *s=context;abbreviated_fx_quad_t q=*source;
 if(q.kind==ABBREVIATED_SLASH)return;
 /* C601 stores BGRA e0,80,80,alpha; its inner ring uses80,e0,e0. */
 q.rgb=q.kind==ABBREVIATED_RAYS?s->ray_rgb:
       q.kind==ABBREVIATED_RING&&s->rings++<30?0xe0e080:0x8080e0;
 abbreviated_impact_submit(&q,&s->pvr);
}
static void spell_activation_draw(void) {
 const tutorial_state_t *t=tutorial_state();
 unsigned side,slot;
 if(!tutorial_activation_card(t,&side,&slot)) {spell_live.started=false;return;}
 const tutorial_unit_t *u=&t->units[side][slot];
 const spell_activation_t *a=&t->activation;
 if(!spell_live.started) {
  spell_live.started=true;spell_live.revision=~0u;spell_live.remaining=20;spell_live.fx_ticks=0;
  spell_live.particles=(abbreviated_particles_t){.seed=1+t->spells};
  abbreviated_particles_reset(&spell_live.particles,0);
  practice_matrix(&spell_live.view,0,0,0,1,1);
  spell_live.pose=(abbreviated_card_pose_t){.position={((int)u->x-3)*50.0f,5.01f+tutorial_unit_elevation(t,u),((int)u->z-3)*50.0f},
   .scale={.1f,.1f},.rotation={-16384,(side?32768:0)+((u->flags&8)?16384:0),0}};
  spell_live.target=duel_card_screen_pose(&spell_live.view,&t->camera.current,0,0,1,1);
 }
 if(spell_live.revision!=t->revision) {
  spell_live.revision=t->revision;
  while(spell_live.remaining>a->remaining)
   spell_live.remaining=abbreviated_card_step(&spell_live.pose,&spell_live.target,spell_live.remaining);
  if(!spell_live.remaining) {
   memset(spell_live.pose.rotation,0,sizeof(spell_live.pose.rotation));
   spell_live.pose.scale[0]=spell_live.pose.scale[1]=a->draw_card_scale;
  }
  unsigned ticks=a->tick>=29?a->tick-28:0;
  while(spell_live.fx_ticks<ticks) {
   for(unsigned i=0;i<60;++i)for(unsigned k=0;k<3;++k)spell_live.particles.sparks[i][k]*=1.17f;
   ++spell_live.fx_ticks;
  }
 }
 /* Resolve the card layers first, then the activation overlay in the ordered TR pass. */
 duel_card_pose_draw(&spell_live.view,&spell_live.pose,u->card,side,368,((a->draw_alpha*255/128)<<24)|0xffffff);
 if(a->draw_effect) {
  abbreviated_impact_frame_t f={.active=true,.state={.scale=a->draw_scale,.alpha=a->draw_burst,
   .spark_alpha=a->draw_spark,.ray_alpha=a->draw_ray,.ring_alpha={a->draw_ring[0],a->draw_ring[1]},.rotation=a->draw_rotation}};
  sh4der_blade_frame_t energy;
  dotrdc_energy_prepare(&energy,a->tick);
  spell_submit_t s={.pvr={.material=~0u},.ray_rgb=dotrdc_energy_color(&energy,.5f,0x8080e0)};
  abbreviated_effect_matrix(&s.pvr.impact,320,a->draw_scale);
  abbreviated_impact_geometry(&spell_live.particles,&f,spell_activation_submit,&s);
 }
}
/* Native PVR reconstruction of C500's falling bolt, six radial arcs and
 * rings. Ribbons face the camera with world-space widths. */
static void spell_segment(const pvr_frustum_t *frustum,float x0,float y0,float z0,float x1,float y1,float z1,
                          uint32_t color0,uint32_t color1,float half_width) {
 pvr_vertex_t in[2] __attribute__((aligned(32)))={
  {.flags=PVR_CMD_VERTEX,.x=x0,.y=y0,.z=z0,.argb=color0},
  {.flags=PVR_CMD_VERTEX_EOL,.x=x1,.y=y1,.z=z1,.argb=color1}};
 pvr_vertex_t out[2] __attribute__((aligned(32)));
 pvr_frustum_segment_result_t clip;
 assert(pvr_frustum_clip_segment(out,in,frustum,PVR_FRUSTUM_CLIP_ARGB,&clip)==0);
 if(!clip.visible)return;
 float dx=out[1].x-out[0].x,dy=out[1].y-out[0].y;
 float length=shz_sqrtf(dx*dx+dy*dy);if(length<.001f)return;
 float nx=-dy/length,ny=dx/length;
 pvr_vertex_t v[4] __attribute__((aligned(32)));
 for(unsigned i=0;i<4;++i) {
  v[i]=out[i/2];float width=(i&1?-1:1)*half_width*800*v[i].z;
  v[i].x+=width*nx;v[i].y+=width*ny;
  v[i].flags=i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX;
 }
 assert(pvr_prim(v,sizeof(v))==0);
}
/* C500 0x01e028e8..0x01e029dc: the three flared rings share inner
 * radius .1 and base height 0. The textured GS shell is approximated
 * by a native additive strip with the same outer radius and height. */
static void spell_flare(const matrix_t *m,const pvr_frustum_t *frustum,float radius,float height,uint32_t inner,uint32_t outer) {
 enum { segments=30,vertices=2*(segments+1) };
 point_t lo={.x=-radius,.y=0,.z=-radius},hi={.x=radius,.y=height,.z=radius};
 pvr_frustum_classification_t visibility;
 assert(pvr_frustum_classify_aabb(frustum,&lo,&hi,&visibility)==0);
 if(visibility==PVR_FRUSTUM_OUTSIDE)return;
 pvr_vertex_t in[vertices] __attribute__((aligned(32))),out[vertices] __attribute__((aligned(32)));
 for(unsigned i=0;i<=segments;++i) {
  shz_sincos_t angle=shz_sincosu16((uint16_t)(i*65536u/segments));
  in[2*i]=(pvr_vertex_t){.flags=PVR_CMD_VERTEX,.x=.1f*angle.cos,.z=.1f*angle.sin,.argb=inner};
  in[2*i+1]=(pvr_vertex_t){.flags=i==segments?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
   .x=radius*angle.cos,.y=height,.z=radius*angle.sin,.argb=outer};
 }
 if(visibility==PVR_FRUSTUM_INSIDE) {
  pvr_geometry_stream_t stream={.vertices=in,.vertex_count=vertices,.stride=sizeof(in[0])};
  assert(pvr_geometry_project(out,vertices,&stream,m,NULL)==0);
  assert(pvr_prim(out,sizeof(out))==0);
  return;
 }
 for(unsigned i=2;i<vertices;++i) {
  const pvr_vertex_t triangle[3] __attribute__((aligned(32)))={in[i-2],in[i-1],in[i]};
  pvr_frustum_clip_result_t result;
  assert(pvr_frustum_clip_triangle(out,vertices,triangle,frustum,PVR_FRUSTUM_CLIP_ARGB,&result)==0);
  if(result.output_vertices)assert(pvr_prim(out,result.output_vertices*sizeof(*out))==0);
 }
}
static void spell_ring(const matrix_t *m,const pvr_frustum_t *frustum,unsigned ring,uint32_t inner,uint32_t outer) {
 static const float radii[]={34,37,40},heights[]={28,21,14};
 spell_flare(m,frustum,radii[ring],heights[ring],inner,outer);
}
/* C509 sends three curved trails with a blue-gray core. Sample a short
 * history along each arc for native camera-facing ribbons. */
static void lesson_damage_trails(const pvr_frustum_t *frustum,const sh4der_blade_frame_t *energy,
                                 float x,float z,unsigned age) {
    const float length=shz_sqrtf(x*x+z*z);
    const float inv=length>0?1/length:0;
    const float cross_x=-z*inv,cross_z=x*inv;
    for(int trail=-1;trail<=1;++trail) {
        float previous[3]={0};
        for(unsigned sample=0;sample<=6;++sample) {
            float tick=(float)age-1.5f*sample-trail*1.5f;
            float progress=shz_fminf(1,shz_fmaxf(0,tick/C509_IMPACT_TICK));
            float arc=4*progress*(1-progress);
            float spread=trail*arc*24;
            float point[3]={shz_fmaf(x,1-progress,cross_x*spread),
                20+arc*(45-8*trail),shz_fmaf(z,1-progress,cross_z*spread)};
            if(sample&&tick>0&&progress<1) {
                unsigned alpha=180-24*sample;
                uint32_t head=dotrdc_energy_color(energy,(sample-1)/6.0f,((alpha+24)<<24)|0x80a0c0);
                uint32_t tail=(alpha<<24)|0x7090b0;
                spell_segment(frustum,previous[0],previous[1],previous[2],point[0],point[1],point[2],
                              head,tail,5-.6f*sample);
            }
            memcpy(previous,point,sizeof(previous));
        }
    }
}

/* Keep C509 and C620 above their board fade in the ordered overlay. */
static void lesson_win_effects(const tutorial_state_t *t) {
    if(t->control==TUTORIAL_EXODIA&&t->exodia.tick>=EXODIA_FIRST_PULSE) {
        const unsigned side=t->exodia.side;
        assert(pvr_prim(&duel_additive_header,sizeof(duel_additive_header))==0);
        for(unsigned i=0;i<5;++i) {
            unsigned start=EXODIA_FIRST_PULSE+i*EXODIA_CUE_INTERVAL;
            if(t->exodia.tick<start||t->exodia.tick-start>=EXODIA_PULSE_UPDATES)continue;
            unsigned age=t->exodia.tick-start;
            const tutorial_unit_t *u=&t->units[side][i==4?0:t->exodia.slots[3-i]];
            matrix_t m __attribute__((aligned(32)));pvr_frustum_t frustum;
            practice_matrix(&m,((int)u->x-3)*50.0f,5,((int)u->z-3)*50.0f,1,1);
            assert(pvr_frustum_init(&frustum,&m,0,0,640,480,10,1600)==0);
            bool leader=i==4;
            unsigned alpha=age<8?(age+1)*25:(EXODIA_PULSE_UPDATES-age)*200/(EXODIA_PULSE_UPDATES-8);
            sh4der_blade_frame_t energy;dotrdc_energy_prepare(&energy,age);
            uint32_t hot=dotrdc_energy_color(&energy,.4f,(alpha<<24)|0xffe7a0);
            uint32_t edge=(alpha/3<<24)|0xf88e28;
            float radius=leader?20+age*1.4f:11+age*.85f;
            float height=leader?70+age*2.8f:25+age*2.5f;
            spell_flare(&m,&frustum,radius,leader?32:18,hot,edge);
            spell_segment(&frustum,0,4,0,0,height,0,(alpha<<24)|0xffffe8,edge,leader?9:3);
            for(unsigned ray=0;ray<5;++ray) {
                shz_sincos_t a=shz_sincosu16((uint16_t)(ray*65536u/5+age*500u));
                spell_segment(&frustum,4*a.cos,4,4*a.sin,radius*a.cos,height*.8f,radius*a.sin,hot,edge,leader?2.4f:1.4f);
            }
        }
    }
    if(t->control==TUTORIAL_BATTLE&&t->battle_resolved&&
       t->battle_post_ticks>C509_START_TICK&&t->battle_post_ticks<C509_DAMAGE_TICK) {
        unsigned side=t->battle_effect_damage[0]?0:1;
        const tutorial_unit_t *target=&t->units[side][0];
        matrix_t m __attribute__((aligned(32)));pvr_frustum_t frustum;
        practice_matrix(&m,((int)target->x-3)*50.0f,5,((int)target->z-3)*50.0f,1,1);
        assert(pvr_frustum_init(&frustum,&m,0,0,640,480,10,1600)==0);
        unsigned age=t->battle_post_ticks-C509_START_TICK;
        sh4der_blade_frame_t energy;
        dotrdc_energy_prepare(&energy,age);
        assert(pvr_prim(&duel_additive_header,sizeof(duel_additive_header))==0);
        if(age<C509_IMPACT_TICK+10)
            lesson_damage_trails(&frustum,&energy,((int)t->battle_effect_x-target->x)*50.0f,
                                 ((int)t->battle_effect_z-target->z)*50.0f,age);
        if(age>=C509_IMPACT_TICK) {
            unsigned hit=age-C509_IMPACT_TICK;
            unsigned alpha=hit<3?84*(hit+1):(45-age)*12;
            uint32_t hot=dotrdc_energy_color(&energy,0,(alpha<<24)|0xffe6c0);
            uint32_t edge=(alpha/3<<24)|0xcd6c52;
            float radius=10+hit*1.8f;
            spell_flare(&m,&frustum,radius,24+hit,hot,edge);
            for(unsigned ray=0;ray<6;++ray) {
                shz_sincos_t dir=shz_sincosu16((uint16_t)(ray*65536u/6+hit*113u));
                spell_segment(&frustum,0,19,0,radius*dir.cos,24+2.0f*hit,radius*dir.sin,hot,edge,1.6f);
            }
            abbreviated_draw_counter(-(int)t->battle_effect_damage[side],320,alpha*128/255);
        }
    }
}
static void spell_draw(void) {
 const tutorial_state_t *t=tutorial_state();
 unsigned targets=t->spell_targets,tick=t->spell_ticks;
 if(t->control==TUTORIAL_BATTLE&&tutorial_battle_presentation()->auxiliary_ticks) {
  unsigned packed=t->battle_aux_unit;targets=1u<<((packed>>8)*11+(packed&255));tick=30-tutorial_battle_presentation()->auxiliary_ticks;
 } else if(t->control!=TUTORIAL_SPELL||t->spell_phase!=1)return;
 sh4der_blade_frame_t energy;
 dotrdc_energy_prepare(&energy,tick);
 uint32_t bolt_top=dotrdc_energy_color(&energy,0,0xff80ffff);
 uint32_t bolt_tip=dotrdc_energy_color(&energy,1,0xff80ffff);
 uint32_t arc[6],ring_color[3];
 unsigned age=tick>11?tick-11:0,alpha=255-age*4,fade=age<16?255-age*16:0;
 for(unsigned i=0;i<6;++i)arc[i]=dotrdc_energy_color(&energy,i/5.0f,(alpha<<24)|0x60a0a0);
 for(unsigned i=0;i<3;++i)ring_color[i]=dotrdc_energy_color(&energy,i/2.0f,(fade<<24)|0x804080);
 pvr_poly_cxt_t c;pvr_poly_hdr_t hdr;
 pvr_poly_cxt_col(&c,PVR_LIST_TR_POLY);c.gen.culling=PVR_CULLING_NONE;
 c.depth.write=PVR_DEPTHWRITE_DISABLE;c.blend.src=PVR_BLEND_SRCALPHA;c.blend.dst=PVR_BLEND_ONE;
 pvr_poly_compile(&hdr,&c);assert(pvr_prim(&hdr,sizeof(hdr))==0);
 for(unsigned s=0;s<2;++s)for(unsigned i=1;i<6;++i)if(targets&(1u<<(s*11+i))) {
  const tutorial_unit_t *u=&t->units[s][i];matrix_t m __attribute__((aligned(32)));pvr_frustum_t frustum;
  practice_matrix(&m,((int)u->x-3)*50.0f+u->move_x,5,((int)u->z-3)*50.0f+u->move_z,1,1);
  assert(pvr_frustum_init(&frustum,&m,0,0,640,480,10,1600)==0);
  unsigned f=tick;
  if(f<=10) {float h=200-20*(float)f;spell_segment(&frustum,0,h+80,0,0,h,0,bolt_top,bolt_tip,.75f);}
  else {
   for(unsigned arm=0;arm<6;++arm) {
    float a=arm*1.0471975512f;shz_sincos_t direction=shz_sincosf(a);float px=0,py=25,pz=0;
    for(unsigned segment=1;segment<=5;++segment) {
     unsigned seed=arm*137+segment*31;
     unsigned sample=f/4;
     unsigned hash=(sample*73+seed)*2654435761u;
     unsigned next=((sample+1)*73+seed)*2654435761u;
     float lerp=(f%4)*.25f;
     float sideways=shz_fmaf((int)((next>>24)&15)-(int)((hash>>24)&15),lerp,(hash>>24)&15);
     float vertical=shz_fmaf((int)((next>>16)&15)-(int)((hash>>16)&15),lerp,(hash>>16)&15);
     float jitter=(sideways-7)*.65f;
     float distance=segment*8;float x=direction.cos*distance+direction.sin*jitter,z=direction.sin*distance-direction.cos*jitter;
     float y=25+(vertical-7)*1.5f;
     spell_segment(&frustum,px,py,pz,x,y,z,arc[segment-1],arc[segment],.35f);px=x;py=y;pz=z;
    }
   }
   if(fade)for(unsigned ring=0;ring<3;++ring)
    spell_ring(&m,&frustum,ring,(ring_color[ring]&0xffffff)|(fade/4<<24),ring_color[ring]);
  }
 }
}

typedef struct {
 float radius[2],height[2],u_max;
 uint32_t color[2];
 unsigned segments;
} lesson_band_t;
static void lesson_band_draw(const matrix_t *m,const pvr_frustum_t *frustum,const lesson_band_t *band) {
 float radius=shz_fmaxf(shz_fabsf(band->radius[0]),shz_fabsf(band->radius[1]));
 point_t low={.x=-radius,.y=shz_fminf(band->height[0],band->height[1]),.z=-radius};
 point_t high={.x=radius,.y=shz_fmaxf(band->height[0],band->height[1]),.z=radius};
 pvr_frustum_classification_t visibility;
 assert(pvr_frustum_classify_aabb(frustum,&low,&high,&visibility)==0);
 if(visibility==PVR_FRUSTUM_OUTSIDE)return;
 shz_sincos_t left=shz_sincosu16(0);
 for(unsigned i=0;i<band->segments;++i) {
  shz_sincos_t right=shz_sincosu16((uint16_t)((i+1)*65536u/band->segments));
  pvr_vertex_t v[4] __attribute__((aligned(32)));
  for(unsigned j=0;j<4;++j) {
   unsigned edge=j>>1;
   shz_sincos_t direction=(j&1)?right:left;
   v[j]=(pvr_vertex_t){.flags=j==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,.x=band->radius[edge]*direction.cos,
    .y=band->height[edge],.z=band->radius[edge]*direction.sin,.u=(j&1)?band->u_max:0,.v=edge,.argb=band->color[edge]};
  }
  left=right;
  if(visibility==PVR_FRUSTUM_INSIDE) {
   pvr_geometry_stream_t stream={.vertices=v,.vertex_count=4,.stride=sizeof(*v)};
   pvr_vertex_t out[4] __attribute__((aligned(32)));
   assert(pvr_geometry_project(out,4,&stream,m,NULL)==0);
   assert(pvr_prim(out,sizeof(out))==0);
  } else {
   for(unsigned triangle=0;triangle<2;++triangle) {
    pvr_vertex_t in[3] __attribute__((aligned(32)))={v[triangle?2:0],v[1],v[triangle?3:2]};
    pvr_vertex_t out[PVR_FRUSTUM_CLIP_MAX_VERTICES] __attribute__((aligned(32)));
    pvr_frustum_clip_result_t clip;
    assert(pvr_frustum_clip_triangle(out,PVR_FRUSTUM_CLIP_MAX_VERTICES,in,frustum,
                PVR_FRUSTUM_CLIP_UV|PVR_FRUSTUM_CLIP_ARGB,&clip)==0);
    if(clip.output_vertices)assert(pvr_prim(out,clip.output_vertices*sizeof(*out))==0);
   }
  }
 }
}

/* C613 and C513 reuse the same atlas. Keep both footprint rings above
 * the board, with a small SH4DER-modulated spark budget for each cue. */
static void lesson_reveal_draw(const tutorial_state_t *t) {
 unsigned tick=t->reveal_ticks;
 if(!tick||(tick>LEADER_REVEAL_BURST&&tick<=LEADER_REVEAL_TARGET)||tick>LEADER_REVEAL_FLIP)return;
 bool leader=tick<=LEADER_REVEAL_BURST;
 unsigned age=leader?tick:tick-LEADER_REVEAL_TARGET;
 unsigned duration=leader?LEADER_REVEAL_BURST:LEADER_REVEAL_FLIP-LEADER_REVEAL_TARGET;
 const tutorial_unit_t *u=leader?&t->units[t->moving_side^1][0]:&t->units[t->moving_side][t->moving_slot];
 matrix_t matrix __attribute__((aligned(32)));pvr_frustum_t frustum;
 practice_matrix(&matrix,((int)u->x-3)*50.0f,5+tutorial_unit_elevation(t,u),((int)u->z-3)*50.0f,1,1);
 assert(pvr_frustum_init(&frustum,&matrix,0,0,640,480,10,1600)==0);
 const pvr_poly_hdr_t *ring=&abbreviated_impact_headers[ABBREVIATED_RING_TEXTURE];
 assert(pvr_prim(ring,sizeof(*ring))==0);
 unsigned alpha=(duration+1-age)*6;
 sh4der_blade_frame_t energy;dotrdc_energy_prepare(&energy,age);
 uint32_t color=dotrdc_energy_color(&energy,.5f,(alpha<<24)|0x6070d0);
 float scale=shz_fminf(1,.1f+age*.3f);
 for(unsigned i=0;i<2;++i) {
  float outer=(28+4*i)*scale;
  lesson_band_t band={.radius={outer*.65f,outer},.height={1+age*.3f,10+i*3},
                      .u_max=1,.color={color,color},.segments=30};
  lesson_band_draw(&matrix,&frustum,&band);
 }
 assert(pvr_prim(&duel_additive_header,sizeof(duel_additive_header))==0);
 for(unsigned spark=0;spark<12;++spark) {
  shz_sincos_t dir=shz_sincosu16((uint16_t)(spark*65536u/12+age*198u));
  float d=(14+age*(.8f+.18f*(spark%3)))*scale;
  float height=5+age*(1.7f+.44f*(spark%4));
  spell_segment(&frustum,dir.cos*d,height,dir.sin*d,dir.cos*d*.85f,height-5,dir.sin*d*.85f,color,color&0xffffff,1.2f);
 }
}

/* C625 draws the current BGR 0xe0,0x50,0x80 flash before updating its
 * alpha. Premultiply against GS unity (128) for the PVR additive list. */
static void lesson_destiny_flash(unsigned age) {
 unsigned alpha=age==1?255:age<=34?(age&1?64:128):128-8*(age-34);
 unsigned r=alpha,g=80*alpha/128,b=224*alpha/128;
 if(b>255)b=255;
 quad(&duel_additive_header,0,0,640,480,0,0,0,0,0xff000000|(r<<16)|(g<<8)|b);
}

/* C625 opens in the sky, then cuts to the leader at the retail cue. */
static void lesson_destiny_draw(const tutorial_state_t *t) {
 if(t->destiny_tick<=DESTINY_CHILD_START||t->destiny_tick>DESTINY_RESTORE)return;
 unsigned age=t->destiny_tick-DESTINY_CHILD_START;
 lesson_destiny_flash(age);
 if(t->destiny_tick==DESTINY_RESTORE)return;
 unsigned alpha=age<20?age*6:(DESTINY_CHILD_TICKS-age)*4;
 sh4der_blade_frame_t energy;dotrdc_energy_prepare(&energy,age);
 if(age<20) {
  abbreviated_pvr_impact_t p={.material=~0u};
  abbreviated_effect_matrix(&p.impact,320,1);
  for(unsigned ray=0;ray<12;++ray) {
   shz_sincos_t dir=shz_sincosu16((uint16_t)(ray*65536u/12+age*187u));
   float r=55+age*5.0f;
   abbreviated_fx_quad_t q={.kind=ABBREVIATED_RAYS,.texture=ABBREVIATED_RAY_TEXTURE,
       .rgb=dotrdc_energy_color(&energy,.35f,0x8050e0),.alpha=alpha};
   for(unsigned i=0;i<4;++i) {
    float length=i&2?r:15,width=i&1?10:-10;
    q.vertices[i].x=dir.cos*length-dir.sin*width;
    q.vertices[i].y=dir.sin*length+dir.cos*width;
    q.vertices[i].u=i&1?31.5f:.5f;q.vertices[i].v=i&2?63.5f:.5f;
   }
   abbreviated_impact_submit(&q,&p);
  }
 } else {
  unsigned side=SzDuel_GetTurnOwner();
  const tutorial_unit_t *leader=&t->units[side][0];
  matrix_t matrix __attribute__((aligned(32)));pvr_frustum_t frustum;
  practice_matrix(&matrix,((int)leader->x-3)*50.0f,5,((int)leader->z-3)*50.0f,1,1);
  assert(pvr_frustum_init(&frustum,&matrix,0,0,640,480,10,1600)==0);
  assert(pvr_prim(&duel_additive_header,sizeof(duel_additive_header))==0);
  uint32_t hot=dotrdc_energy_color(&energy,.35f,(alpha<<24)|0xd0c0ff);
  spell_flare(&matrix,&frustum,24+(age-20)*1.6f,48,hot,0x5050d0);
  spell_segment(&frustum,0,0,0,0,160,0,hot,hot&0xffffff,8);
 }
}

/* Mirror Force's C034 dome. Keep the source profile and gradient
 * with six bands and one additive coverage pass on PVR2. */
static void mirror_flash_dome(const matrix_t *m,const pvr_frustum_t *frustum,
                              const sh4der_blade_frame_t *energy,unsigned alpha) {
 enum {bands=6,segments=12};
 for(unsigned i=0;i<bands;++i) {
  lesson_band_t band={.segments=segments};
  for(unsigned edge=0;edge<2;++edge) {
   unsigned level=i+edge;
   shz_sincos_t direction=shz_sincosu16((uint16_t)(level*16384u/bands));
   band.radius[edge]=35*(bands-level)/(float)bands;
   band.height[edge]=16*direction.sin;
   unsigned opacity=alpha*level/bands;
   band.color[edge]=dotrdc_energy_color(energy,level/(float)bands,(opacity<<24)|0xffffff);
  }
  lesson_band_draw(m,frustum,&band);
 }
}

static void lesson_ritual_light(const tutorial_reaction_t *r) {
 if(r->tick<2)return;
 matrix_t m __attribute__((aligned(32)));
 pvr_frustum_t frustum;
 practice_matrix(&m,0,120,0,1,1);
 assert(pvr_frustum_init(&frustum,&m,0,0,640,480,10,1600)==0);
 assert(pvr_prim(&ritual_ring_header,sizeof(ritual_ring_header))==0);
 /* C059 spawns its rising purple ring every seven updates. The ring
  * rises nine units per update and retires at 160. Use the original
  * five sectors and texture, drawn once on the native board. */
 for(unsigned age=(r->tick-1)%7;age<18&&age<r->tick;age+=7) {
  int rise=9*(int)age;
  unsigned fade_in=age>4?age-4:0;
  unsigned alpha=10+19*(fade_in<7?fade_in:7);
  if(age>14)alpha-=(age-14)*15;
  if(r->tick>RITUAL_SCENE_TICKS-11)alpha=alpha*(RITUAL_SCENE_TICKS-r->tick)/11;
  unsigned mod_alpha=alpha<128?2*alpha:255;
  const float degrees=65536.0f/360.0f;
  float inner=65*shz_sincosu16((uint16_t)(rise*degrees)).sin;
  float outer=65*shz_sincosu16((uint16_t)(int)((rise-5)*degrees)).sin;
  lesson_band_t band={.radius={inner,outer},.height={rise-90,rise-102},.u_max=44.0f/64,
                      .color={(mod_alpha<<24)|0xb080b0,(mod_alpha<<24)|0xb080b0},.segments=5};
  lesson_band_draw(&m,&frustum,&band);
 }
}

enum { RITUAL_GLOW_RIM=8, RITUAL_TRAIL_ROWS=5, RITUAL_MESH_VERTS=1+2*RITUAL_GLOW_RIM };

/* Project each unique vertex once on the fully visible path. Near-plane
 * crossings use the same color-aware PVR clipper as the rest of the duel. */
static void ritual_mesh_draw(const matrix_t *m,const pvr_frustum_t *frustum,
                             const pvr_vertex_t *v,unsigned count,
                             const uint8_t tris[][3],unsigned triangles) {
 assert(count<=RITUAL_MESH_VERTS);
 point_t low={.x=v[0].x,.y=v[0].y,.z=v[0].z},high=low;
 for(unsigned i=1;i<count;++i) {
  low.x=shz_fminf(low.x,v[i].x);low.y=shz_fminf(low.y,v[i].y);low.z=shz_fminf(low.z,v[i].z);
  high.x=shz_fmaxf(high.x,v[i].x);high.y=shz_fmaxf(high.y,v[i].y);high.z=shz_fmaxf(high.z,v[i].z);
 }
 pvr_frustum_classification_t visibility;
 assert(pvr_frustum_classify_aabb(frustum,&low,&high,&visibility)==0);
 if(visibility==PVR_FRUSTUM_OUTSIDE)return;
 pvr_vertex_t projected[RITUAL_MESH_VERTS] __attribute__((aligned(32)));
 if(visibility==PVR_FRUSTUM_INSIDE) {
  pvr_geometry_stream_t stream={.vertices=v,.vertex_count=count,.stride=sizeof(*v)};
  assert(pvr_geometry_project(projected,count,&stream,m,NULL)==0);
  v=projected;
 }
 for(unsigned i=0;i<triangles;++i) {
  pvr_vertex_t in[3] __attribute__((aligned(32)))={v[tris[i][0]],v[tris[i][1]],v[tris[i][2]]};
  in[0].flags=in[1].flags=PVR_CMD_VERTEX;in[2].flags=PVR_CMD_VERTEX_EOL;
  if(visibility==PVR_FRUSTUM_INSIDE) {
   assert(pvr_prim(in,sizeof(in))==0);
  } else {
   pvr_vertex_t out[PVR_FRUSTUM_CLIP_MAX_VERTICES] __attribute__((aligned(32)));
   pvr_frustum_clip_result_t clip;
   assert(pvr_frustum_clip_triangle(out,PVR_FRUSTUM_CLIP_MAX_VERTICES,in,frustum,
               PVR_FRUSTUM_CLIP_ARGB,&clip)==0);
   if(clip.output_vertices)assert(pvr_prim(out,clip.output_vertices*sizeof(*out))==0);
  }
 }
}

static void ritual_glow_draw(const matrix_t *m,const pvr_frustum_t *frustum,
                             const uint8_t tris[][3],unsigned triangles,
                             const float center[3],const float eye[3],float radius,unsigned alpha) {
 float xyz[RITUAL_MESH_VERTS][3],level[RITUAL_MESH_VERTS];
 sh4der_bloom_disc_feather(xyz,level,center,radius,.88f,eye,1,RITUAL_GLOW_RIM);
 pvr_vertex_t v[RITUAL_MESH_VERTS] __attribute__((aligned(32)));
 for(unsigned i=0;i<RITUAL_MESH_VERTS;++i) {
  unsigned channel=(unsigned)(80+96*level[i]);
  unsigned blue=(unsigned)(255-64*level[i]);
  unsigned opacity=(unsigned)(alpha*level[i]);
  v[i]=(pvr_vertex_t){.x=xyz[i][0],.y=xyz[i][1],.z=xyz[i][2],
       .argb=(opacity<<24)|(channel<<16)|(channel<<8)|blue,.flags=PVR_CMD_VERTEX};
 }
 ritual_mesh_draw(m,frustum,v,RITUAL_MESH_VERTS,tris,triangles);
}

/* C059 0x1e04874 seeds the falling linked trail. 0x1e05710 advances
 * height by -5 and yaw by -5 degrees; 0x1e02f40 draws it at three yaws.
 * Sample that motion into three short feathered ribbons around the spell. */
static void ritual_trails_draw(const matrix_t *m,const pvr_frustum_t *frustum,
                               float x,float z,unsigned tick) {
 static const unsigned yaw[]={40,160,280};
 static const uint8_t tris[][3]={
  {0,1,3},{3,1,4},{1,2,4},{4,2,5},
  {3,4,6},{6,4,7},{4,5,7},{7,5,8},
  {6,7,9},{9,7,10},{7,8,10},{10,8,11},
  {9,10,12},{12,10,13},{10,11,13},{13,11,14}
 };
 sh4der_blade_frame_t energy;dotrdc_energy_prepare(&energy,tick);
 const float degrees=65536.0f/360.0f;
 for(unsigned trail=0;trail<sizeof(yaw)/sizeof(*yaw);++trail) {
  pvr_vertex_t v[3*RITUAL_TRAIL_ROWS] __attribute__((aligned(32)));
  for(unsigned row=0;row<RITUAL_TRAIL_ROWS;++row) {
   int age=(int)tick-(int)row;
   float height=shz_fmaxf(0,80-5*(age>0?age:0));
   float radius=.65f*height+5;
   int angle=(int)yaw[trail]-5*(int)tick+15*(int)row;
   shz_sincos_t dir=shz_sincosu16((uint16_t)(int)(angle*degrees));
   unsigned alpha=age>0&&height>0?(RITUAL_TRAIL_ROWS-row)*22:0;
   uint32_t core=dotrdc_energy_color(&energy,row/(float)(RITUAL_TRAIL_ROWS-1),(alpha<<24)|0xe0e0e0);
   for(unsigned edge=0;edge<3;++edge) {
    float r=radius+((int)edge-1)*5;
    v[row*3+edge]=(pvr_vertex_t){.x=x+dir.cos*r,.y=5+height,.z=z+dir.sin*r,
      .argb=edge==1?core:0x00606060,.flags=PVR_CMD_VERTEX};
   }
  }
  ritual_mesh_draw(m,frustum,v,3*RITUAL_TRAIL_ROWS,tris,sizeof(tris)/sizeof(*tris));
 }
}

/* C059 creates all three blue glows on scene update 1. Their radius
 * grows by 4 up to 60, and their alpha rises by 16 and drops by 15 in
 * the final ten updates. After the sacrifice the lights meet at the
 * new unit. Merge that shared center into one native halo. */
static void lesson_ritual_bloom(const tutorial_state_t *t) {
 const tutorial_reaction_t *r=&t->reaction;
 unsigned tick=r->tick;
 if(!tick||tick>=RITUAL_SCENE_TICKS)return;
 unsigned fade=tick>RITUAL_SCENE_TICKS-10?tick-(RITUAL_SCENE_TICKS-10):0;
 unsigned alpha=(tick<11?tick*16:176)-fade*15;
 float radius=tick<15?tick*2.0f:30.0f;
 bool merged=tick>=RITUAL_MATERIALS_STATUS;
 float x=((int)r->anchor_x-3)*50.0f,z=((int)r->anchor_z-3)*50.0f;
 const practice_camera_pose_t *camera=&t->camera.current;
 shz_sincos_t yaw=shz_sincosf(camera->polar[1]),pitch=shz_sincosf(camera->polar[2]);
 float dist=camera->polar[0],horizontal=dist*pitch.cos;
 float eye[3]={shz_fmaf(horizontal,yaw.cos,camera->target[0]),
    shz_fmaf(dist,pitch.sin,camera->target[1]),shz_fmaf(horizontal,yaw.sin,camera->target[2])};
 matrix_t m __attribute__((aligned(32)));
 pvr_frustum_t frustum;
 practice_matrix(&m,0,0,0,1,1);
 assert(pvr_frustum_init(&frustum,&m,0,0,640,480,10,1600)==0);
 pvr_poly_cxt_t c;pvr_poly_hdr_t header;
 pvr_poly_cxt_col(&c,PVR_LIST_TR_POLY);c.gen.culling=PVR_CULLING_NONE;
 c.depth.write=PVR_DEPTHWRITE_DISABLE;c.blend.src=PVR_BLEND_SRCALPHA;c.blend.dst=PVR_BLEND_ONE;
 pvr_poly_compile(&header,&c);assert(pvr_prim(&header,sizeof(header))==0);
 if(tick<16+RITUAL_TRAIL_ROWS-1)ritual_trails_draw(&m,&frustum,0,0,tick);
 uint8_t tris[3*RITUAL_GLOW_RIM][3];
 unsigned triangles=sh4der_bloom_disc_feather_tris(RITUAL_GLOW_RIM,tris);
 if(merged) {
  reaction_unit_pose_t pose=ritual_result_pose(x,z,tick);
  float center[3]={pose.x,5.5f+pose.y,pose.z};
  ritual_glow_draw(&m,&frustum,tris,triangles,center,eye,radius*1.25f,alpha);
 } else {
  for(unsigned slot=1;slot<6;++slot)if(r->targets&(1u<<slot)) {
   const tutorial_unit_t *u=&t->units[r->caster_side][slot];
   if(!u->active||!u->visible)continue;
   reaction_unit_pose_t pose=tutorial_reaction_pose(t,r->caster_side,slot);
   float center[3]={pose.x,6+pose.y,pose.z};
   ritual_glow_draw(&m,&frustum,tris,triangles,center,eye,radius,alpha);
  }
 }
}

static unsigned lesson_ritual_flash_alpha(const tutorial_state_t *t) {
 if(t->control!=TUTORIAL_REACTION||t->reaction.kind!=TUTORIAL_ULTIMATE_RITUAL||
    t->reaction.phase!=REACTION_RITUAL)return 0;
 unsigned tick=t->reaction.tick;
 if(tick<100)return 0;
 unsigned age=tick-(tick>=130?130:100);
 /* C059's white bursts start at scene 100 and 130. The two source
  * channels climb by 0x30, hold, then decay by 0x10. */
 if(age<5) {unsigned alpha=(age+1)*96;return alpha<255?alpha:255;}
 if(age<8)return 255;
 return age<23?shz_fminf(255,(23-age)*32):0;
}

static void lesson_mirror_hit(const tutorial_state_t *t,unsigned side,unsigned slots,unsigned age) {
 if(age>=12)return;
 const pvr_poly_hdr_t *header=&abbreviated_impact_headers[ABBREVIATED_RING_TEXTURE];
 assert(pvr_prim(header,sizeof(*header))==0);
 unsigned alpha=(12-age)*16;
 uint32_t color=(alpha<<24)|0xffa0a0;
 for(unsigned i=1;i<11;++i)if(slots&(1u<<i)) {
  const tutorial_unit_t *u=&t->units[side][i];
  if(!u->active||!u->visible)continue;
  matrix_t m __attribute__((aligned(32)));pvr_frustum_t frustum;
  practice_matrix(&m,((int)u->x-3)*50.0f+u->move_x,5,((int)u->z-3)*50.0f+u->move_z,1,1);
  assert(pvr_frustum_init(&frustum,&m,0,0,640,480,10,1600)==0);
  /* C555 sets up three 30-section 0x8e rings on this exact atlas region.
   * The world scales and BGR initialization are in 0x1e02984–0x1e02ac0. */
  for(unsigned ring=0;ring<3;++ring) {
   static const float height[]={28,21,15};
   lesson_band_t band={.radius={.05f,34+3*ring},.height={0,height[ring]},.u_max=1,
                      .color={color,color},.segments=30};
   lesson_band_draw(&m,&frustum,&band);
  }
 }
}

/* C603 scatters a grid sampled from the focused card. An 8 by 12 grid
 * preserves the breakup on the PVR with a single texture header. */
static void lesson_card_scatter(const tutorial_unit_t *u,unsigned side,unsigned age,bool landing) {
 const unsigned columns=landing?16:8,rows=landing?16:12;
 bool face=u->open_rate>=128;
 const pvr_poly_hdr_t *header=practice_card_header(u->card,face,true);
 float u_max=face&&u->card!=683?120.0f/128:1;
 float v_max=face&&u->card!=683?180.0f/256:368.0f/512;
 shz_sincos_t turn=shz_sincosu16((uint16_t)(u->defense_rate*16384/255+age*(age+1)*64));
 shz_sincos_t flip=shz_sincosu16((uint16_t)((255-u->open_rate)*32768/255));
 matrix_t m __attribute__((aligned(32)));
 pvr_frustum_t frustum;
 practice_matrix(&m,((int)u->x-3)*50.0f+u->move_x,5.02f,((int)u->z-3)*50.0f+u->move_z,1,side?-1:1);
 assert(pvr_frustum_init(&frustum,&m,0,0,640,480,10,1600)==0);
 unsigned alpha=255-age*4;
 float spread=age*age*.024f;
 float lift=age*.55f;
 float radius=23+spread;
 point_t low={.x=-radius,.y=lift-radius,.z=-radius},high={.x=radius,.y=lift+radius,.z=radius};
 pvr_frustum_classification_t visibility;
 assert(pvr_frustum_classify_aabb(&frustum,&low,&high,&visibility)==0);
 if(visibility==PVR_FRUSTUM_OUTSIDE)return;
 assert(pvr_prim(header,sizeof(*header))==0);
 for(unsigned row=0;row<rows;++row)for(unsigned col=0;col<columns;++col) {
  unsigned seed=(1+col+row*columns)*2654435761u;
  float dx=((int)((seed>>24)&31)-15)*spread/16;
  float dy=((int)((seed>>16)&31)-15)*spread/16;
  float dz=((int)((seed>>8)&31)-15)*spread/16;
  pvr_vertex_t v[4] __attribute__((aligned(32)));
  for(unsigned i=0;i<4;++i) {
   float s=(col+(i&1))/(float)columns,t=(row+(i>>1))/(float)rows;
   float x=(s-.5f)*25.6f,z=(t-.5f)*36.8f;
   v[i]=(pvr_vertex_t){.flags=i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
    .x=x*flip.cos*turn.cos+z*turn.sin+dx,.y=x*flip.sin+lift+dy,.z=z*turn.cos-x*flip.cos*turn.sin+dz,
    .u=(face?s:1-s)*u_max,.v=t*v_max,.argb=(alpha<<24)|0xffffff};
  }
  if(visibility==PVR_FRUSTUM_INSIDE) {
   pvr_geometry_stream_t stream={.vertices=v,.vertex_count=4,.stride=sizeof(*v)};
   pvr_vertex_t out[4] __attribute__((aligned(32)));
   assert(pvr_geometry_project(out,4,&stream,&m,NULL)==0);
   assert(pvr_prim(out,sizeof(out))==0);
   continue;
  }
  for(unsigned i=0;i<2;++i) {
   pvr_vertex_t in[3] __attribute__((aligned(32)))={v[i?2:0],v[1],v[i?3:2]};
   pvr_vertex_t out[PVR_FRUSTUM_CLIP_MAX_VERTICES] __attribute__((aligned(32)));
   pvr_frustum_clip_result_t clip;
   assert(pvr_frustum_clip_triangle(out,PVR_FRUSTUM_CLIP_MAX_VERTICES,in,&frustum,
               PVR_FRUSTUM_CLIP_UV|PVR_FRUSTUM_CLIP_ARGB,&clip)==0);
   if(clip.output_vertices)assert(pvr_prim(out,clip.output_vertices*sizeof(*out))==0);
  }
 }
}

/* Share the ordered world TR list and SH4DER color ramp. Each module
 * keeps its own draw window and anchor, with no additional surfaces. */
static void lesson_reaction_draw(void) {
 const tutorial_state_t *t=tutorial_state();
 if(t->control!=TUTORIAL_REACTION)return;
 const tutorial_reaction_t *r=&t->reaction;
 unsigned side=r->caster_side^1,slots=r->targets,age=r->tick,duration;
 bool flash=false,scatter=false,strike=false;
 unsigned alpha=0;
 if(r->kind==TUTORIAL_CIRCLE) {
  if(r->circle_phase==CIRCLE_CARD_CUE) {
   side=r->caster_side;slots=1u<<r->caster;duration=CIRCLE_CARD_CUE_TICKS;
  } else if(r->circle_phase==CIRCLE_STRIKE) {
   slots=1u<<r->subject;duration=CIRCLE_STRIKE_TICKS;strike=true;
  } else return;
 } else if(r->kind==TUTORIAL_MIRROR_FORCE) {
  switch(r->phase) {
  case REACTION_CARD_CUE:
   side=r->caster_side;slots=1u<<r->caster;duration=MIRROR_CUE_TICKS;
   break;
  case REACTION_FLASH:
   if(age<9||age>=30)return;
   slots=1u<<r->subject;duration=MIRROR_FLASH_TICKS;flash=true;
   alpha=age<18?(unsigned)shz_fminf(192,(age-8)*32):192-(age-18)*16;
   break;
  case REACTION_HIT:
   lesson_mirror_hit(t,side,slots,age);
   return;
  case REACTION_SCATTER:
   slots=1u<<r->scatter_slot;duration=MIRROR_SCATTER_TICKS;scatter=true;
   break;
  default:return;
  }
 } else {
  if(r->phase==REACTION_RITUAL&&age<RITUAL_SCENE_TICKS) {
   lesson_ritual_light(r);
   lesson_ritual_bloom(t);
  }
  return;
 }
 if(age>=duration||!slots)return;
 if(scatter) {
  const tutorial_unit_t *u=&t->units[side][r->scatter_slot];
  if(u->active&&u->visible)lesson_card_scatter(u,side,age,false);
  return;
 }
 sh4der_blade_frame_t energy;dotrdc_energy_prepare(&energy,age);
 static const uint32_t colors[]={0x9564fa,0x70ddff,0xffae72};
 uint32_t rgb=colors[r->kind];
 unsigned fade=(duration-age)*5;
 uint32_t outer=dotrdc_energy_color(&energy,.8f,((fade<255?fade:255)<<24)|rgb);
 uint32_t inner=dotrdc_energy_color(&energy,.2f,0x10000000|rgb);
 pvr_poly_cxt_t c;pvr_poly_hdr_t hdr;
 pvr_poly_cxt_col(&c,PVR_LIST_TR_POLY);c.gen.culling=PVR_CULLING_NONE;
 c.depth.write=PVR_DEPTHWRITE_DISABLE;c.blend.src=PVR_BLEND_SRCALPHA;c.blend.dst=PVR_BLEND_ONE;
 pvr_poly_compile(&hdr,&c);assert(pvr_prim(&hdr,sizeof(hdr))==0);
 for(unsigned i=1;i<11;++i)if(slots&(1u<<i)) {
  const tutorial_unit_t *u=&t->units[side][i];
  if(!u->active||!u->visible)continue;
  matrix_t m __attribute__((aligned(32)));pvr_frustum_t frustum;
  float x=((int)u->x-3)*50.0f+u->move_x,z=((int)u->z-3)*50.0f+u->move_z;
  practice_matrix(&m,x,flash?50:5,z+(flash?(side?32:-32):0),1,1);
  assert(pvr_frustum_init(&frustum,&m,0,0,640,480,10,1600)==0);
  if(flash) {
   mirror_flash_dome(&m,&frustum,&energy,alpha);
   continue;
  }
  spell_ring(&m,&frustum,r->kind,inner,outer);
  if(strike) {
   /* C544 schedules eight staggered waves. Native SH4DER vertex colors
    * and clipped ribbons use the same phase within each wave. */
   for(unsigned wave=0;wave<8;++wave) {
    unsigned start=wave*4;
    if(age<start||age>=start+10)continue;
    const float height=90-9*(float)(age-start);
    shz_sincos_t rot=shz_sincosu16((uint16_t)(wave*8192+age*768));
    float x=16*rot.cos,z=16*rot.sin;
    spell_segment(&frustum,x,height+23,z,x*.45f,height,z*.45f,outer,inner,.85f);
   }
  }
 }
}

