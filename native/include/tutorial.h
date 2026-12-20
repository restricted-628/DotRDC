#ifndef DOTR_TUTORIAL_H
#define DOTR_TUTORIAL_H
#include "duel_rules.h"
#include "abbreviated_player.h"
#include "practice_camera.h"
#include "spell_activation.h"
#include "duel_hud.h"
#include "hand_arrival.h"
#include "reaction_motion.h"
typedef struct {u16 card;u8 x,z,flags,curse,curse_new,open_rate,defense_rate,model_rate;bool active,visible,leader_bound;u8 visibility_goal;s8 move_x,move_z;s16 equip_bonus,stat_modifier;unsigned revision,presented,motion_frame;} tutorial_unit_t;
static inline unsigned tutorial_unit_bind(const tutorial_unit_t *u) {return u->leader_bound?255:u->curse;}
static inline float tutorial_model_reveal(const tutorial_unit_t *unit,unsigned slot) {
 return !slot?1.0f:unit->model_rate/128.0f;
}
typedef enum {TUTORIAL_BOARD,TUTORIAL_SUMMON_SQUARE,TUTORIAL_HAND,TUTORIAL_PLACE,TUTORIAL_MOVE,TUTORIAL_BATTLE,TUTORIAL_INFO,TUTORIAL_SPELL,TUTORIAL_SURRENDER,TUTORIAL_HAND_DESTROY,TUTORIAL_OVERRUN,TUTORIAL_COMMIT_MOVE,TUTORIAL_CRUSH,TUTORIAL_REVEAL,TUTORIAL_OPTIONS,TUTORIAL_HAND_REVIEW,TUTORIAL_COMBINE,TUTORIAL_REACTION,TUTORIAL_EXODIA,TUTORIAL_DESTINY} tutorial_control_t;
typedef enum {DUEL_UNDECIDED,DUEL_PLAYER_WON,DUEL_OPPONENT_WON,DUEL_DRAW} duel_result_t;
static inline bool tutorial_control_has_hand(tutorial_control_t c) {
 return c==TUTORIAL_HAND||c==TUTORIAL_PLACE||c==TUTORIAL_HAND_REVIEW;
}
enum { TUTORIAL_TURN_CAMERA_UPDATES=32, TUTORIAL_ENTRY_FADE_MAX=128,
       EXODIA_CUE_INTERVAL=16,EXODIA_FIRST_PULSE=80,EXODIA_PULSE_UPDATES=42,EXODIA_FADE_UPDATES=24,
       CRUSH_FADE_START=32,CRUSH_FADE_UPDATES=17,CRUSH_WAVE_END=53,
       CRUSH_REMOVE_UPDATE=65,CRUSH_END_UPDATE=67 };
enum { DUEL_ENTRY_PULLBACK=28,DUEL_ENTRY_BOARD_UP=44,DUEL_ENTRY_CLOSE=75,
       DUEL_ENTRY_SUMMON=91,DUEL_ENTRY_REVEAL=109,DUEL_ENTRY_EFFECT_END=133,DUEL_ENTRY_HOLD_END=163 };
enum { C509_START_TICK=7,C509_IMPACT_TICK=22,C509_DAMAGE_TICK=C509_START_TICK+45,
       C509_RETURN_TICKS=23, HAND_DESTROY_TICKS=60 };
enum { LEADER_REVEAL_BURST=20,LEADER_REVEAL_TARGET=37,LEADER_REVEAL_FLIP=53,
       LEADER_REVEAL_RETURN=54,LEADER_REVEAL_END=72,
       DESTINY_CHILD_START=10,DESTINY_CHILD_TICKS=49,DESTINY_RESTORE=DESTINY_CHILD_START+DESTINY_CHILD_TICKS,
       DESTINY_DRAW=DESTINY_RESTORE+17 };

