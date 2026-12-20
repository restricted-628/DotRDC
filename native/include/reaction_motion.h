#ifndef DOTR_REACTION_MOTION_H
#define DOTR_REACTION_MOTION_H
#include "dotrdc_math.h"

enum {
    MIRROR_CUE_TICKS=30,            /* C602 */
    MIRROR_FLASH_TICKS=43,          /* C034 */
    MIRROR_HIT_STATUS=7,            /* C555 status 2 */
    MIRROR_HIT_TICKS=25,            /* C555 retirement */
    MIRROR_SCATTER_START=MIRROR_HIT_STATUS+16,
    MIRROR_SCATTER_TICKS=60,        /* C603 */
    RITUAL_MATERIALS_STATUS=134,    /* C059 status 2 */
    RITUAL_RESULT_TICK=135,         /* C059 calls SzDuel_AddUnit */
    RITUAL_FALL_TICK=151,
    RITUAL_SCENE_TICKS=216,
    REACTION_RETURN_TICKS=18
};

typedef struct {float x,y,z;unsigned alpha;} reaction_unit_pose_t;

/* C059 stages at three fixed world points around the board origin.
 * Its approach to the center uses half of the staging velocity. */
static inline reaction_unit_pose_t ritual_material_pose(float x,float z,unsigned ordinal,
                                                         unsigned tick) {
    static const float staging[3][2]={{-150,0},{150,150},{150,-150}};
    float stage_x=staging[ordinal][0],stage_z=staging[ordinal][1];
    float open=shz_fminf(1,tick/35.0f);
    float converge=tick>35?shz_fminf(1,(tick-35)/70.0f):0;
    float rise=tick>103?shz_fminf(1,(tick-103)/26.0f):0;
    unsigned fade=tick>103?tick-103:0;
    float start_x=shz_fmaf(stage_x-x,open,x);
    float start_z=shz_fmaf(stage_z-z,open,z);
    return (reaction_unit_pose_t){start_x*(1-converge),30*open+100*rise,
        start_z*(1-converge),fade<19?255-fade*14:0};
}

/* C059 spawns the result over board center and moves it to its slot. */
static inline reaction_unit_pose_t ritual_result_pose(float x,float z,unsigned tick) {
    unsigned fall=tick>RITUAL_FALL_TICK?tick-RITUAL_FALL_TICK:0;
    float landed=shz_fminf(1,fall/52.0f);
    return (reaction_unit_pose_t){x*landed,130*(1-landed),z*landed,255};
}
#endif
