#include "card_control.h"
#include <stdio.h>
#include <string.h>
static uint32_t bits(float x){uint32_t v;memcpy(&v,&x,4);return v;}
int main(void) {
 const abbreviated_card_pose_t a={{-250,8,800},{.46875f,.489130437f},{0,65536,65536},{-8192,-32768,0}};
 const abbreviated_card_pose_t b={{50,5.01f,-100},{.1f,.1f},{-16384,32768,32768},{0,0,0}};
 for(unsigned tick=0;tick<=30;++tick) {
  abbreviated_card_pose_t p=card_control_pose(&a,&b,tick);
  printf("[%u,%u,%u,%u,%u,%d,%d,%d,%d,%d,%d]\n",
   bits(p.position[0]),bits(p.position[1]),bits(p.position[2]),bits(p.scale[0]),bits(p.scale[1]),
   p.rotation[0],p.rotation[1],p.rotation[2],p.look[0],p.look[1],p.look[2]);
 }
}
