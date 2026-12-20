#include "custom_duel.h"
#include "campaign_deck.h"
#include "campaign_save.h"
#include "profile.h"
#include "practice.h"

static custom_duel_t menu;

const custom_duel_t *custom_duel_state(void) {return &menu;}
const char *custom_duel_master_name(unsigned master) {
    static const char *const names[]={"DECK MASTER K","DECK MASTER S","DECK MASTER T","DECK MASTER I"};
    return master<CUSTOM_MASTER_COUNT?names[master]:NULL;
}

void custom_duel_open(void) {
    menu=(custom_duel_t){.life=4000,.charge=3,.abilities=true};
}

static unsigned bound(int value,int min,int max) {
    return value<min?min:value>max?max:value;
}

void custom_duel_act(unsigned pressed,unsigned repeat) {
    if(menu.editing) {
        if(campaign_deck_act(pressed,repeat))menu.editing=false;
        return;
    }
    if(pressed&DOTR_CANCEL) {SzGame_Pop();return;}
    if(pressed&DOTR_START) {
        if(practice_request_custom(menu.master,22+menu.field,menu.life,menu.charge,menu.abilities)) {
            menu.notice=NULL;SzSound_PlaySE(0,1);SzGame_Push(DOTR_DUEL,0);
        } else {menu.notice="Choose a complete deck";SzSound_PlaySE(0,6);}
        return;
    }
    if(pressed&DOTR_CONFIRM&&menu.row==CUSTOM_DECK) {
        campaign_deck_open();menu.editing=true;SzSound_PlaySE(0,4);return;
    }
    if(pressed&DOTR_CONFIRM&&menu.row==CUSTOM_SAVE) {
        campaign_save_status_t result=campaign_save_write_profile();
        menu.notice=campaign_save_message(result);SzSound_PlaySE(0,result==CAMPAIGN_SAVE_OK?4:6);return;
    }
    if(repeat&(DOTR_UP|DOTR_DOWN)) {
        menu.row=(menu.row+(repeat&DOTR_UP?CUSTOM_ROWS-1:1))%CUSTOM_ROWS;
    } else if(repeat&(DOTR_LEFT|DOTR_RIGHT)) {
        int step=repeat&DOTR_LEFT?-1:1;
        switch(menu.row) {
        case CUSTOM_OPPONENT:menu.master=(menu.master+CUSTOM_MASTER_COUNT+step)%CUSTOM_MASTER_COUNT;break;
        case CUSTOM_DECK: {
            unsigned deck=(SzData_GetCurrentDeck(0)+CAMPAIGN_DECK_SLOTS+step)%CAMPAIGN_DECK_SLOTS;
            if(!campaign_deck_ready(SzData_GetData(0),deck)||!SzData_SetCurrentDeck(0,deck)) {
                menu.notice="That deck needs 40 cards and a leader";SzSound_PlaySE(0,6);return;
            }
            break;
        }
        case CUSTOM_FIELD:menu.field=(menu.field+24+step)%24;break;
        case CUSTOM_LIFE:menu.life=bound(((menu.life+50)/100+step)*100,1,9999);break;
        case CUSTOM_CHARGE:menu.charge=bound(menu.charge+step,1,12);break;
        case CUSTOM_ABILITIES:menu.abilities=!menu.abilities;break;
        }
    } else return;
    menu.notice=NULL;SzSound_PlaySE(0,3);
}
