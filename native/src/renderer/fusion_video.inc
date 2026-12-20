#include "fusion_motion.h"

/* C600 and C536 share the original TexEff[15] rings, burst and rays.
 * C600 additionally binds TexEff[12], then uses the same TexEff[15] spark
 * region as C604. Scalar envelopes are from the overlay entry traces. */
typedef struct {
    uint32_t seed,random;
    unsigned pair,step;
    uint16_t rays[64][3],spin[60][3];
    float rotating[60][2],final[60][3],rain[2][64][3];
} fusion_particles_t;
static fusion_particles_t *fusion_particles;
static bool fusion_particles_open(void) {
    fusion_particles=calloc(1,sizeof(*fusion_particles));
    return fusion_particles!=NULL;
}
static void fusion_particles_close(void) {
    free(fusion_particles);fusion_particles=NULL;
}

static unsigned fusion_random(fusion_particles_t *p) {
    p->random=(p->random*UINT32_C(1103515245)+12345)&UINT32_C(0x7fffffff);
    return p->random;
}
static void fusion_rain_point(fusion_particles_t *p,float v[3],bool reset) {
    const float scale=reset?.1f:1;
    v[0]=scale*((int)(fusion_random(p)%480)-240);
    v[1]=scale*((int)(fusion_random(p)%480)-240);
    v[2]=scale*(fusion_random(p)%240)+(reset?0:240);
}
static void fusion_particles_reset(fusion_particles_t *p,const tutorial_combo_t *c,bool equip) {
    p->seed=c->effect_seed;p->random=c->effect_seed;p->pair=c->pair;p->step=0;
    if(!equip)for(unsigned i=0;i<2;++i)for(unsigned j=0;j<64;++j)fusion_rain_point(p,p->rain[i][j],false);
    for(unsigned i=0;i<64;++i)for(unsigned k=0;k<3;++k)p->rays[i][k]=(uint16_t)fusion_random(p);
    if(equip)return;
    for(unsigned i=0;i<60;++i) {
        p->final[i][0]=(int)(fusion_random(p)%50)-25;
        p->final[i][1]=fusion_random(p)%25;
        p->final[i][2]=(int)(fusion_random(p)%50)-25;
    }
    for(unsigned i=0;i<60;++i) {
        unsigned angle=(uint16_t)fusion_random(p);
        float radius=fusion_random(p)%20;
        shz_sincos_t sc=shz_sincosu16(angle);
        p->rotating[i][0]=radius*sc.sin;p->rotating[i][1]=radius*sc.cos;
        for(unsigned k=0;k<3;++k)p->spin[i][k]=(uint16_t)fusion_random(p);
    }
}
static float fusion_rain_inverse_length(const float v[3]) {
    float length=v[0]*v[0]+v[1]*v[1]+v[2]*v[2];
    return length>0?1/shz_sqrtf(length):0;
}
static void fusion_particles_advance(fusion_particles_t *p,unsigned step,bool equip) {
    for(;p->step<step;++p->step) {
        if(equip)continue;
        if(p->step>=FUSION_FLASH+1-FUSION_ORBIT_START)
            for(unsigned i=0;i<60;++i)for(unsigned k=0;k<3;++k)p->final[i][k]*=1.3f;
        for(unsigned i=0;i<2;++i)for(unsigned j=0;j<64;++j) {
            float *v=p->rain[i][j],rate=20*fusion_rain_inverse_length(v);
            for(unsigned k=0;k<3;++k)v[k]-=v[k]*rate;
            if(v[2]>=300)fusion_rain_point(p,v,true);
        }
        if(p->step%11==10)for(unsigned i=0;i<2;++i)
            for(unsigned j=0;j<64;++j)fusion_rain_point(p,p->rain[i][j],false);
    }
}
static unsigned fusion_decay(unsigned start,unsigned step,unsigned delta) {
    return step*delta<start?start-step*delta:0;
}

