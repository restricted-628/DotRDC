/* Actual cooked Chunk mesh and yaw track against scalar rotation, before
 * the unchanged screen quantization and additive render passes. */
#include "title_rose_mesh.h"
#include <math.h>

extern const unsigned char roses[];
extern float RhMath_SinI(int), RhMath_CosI(int);
extern void RhGeom_GetRotXYZMatrix(void *, void *);
extern int64_t RhGeom_RotationInterpolate(int, int, float, float);

volatile unsigned checks, failures, first;
#define CHECK(expr) do { ++checks; if (!(expr)) { ++failures; if (!first) first=__LINE__; } } while (0)
__attribute__((noinline)) int title_result(void) { return failures != 0; }

int main(void) {
    static dotr_rose_pair_t pair;
    CHECK(!dotr_rose_pair_open(&pair,roses+32768,1316));
    if (!pair.ready) return title_result();
    const dotr_title_rose_camera_t camera = {320.f, 288.f};
    const uint32_t colors[6] = {1,2,3,4,5,6};
    for (unsigned side=0;side<2;side++) {
        dotr_title_rose_input_t s = {.scale={1.25f,1.25f,1.25f},
            .rotation={1200,-3400,801}, .local_rotation={-1000,291,544},
            .position={side ? 8.f : -8.f,-3,5}};
        float outer[16], local[16];
        RhGeom_GetRotXYZMatrix(outer,s.rotation);
        RhGeom_GetRotXYZMatrix(local,s.local_rotation);
        for (int tick=-1;tick<=400;tick++) {
            dotr_rose_point_t points[6];
            float reference[6][3];
            s.frame=tick<0 ? -1.f : 0.5f*tick;
            CHECK(!dotr_rose_pose(&pair,side,&s,points));
            int yaw=tick<0 ? 0 : pair.angle[tick/2];
            if (tick>=0 && (tick&1))
                yaw=RhGeom_RotationInterpolate(yaw,pair.angle[tick/2+1],0.5f,0.5f);
            float c=RhMath_CosI(yaw), sn=RhMath_SinI(yaw);
            for (int i=0;i<6;i++) {
                const float *p=pair.mesh[side].position[i];
                float x=c*p[0]+sn*p[2], z=c*p[2]-sn*p[0], v[3];
                for (int j=0;j<3;j++)
                    v[j]=local[j]*x+local[j+4]*p[1]+local[j+8]*z;
                for (int j=0;j<3;j++) {
                    float expect=outer[j]*v[0]+outer[j+4]*v[1]+outer[j+8]*v[2];
                    expect=expect*s.scale[0]+s.position[j];
                    reference[i][j]=expect;
                    CHECK(fabsf(points[i].xyzw[j]-expect)<0.0001f);
                }
            }
            pvr_vertex_t output[14];
            CHECK(!dotr_rose_vertices(&pair,side,&camera,points,colors,output));
            for (int i=0;i<14;i++) {
                const dotr_rose_corner_t *corner=&pair.mesh[side].corners[i];
                const float *v=reference[corner->index];
                float depth=50.f+v[2];
                /* Subpixel tolerance before the existing 1/16-pixel snap. */
                CHECK(fabsf(output[i].x-(320.f-camera.focal_x*v[0]/depth))<0.01f);
                CHECK(fabsf(output[i].y-(224.f-camera.focal_y*v[1]/depth))<0.01f);
                CHECK(fabsf(output[i].z-1.f/depth)<0.000001f);
                CHECK(output[i].argb==colors[corner->index]);
                CHECK(output[i].flags==(corner->end ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX));
            }
        }
    }
    return title_result();
}
