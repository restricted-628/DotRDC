#ifndef DOTR_ABBREVIATED_CARD_MATRIX_H
#define DOTR_ABBREVIATED_CARD_MATRIX_H
#include "abbreviated_card.h"
#include <string.h>
#ifndef ABBREVIATED_CARD_SINCOS
#error Supply the selected SH4ZAM or test trigonometry provider
#endif
/* Column-major native card transform. C604 explicitly enables the split
 * rotation path: T(position) R(look) Ry(spin) Rxz(tilt) S(scale).
 * Combining rotation+look componentwise changes the arrival animation. */
static inline void abbreviated_card_rotation(float m[4][4],const int32_t a[3]) {
 float s[3],c[3];for(unsigned i=0;i<3;++i)ABBREVIATED_CARD_SINCOS((uint16_t)a[i],&s[i],&c[i]);
 memset(m,0,sizeof(float)*16);m[3][3]=1;
 m[0][0]=c[1]*c[2];m[0][1]=c[1]*s[2];m[0][2]=-s[1];
 m[1][0]=s[0]*s[1]*c[2]-c[0]*s[2];m[1][1]=s[0]*s[1]*s[2]+c[0]*c[2];m[1][2]=s[0]*c[1];
 m[2][0]=c[0]*s[1]*c[2]+s[0]*s[2];m[2][1]=c[0]*s[1]*s[2]-s[0]*c[2];m[2][2]=c[0]*c[1];
}
static inline void abbreviated_card_matrix_multiply(float out[4][4],const float a[4][4],const float b[4][4]) {
 float m[4][4];
 for(unsigned c=0;c<4;++c)for(unsigned r=0;r<4;++r) {
  m[c][r]=a[0][r]*b[c][0];for(unsigned k=1;k<4;++k)m[c][r]+=a[k][r]*b[c][k];
 }
 memcpy(out,m,sizeof(m));
}
static inline void abbreviated_card_model(float out[4][4],const abbreviated_card_pose_t *p) {
 float look[4][4],yaw[4][4],tilt[4][4];
 int32_t y[3]={0,p->rotation[1],0},xz[3]={p->rotation[0],0,p->rotation[2]};
 abbreviated_card_rotation(look,p->look);abbreviated_card_rotation(yaw,y);abbreviated_card_rotation(tilt,xz);
 for(unsigned r=0;r<3;++r)look[3][r]=p->position[r];
 for(unsigned r=0;r<4;++r){tilt[0][r]*=p->scale[0];tilt[1][r]*=p->scale[1];}
 abbreviated_card_matrix_multiply(yaw,look,yaw);abbreviated_card_matrix_multiply(out,yaw,tilt);
}
#endif
