#include <math.h>
#include <stdio.h>
static void trig(unsigned a,float *s,float *c){double r=a*(6.28318530717958647692/65536);*s=sin(r);*c=cos(r);}
#define ABBREVIATED_CARD_SINCOS trig
#include "abbreviated_card_matrix.h"
int main(void) {
 abbreviated_card_pose_t p;
 while(scanf("%f %f %f %f %f %d %d %d %d %d %d",&p.position[0],&p.position[1],&p.position[2],&p.scale[0],&p.scale[1],&p.rotation[0],&p.rotation[1],&p.rotation[2],&p.look[0],&p.look[1],&p.look[2])==11) {
  float m[4][4];abbreviated_card_model(m,&p);printf("[");
  for(unsigned i=0;i<16;++i)printf("%s%.9g",i?",":"",m[i/4][i%4]);puts("]");
 }
}