static void fusion_effect_matrix(matrix_t *matrix,float scale) {
    abbreviated_effect_matrix(matrix,195,scale);
    (*matrix)[3][1]-=800*8*.94f*480/448;
}
static void fusion_rain_draw(const fusion_particles_t *p,unsigned alpha) {
    if(!alpha)return;
    uint32_t colors[2];
    unsigned passes=abbreviated_modulation_colors(0xa0a080,alpha>128?128:alpha,colors);
    uint32_t overflow[2];
    unsigned extra=abbreviated_modulation_colors(0xa0a080,alpha>128?alpha-128:0,overflow);
    unsigned total=passes+extra;
    assert(pvr_prim(&duel_additive_header,sizeof(duel_additive_header))==0);
    for(unsigned group=0;group<2;++group)for(unsigned i=0;i<64;++i) {
        const float *a=p->rain[group][i];
        float scale=1+80*fusion_rain_inverse_length(a);
        float ax=195+800*a[0]/(800+a[2]),bx=195+800*scale*a[0]/(800+scale*a[2]);
        float ay=(224+.94f*(-8-800*a[1]/(800+a[2])))*480/448;
        float by=(224+.94f*(-8-800*scale*a[1]/(800+scale*a[2])))*480/448;
        float dx=bx-ax,dy=by-ay,len=dx*dx+dy*dy;
        if(len==0)continue;
        float radius=.5f/shz_sqrtf(len),px=-dy*radius,py=dx*radius;
        for(unsigned pass=0;pass<total;++pass) {
            uint32_t rgb=pass<passes?colors[pass]:overflow[pass-passes];
            float depth=layer++;
            pvr_vertex_t vertices[4] __attribute__((aligned(32)))={
                {.flags=PVR_CMD_VERTEX,.x=ax+px,.y=ay+py,.z=depth,.argb=rgb},
                {.flags=PVR_CMD_VERTEX,.x=ax-px,.y=ay-py,.z=depth,.argb=rgb},
                {.flags=PVR_CMD_VERTEX,.x=bx+px,.y=by+py,.z=depth,.argb=0xff000000},
                {.flags=PVR_CMD_VERTEX_EOL,.x=bx-px,.y=by-py,.z=depth,.argb=0xff000000}};
            assert(pvr_prim(vertices,sizeof(vertices))==0);
        }
    }
}

