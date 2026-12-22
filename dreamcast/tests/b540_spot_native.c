#include "battle_spot.h"
#include "b540_spot_sample.h"
#include <errno.h>
#include <string.h>
#include <arch/arch.h>
#include <kos/regfield.h>

static unsigned checks, errors, partial, hidden, full;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)
static _Alignas(32) unsigned char output[4096], saved[4096], before[32], after[32], far_run[32];
static dotr_b540_material_t material;
static dotr_battle_order_t scope;
static dotr_battle_run_t runs[4];
static dotr_field_packet_buffer_t span;
/* All matrix inputs in this test are explicit. */
void RhView_GetWorldScreenMatrix(void *unused) { (void)unused; ++errors; }
/* Only the textured SDK header branch needs the VRAM address aperture. */
int hardware_sys_mode(int *region) { (void)region; ++errors; return HW_TYPE_RETAIL; }
static void open_scope(unsigned capacity,unsigned descriptors) {
    memset(output,0xa5,sizeof(output)); memcpy(saved,output,sizeof(output));
    span=(dotr_field_packet_buffer_t){.packets=output,.bytes=32,.capacity=capacity};
    CHECK(!dotr_battle_order_begin(&scope,&span,runs,descriptors,&material,3,5));
}
static int match(const pvr_vertex_t *v,struct sample p) {
    const unsigned c=0xff000000u|(((p.r*p.a+64)>>7)<<16)|(((p.g*p.a+64)>>7)<<8)|((p.b*p.a+64)>>7);
    return v->x==p.x*0x1p-4f-3 && v->y==p.y*0x1p-4f-5 && v->z==p.z*0x1p-24f && v->argb==c;
}
static void compare(float m[16],unsigned gain) {
    open_scope(sizeof(output),4); triangles=0;
    CHECK(original_spot(m,gain)==0);
    CHECK(!dotr_battle_order_ready(&scope,0,before,32));
    CHECK(!native_spot(m,gain));
    CHECK(!dotr_battle_order_ready(&scope,0,after,32));
    CHECK(!dotr_battle_order_ready(&scope,0xffffff,far_run,32));
    CHECK(!memcmp(output,saved,sizeof(output)) && span.bytes==32);
    CHECK(!dotr_battle_order_finish(&scope,0));
    CHECK(!memcmp(output,saved,32) && !memcmp(output+32,far_run,32) && !memcmp(output+64,after,32));
    size_t off=96;
    if(triangles) {
        CHECK(!memcmp(output+off,&material.additive,sizeof(material.additive))); off+=sizeof(material.additive);
    }
    if(triangles==36) { ++full; CHECK(span.bytes==128+32+72*32); }
    else if(triangles) ++partial; else ++hidden;
    unsigned seen=0;
    while(seen<triangles && off+3*32<=span.bytes-32) {
        const pvr_vertex_t *v=(void *)(output+off);
        int pair=v[2].flags!=PVR_CMD_VERTEX_EOL;
        CHECK(v[0].flags==PVR_CMD_VERTEX && v[1].flags==PVR_CMD_VERTEX);
        struct sample *first=reference[triangles-1-seen++];
        CHECK(match(v,first[2]) && match(v+1,first[0]) && match(v+2,first[1]));
        if(pair) {
            CHECK(v[2].flags==PVR_CMD_VERTEX && v[3].flags==PVR_CMD_VERTEX_EOL);
            if(seen>=triangles) { ++errors; break; }
            struct sample *second=reference[triangles-1-seen++];
            CHECK(match(v+1,second[0]) && match(v+3,second[1]) && match(v+2,second[2]));
        }
        off+=(pair?4:3)*32;
    }
    CHECK(seen==triangles && off+32==span.bytes && !memcmp(output+off,before,32));
    CHECK(!memcmp(output+span.bytes,saved+span.bytes,sizeof(output)-span.bytes));
}
__attribute__((noinline)) void dotr_b540_result(void) { __asm__ volatile(""); }
int main(void) {
    float m[16]={0}; m[0]=m[5]=m[10]=m[15]=1; m[14]=20;
    dotr_b540_bind_spot(&material); memset(before,0x11,32);
    CHECK(FIELD_GET(material.additive.cmd,PVR_TA_CMD_TYPE)==PVR_LIST_TR_POLY);
    CHECK(FIELD_GET(material.additive.cmd,PVR_TA_CMD_SHADE)==PVR_SHADE_GOURAUD);
    CHECK(!(material.additive.cmd & PVR_TA_CMD_TXRENABLE));
    CHECK(FIELD_GET(material.additive.mode1,PVR_TA_PM1_DEPTHCMP)==PVR_DEPTHCMP_GEQUAL);
    CHECK(FIELD_GET(material.additive.mode1,PVR_TA_PM1_DEPTHWRITE)==PVR_DEPTHWRITE_DISABLE);
    CHECK(FIELD_GET(material.additive.mode2,PVR_TA_PM2_SRCBLEND)==PVR_BLEND_ONE);
    CHECK(FIELD_GET(material.additive.mode2,PVR_TA_PM2_DSTBLEND)==PVR_BLEND_ONE);
    memset(after,0x22,32); memset(far_run,0x33,32);
    const float origins[][2]={{100,120},{0,120},{120,0},{4090,4090},{-40,120}};
    for(unsigned persp=0;persp<2;++persp) for(unsigned j=0;j<5;++j) {
        m[3]=persp*0.01f; m[12]=origins[j][0]; m[13]=origins[j][1];
        for(int gain=255;gain>=0;gain= gain>0?(gain>=16?gain-16:0):-1) compare(m,gain);
    }
    CHECK(full && partial && hidden && !oracle_errors);
    m[3]=0; m[12]=m[13]=120;
    open_scope(32+32+72*32-1,2); CHECK(native_spot(m,255)==-ENOSPC);
    CHECK(dotr_battle_order_finish(&scope,0)==-ENOSPC && span.bytes==32 && !memcmp(output,saved,sizeof(output)));
    open_scope(sizeof(output),1); CHECK(!native_spot(m,255));
    CHECK(dotr_battle_order_ready(&scope,0,before,32)==-ENOSPC);
    CHECK(dotr_battle_order_finish(&scope,0)==-ENOSPC && !memcmp(output,saved,sizeof(output)));
    open_scope(sizeof(output),2); CHECK(!native_spot(m,255)); CHECK(native_spot(m,255)==-EALREADY);
    CHECK(dotr_battle_order_finish(&scope,0)==-EALREADY && span.bytes==32);
    open_scope(sizeof(output),2); CHECK(dotr_b540_record_spot(0,36,0,30,128,64,64,255,m)==-ENOTSUP);
    CHECK(dotr_battle_order_finish(&scope,0)==-ENOTSUP);
    open_scope(sizeof(output),2); CHECK(dotr_battle_order_ready(&scope,0,output,32)==-EINVAL);
    CHECK(dotr_battle_order_finish(&scope,0)==-EINVAL);
    open_scope(sizeof(output),2); CHECK(!native_spot(m,255)); span.packets=saved;
    CHECK(dotr_battle_order_finish(&scope,0)==-ESTALE && span.bytes==32);
    open_scope(sizeof(output),2); CHECK(!native_spot(m,255));
    CHECK(dotr_battle_order_finish(&scope,-EIO)==-EIO && !memcmp(output,saved,sizeof(output)));
    CHECK(native_spot(m,255)==-ESTALE);
    dotr_b540_result(); return errors!=0;
}
