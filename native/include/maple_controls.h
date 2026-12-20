#ifndef DOTR_MAPLE_CONTROLS_H
#define DOTR_MAPLE_CONTROLS_H
#include "resident.h"
/* L/R latch in the selected-card context. On the board their actions fire
 * on release, so either trigger can be the first one held for surrender. */
enum {MAPLE_A=1,MAPLE_B=2,MAPLE_X=4,MAPLE_Y=8,MAPLE_START=16};
typedef enum {MAPLE_MENU,MAPLE_DECK,MAPLE_BOARD,MAPLE_SELECTED,MAPLE_GRAVE,MAPLE_DETAILS,MAPLE_DUEL_OTHER} maple_context_t;
typedef struct {unsigned buttons,directions;int joyx,joyy;unsigned left,right;bool connected;} maple_input_t;
typedef struct {bool left,right,board_start_claimed;maple_context_t context;unsigned left_action,right_action;} maple_controls_t;
static inline unsigned maple_controls_sample(maple_controls_t *s,maple_input_t p,maple_context_t context,unsigned unit_flags) {
    if(!p.connected) {*s=(maple_controls_t){0};return 0;}
    bool left=p.left>(s->left?96u:144u),right=p.right>(s->right?96u:144u);
    unsigned out=p.directions;
    if(p.joyx<=-48)out|=DOTR_LEFT;else if(p.joyx>=48)out|=DOTR_RIGHT;
    if(p.joyy<=-48)out|=DOTR_UP;else if(p.joyy>=48)out|=DOTR_DOWN;
    if(p.buttons&MAPLE_A)out|=DOTR_CONFIRM;
    if(p.buttons&MAPLE_B)out|=DOTR_CANCEL;
    if(p.buttons&MAPLE_X)out|=context<=MAPLE_DECK?DOTR_PAGE_PREV:DOTR_SUMMON;
    if(p.buttons&MAPLE_Y)out|=context<=MAPLE_DECK?DOTR_PAGE_NEXT:DOTR_INSPECT;
    bool start=(p.buttons&MAPLE_START)!=0;
    if(!start)s->board_start_claimed=false;
    if(start&&context==MAPLE_BOARD&&(left||right))s->board_start_claimed=true;
    if(start&&!s->board_start_claimed)out|=DOTR_START;
    if(context==MAPLE_BOARD) {
        if(context!=s->context||(left&&right)||start)s->left_action=s->right_action=0;
        if(left&&!s->left&&!right&&!start)s->left_action=DOTR_OPTIONS;
        if(right&&!s->right&&!left&&!start)s->right_action=DOTR_GRAVE;
        if(!left) {out|=s->left_action;s->left_action=0;}
        if(!right) {out|=s->right_action;s->right_action=0;}
        if(left&&right&&start)out|=DOTR_SURRENDER;
        s->left=left;s->right=right;s->context=context;return out;
    }
    if(context!=s->context||!left)s->left_action=0;
    if(context!=s->context||!right)s->right_action=0;
    if(left&&!s->left) {
        if(context==MAPLE_SELECTED)s->left_action=unit_flags&8?DOTR_ATTACK:DOTR_DEFENSE;
        else if(context==MAPLE_GRAVE)s->left_action=DOTR_PAGE_PREV;
        else if(context==MAPLE_DECK)s->left_action=DOTR_INSPECT;
    }
    if(right&&!s->right) {
        if(context==MAPLE_SELECTED)s->right_action=unit_flags&4?DOTR_FACE_DOWN:DOTR_FACE_UP;
        else if(context==MAPLE_GRAVE)s->right_action=DOTR_PAGE_NEXT;
        else if(context==MAPLE_DECK)s->right_action=DOTR_OPTIONS;
    }
    out|=s->left_action|s->right_action;
    s->left=left;s->right=right;s->context=context;return out;
}
#endif