static void fusion_textured_layers(const tutorial_combo_t *c,unsigned tick,bool equip) {
    unsigned start=equip?FUSION_EQUIP_EFFECT:FUSION_ORBIT_START;
    if(tick<start)return;
    unsigned step=tick-start;
    fusion_particles_t *particles=fusion_particles;
    if(particles->seed!=c->effect_seed||particles->pair!=c->pair||step==0||step<particles->step)
        fusion_particles_reset(particles,c,equip);
    fusion_particles_advance(particles,step,equip);
    unsigned impact=equip?21:FUSION_FLASH+1;
    unsigned fade=tick>impact?tick-impact:0;
    float scale=equip?shz_fminf(1.1f,.1f+.2f*step):shz_fminf(1,.1f+.02f*step);
    abbreviated_pvr_impact_t submit={.material=~0u,.discard_off_camera=true};
    fusion_effect_matrix(&submit.impact,scale+.005f*fade);
    const uint32_t rgb=equip?0x8080e0:0xa0a080;
    abbreviated_fx_quad_t q={.kind=ABBREVIATED_RING,.texture=ABBREVIATED_RING_TEXTURE};
    for(unsigned ring=0;ring<2;++ring) {
        q.rgb=equip&&!ring?0xe0e080:rgb;
        q.alpha=fusion_decay(equip&&ring?48:32,fade,2);
        if(!q.alpha)continue;
        for(unsigned segment=0;segment<30;++segment) {
            for(unsigned v=0;v<4;++v) {
                float radius=v&1?(ring?130.0f:115.0f):120.0f;
                unsigned point=segment+(v>>1);
                q.vertices[v]=(abbreviated_fx_vertex_t){
                    radius*abbreviated_circle[point][0],radius*abbreviated_circle[point][1],0,
                    v&2?32:0,v&1?0:64};
            }
            abbreviated_impact_submit(&q,&submit);
        }
    }
    q.kind=ABBREVIATED_BURST;q.texture=ABBREVIATED_BURST_TEXTURE;q.rgb=rgb;
    q.alpha=fusion_decay(96,fade,3);
    if(q.alpha)for(unsigned corner=0;corner<4;++corner) {
        float x=corner==1||corner==2?100:-100,y=corner<2?100:-100;
        q.vertices[0]=(abbreviated_fx_vertex_t){x,y,0,0,0};
        q.vertices[1]=(abbreviated_fx_vertex_t){0,y,0,0,0};
        q.vertices[2]=(abbreviated_fx_vertex_t){x,0,0,0,0};
        q.vertices[3]=(abbreviated_fx_vertex_t){0,0,0,0,0};
        abbreviated_fx_uv(&q,32,32);
        abbreviated_impact_submit(&q,&submit);
    }
    if(!equip)fusion_effect_matrix(&submit.impact,shz_fminf(1,.1f+.3f*fade));
    q.kind=ABBREVIATED_RAYS;q.texture=ABBREVIATED_RAY_TEXTURE;
    q.alpha=fusion_decay(equip?32:64,fade,equip?2:4);
    if(q.alpha)for(unsigned i=0;i<64;++i) {
        abbreviated_rotation_t r=abbreviated_rotation(particles->rays[i],step*0x80);
        for(unsigned v=0;v<4;++v)abbreviated_rotated(&q.vertices[v],abbreviated_ray_shape[v],&r);
        abbreviated_fx_uv(&q,33,63);
        abbreviated_impact_submit(&q,&submit);
    }
    if(equip)return;
    unsigned spin_fade=step>18?step-18:0;
    q.alpha=fusion_decay(128,spin_fade,4);
    q.rgb=0x808080;q.texture=ABBREVIATED_IMPACT_TEXTURES;q.kind=ABBREVIATED_SPARKS;
    if(q.alpha) {
        fusion_effect_matrix(&submit.impact,shz_fminf(10,1+.5f*step));
        shz_sincos_t spin=shz_sincosu16((step+1)*0x1000);
        for(unsigned i=0;i<60;++i) {
            const float *p=particles->rotating[i];
            abbreviated_rotation_t r=abbreviated_rotation(particles->spin[i],step*0x1000);
            for(unsigned k=0;k<4;++k) {
                const float v[3]={k&1?5:-5,k&2?-2.5f:2.5f,0};
                abbreviated_rotated(&q.vertices[k],v,&r);
                q.vertices[k].x+=p[0]*spin.cos-p[1]*spin.sin;
                q.vertices[k].y+=p[0]*spin.sin+p[1]*spin.cos;
            }
            abbreviated_fx_uv(&q,127,63);
            abbreviated_impact_submit(&q,&submit);
        }
    }
    if(tick>FUSION_FLASH) {
        fusion_effect_matrix(&submit.impact,shz_fminf(1,.1f+.3f*fade));
        q.alpha=128;q.rgb=0xa0a080;q.texture=ABBREVIATED_SPARK_TEXTURE;
        for(unsigned i=0;i<60;++i) {
            const float *v=particles->final[i];
            for(unsigned k=0;k<4;++k)q.vertices[k]=(abbreviated_fx_vertex_t){
                v[0]*1.3f+(k&1?3:-3),v[1]*1.3f+(k&2?-3:3),v[2]*1.3f,0,0};
            abbreviated_fx_uv(&q,31,31);
            abbreviated_impact_submit(&q,&submit);
        }
    }
    unsigned cycle=step%11;
    unsigned rain=cycle<=4?cycle*64:255-(cycle-4)*32;
    if(tick>FUSION_FLASH)rain=fusion_decay(191,fade+1,32);
    fusion_rain_draw(particles,rain);
}

static abbreviated_card_pose_t fusion_board_pose(unsigned x,unsigned z,unsigned side,unsigned flags) {
    float height=tutorial_board_card_height(tutorial_state(),x,z);
    return (abbreviated_card_pose_t){.position={((int)x-3)*50.0f,height,((int)z-3)*50.0f},
        .scale={.1f,.1f},.rotation={-16384,(side?32768:0)+((flags&8)?16384:0),0}};
}

static void fusion_flat_card(unsigned card,unsigned side,fusion_screen_point_t p,unsigned alpha,int bonus,bool large) {
    const float sy=480.0f/448;
    float x=260+p.x,y=240+(p.y-90)*.94f*sy,h=180*.94f*sy;
    if(card==CARD_NONE)duel_sprite(1,side*128,256,120,180,x,y,120,h,(alpha<<24)|0xffffff);
    else duel_card_with_bonus(card,side,false,large,0,x,y,120,h,(alpha<<24)|0xffffff,bonus);
}

