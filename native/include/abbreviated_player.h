#ifndef DOTR_ABBREVIATED_PLAYER_H
#define DOTR_ABBREVIATED_PLAYER_H
#include "abbreviated_battle.h"
#include "abbreviated_sequence.h"
/* Application scheduler: children update once before their caller, matching
 * the explicit provider used by the original-entry caller oracle. A frame
 * snapshot remains immutable until the next accepted tutorial update. */
typedef struct {
 abbreviated_sequence_t sequence;
 abbreviated_impact_t impact,impact_frame;
 abbreviated_return_t returning,return_frame;
 abbreviated_sequence_input_t observation;
 unsigned auxiliary_ticks;
 bool impact_live,return_live,return_awake,impact_visible,return_visible;
} abbreviated_player_t;
typedef struct {abbreviated_player_t *player;abbreviated_event_fn emit;void *user;} abbreviated_dispatch_t;
static inline void abbreviated_player_event(abbreviated_event_t e,void *data) {
 abbreviated_dispatch_t *d=data;abbreviated_player_t *p=d->player;
 if(e.kind==ABBR_SPAWN&&e.a==604) {
  p->impact=abbreviated_impact_begin(p->sequence.config.mode,!p->sequence.config.leader,false);
  p->impact_frame=p->impact;p->impact_live=p->impact_visible=true;
 } else if(e.kind==ABBR_SPAWN&&e.a==605) {
  p->returning=abbreviated_return_begin(p->sequence.config.destroy_mask,!p->sequence.config.leader);
  p->return_live=true;p->return_awake=p->sequence.config.leader;
 } else if(e.kind==ABBR_SLEEP&&e.a==1)p->return_awake=!e.b;
 else if(e.kind==ABBR_SPAWN&&e.a==500)p->auxiliary_ticks=30;
 d->emit(e,d->user);
}
static inline void abbreviated_player_begin(abbreviated_player_t *p,
 abbreviated_sequence_config_t config,abbreviated_event_fn emit,void *user) {
 *p=(abbreviated_player_t){0};abbreviated_dispatch_t d={p,emit,user};
 abbreviated_sequence_begin(&p->sequence,config,abbreviated_player_event,&d);
}
static inline bool abbreviated_player_step(abbreviated_player_t *p,
 bool ready,bool loaded,bool windows,abbreviated_event_fn emit,void *user) {
 if(p->sequence.done)return false;
 unsigned status=0;p->impact_visible=p->impact_live;
 p->return_visible=p->return_live&&p->return_awake;
 if(p->impact_live) {
  p->impact_frame=p->impact;status=abbreviated_impact_step(&p->impact);
  p->impact_live=!p->impact.done;
 }
 if(p->return_visible) {
  p->return_frame=p->returning;abbreviated_return_step(&p->returning);
  p->return_live=!p->returning.done;
 }
 bool auxiliary=p->auxiliary_ticks!=0;if(auxiliary)--p->auxiliary_ticks;
 abbreviated_sequence_input_t input={.impact_alive=p->impact_live,.return_alive=p->return_live,
  .impact_status=status,.ready=ready,.loaded=loaded,.window_display=windows,.aux_alive=auxiliary};
 p->observation=input;
 abbreviated_dispatch_t d={p,emit,user};
 return abbreviated_sequence_step(&p->sequence,&input,abbreviated_player_event,&d);
}
#endif
