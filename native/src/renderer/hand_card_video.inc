#include "card_control.h"
/* Single-card path of SzDuel_Act44..46 and4c..50. World and screen endpoints
 * are native poses; the original quantized interpolation stays in simulation
 * time. Existing shared card layers and the ordered UI pass own the draw. */
static void duel_hand_cards(const duel_ui_state_t *v) {
 const tutorial_state_t *t=tutorial_state();const float sy=480.0f/448;
 matrix_t view __attribute__((aligned(32)));
 practice_camera_matrix(&view,&t->camera.current);
 if(t->control==TUTORIAL_HAND||t->control==TUTORIAL_HAND_REVIEW) {
  for(unsigned i=0;i<v->players[v->side].hand;++i) {
   const hand_arrival_t *h=&t->hand_arrival;
   if(i>=h->next&&(i!=h->next||h->rise<128||!h->tick))continue;
   unsigned raw=v->hidden?0:SzDuel_InqHand(v->side,i),card=v->hidden?CARD_NONE:raw&4095;
   float cx=(int)i*125-250,cy=shz_fmaf(-456,(float)h->rise/128,448);
   if(i==h->next) {
    /* Act42 quantizes progress6,12,18,24,30 through a128-step control. */
    cx=shz_fmaf(cx-750,(float)(h->tick*6*128/30)/128,750);cy=-8;
   }
   float x=260+cx,y=139+cy;
   unsigned cost=v->hidden?0:tutorial_summon_cost(v->side,card);
   abbreviated_card_pose_t pose=duel_card_screen_pose(&view,&t->camera.current,cx,cy,.46875f,.489130437f);
   duel_card_pose_draw_style(&view,&pose,card,v->side,368,
                   cost>v->players[v->side].power?0xff808080:0xffffffff,false,0);
   if(i==t->hand_slot&&hand_arrival_ready(h)) {
    /* SzDuel_DrawHandCursor_Pipe: twelve by nineteen tiles of frame8,
     * over the face. The hand's side colour pulses within that outline. */
    unsigned wave=t->frame%48;
    unsigned alpha=(wave<=24?wave:48-wave)*3;
    const duel_ui_slice_t *s=&duel_ui_icons[0x3b+9*8];
    float w=(s[0].u1-s[0].u0)+12*(s[1].u1-s[1].u0)+(s[2].u1-s[2].u0);
    float height=(s[0].v1-s[0].v0)+19*(s[3].v1-s[3].v0)+(s[6].v1-s[6].v0);
    if(cost>v->players[v->side].power)alpha/=2;
    quad(&duel_additive_header,x,(y+4)*sy,120,169*sy,0,0,0,0,
         (alpha<<24)|(duel_ui_colors[v->side][1]&0xffffffu));
    duel_nine_slice(0x3b+9*8,x,(y-4)*sy,w,height*sy,0xffffffff);
   }
   unsigned tag=raw>>12;
   if(tag&&hand_arrival_ready(h)) {
    /* D_002902A6 is icon55. The order digit uses window font2. */
    const duel_ui_slice_t *badge=&duel_ui_icons[55];
    const duel_ui_slice_t *digit=&duel_ui_fonts[2*37+26+tag];
    assert(tag<=5);
    duel_slice(badge,x,(y-28)*sy,badge->u1-badge->u0,(badge->v1-badge->v0)*sy,0xffffffff);
    duel_slice(digit,x+16,(y-23)*sy,digit->u1-digit->u0,(digit->v1-digit->v0)*sy,0xffffffff);
   }
  }
  return;
 }
 assert(t->control==TUTORIAL_PLACE);
 const practice_camera_pose_t *camera=t->card_deploy?&t->card_camera:&t->camera.current;
 matrix_t anchor __attribute__((aligned(32)));practice_camera_matrix(&anchor,camera);
 if(!t->card_deploy) {
  unsigned progress=t->card_ticks<15?t->card_ticks*2:30;
  for(unsigned i=0;i<v->players[v->side].hand;++i) {
   /* Once selection settles, only the centered card remains. Other cards
    * are below the viewport; do not keep submitting their layered quads. */
   if(t->card_ticks>=15&&i!=t->hand_slot)continue;
   unsigned card=v->hidden?CARD_NONE:SzDuel_InqHand(v->side,i)&4095;
   abbreviated_card_pose_t from=duel_card_screen_pose(&anchor,camera,(int)i*125-250,-8,.46875f,.489130437f);
   abbreviated_card_pose_t to=duel_card_screen_pose(&anchor,camera,i==t->hand_slot?0:(int)i*125-250,i==t->hand_slot?-8:448,.46875f,.489130437f);
   from.rotation[0]=from.rotation[1]=from.rotation[2]=0;
   to.rotation[0]=to.rotation[2]=0;to.rotation[1]=i==t->hand_slot?65536:0;
   abbreviated_card_pose_t pose=card_control_pose(&from,&to,progress);
   unsigned cost=v->hidden?0:tutorial_summon_cost(v->side,card);
   /* SzDuel_DrawHandCard switches the selected small card to its
    * calculation layout on the first back-facing portion of the spin. */
   duel_card_pose_draw_style(&view,&pose,card,v->side,368,cost>v->players[v->side].power?0xff808080:0xffffffff,i==t->hand_slot&&t->card_ticks>=4,0);
  }
 } else {
  abbreviated_card_pose_t from=duel_card_screen_pose(&anchor,camera,0,-8,.46875f,.489130437f);
  /* Our board uses positive-up coordinates. The back-facing endpoint has
   * the same orientation/25.6x36.8 footprint as practice_draw_board_card. */
  abbreviated_card_pose_t to={.position={((int)v->x-3)*50.0f,tutorial_board_card_height(t,v->x,v->z),((int)v->z-3)*50.0f},
   .scale={.1f,.1f},.rotation={-16384,v->side?32768:0,32768}};
  abbreviated_card_pose_t pose=card_control_pose(&from,&to,t->card_ticks);
  duel_card_pose_draw(&view,&pose,v->card,v->side,368,0xffffffff);
 }
}