typedef struct {
 u16 cards[6],results[5],grave[10];
 s16 pair_bonus[6];
 unsigned count,grave_count,hand_mask,bonus,pair,tick,side,x,z;
 unsigned fusion_mask,equip_mask;
 bool preview,preview_return;
 u32 effect_seed;
 int field_slot,moving_slot;
} tutorial_combo_t;
typedef enum {TUTORIAL_CIRCLE,TUTORIAL_MIRROR_FORCE,TUTORIAL_ULTIMATE_RITUAL} tutorial_reaction_kind_t;
typedef enum {
    CIRCLE_REVEAL,CIRCLE_CARD_CUE,CIRCLE_ACTIVATE,CIRCLE_STRIKE,CIRCLE_RETURN
} tutorial_circle_phase_t;
enum { CIRCLE_CARD_CUE_TICKS=30,CIRCLE_STRIKE_TICKS=46,CIRCLE_RETURN_TICKS=18 };
typedef enum {
    REACTION_REVEAL,REACTION_CARD_CUE,REACTION_ACTIVATION,REACTION_FLASH,
    REACTION_HIT,REACTION_SCATTER,REACTION_MATERIAL_REVEAL,REACTION_RITUAL,REACTION_RETURN
} tutorial_reaction_phase_t;
typedef struct {
 practice_camera_pose_t camera;
 unsigned focus,focus_side,caster_side,caster,subject,targets,result_slot,tick;
 tutorial_reaction_kind_t kind;
 tutorial_circle_phase_t circle_phase;
 tutorial_reaction_phase_t phase;
 unsigned scatter_slot,anchor_x,anchor_z;
} tutorial_reaction_t;
typedef struct {
 unsigned lesson,stage,input,frame,message,message_kind,blackout,focus_card,focus_side;
 bool live;
 duel_result_t result;
 unsigned ai_wait,result_ticks;
 u16 reward_pool[16],reward[8],rank_changes[683];
 u8 reward_stops[3],reward_lines;
 bool result_acknowledged;
 unsigned reward_count,reward_stopped,reward_awarded,rank_count,rank_cursor,hidden_card;
 unsigned entry_fade;
 unsigned turn_settle;
 unsigned blur_level;
 practice_camera_t camera;
 int camera_unit;
 duel_hud_t hud;
 int message_x,message_y,hint_x,hint_y;
 unsigned hint_ticks,hint_rotation,revision,presented,blocked;
 unsigned hand_slot,selected_unit,origin_x,origin_z;
 unsigned moving_side,moving_slot,moving_x,moving_z;
 unsigned moving_next_x,moving_next_z;
 bool moving_into_crush;
 unsigned crush_phase,crush_ticks,crush_destroyed,reveal_ticks;
 practice_camera_pose_t crush_camera;
 unsigned crush_focus_card,crush_focus_side;
 practice_camera_pose_t reveal_camera,destiny_camera;
 unsigned reveal_focus_card,reveal_focus_side,destiny_tick;
 hand_arrival_t hand_arrival;
 unsigned card_ticks;bool card_deploy,card_deploy_full;practice_camera_pose_t card_camera;
 tutorial_combo_t combo;
 tutorial_reaction_t reaction;
 unsigned trap_preview;
 unsigned hand_destroy_card,hand_destroy_ticks,hand_destroyed;
 unsigned info_card,info_page,info_side,surrender_choice;
 tutorial_control_t info_return;
 unsigned surrender_slide;bool surrender_closing;
 unsigned option_row,option_bits,option_slide;bool option_closing,option_manual;
 u8 analog[4];
 unsigned spell_targets,spell_ticks,spell_phase,spells,spell_side,spell_slot;
 spell_activation_t activation;
 unsigned overrun_side,overrun_attacker,overrun_target,overrun_ticks,overruns;
 bool overrun_attacker_loses,overrun_friendly,overrun_moving;
 bool message_open,hint_open,ready,complete,exit_requested,ignore_judge,entry_pending,turn_camera;
 unsigned entry_tick;
 unsigned battles,battle_ticks,battle_side,battle_attacker,battle_defender;
 unsigned battle_cards[2],battle_effect_damage[2];
 bool battle_lp_applied,battle_resolved,battle_effect_applied,battle_capture_pending;
 unsigned battle_post_ticks,battle_aux_unit;
 unsigned battle_post_x,battle_post_z;
 unsigned battle_effect_x,battle_effect_z;
 struct {
  practice_camera_pose_t camera;
  unsigned tick,side;
  u8 slots[4];
  bool pending,shown;
 } exodia;
 duel_battle_result_t battle;
 tutorial_control_t control;
 tutorial_unit_t units[2][11];u8 terrain[49];
} tutorial_state_t;
static inline float tutorial_board_entry_height(const tutorial_state_t *t) {
    if(t->entry_pending)return -35.0f;
    if(!t->entry_tick||t->entry_tick>=DUEL_ENTRY_BOARD_UP)return 0;
    if(t->entry_tick<=DUEL_ENTRY_PULLBACK)return -35.0f;
    return -35.0f+35.0f*(t->entry_tick-DUEL_ENTRY_PULLBACK)/(DUEL_ENTRY_BOARD_UP-DUEL_ENTRY_PULLBACK);
}
static inline float tutorial_entry_leader_alpha(const tutorial_state_t *t) {
    if(!t->live)return 1;
    if(t->entry_pending||(t->entry_tick&&t->entry_tick<=DUEL_ENTRY_REVEAL))return 0;
    if(!t->entry_tick||t->entry_tick>=DUEL_ENTRY_REVEAL+16)return 1;
    return (t->entry_tick-DUEL_ENTRY_REVEAL)/16.0f;
}

