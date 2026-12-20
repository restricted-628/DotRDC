#ifndef DOTR_PRACTICE_CAMERA_H
#define DOTR_PRACTICE_CAMERA_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "dotrdc_math.h"
#define PRACTICE_ANGLE (3.1415927f/32768.0f)
/* Tutorial snapshots are exactly two float vectors, not a focus-card ID.
 * Target uses the native positive-up world; polar is distance/yaw/pitch/0. */
typedef struct {float target[4],polar[4];} practice_camera_pose_t;
_Static_assert(sizeof(practice_camera_pose_t)==32,"tutorial camera slot");
typedef struct {
 practice_camera_pose_t current,from,to;
 unsigned duration,elapsed;
} practice_camera_t;
static inline practice_camera_pose_t practice_camera_default(void) {
 return (practice_camera_pose_t){.target={0,0,0,1},.polar={450,0x4000*PRACTICE_ANGLE,0x17ff*PRACTICE_ANGLE,0}};
}
static inline practice_camera_pose_t practice_camera_entry(unsigned side) {
 /* SzDuel_Init loads these two vectors from SLUS_205.15 at 0x2910c0/0x2910d0,
  * then overrides the heading with the first side's yaw. */
 return (practice_camera_pose_t){.target={0,0,0,1},
  .polar={50,(side?0xc000:0x4000)*PRACTICE_ANGLE,1.5706217288970947f,0}};
}
static inline bool practice_camera_moving(const practice_camera_t *c) {return c->elapsed<c->duration;}
static inline void practice_camera_request(practice_camera_t *c,practice_camera_pose_t pose,unsigned frames) {
 c->from=c->current;c->to=pose;c->elapsed=0;c->duration=(uint8_t)frames;
 if(!c->duration)c->duration=1;
 /* SzView_ReqCamera chooses the yaw arc using rounded 0x1000 bins.
  * Preserve the source tie at +half a turn rather than using remainderf. */
 int32_t a=(int32_t)((32768.0f*c->from.polar[1])/3.1415927f),b=(int32_t)((32768.0f*pose.polar[1])/3.1415927f);
 int32_t delta=((b+(b>0?2048:-2048))>>12)-((a+(a>0?2048:-2048))>>12);
 if(delta < -8)c->to.polar[1]+=2*3.1415927f;
 else if(delta>=8)c->to.polar[1]-=2*3.1415927f;
}
/* One accepted simulation update, never a render callback. */
static inline bool practice_camera_step(practice_camera_t *c) {
 if(!practice_camera_moving(c))return false;
 float f=(float)++c->elapsed/(float)c->duration;
 for(unsigned i=0;i<3;++i) {
  c->current.target[i]=c->from.target[i]+f*(c->to.target[i]-c->from.target[i]);
  c->current.polar[i]=c->from.polar[i]+f*(c->to.polar[i]-c->from.polar[i]);
 }
 /* SetLookSP wraps the interpolated yaw after each request update. */
 c->current.polar[1]=shz_fmodf(6.2831855f+c->current.polar[1],6.2831855f);
 c->current.target[3]=1;c->current.polar[3]=0;return true;
}
#endif