static void fusion_card_deploy(const tutorial_combo_t *c,unsigned card) {
    const practice_camera_pose_t *camera=&tutorial_state()->camera.current;
    matrix_t view __attribute__((aligned(32)));practice_camera_matrix(&view,camera);
    abbreviated_card_pose_t from=duel_card_screen_pose(&view,camera,0,-8,.46875f,.48913f);
    int bonus=c->pair_bonus[c->count-1];
    if(c->tick<=FUSION_HAND_CENTER_TICKS) {
        /* Act 0x4A restores the selected slot's full-turn rotation control
         * as 0x4B advances three units per update. */
        abbreviated_card_pose_t left=duel_card_screen_pose(&view,camera,-125,-8,.46875f,.48913f);
        left.rotation[1]=0;
        abbreviated_card_pose_t pose=card_control_pose(&left,&from,c->tick*3);
        duel_card_pose_draw_style(&view,&pose,card,c->side,368,0xffffffff,true,bonus);
        return;
    }
    abbreviated_card_pose_t to=fusion_board_pose(c->x,c->z,c->side,0);
    if(!tutorial_combo_result_face_up(tutorial_state()))to.rotation[2]=32768;
    abbreviated_card_pose_t pose=card_control_pose(&from,&to,c->tick-FUSION_HAND_CENTER_TICKS);
    duel_card_pose_draw_style(&view,&pose,card,c->side,368,0xffffffff,true,bonus);
}

static void fusion_field_transit(const tutorial_combo_t *c,unsigned card,unsigned id,
                                  unsigned tick,unsigned duration,bool returning) {
    const tutorial_state_t *t=tutorial_state();
    const practice_camera_pose_t *camera=&t->camera.current;
    const tutorial_unit_t *u=&t->units[c->side][id?c->moving_slot:c->field_slot];
    matrix_t view __attribute__((aligned(32)));practice_camera_matrix(&view,camera);
    abbreviated_card_pose_t board=fusion_board_pose(returning?c->x:u->x,returning?c->z:u->z,c->side,u->flags);
    abbreviated_card_pose_t screen=duel_card_screen_pose(&view,camera,returning?-125:id?125:-125,-8,.46875f,.48913f);
    abbreviated_card_pose_t pose=returning?screen:board;
    const abbreviated_card_pose_t *target=returning?&board:&screen;
    for(unsigned i=0;i<tick;++i)abbreviated_card_step(&pose,target,duration-i);
    int bonus=returning?c->pair_bonus[c->pair+1]:u->equip_bonus+u->stat_modifier;
    duel_card_pose_draw_style(&view,&pose,card,c->side,368,0xffffffff,returning,bonus);
}

static void fusion_hand_reveal_draw(const tutorial_combo_t *c,unsigned tick) {
    const practice_camera_pose_t *camera=&tutorial_state()->camera.current;
    matrix_t view __attribute__((aligned(32)));practice_camera_matrix(&view,camera);
    bool field=c->field_slot>=0;
    if(field)fusion_field_transit(c,c->cards[0],0,tick,FUSION_HAND_REVEAL,false);
    int count=SzDuel_GetHandCount(c->side);
    for(int slot=0;slot<count;++slot) {
        int raw=SzDuel_InqHand(c->side,slot);
        if(raw<0)continue;
        unsigned order=c->hand_mask&(1u<<slot)?(raw>>12?raw>>12:1):0;
        unsigned card=tutorial_state()->live&&c->side?CARD_NONE:raw&4095;
        if(!order&&tick==FUSION_HAND_REVEAL)continue;
        fusion_screen_point_t target=fusion_hand_target(slot,order,field);
        abbreviated_card_pose_t from=duel_card_screen_pose(&view,camera,slot*125-250,-8,.46875f,.48913f);
        abbreviated_card_pose_t to=duel_card_screen_pose(&view,camera,target.x,target.y,.46875f,.48913f);
        from.rotation[1]=from.rotation[2]=to.rotation[2]=0;
        to.rotation[1]=order?65536:0;
        abbreviated_card_pose_t pose=card_control_pose(&from,&to,tick*2);
        duel_card_pose_draw_style(&view,&pose,card,c->side,368,0xffffffff,order&&tick>=4,0);
    }
}