/* Use one card plane for all terrain. The tallest mesh, Forest, reaches
 * 30.49 units, so the common plane is just above 31. */
static inline float tutorial_card_elevation(unsigned field) {
    (void)field;
    return 26.0f;
}
static inline float tutorial_board_card_height(const tutorial_state_t *state,unsigned x,unsigned z) {
    return 5.01f+tutorial_card_elevation(state->terrain[z*7+x]);
}
int tutorial_leader_stat_bonus(unsigned side,unsigned card,unsigned x,unsigned z);
int tutorial_unit_stat_bonus(const tutorial_state_t *state,const tutorial_unit_t *u);
unsigned tutorial_summon_cost(unsigned side,unsigned card);
static inline float tutorial_unit_elevation(const tutorial_state_t *state,const tutorial_unit_t *u) {
    float x=u->x+u->move_x*.02f,z=u->z+u->move_z*.02f;
    unsigned col=(unsigned)x,row=(unsigned)z;
    unsigned right=col<6?col+1:col,bottom=row<6?row+1:row;
    float dx=x-col,dz=z-row;
    float a=tutorial_card_elevation(state->terrain[row*7+col]);
    float b=tutorial_card_elevation(state->terrain[row*7+right]);
    float c=tutorial_card_elevation(state->terrain[bottom*7+col]);
    float d=tutorial_card_elevation(state->terrain[bottom*7+right]);
    a=shz_fmaf(b-a,dx,a);c=shz_fmaf(d-c,dx,c);
    return shz_fmaf(c-a,dz,a);
}
static inline bool tutorial_activation_card(const tutorial_state_t *state,unsigned *side,unsigned *slot) {
    if(state->control==TUTORIAL_SPELL&&state->spell_phase==5) {
        *side=state->spell_side;*slot=state->spell_slot;
        return true;
    }
    if(state->control==TUTORIAL_REACTION&&
       ((state->reaction.kind==TUTORIAL_CIRCLE&&state->reaction.circle_phase==CIRCLE_ACTIVATE)||
        (state->reaction.kind==TUTORIAL_ULTIMATE_RITUAL&&state->reaction.phase==REACTION_ACTIVATION))) {
        *side=state->reaction.caster_side;*slot=state->reaction.caster;
        return true;
    }
    return false;
}
static inline reaction_unit_pose_t tutorial_reaction_pose(const tutorial_state_t *state,unsigned side,unsigned slot) {
    const tutorial_unit_t *u=&state->units[side][slot];
    float x=((int)u->x-3)*50.0f+u->move_x,z=((int)u->z-3)*50.0f+u->move_z;
    reaction_unit_pose_t pose={x,0,z,255};
    if(state->control!=TUTORIAL_REACTION)return pose;
    const tutorial_reaction_t *r=&state->reaction;
    if(r->kind==TUTORIAL_ULTIMATE_RITUAL&&r->phase==REACTION_RITUAL&&side==r->caster_side) {
        if(r->result_slot==slot&&r->result_slot)return ritual_result_pose(x,z,r->tick);
        else if(r->tick<RITUAL_MATERIALS_STATUS&&(r->targets&(1u<<slot))) {
            unsigned lower=r->targets&((1u<<slot)-1);
            unsigned ordinal=__builtin_popcount(lower);
            return ritual_material_pose(x,z,ordinal,r->tick);
        }
    } else if(r->kind==TUTORIAL_MIRROR_FORCE&&r->phase==REACTION_SCATTER&&side!=r->caster_side&&
              (r->targets&(1u<<slot))) {
        /* The focused card is submitted as fragments by the scatter effect. */
        pose.alpha=0;
    }
    if(r->kind==TUTORIAL_ULTIMATE_RITUAL&&r->phase==REACTION_RITUAL)
        pose.alpha=r->tick<7?255-38*r->tick:0;
    return pose;
}
static inline float tutorial_reaction_model_scale(const tutorial_state_t *state,unsigned side,unsigned slot) {
    const tutorial_reaction_t *r=&state->reaction;
    if(state->control!=TUTORIAL_REACTION)return 1;
    if(r->kind==TUTORIAL_MIRROR_FORCE&&r->phase==REACTION_SCATTER&&side!=r->caster_side&&(r->targets&(1u<<slot)))
        return slot==r->scatter_slot&&r->tick<32?1:0;
    /* C059 shrinks all existing models as the camera follows the cards.
     * The result's airborne presentation is also a card request. */
    if(r->kind==TUTORIAL_ULTIMATE_RITUAL&&r->phase==REACTION_RITUAL)
        return shz_fmaxf(0,1-.18f*r->tick);
    return 1;
}
static inline bool tutorial_combo_owns_unit(const tutorial_state_t *state,unsigned side,unsigned slot) {
    return state->control==TUTORIAL_COMBINE&&side==state->combo.side&&
        (slot==(unsigned)state->combo.field_slot||slot==(unsigned)state->combo.moving_slot);
}
static inline bool tutorial_combo_previews_unit(const tutorial_state_t *state,unsigned side,unsigned slot) {
    return state->control==TUTORIAL_PLACE&&state->combo.preview&&
        side==state->combo.side&&slot==(unsigned)state->combo.field_slot;
}
static inline bool tutorial_combo_result_face_up(const tutorial_state_t *state) {
    const tutorial_combo_t *combo=&state->combo;
    assert(combo->count>=2);
    return !state->live||combo->moving_slot>=0||
        (combo->equip_mask&(1u<<(combo->count-2)));
}
static inline float tutorial_combo_preview_model_scale(const tutorial_state_t *state,unsigned side,unsigned slot) {
    if(!tutorial_combo_previews_unit(state,side,slot))return 1;
    return state->card_ticks>=8?0:1-state->card_ticks/8.0f;
}
static inline unsigned tutorial_field_card_alpha(const tutorial_state_t *state, unsigned side, unsigned slot) {
    if(!slot&&state->live&&(state->entry_pending||state->entry_tick))
        return (unsigned)(tutorial_entry_leader_alpha(state)*255.0f);
    if(tutorial_combo_owns_unit(state,side,slot)||tutorial_combo_previews_unit(state,side,slot))return 0;
    if(state->control==TUTORIAL_REACTION)return tutorial_reaction_pose(state,side,slot).alpha;
    if (state->control==TUTORIAL_CRUSH&&state->crush_phase==1&&
        state->crush_ticks>CRUSH_FADE_START&&side==state->moving_side&&slot==state->moving_slot) {
        unsigned elapsed=state->crush_ticks-CRUSH_FADE_START;
        return elapsed<CRUSH_FADE_UPDATES?(CRUSH_FADE_UPDATES-elapsed)*255/CRUSH_FADE_UPDATES:0;
    }
    if (state->control != TUTORIAL_OVERRUN||state->overrun_moving) return 255;
    bool fading;
    if (state->overrun_attacker_loses)
        fading = side == state->overrun_side && slot == state->overrun_attacker;
    else
        fading = side == (state->overrun_side ^ !state->overrun_friendly) && slot == state->overrun_target;
    return fading ? (16 - state->overrun_ticks) * 255 / 16 : 255;
}
bool tutorial_start(unsigned lesson, const duel_setup_t *setup);
bool tutorial_start_campaign(const duel_setup_t *setup);
void tutorial_init(unsigned lesson);
void tutorial_tick(unsigned keys);
void tutorial_animate(unsigned ticks);
const tutorial_state_t *tutorial_state(void);
unsigned tutorial_reel_card(unsigned reel,int row);
bool tutorial_popup_waits_for_input(void);
const abbreviated_player_t *tutorial_battle_presentation(void);
void tutorial_frame_submitted(unsigned revision);
unsigned tutorial_frame_token(void);
unsigned tutorial_step(void);
bool tutorial_has_model(unsigned card);
bool tutorial_summon_square(unsigned side,int x,int z);
bool tutorial_move_square(int x,int z);
unsigned tutorial_unit_move_range(unsigned side,unsigned slot);
int tutorial_selftest(void);
s32 tutorial_pad_check(s32 pad,s32 kind,s32 mask);
void tutorial_analog(s32 pad,s32 axis,s32 value);
s32 TaTuto_Lesson1(s32 event,u8 *ctl);
s32 TaTuto_Lesson2(s32 event,void *ctl);
s32 TaTuto_Lesson3(s32 event,void *ctl);
s32 TaTuto_Lesson4(s32 event,void *ctl);
s32 TaTuto_Lesson5(s32 event,void *ctl);
void func_00178320(s32 event);
void TaTuto_DrawTrapArea(void *ctl,s32 interval,s32 x,s32 z);
void func_0027F5B0(void);
void func_00175E60(void);
s32 func_0027FB30(s32 msg,u16 *time);
s32 func_0027FBA0(s32 msg,u16 *time);
s32 func_0027FC20(s32 start,s32 end,void *ctl);
s32 func_0027FDA0(s32 msg);
s32 func_0027F630(void *ctl,s32 interval,s32 rotation,s32 x,s32 y);
s32 func_0027F890(s32 speed,s32 direction,s32 unused);
s32 func_0027FA30(void *camera,s32 speed);
s32 func_0027FAB0(void *camera);
s32 func_00172510(s32 card);
void TaTuto_FocusUnit_001745F0(s32 card);
void TaTuto_FocusUnit_00175BA0(s32 card);
void TaView_ReqStdCompleteView(s32 frames);
void TaView_ReqHalfFarView(s32 frames);
void SzDuel_OpenMsgPopup(s32 kind,s32 x,s32 y,s32 message);
void SzDuel_CloseMsgPopup(void);
void SzDuel_CloseHandCursor(void);
s32 SzDuel_SetPlayerCur(s32 side,s32 x,s32 z);
void SzDuel_AddUnit(s32 side,s32 x,s32 z,s32 card,s32 leader);
s32 SzDuel_DelUnit(s32 side,s32 unit);
void *SzDuel_MoveUnit(s32 side,s32 unit,s32 x,s32 z);
s32 SzDuel_SetUnitStatus(s32 side,s32 unit,s32 flag,s32 on);
s32 SzDuel_SetField(s32 x,s32 z,s32 field);
void SzDuel_SetIgnoreJudge(s32 value);
s32 SzEffect_IsModelStandby2(s32 id);
void SzDuel_SetUnitCurseRest(s32 side,s32 unit,s32 turns);
void Ta_SetUnitCurseRest(s32 side,s32 unit,s32 turns);
s32 SzDuel_SetUnitCtlGoal(s32 side,s32 unit,s8 goal);
s32 SzDuel_SetUnitCtlRate(s32 side,s32 unit,s32 direction,s32 rate);
#endif
