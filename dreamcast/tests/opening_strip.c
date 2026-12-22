/* Shared projected positions must not merge the two sides of a UV seam. */
#include "retained_surface.h"

volatile unsigned checks, errors;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)
static _Alignas(32) pvr_vertex_t packets[10], corners[7];
static dotr_model_vertex_t vertices[4];
static const uint16_t indices[] = {0, 1, 2, 3, 2, 1, 0};

__attribute__((noinline)) void strip_done(void) { __asm__ volatile(""); }

int main(void) {
    /* X/Y/W come from a nonidentity joint. Compare the fused clip summary
     * against the original planes, including the side-guard boundaries. */
    const dotr_model_nonpoint_t method = {.homogeneous=true};
    const dotr_model_joint_t joint = {.position={{1},{0,1},{0,0,0,1},{0,0,1,0}}};
    const dotr_model_material_t material = {.alpha=128};
    const dotr_surface_planes_t planes = {640,448,1.01f,99.99f};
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
    strip_done();
    return 0;
}
