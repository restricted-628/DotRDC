/* Shared projected positions must not merge the two sides of a UV seam. */
#include "retained_surface.h"

volatile unsigned checks, errors;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)
static _Alignas(32) pvr_vertex_t packets[10], corners[7];
static dotr_model_vertex_t vertices[4];
static uint16_t indices[] = {0, 1, 2, 3, 2, 1, 0};

__attribute__((noinline)) void strip_done(void) { __asm__ volatile(""); }

int *__errno(void) { static int e; return &e; }
int pvr_frustum_clip_triangle(pvr_vertex_t *out,size_t n,const pvr_vertex_t in[3],
                              const pvr_frustum_t *f,uint32_t flags,pvr_frustum_clip_result_t *r) {
    (void)out; (void)n; (void)in; (void)f; (void)flags; (void)r;
    ++errors;
    return -1;
}
int main(void) {
    /* X/Y/W come from a nonidentity joint. Compare the fused clip summary
     * against the original planes, including the side-guard boundaries. */
    const dotr_model_nonpoint_t method = {.homogeneous=true};
    const dotr_model_joint_t joint = {.position={{1},{0,1},{0,0,0,1},{0,0,1,0}}};
    const dotr_model_material_t material = {.alpha=128};
    const dotr_surface_planes_t planes = {640,448,1.01f,99.99f};
    CHECK(dotr_model_surface_box(&joint,(const int16_t[]){10,10,4,100,100,5},&planes)==1);
    CHECK(dotr_model_surface_box(&joint,(const int16_t[]){-100,10,4,-10,100,5},&planes)==-1);
    CHECK(dotr_model_surface_box(&joint,(const int16_t[]){-10,10,4,10,100,5},&planes)==0);
    CHECK(dotr_model_surface_box(&joint,(const int16_t[]){10,10,-1,100,100,5},&planes)==0);
    const dotr_model_rigid_row_t rows[] = {
        {.influence={.xyz={0,0,2}}}, {.influence={.xyz={1280,896,2}}},
        {.influence={.xyz={-1280,0,2}}}, {.influence={.xyz={-1281,-1,2}}},
        {.influence={.xyz={2560,0,2}}}, {.influence={.xyz={2561,897,2}}},
        {.influence={.xyz={0,0,1}}}, {.influence={.xyz={0,0,100}}},
    };
    const unsigned char expected[] = {0,0,1,69,2,74,16,32};
    unsigned char codes[8] = {0};
    dotr_model_vertex_t projected[8];
    dotr_surface_summary_t summary = {0};
    CHECK(dotr_model_rigid_surface(&method,&joint,rows,8,&material,projected,false,
                                   &planes,codes,&summary,NULL));
    CHECK(summary.ready && !summary.common && summary.any==127);
    for(unsigned i=0; i<8; ++i) {
        CHECK(codes[i]==expected[i]);
        CHECK(projected[i].q==0 && projected[i].screen[2]==rows[i].influence.xyz[2]);
    }
    CHECK(dotr_model_rigid_surface(&method,&joint,rows+2,2,&material,projected,false,
                                   &planes,codes,&summary,NULL));
    CHECK(summary.common==1 && summary.any==69);
    CHECK(dotr_model_rigid_surface(&method,&joint,rows,2,&material,projected,false,
                                   &planes,NULL,&summary,NULL));
    CHECK(summary.ready && !summary.common && !summary.any && projected[0].q==0);
    /* One light calculation may serve different depths, but each vertex
     * keeps its own fog and clipping. A new frame changes the source color. */
    const dotr_model_rigid_row_t shared[] = {
        {.influence={.normal={2},.xyz={0,0,2}}},
        {.material=1,.influence={.normal={2},.xyz={0,0,5}}},
        {.influence={.normal={2},.xyz={-1,0,9}}},
        {.influence={.normal={2},.xyz={0,0,15}}},
    };
    const uint8_t back[] = {0,0,2,1};
    const dotr_model_material_t colors[] = {
        {.diffuse={1},.ceiling={255},.alpha=255},
        {.ambient={7},.ceiling={255},.alpha=64},
    };
    dotr_model_nonpoint_t lit = method;
    lit.fog.depth_offset = 200;
    lit.fog.depth_slope = 2;
    dotr_model_joint_t moving = joint;
    for(unsigned pass=1;pass<=2;++pass) {
        moving.normal_rgb[0][0] = 15*pass;
        CHECK(dotr_model_rigid_surface(&lit,&moving,shared,4,colors,projected,false,
                                       &planes,codes,&summary,back));
        CHECK(projected[1].rgba[0]==7 && projected[1].rgba[3]==64);
        CHECK(projected[2].rgba[0]==30*pass && projected[3].rgba[0]==30*pass);
        CHECK(projected[2].rgba[3]==255 && codes[2]==1 && !codes[3]);
        CHECK(projected[0].fog==196 && projected[2].fog==182 && projected[3].fog==170);
    }
    /* The old path projected a view-space joint per vertex. Compare a
     * rotated + translated joint folded into the viewport once instead,
     * including points crossing the eye, guard and far planes. */
    dotr_model_nonpoint_t camera = {
        .homogeneous=true, .clipped=true, .height_fog=true,
        .view_to_screen={{800},{0,-752},{320,224,0,1},{0,0,1}},
        .screen_to_world_y={0,-1.0f/752,0,224.0f/752},
        .fog={.depth_offset=210,.depth_slope=1,.height_slope=0.5f}
    };
    const dotr_model_joint_t view = {.position={{0,0,-1},{0,1},{1},{1,-2,10,1}}};
    const dotr_model_joint_t folded = {
        .position={{-320,-224,0,-1},{0,-752},{800},{4000,3744,1,10}}
    };
    dotr_model_vertex_t reference[8];
    unsigned char ref_codes[8];
    dotr_surface_summary_t ref_summary;
    CHECK(dotr_model_rigid_surface(&camera,&view,rows,8,&material,reference,false,
                                   &planes,ref_codes,&ref_summary,NULL));
    camera.clipped=false;
    CHECK(dotr_model_rigid_surface(&camera,&folded,rows,8,&material,projected,false,
                                   &planes,codes,&summary,NULL));
    CHECK(summary.any==ref_summary.any && summary.common==ref_summary.common);
    for(unsigned i=0;i<8;++i) {
        CHECK(codes[i]==ref_codes[i] && projected[i].fog==reference[i].fog);
        for(unsigned j=0;j<3;++j) {
            float delta=projected[i].screen[j]-reference[i].screen[j];
            CHECK(delta>=-0.01f && delta<=0.01f);
        }
    }
    for(unsigned i = 0; i < 4; ++i)
        vertices[i] = (dotr_model_vertex_t){
            .screen = {32 + i, 24 - i, 2 + i}, .rgba = {7, 31, 82, 224}, .fog = i
        };
    for(unsigned i = 0; i < 7; ++i) {
        corners[i].u = i * 0.125f;
        corners[i].v = 1 - corners[i].u;
        corners[i].oargb = 0x7f003300u + i;
    }
    for(unsigned pad = 0; pad <= 1; ++pad) {
        memset(packets, 0, sizeof(packets));
        surface_write_run(packets, corners, indices, vertices, 7, pad);
        if(pad)
            CHECK(!memcmp(packets, packets + 1, sizeof(*packets)));
        for(unsigned i = 0; i < 7; ++i) {
            const unsigned j = indices[i];
            const float q = 1.0f / (2 + j);
            const pvr_vertex_t *v = packets + pad + i;
            CHECK(v->flags == (i == 6 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX));
            CHECK(v->x == (32 + j) * q && v->y == (24 - j) * q + 16 && v->z == q);
            CHECK(v->u == corners[i].u && v->v == corners[i].v);
            CHECK(v->argb == 0xe0071f52u && v->oargb == (((255u - j) << 24) | (0x3300u + i)));
            CHECK(vertices[j].screen[2] == 2 + j && vertices[j].q == q);
        }
        CHECK(!packets[7 + pad].flags);
    }
    /* Poison all earlier codes. A fully interior ordered strip has none. */
    bool stale[4]={true,true,true,true};
    pvr_chunk_cached_strip_t strip={.vertex_count=7};
    pvr_chunk_model_cache_t cache={.strip_count=1,.strips=&strip,.vertices=corners,
                                    .source_indices=indices,.vertex_count=7};
    pvr_poly_hdr_t header={0};
    header.m0.list_type=PVR_LIST_TR_POLY;
    const pvr_poly_hdr_t *materials[]={&header};
    dotr_practice_model_draw_t model={.mesh={&cache,4,NULL},.materials=materials};
    retained_model_work_t work={.vertices=vertices,.accepted=stale,.vertex_capacity=4,
                                 .surface={.ready=true}};
    dotr_model_view_t v={.width=640,.height=448,.near_depth=1,.far_depth=100};
    dotr_scene_model_frame_t frame={.opaque={packets,0,0},.cutout={packets,0,0},
                                    .ordered={packets,sizeof(packets),0}};
    CHECK(!dotr_surface_packets(&v,&model,&work,&frame,true,0,NULL,0,NULL));
    CHECK(frame.ordered.bytes==8*32 && packets[7].flags==PVR_CMD_VERTEX_EOL);
    strip_done();
    return 0;
}