static void fusion_rejected_cards(const tutorial_combo_t *c,const unsigned cards[2],unsigned tick) {
    const practice_camera_pose_t *camera=&tutorial_state()->camera.current;
    if(tick>=9)for(int trail=3;trail>0;--trail) {
        unsigned age=tick>(unsigned)trail?tick-trail:0;
        fusion_flat_card(cards[1],c->side,fusion_rejected_point(age,1),255/(trail+1),0,false);
    }
    fusion_flat_card(cards[1],c->side,fusion_rejected_point(tick,1),255,0,false);
    if(tick<=12)fusion_flat_card(cards[0],c->side,fusion_rejected_point(tick,0),255,c->pair_bonus[c->pair],false);
    else if(tick<22) {
        fusion_screen_point_t p=fusion_rejected_point(tick,0);
        matrix_t view __attribute__((aligned(32)));practice_camera_matrix(&view,camera);
        abbreviated_card_pose_t pose=duel_card_screen_pose(&view,camera,p.x,p.y,.46875f,.48913f);
        pose.rotation[0]=pose.rotation[2]=(tick-12)*4096;
        duel_card_pose_draw_style(&view,&pose,cards[0],c->side,368,0xffffffff,false,c->pair_bonus[c->pair]);
    }
}

static void fusion_equip_cards(const tutorial_combo_t *c,const unsigned cards[2],unsigned result,unsigned tick) {
    const duel_equip_rule_t *rule=&duel_equip_rules[(cards[0]<683?cards[1]:cards[0])-752];
    if(fusion_equipment_effect(rule->kind,rule->score)==EQUIP_POWER)fusion_textured_layers(c,tick,true);
    unsigned alpha=fusion_equip_alpha(tick)*255/128;
    if(tick>=9&&tick<15)for(int trail=3;trail>0;--trail)
        fusion_flat_card(cards[1],c->side,fusion_rejected_point(tick-trail,1),255/(trail+1),0,false);
    for(unsigned i=0;i<2;++i) {
        unsigned opacity=cards[i]==result?255:alpha;
        int bonus=cards[i]!=result?0:c->pair_bonus[c->pair+(tick>=FUSION_EQUIP_APPLIED)];
        if(opacity)fusion_flat_card(cards[i],c->side,i?fusion_rejected_point(tick,1):
            (fusion_screen_point_t){-125,-8},opacity,bonus,false);
    }
}

static void duel_combo_cards(const tutorial_combo_t *c) {
    unsigned pair=c->pair,tick=c->tick;
    if(pair>=c->count-1) {fusion_card_deploy(c,c->results[c->count-2]);return;}
    unsigned cards[2]={pair?c->results[pair-1]:c->cards[0],c->cards[pair+1]};
    unsigned result=c->results[pair];
    bool fusion=(c->fusion_mask&(1u<<pair))!=0;
    bool equip=(c->equip_mask&(1u<<pair))!=0;
    if(c->moving_slot>=0) {
        unsigned return_at=fusion?FUSION_FIELD_RETURN:
            FUSION_FIELD_APPROACH+(equip?FUSION_EQUIP_END:FUSION_REJECTED_END);
        if(tick<FUSION_FIELD_APPROACH) {
            for(unsigned i=0;i<2;++i)fusion_field_transit(c,cards[i],i,tick,FUSION_FIELD_APPROACH,false);
            return;
        }
        if(tick>=return_at) {
            fusion_field_transit(c,result,0,tick-return_at,FUSION_FIELD_APPROACH,true);
            return;
        }
        tick-=FUSION_FIELD_APPROACH;
    }
    if(equip) {fusion_equip_cards(c,cards,result,tick);return;}
    if(!fusion) {fusion_rejected_cards(c,cards,tick);return;}
    fusion_textured_layers(c,tick,false);
    if(tick>=FUSION_FLASH) {
        fusion_flat_card(result,c->side,(fusion_screen_point_t){-125,-8},255,c->pair_bonus[pair+1],true);
        /* C600 sets status 2 one update before its first white packet. */
        if(tick>FUSION_FLASH) {
            unsigned alpha=fusion_flash_alpha(tick-1);
            unsigned gain=alpha>128?255:alpha*255/128;
            if(gain)quad(&duel_additive_header,0,0,640,480,0,0,0,0,(gain<<24)|0xffffff);
        }
        return;
    }
    unsigned first=tick>=2?3:0;
    for(int trail=(int)first;trail>=0;--trail) {
        unsigned age=tick>(unsigned)trail?tick-trail:0;
        /* Use the detailed calculation face on the leading cards. The
         * translucent copies retain the compact face to bound TA packets. */
        for(unsigned i=0;i<2;++i)fusion_flat_card(cards[i],c->side,
            fusion_screen_point(age,i),255/(trail+1),i?0:c->pair_bonus[pair],trail==0);
    }
}
