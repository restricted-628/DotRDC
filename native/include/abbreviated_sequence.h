#ifndef DOTR_ABBREVIATED_SEQUENCE_H
#define DOTR_ABBREVIATED_SEQUENCE_H
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
/* Native BTL_001 caller for admitted ordinary tutorial battles. Child
 * lifetime observations are inputs; this module owns no render/audio/loader
 * resources. Events are dispatched by the caller once per accepted update.
 * Attribute-revision C513 and AP/DP modifiers are outside this admission. */
enum abbreviated_event_kind {
 ABBR_WINDOW,ABBR_LOAD,ABBR_CAMERA,ABBR_RESTORE,ABBR_SOUND,ABBR_BLUR,
 ABBR_BUSY,ABBR_CLOSE,ABBR_SPAWN,ABBR_SLEEP,ABBR_FADE_BOARD,ABBR_FADE_MONSTER,
 ABBR_LP,ABBR_CURSE,ABBR_POPUP,ABBR_LEADER_EXP
};
typedef struct {enum abbreviated_event_kind kind;int32_t a,b,c,d;} abbreviated_event_t;
typedef void (*abbreviated_event_fn)(abbreviated_event_t,void *);
typedef struct {
 unsigned from,to,mode,damage,destroy_mask,bind_mask;
 bool leader;
} abbreviated_sequence_config_t;
typedef struct {
 bool impact_alive,return_alive,aux_alive,ready,loaded,window_display;
 unsigned impact_status;
} abbreviated_sequence_input_t;
typedef struct {
 abbreviated_sequence_config_t config;
 unsigned camera_stage,camera_ticks,phase,fade,impact_events,return_ticks;
 bool auxiliary,done;
} abbreviated_sequence_t;
static inline void abbreviated_sequence_emit(abbreviated_event_fn fn,void *user,
 enum abbreviated_event_kind k,int32_t a,int32_t b,int32_t c,int32_t d) {
 fn((abbreviated_event_t){k,a,b,c,d},user);
}
#define ABBR_EVENT(k,a,b,c,d) abbreviated_sequence_emit(emit,user,ABBR_##k,a,b,c,d)
static inline void abbreviated_sequence_begin(abbreviated_sequence_t *s,
 abbreviated_sequence_config_t config,abbreviated_event_fn emit,void *user) {
 assert(config.mode<4&&config.destroy_mask<4&&config.bind_mask<4&&config.damage<65535);
 *s=(abbreviated_sequence_t){.config=config,.fade=128};
 ABBR_EVENT(WINDOW,0,0,0,0);ABBR_EVENT(LOAD,604,0,0,0);ABBR_EVENT(LOAD,605,0,0,0);
 ABBR_EVENT(CAMERA,0,config.from,300,280);
}
/* BTL_000 (0x273e60), ordinary leader attack without ability6 or AP/DP
 * modifiers. Keep the leader address for camera/LP, but pass target0 to
 * C604/C605: the leader never becomes a second flying card. */
