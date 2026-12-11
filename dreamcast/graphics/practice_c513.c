#include "practice_c513.h"
#include "practice_effect_order.h"

#include <errno.h>
#include <math.h>
#include <string.h>
#include "dreamcast/geom_transform.h"

static dotr_practice_c513_t *active;

void dotr_practice_c513_begin(dotr_practice_c513_t *out, dotr_field_packet_buffer_t *span,
                              float x, float y) {
    out->span = span;
    out->start = span->bytes;
    out->x = x;
    out->y = y;
    out->count = 0;
    out->status = 0;
}

int dotr_practice_c513_open(dotr_practice_c513_t *out) {
    if(active)
        return -EBUSY;
    if(out->status)
        return out->status;
    if(out->span->bytes != out->start)
        return -ESTALE;
    active = out;
    return 0;
}

int dotr_practice_c513_close(dotr_practice_c513_t *out, int invocation) {
    if(out != active)
        return -ESTALE;
    active = NULL;
    return invocation < 0 ? invocation : out->status;
}

static const enum dotr_c604_glow_kind views[] = {
    [DOTR_C513_SPARK] = DOTR_C604_QUAD_SPARK,
    [DOTR_C513_RING] = DOTR_C604_QUAD_RING,
    [DOTR_C513_RADIAL0] = DOTR_C604_QUAD_RADIAL0,
    [DOTR_C513_RADIAL1] = DOTR_C604_QUAD_RADIAL1,
    [DOTR_C513_ROTATED] = DOTR_C604_QUAD_ROTATED,
    [DOTR_C514_CREST] = DOTR_C604_QUAD_CREST,
    [DOTR_BOARD_CELL0] = DOTR_C604_QUAD_BOARD0,
    [DOTR_BOARD_CELL1] = DOTR_C604_QUAD_BOARD1,
};

void dotr_practice_c513_quad(enum dotr_c513_material material, const dotr_c513_quad_t *quad) {
    dotr_practice_c513_t *out = active;
    if(!out || out->status)
        return;
    if(!quad || quad->gain > 128 || (unsigned)material >= sizeof(views) / sizeof(views[0])) {
        out->status = -ENOTSUP;
        return;
    }
    if(!quad->gain)
        return;
    const size_t bytes = out->start + (out->count + 1) * DOTR_EFFECT_QUAD_BYTES;
    if(out->count == DOTR_C513_BATCH_QUADS || bytes > out->span->capacity) {
        out->status = -ENOSPC;
        return;
    }
    const float *w = NULL;
    if(material == DOTR_C513_SPARK || material == DOTR_BOARD_CELL0 || material == DOTR_BOARD_CELL1) {
        for(unsigned j = 0; j < 4; ++j) {
            if(!(quad->view_w[j] > 0.0f) || !isfinite(quad->view_w[j])) {
                out->status = -ERANGE;
                return;
            }
        }
        w = quad->view_w;
    }
    const unsigned index = out->count++;
    out->keys[index] = dotr_effect_ot_key(quad->order_key);
    out->kinds[index] = views[material];
    const dotr_c604_spark_t projected = {
        .x = {quad->x[0], quad->x[1], quad->x[2], quad->x[3]},
        .y = {quad->y[0], quad->y[1], quad->y[2], quad->y[3]},
        .gain = quad->gain,
    };
    dotr_practice_glow_vertices((void *)((uint8_t *)out->span->packets + bytes - DOTR_EFFECT_QUAD_BYTES),
                                  views[material], &projected, w, out->x, out->y);
}

static void emit_fan(const void *center, const void *outline, const void *view,
                     unsigned gain, enum dotr_c513_material material) {
    if(!center || !outline || !view || gain > 128) {
        dotr_practice_c513_quad(material, NULL);
        return;
    }
    if(!gain) return;
    _Alignas(16) float p[9][4];
    memcpy(p, outline, 8*sizeof(*p));
    memcpy(p[8], center, sizeof(*p));
    for(unsigned i=0;i<8;++i)
        for(unsigned j=0;j<3;++j) p[i][j] += p[8][j];
    for(unsigned i=0;i<9;++i) p[i][3]=1;
    dotr_geom_transform_batch(p,view,p,9);
    uint16_t x[9], y[9];
    unsigned mask=0;
    for(unsigned i=0;i<9;++i) {
        float q=1.0f/p[i][3], px=p[i][0]*q, py=p[i][1]*q, z=p[i][2]*q;
        if(!(px>=0 && px<=4095 && py>=0 && py<=4095 && z>=1 && z<=16777215)) continue;
        x[i]=(int)(16*px); y[i]=(int)(16*py); mask|=1u<<i;
    }
    for(unsigned i=0;i<4;++i) {
        const unsigned at[]={2*i+1,i<2?2:6,(i==1||i==2)?4:0,8};
        unsigned needed=(1u<<at[0])|(1u<<at[1])|(1u<<at[2])|(1u<<8);
        if((mask&needed)!=needed) continue;
        dotr_c513_quad_t quad={.gain=gain};
        for(unsigned j=0;j<4;++j) {
            quad.x[j]=x[at[j]]; quad.y[j]=y[at[j]];
            quad.view_w[j]=p[at[j]][3];
        }
        if(material != DOTR_C514_CREST) {
            const float *w=quad.view_w;
            const float depth=(w[0]+w[1]+w[2]+w[3])*0.25f;
            if(!(depth>=0 && depth<0x1p32f)) {
                dotr_practice_c513_quad(material,NULL);
                return;
            }
            quad.order_key=(uint32_t)depth;
        }
        dotr_practice_c513_quad(material,&quad);
    }
}

void dotr_practice_c514_fan(const void *center,const void *outline,const void *view,unsigned gain) {
    emit_fan(center,outline,view,gain,DOTR_C514_CREST);
}

void dotr_practice_board_fan(const void *center,const void *outline,const void *view,unsigned gain,unsigned cell) {
    if(cell >= 2) {
        dotr_practice_c513_quad(DOTR_BOARD_CELL0,NULL);
        return;
    }
    emit_fan(center,outline,view,gain,cell ? DOTR_BOARD_CELL1 : DOTR_BOARD_CELL0);
}

int dotr_practice_c513_finish(dotr_practice_c513_t *out,
                               const pvr_poly_hdr_t materials[DOTR_C604_QUAD_COUNT],
                               const pvr_poly_hdr_t *spark) {
    if(active || out->span->bytes != out->start)
        return -ESTALE;
    if(out->status || !out->count)
        return out->status;

    const pvr_poly_hdr_t *headers[DOTR_C604_QUAD_COUNT];
    for(unsigned i = 0; i < DOTR_C604_QUAD_COUNT; ++i)
        headers[i] = i == DOTR_C604_QUAD_SPARK ? spark : &materials[i];
    uint16_t order[DOTR_C513_BATCH_QUADS];
    uint8_t kinds[DOTR_C513_BATCH_QUADS];
    return dotr_effect_finish_quads(out->span, out->keys, out->kinds, out->count, headers, order, kinds);
}
