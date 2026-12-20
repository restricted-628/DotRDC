#ifndef DOTR_PRACTICE_VIEW_H
#define DOTR_PRACTICE_VIEW_H
#include <stdbool.h>
#include <dc/matrix.h>
#include "dotrdc_math.h"
#include <dc/sh4zam.h>
#include "practice_camera.h"
/* Prepare once per changed camera, then reuse across all PVR lists/meshes.
 * Native positive-up coordinates; source yaw 0x4000 looks from positive Z. */
static inline void practice_camera_matrix(matrix_t *matrix,const practice_camera_pose_t *pose) {
    shz_sincos_t a=shz_sincosf(0x4000*PRACTICE_ANGLE-pose->polar[1]);
    shz_sincos_t p=shz_sincosf(pose->polar[2]);
    float r[3]={a.cos,0,-a.sin},u[3]={-a.sin*p.sin,p.cos,-a.cos*p.sin};
    float f[3]={-a.sin*p.cos,-p.sin,-a.cos*p.cos};
    float v[4][3];
    for(unsigned c=0;c<3;++c){v[c][0]=r[c];v[c][1]=u[c];v[c][2]=f[c];}
    v[3][0]=v[3][1]=0;v[3][2]=pose->polar[0];
    for(unsigned c=0;c<3;++c)for(unsigned i=0;i<3;++i)v[3][i]-=pose->target[c]*v[c][i];
    for(unsigned c=0;c<4;++c) {
        (*matrix)[c][0]=320*v[c][2]+800*v[c][0];
        (*matrix)[c][1]=240*v[c][2]-(800*.94f*480/448)*v[c][1];
        (*matrix)[c][2]=0;(*matrix)[c][3]=v[c][2];
    }
}
static inline void practice_camera_model(matrix_t *out,const matrix_t *view,float x,float y,float z,float scale,float facing) {
    for(unsigned r=0;r<4;++r) {
        (*out)[0][r]=(*view)[0][r]*scale*facing;
        (*out)[1][r]=(*view)[1][r]*scale;
        (*out)[2][r]=(*view)[2][r]*scale*facing;
        (*out)[3][r]=(*view)[3][r]+x*(*view)[0][r]+y*(*view)[1][r]+z*(*view)[2][r];
    }
}
/* Closer fixed native board view: distance 450, source pitch 0x17ff.
 * SzView defaults supply screen distance 800 and vertical scale .94.
 * Distance is a user-requested presentation adjustment, not retail parity.
 * Script focus may move the target; controller input cannot change zoom. */
static inline void practice_view_matrix(matrix_t *matrix,unsigned zoom,bool focus,unsigned cx,unsigned cz,
                                       float x,float y,float z,float scale,float facing) {
    (void)zoom;
    const float pitch=0x17ff*(3.14159265358979323846f/32768.0f);
    shz_sincos_t rotation=shz_sincosf(pitch);
    float ey=450.0f*rotation.sin,ez=450.0f*rotation.cos;
    float len=shz_sqrtf(ey*ey+ez*ez),fy=-ey/len,fz=-ez/len;
    float target_z=focus?((float)(int)cz-3.0f)*50.0f:0;
    float target_x=focus?((float)(int)cx-3.0f)*50.0f:0;
    float view[4][3]={{facing*scale,0,0},{0,-fz*scale,fy*scale},{0,fy*facing*scale,fz*facing*scale},
        {x-target_x,-fz*y+fy*(z-target_z)+fz*ey-fy*ez,fy*y+fz*(z-target_z)-fy*ey-fz*ez}};
    for(unsigned c=0;c<4;++c) {
        (*matrix)[c][0]=320.0f*view[c][2]+800.0f*view[c][0];
        (*matrix)[c][1]=240.0f*view[c][2]-(800.0f*.94f*480.0f/448.0f)*view[c][1];
        (*matrix)[c][2]=0;(*matrix)[c][3]=view[c][2];
    }
}
/* FieldPiece's 96x64 window: reuse the admitted mesh and its textures in a
 * small PVR viewport, rather than allocate the PS2's full-frame RTT. The
 * source advances RotY by 0x200 per tick. Preserve the fixed native pitch. */
static inline void practice_field_matrix(matrix_t *matrix,float left,float top,unsigned tick) {
    const float pitch=0x17ff*(3.14159265358979323846f/32768.0f);
    shz_sincos_t rotation=shz_sincosf(pitch);
    float ey=100*rotation.sin+25,ez=100*rotation.cos,len=shz_sqrtf(ey*ey+ez*ez);
    float fy=-ey/len,fz=-ez/len;
    shz_sincos_t yaw=shz_sincosu16((uint16_t)(tick*0x200));
    float view[4][3]={{yaw.cos,fy*-yaw.sin,fz*-yaw.sin},{0,-fz,fy},
                     {yaw.sin,fy*yaw.cos,fz*yaw.cos},{0,0,len}};
    float cx=left+48,cy=(top+33.5f)*(480.0f/448);
    for(unsigned c=0;c<4;++c) {
        (*matrix)[c][0]=cx*view[c][2]+112.5f*view[c][0];
        (*matrix)[c][1]=cy*view[c][2]-(800.0f*.94f*61/448*(480.0f/448))*view[c][1];
        (*matrix)[c][2]=0;(*matrix)[c][3]=view[c][2];
    }
}
/* SzDuel_AddUnit: side zero uses yaw 0x8000, side one uses zero. */
static inline float practice_model_facing(unsigned side) {return side?1.0f:-1.0f;}
#endif
