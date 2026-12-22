/* Rotating battle particles. Emit into the caller's retained translucent
 * span, never into an overlay work buffer or a second submission queue. */
extern float Ex3d_GetLookVector(void *);
extern void S_I_P_IN(void *, void *, void *, void *);
extern int MATRIX_XYZ_ININ33(void *, void *, int, int);
extern int32_t MATRIX_XYZ_ININ_4(uint8_t *, void *, int32_t, int32_t);

static void jitter_quad(float points[4][4], const dotr_battle_jitter_t *d, uint32_t color, unsigned sample) {
    static const uint8_t uv[4][4] = {{0,1,2,3}, {2,0,3,1}, {1,3,0,2}, {1,0,3,2}};
    /* B517 writes only the first turn in its otherwise cleared array. */
    const unsigned turned=pool.sway ? 0 : d->pattern>=DOTR_JITTER_TURN_ROW ? (d->turn>>(2*sample))&3u :
        (d->turn==5 && (!sample || d->pattern==DOTR_JITTER_TILTED) ? 2 : 0);
    const int front=d->pattern==DOTR_JITTER_FRONT_ROW;
    const int smoke=d->pattern==DOTR_JITTER_SMOKE;
    pvr_vertex_t vertices[4];
    float sum = 0;
    for (unsigned i=0; i<4; ++i) {
        const float w=points[i][3];
        if (!(w>0) || !isfinite(w)) return;
        float q=1.0f/w, x=points[i][0]*q, y=points[i][1]*q, z=points[i][2]*q;
        if (!(x>=0 && x<=4095 && y>=0 && y<=4095 && z>=1 && z<=16777215)) return;
        int corner=uv[turned][i];
        vertices[i]=(pvr_vertex_t){
            .flags=i==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x=(int)(16*x)*0.0625f-pool.x, .y=(int)(16*y)*0.0625f-pool.y, .z=front ? 1.f : q,
            .u=smoke ? ((int)d->frame+(corner&1))*0.125f :
                (((int)d->frame&3)*32+31*(corner&1))*(1.0f/128.0f),
            .v=smoke ? (float)(corner>>1) :
                ((int)(d->frame>>2)*32+1+31*(corner>>1))*(1.0f/64.0f),
            .argb=color,
        };
        sum+=w;
    }
    /* One sixteenth squared is the smallest nonzero projected area. */
    const pvr_vertex_t *v=vertices;
    if (!sh4der_tri_area_px_ok(v[0].x,v[0].y,v[1].x,v[1].y,v[2].x,v[2].y,1.f/256) &&
        !sh4der_tri_area_px_ok(v[1].x,v[1].y,v[2].x,v[2].y,v[3].x,v[3].y,1.f/256)) return;
    if (pool.count==LIMIT || (pool.count+1)*sizeof(vertices)>pool.out->capacity-pool.out->bytes) {
        pool.error=-ENOSPC;
        return;
    }
    /* A -1 order clamps to the last ordinary key; keep projected depth. */
    float key=d->pattern==DOTR_JITTER_BACK_ROW ? DOTR_EFFECT_LAST_OT_KEY : front ? 0 : sum*0.25f;
    pool.keys[pool.count]=key>=DOTR_EFFECT_LAST_OT_KEY ? DOTR_EFFECT_LAST_OT_KEY : (unsigned)key;
    pool.kinds[pool.count]=pool.sway ? d->pattern-DOTR_JITTER_SWAY0 :
        d->pattern==DOTR_JITTER_DARK_ROW ? 3 : smoke ? 2 : d->additive;
    memcpy((uint8_t *)pool.packets+pool.count*sizeof(vertices),vertices,sizeof(vertices));
    ++pool.count;
}

void dotr_battle_jitter_emit(const dotr_battle_jitter_t *d) {
    if (!pool.out || pool.error) return;
    static const unsigned samples[]={6,18,12};
    const unsigned sheet=d ? d->pattern-DOTR_JITTER_SWAY0 : 3;
    if (!pool.jitter || !d || !d->sine || !d->samples || d->frame>=8 ||
        (pool.sway!=(sheet<3)) ||
        (pool.sway && (d->turn || !d->additive || d->count!=samples[sheet])) ||
        (pool.sway || d->pattern<DOTR_JITTER_TURN_ROW ? (d->turn!=0 && d->turn!=5) :
            (d->turn>UINT16_MAX || d->count>8 || d->additive)) ||
        d->additive>1 || !d->count || (!pool.sway && d->count>10) ||
        d->pattern>DOTR_JITTER_SWAY2 || d->base<0 || d->base+d->count>256-180 ||
        (d->pattern==DOTR_JITTER_DARK_ROW && !pool.dark_ready) ||
        (d->pattern==DOTR_JITTER_SMOKE && (!pool.smoke_ready || !d->additive || d->turn))) {
        pool.error=-EINVAL;
        return;
    }
    if (!d->rgba[3] || !d->half) return;
    uint32_t color=(gain(d->rgba[3])<<24)|(gain(d->rgba[0])<<16)|
                   (gain(d->rgba[1])<<8)|gain(d->rgba[2]);
    int32_t look[4]={0}, spin[4]={0,d->spin,0,0};
    const int table=(int)(uintptr_t)d->sine;
    float pos[4], matrix[4][4], scale[4]={0.1f,0.1f,0.1f,1};
    memcpy(pos,d->origin,sizeof(pos));
    Ex3d_GetLookVector(look);
    look[0]=-(look[0]/180);
    look[1]=-(look[1]/180);
    look[2]=d->tilt;
    S_I_P_IN(matrix,scale,NULL,pos);

    /* Camera rotation is invariant across the node's samples. */
    float h=d->half;
    float corners[4][4]={{-h,h,0,1},{h,h,0,1},{-h,-h,0,1},{h,-h,0,1}};
    const int tilted=d->pattern==DOTR_JITTER_TILTED || d->pattern==DOTR_JITTER_SMOKE;
    for (int axis=pool.sway ? 0 : tilted ? 2 : 1; axis>=0; --axis)
        MATRIX_XYZ_ININ_4((uint8_t *)corners,look,axis,table);
    for (unsigned i=0; i<d->count && !pool.error; ++i) {
        const int8_t *t=d->samples+d->base+i;
        float factor=d->scale+(int)(i>>1);
        float offset[4]={t[0]/20.0f*factor,t[100]/20.0f*factor,0,0};
        if (tilted) {
            MATRIX_XYZ_ININ33(offset,spin,0,table);
            offset[2]=t[180]/20.0f*factor;
        } else {
            offset[2]=t[180]/20.0f*factor;
            if (d->pattern==DOTR_JITTER_CLOUD)
                MATRIX_XYZ_ININ33(offset,spin,0,table);
        }
        float points[4][4];
        for (unsigned k=0; k<4; ++k) {
            for (unsigned j=0; j<3; ++j) points[k][j]=corners[k][j]+offset[j];
        }
        dotr_geom_transform_points(points,matrix,points,4);
        jitter_quad(points,d,color,i);
    }
}