static inline bool abbreviated_leader_step(abbreviated_sequence_t *s,
 const abbreviated_sequence_input_t *in,abbreviated_event_fn emit,void *user) {
 const abbreviated_sequence_config_t *c=&s->config;
 if(!in->loaded)return true;
 switch(s->phase) {
 case 0:
  ABBR_EVENT(BUSY,c->from,1,0,0);ABBR_EVENT(BUSY,c->to,1,0,0);++s->phase;return true;
 case 1:ABBR_EVENT(CLOSE,0,0,0,0);++s->phase;return true;
 case 2:
  s->fade=s->fade>15?s->fade-15:0;
  ABBR_EVENT(FADE_BOARD,s->fade,0,0,0);ABBR_EVENT(FADE_MONSTER,s->fade,0,0,0);
  if(!s->fade)++s->phase;
  return true;
 case 3:
  ABBR_EVENT(SPAWN,604,c->from,0,c->damage?c->damage:0x30000);
  ++s->phase;return true;
 case 4:
  if(in->impact_alive) {
   if(in->impact_status==2) {
    if(s->impact_events==1)ABBR_EVENT(SOUND,1,65,0,0);
    ++s->impact_events;
   }
   return true;
  }
  ABBR_EVENT(SPAWN,605,c->from,0,0);
  ABBR_EVENT(LP,c->to>>8,1,c->damage,0);
  ABBR_EVENT(LEADER_EXP,c->from,c->to>>8,0,0);
  s->return_ticks=0;++s->phase;return true;
 case 5:
  s->fade=s->fade+15<128?s->fade+15:128;
  if(s->fade<128) {ABBR_EVENT(FADE_BOARD,s->fade,0,0,0);ABBR_EVENT(FADE_MONSTER,s->fade,0,0,0);}
  if(in->return_alive) {
   if(s->return_ticks++==20)ABBR_EVENT(SOUND,0,2,0,0);
   return true;
  }
  ++s->phase;return true;
 default:
  s->fade=s->fade+15<128?s->fade+15:128;
  if(s->fade<128) {ABBR_EVENT(FADE_BOARD,s->fade,0,0,0);ABBR_EVENT(FADE_MONSTER,s->fade,0,0,0);return true;}
  ABBR_EVENT(FADE_BOARD,128,0,0,0);ABBR_EVENT(FADE_MONSTER,128,0,0,0);
  if(in->window_display)ABBR_EVENT(WINDOW,1,0,0,0);
  ABBR_EVENT(CLOSE,0,0,0,0);s->done=true;return false;
 }
}
static inline bool abbreviated_sequence_step(abbreviated_sequence_t *s,
 const abbreviated_sequence_input_t *in,abbreviated_event_fn emit,void *user) {
 if(s->done)return false;
 const abbreviated_sequence_config_t *c=&s->config;
 ABBR_EVENT(WINDOW,0,0,0,0);
 if(s->camera_stage<2) {
  if(!s->camera_ticks++) {
   ABBR_EVENT(SOUND,0,39,0,0);ABBR_EVENT(BLUR,6,0,0,0);
   ABBR_EVENT(CAMERA,12,s->camera_stage?c->to:c->from,100,180);return true;
  }
  if(s->camera_ticks>=12)ABBR_EVENT(BLUR,4,0,0,0);
  if(s->camera_ticks>=24&&in->ready) {
   ABBR_EVENT(BLUR,0,0,0,0);
   if(!s->camera_stage)ABBR_EVENT(CAMERA,0,c->to,300,280);
   else ABBR_EVENT(RESTORE,0,0,0,0);
   ++s->camera_stage;s->camera_ticks=0;
  }
  return true;
 }
 if(c->leader)return abbreviated_leader_step(s,in,emit,user);
 switch(s->phase) {
 case 0:
  if(in->loaded) {
   ABBR_EVENT(BUSY,c->from,1,0,0);ABBR_EVENT(BUSY,c->to,1,0,0);++s->phase;
  }
  return true;
 case 1:ABBR_EVENT(CLOSE,0,0,0,0);++s->phase;return true;
 case 2:
  ++s->camera_ticks;s->fade=s->fade>15?s->fade-15:0;
  ABBR_EVENT(FADE_BOARD,s->fade,0,0,0);ABBR_EVENT(FADE_MONSTER,s->fade,0,0,0);
  if(!s->fade&&s->camera_ticks>=8) {
   ABBR_EVENT(SPAWN,604,c->from,c->to,(c->mode<<16)|c->damage);
   ABBR_EVENT(SPAWN,605,c->from,c->to,c->destroy_mask);
   ABBR_EVENT(SLEEP,1,1,0,0);++s->phase;
  }
  return true;
 case 3:
  if(in->impact_alive) {
   if(in->impact_status==2) {
    /* The first status2 is the optional 3D-battle diversion. Tutorial
     * callers stay here; subsequent status2 events produce the impacts. */
    if(s->impact_events&&s->impact_events<3) {ABBR_EVENT(LOAD,500,0,0,0);ABBR_EVENT(SOUND,1,65,0,0);}
    if(s->impact_events<3)++s->impact_events;
   }
   return true;
  }
  s->fade=0;ABBR_EVENT(FADE_BOARD,0,0,0,0);ABBR_EVENT(FADE_MONSTER,0,0,0,0);
  if(c->mode<2)ABBR_EVENT(LP,(c->mode?c->from:c->to)>>8,1,c->damage,0);
  ABBR_EVENT(SLEEP,1,0,0,0);s->return_ticks=0;++s->phase;return true;
 case 4:
  s->fade=s->fade+15<128?s->fade+15:128;
  if(s->fade<128){ABBR_EVENT(FADE_BOARD,s->fade,0,0,0);ABBR_EVENT(FADE_MONSTER,s->fade,0,0,0);}
  if(in->return_alive) {
   unsigned tick=s->return_ticks++;
   if(!tick) {
    for(unsigned i=0;i<2;++i)if(c->destroy_mask&(i?1u:2u)){ABBR_EVENT(SOUND,1,66,0,0);ABBR_EVENT(SOUND,1,45,0,0);}
   } else if((tick==20&&!c->destroy_mask)||(tick==40&&c->destroy_mask)) {
    for(unsigned i=0;i<2;++i)if(!(c->destroy_mask&(i?1u:2u)))ABBR_EVENT(SOUND,0,2,0,0);
   }
   return true;
  }
  if((c->bind_mask&1)&&!(c->destroy_mask&2)) {
   ABBR_EVENT(CURSE,c->from>>8,c->from&255,1,0);ABBR_EVENT(CAMERA,0,c->from,180,180);
   ABBR_EVENT(POPUP,0,-120,80,264);ABBR_EVENT(SPAWN,500,0,c->from,0);s->auxiliary=true;
  } else if((c->bind_mask&2)&&!(c->destroy_mask&1)) {
   ABBR_EVENT(POPUP,0,-120,80,264);ABBR_EVENT(CURSE,c->to>>8,c->to&255,1,0);
   ABBR_EVENT(CAMERA,0,c->to,180,180);ABBR_EVENT(SPAWN,500,0,c->to,0);s->auxiliary=true;
  }
  /* Retail writes5 and immediately overwrites it with16. Its default
   * branch still waits for the selected auxiliary effect before retiring. */
  s->phase=16;return true;
 default:
  s->fade=s->fade+15<128?s->fade+15:128;
  if(s->fade<128){ABBR_EVENT(FADE_BOARD,s->fade,0,0,0);ABBR_EVENT(FADE_MONSTER,s->fade,0,0,0);return true;}
  if(s->auxiliary?in->aux_alive:in->impact_alive)return true;
  ABBR_EVENT(CLOSE,0,0,0,0);ABBR_EVENT(RESTORE,0,0,0,0);
  if(in->window_display)ABBR_EVENT(WINDOW,1,0,0,0);
  ABBR_EVENT(CLOSE,0,0,0,0);s->done=true;return false;
 }
}
#undef ABBR_EVENT
#endif
