#include "campaign_window_draw.h"
#include <errno.h>
#include <string.h>

static _Alignas(32) unsigned char packets[64*1024];
static dotr_campaign_window_materials_t materials;
static dotr_field_packet_buffer_t span;
static dotr_map_quad_writer_t writer;
static _Alignas(32) pvr_poly_hdr_t vmu;
const pvr_poly_hdr_t *dotr_campaign_map_vmu_header(void) { return &vmu; }

void map_packets_start(void) {
    memset(&vmu, 4, 32);
    memset(&materials.solid, 1, 32);
    memset(&materials.icons.images[0], 2, 32);
    memset(&materials.icons.images[1], 3, 32);
    span=(dotr_field_packet_buffer_t){packets,sizeof packets,0};
    writer=(dotr_map_quad_writer_t){.materials=&materials,.ordered=&span};
}

int map_packets_quad(const dotr_campaign_ui_quad_t *quad) {
    size_t start=span.bytes;
    int rc=dotr_campaign_map_quad_append(&writer,quad);
    if(!rc && quad->texture==DOTR_CAMPAIGN_UI_VMU) {
        const pvr_vertex_t *v=(const void *)(packets+start+32);
        if(span.bytes!=start+160 || packets[start]!=4 || v[0].u!=0 || v[0].v!=0 ||
           v[3].u!=1 || v[3].v!=1 || v[0].argb!=0xffffffffu) return -EIO;
    }
    return rc;
}

int map_packets_bytes(void) { return span.bytes; }

int map_packets_control(void) {
    map_packets_start();
    dotr_campaign_ui_quad_t q={.texture=0, .depth=0xfffff8};
    for(int i=0;i<4;i++)
        q.corners[i]=(dotr_campaign_ui_corner_t){(i&1)*24,(i>>1)*23,16,32,64,128,192,128};
    if(map_packets_quad(&q) || span.bytes!=160 || packets[0]!=3) return 1;
    const pvr_vertex_t *v=(void *)(packets+32);
    if(v->argb!=0xff80ffff || v[3].x!=24 || v[3].y!=39 || v[3].flags!=PVR_CMD_VERTEX_EOL) return 2;
    if(map_packets_quad(&q) || span.bytes!=288) return 3;
    span.bytes+=32; /* another writer has inserted a header */
    if(map_packets_quad(&q) || span.bytes!=480 || packets[320]!=3) return 4;
    q.texture=1;
    if(map_packets_quad(&q) || span.bytes!=640 || packets[480]!=2) return 5;
    q.texture=DOTR_CAMPAIGN_UI_SOLID;
    span.capacity=799;
    if(map_packets_quad(&q)!=-ENOSPC || span.bytes!=640) return 6;
    span.capacity=800;
    if(map_packets_quad(&q) || span.bytes!=800 || packets[640]!=1) return 7;
    v=(void *)(packets+672);
    return v->argb==0xff4080c0 ? 0 : 8;
}
