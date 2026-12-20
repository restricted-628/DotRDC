/* C612's two emitters and four staggered spark waves. They use the slot 15
 * atlas and the world TR pass. SH4DER evaluates one energy profile per tick. */
enum { CRUSH_WAVES=4,CRUSH_SPARKS_PER_WAVE=16,CRUSH_EMITTERS=2,CRUSH_SPRITES_PER_EMITTER=8 };
enum { CRUSH_SPRITE_CAPACITY=CRUSH_WAVES*CRUSH_SPARKS_PER_WAVE+CRUSH_EMITTERS*CRUSH_SPRITES_PER_EMITTER };

typedef struct {float radius;uint8_t frame;} crush_sprite_t;

static unsigned crush_random(unsigned i,unsigned lane) {
    /* Use a fixed seed. Rendering must never advance the duel PRNG. */
    uint32_t n=(i+1)*0x9e3779b9u+(lane+1)*0x85ebca6bu;
    n=(n^(n>>16))*0x7feb352du;
    return (n^(n>>15))>>24;
}

static void crush_draw(void) {
    const tutorial_state_t *t=tutorial_state();
    if(t->control!=TUTORIAL_CRUSH||(t->crush_phase!=1&&t->crush_phase!=3))return;
    unsigned tick=t->crush_ticks,count=0;
    pvr_vertex_t world[CRUSH_SPRITE_CAPACITY] __attribute__((aligned(32)));
    pvr_vertex_t projected[CRUSH_SPRITE_CAPACITY] __attribute__((aligned(32)));
    crush_sprite_t sprites[CRUSH_SPRITE_CAPACITY];
    sh4der_blade_frame_t energy;
    dotrdc_energy_prepare(&energy,tick);

    /* The PS2 submits 256 largely overlapping samples per wave. Use a
     * bounded set with the same stagger, expansion, color and envelope. */
    for(unsigned wave=0;wave<CRUSH_WAVES&&tick<CRUSH_WAVE_END;++wave) {
        if(tick<2*wave)continue;
        unsigned age=(tick-2*wave)%10;
        if(!age||age>=8)continue;
        uint32_t color=dotrdc_energy_color(&energy,age/10.0f,
            ((128-age*16)*255/128<<24)|0xffdf80);
        for(unsigned i=0;i<CRUSH_SPARKS_PER_WAVE;++i) {
            unsigned index=i+wave*CRUSH_SPARKS_PER_WAVE;
            int a=(int)crush_random(index,0)-128,b=(int)crush_random(index,1)-128;
            float expansion=.0004f*age*(32+abs(a));
            world[count]=(pvr_vertex_t){.flags=PVR_CMD_VERTEX,.x=a*expansion,
                .y=b*expansion,.argb=color};
            sprites[count++]=(crush_sprite_t){.radius=.3f};
        }
    }
    unsigned sparks=count;
    float scale=shz_fminf(1,.1f+.2f*tick);
    for(unsigned emitter=0;emitter<CRUSH_EMITTERS;++emitter) {
        uint32_t color=((uint32_t)63<<24)|(emitter?0xff80ff:0x8040bf);
        color=dotrdc_energy_color(&energy,.12f+emitter*.1f,color);
        for(unsigned i=0;i<CRUSH_SPRITES_PER_EMITTER;++i) {
            int age=(int)tick-3*(int)i;
            unsigned frame=age<0?0:(unsigned)age/2%8;
            unsigned index=i+emitter*CRUSH_SPRITES_PER_EMITTER;
            if(age<0)continue;
            float spread=1.0f+.015f*tick;
            world[count]=(pvr_vertex_t){.flags=PVR_CMD_VERTEX,
                .x=((int)(crush_random(index,2)%20)-10)*spread,
                .y=((int)(crush_random(index,3)%16)-4)*spread,.argb=color};
            sprites[count++]=(crush_sprite_t){.radius=12*scale,.frame=frame};
        }
    }
    if(!count)return;
    world[count-1].flags=PVR_CMD_VERTEX_EOL;
    matrix_t matrix __attribute__((aligned(32)));
    float height=24+tutorial_card_elevation(t->terrain[t->moving_z*7+t->moving_x]);
    practice_matrix(&matrix,((int)t->moving_x-3)*50.0f,height,((int)t->moving_z-3)*50.0f,1,1);
    pvr_geometry_stream_t stream={world,count,sizeof(*world)};
    if(pvr_geometry_project(projected,count,&stream,&matrix,NULL)<0)return;
    for(unsigned i=0;i<count;++i) {
        if(i==0&&sparks)
            assert(pvr_prim(&abbreviated_impact_headers[ABBREVIATED_SPARK_TEXTURE],sizeof(pvr_poly_hdr_t))==0);
        if(i==sparks)assert(pvr_prim(&crush_emitter_header,sizeof(crush_emitter_header))==0);
        const pvr_vertex_t *p=&projected[i];
        if(p->z<=0)continue;
        float w=sprites[i].radius*800*p->z,h=w*.94f*480/448;
        float u0=.5f/32,v0=.5f/32,u1=31.5f/32,v1=31.5f/32;
        if(i>=sparks) {
            unsigned frame=sprites[i].frame,u=32*(frame%4),v=32*(frame/4);
            u0=(u+.5f)/128;u1=(u+31.5f)/128;
            v0=(v+.5f)/64;v1=(v+31.5f)/64;
        }
        pvr_vertex_t quad[4] __attribute__((aligned(32)));
        for(unsigned j=0;j<4;++j) {
            quad[j]=(pvr_vertex_t){.flags=j==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
                .x=p->x+(j&1?w:-w),.y=p->y+(j&2?h:-h),.z=p->z,
                .u=j&1?u1:u0,.v=j&2?v1:v0,.argb=p->argb};
        }
        assert(pvr_prim(quad,sizeof(quad))==0);
    }
    practice_draw_vertices+=4*count;
    practice_draw_strips+=count;
}
