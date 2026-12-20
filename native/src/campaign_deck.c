#include "campaign_deck.h"
#include "duel_api.h"
#include "profile.h"

static campaign_deck_t editor;
enum {TRUNK,DECK};
static unsigned finished_duels;

const campaign_deck_t *campaign_deck_state(void) {return &editor;}
unsigned campaign_deck_reincarnation_count(void) {return finished_duels;}
void campaign_deck_set_reincarnation_count(unsigned count) {finished_duels=count>5?5:count;}
void campaign_deck_record_duel(void) {campaign_deck_set_reincarnation_count(finished_duels+1);}

int campaign_deck_leader(void) {
    int slot=SzData_GetCurrentDeck(0);
    if((unsigned)slot>=CAMPAIGN_DECK_SLOTS)return CARD_NONE;
    int leader=SzData_GetLeader(0,slot);
    return (unsigned)leader<683&&leader!=CARD_REJECTED?leader:CARD_NONE;
}

static void update_deck(void) {
    editor.count[DECK]=0;
    for(unsigned i=0;i<CAMPAIGN_DECK_CARDS;++i) {
        if(SzData_GetCardNo(0,editor.slot,i)!=CARD_NONE)
            editor.deck_entries[editor.count[DECK]++]=i;
    }
    if(editor.cursor[DECK]>=editor.count[DECK])
        editor.cursor[DECK]=editor.count[DECK]?editor.count[DECK]-1:0;
}

static void update_trunk(void) {
    editor.count[TRUNK]=0;
    for(unsigned card=0;card<CARD_COUNT;++card) {
        if(SzData_GetBagCount(0,card,-1)>0)editor.trunk[editor.count[TRUNK]++]=card;
    }
    if(editor.cursor[TRUNK]>=editor.count[TRUNK])
        editor.cursor[TRUNK]=editor.count[TRUNK]?editor.count[TRUNK]-1:0;
}

void campaign_deck_open(void) {
    editor=(campaign_deck_t){.slot=(unsigned)SzData_GetCurrentDeck(0),.view_card=CARD_NONE};
    if(editor.slot>=CAMPAIGN_DECK_SLOTS)editor.slot=0;
    update_trunk();
    update_deck();
}

static bool replace_leader(unsigned card) {
    int previous=SzData_GetLeader(0,editor.slot);
    if((int)card==previous)return true;
    if(SzData_GetRank(0,card)<=0||SzData_GetBagCount(0,card,3)<=0)return false;
    if(previous!=CARD_NONE&&!SzData_PullDeckLeader(0,editor.slot))return false;
    if(SzData_PushDeckLeader(0,editor.slot,card))return true;
    if(previous!=CARD_NONE) {
        int restored=SzData_PushDeckLeader(0,editor.slot,previous);
        assert(restored);
    }
    return false;
}

/* Ta_GetReincarnation and Ta_GetRecycleRequestLvl use the best leader of
 * deck slots 0 and 1 and the card's deck cost byte. */
static unsigned reincarnation_draw(unsigned source,int rank) {
    const CardConstInfo *card=SzDuel_GetCardConstInfo(source);
    int roll=func_0019A5C8()%10;
    bool monster=(card->kind>>5)==0?roll<8:roll>=4;
    bool above=(rank-1)*2+func_0019A5C8()%100>=90;
    int cost=card->deckCost+1+(above?func_0019A5C8()%10:-(func_0019A5C8()%12));
    u16 candidates[CARD_COUNT];
    for(;cost>0;--cost) {
        unsigned count=0;
        for(unsigned id=monster?0:683;id<(monster?683:CARD_COUNT);++id) {
            const CardConstInfo *c=SzDuel_GetCardConstInfo(id);
            if(id!=source&&c&&c->deckCost==cost&&(c->apWithFlags&0x8000))candidates[count++]=id;
        }
        if(count)return candidates[func_0019A5C8()%count];
    }
    return 820;
}

static bool reincarnate(unsigned card) {
    int rank=0;
    for(unsigned slot=0;slot<2;++slot) {
        int candidate=SzData_GetRank(0,SzData_GetLeader(0,slot));
        if(candidate>rank)rank=candidate;
    }
    for(unsigned i=0;i<3;++i) {
        unsigned reward=reincarnation_draw(card,rank);
        unsigned copies=SzData_GetBagCount(0,reward,-1);
        for(unsigned j=0;j<i;++j)copies+=editor.reincarnated[j]==reward;
        if(copies>=9)return false;
        editor.reincarnated[i]=reward;
    }
    if(!SzData_DelBag(0,card))return false;
    for(unsigned i=0;i<3;++i) {
        int added=SzData_AddBag(0,0,editor.reincarnated[i]);
        assert(added);(void)added;
    }
    finished_duels=0;update_trunk();return true;
}

bool campaign_deck_act(unsigned pressed,unsigned repeat) {
    unsigned column=editor.column,count=editor.count[column];
    unsigned *position=&editor.cursor[column];
    unsigned selected=count?(column==TRUNK?editor.trunk[*position]:
        (unsigned)SzData_GetCardNo(0,editor.slot,editor.deck_entries[*position])):CARD_NONE;
    if(editor.view_card!=CARD_NONE) {
        if(pressed&(DOTR_CANCEL|DOTR_INSPECT))editor.view_card=CARD_NONE;
        else if(repeat&(DOTR_LEFT|DOTR_RIGHT))editor.view_angle+=repeat&DOTR_LEFT?-1024:1024;
        return false;
    }
    if(editor.reincarnate_result||editor.reincarnate_confirm) {
        if(pressed&DOTR_CONFIRM) {
            if(editor.reincarnate_confirm) {
                editor.reincarnate_result=reincarnate(selected);
                editor.notice=editor.reincarnate_result?NULL:"Trunk is full for a reincarnation reward";
                SzSound_PlaySE(0,editor.reincarnate_result?7:6);
            } else editor.reincarnate_result=false;
            editor.reincarnate_confirm=false;
        } else if(pressed&DOTR_CANCEL)editor.reincarnate_confirm=editor.reincarnate_result=false;
        return false;
    }
    if((pressed&DOTR_INSPECT)&&selected!=CARD_NONE) {
        editor.view_card=selected;editor.view_angle=0;return false;
    }
    if(pressed&DOTR_OPTIONS) {
        const void *profile=SzData_GetData(0);
        bool ready=false;
        for(unsigned slot=0;slot<CAMPAIGN_DECK_SLOTS;++slot)ready|=campaign_deck_ready(profile,slot);
        editor.reincarnate_confirm=column==TRUNK&&selected!=CARD_NONE&&finished_duels>=5&&ready&&
            SzData_GetBagCount(0,selected,3)>0;
        editor.notice=editor.reincarnate_confirm?NULL:"Reincarnation needs 5 duels, a complete deck and a spare trunk card";
        SzSound_PlaySE(0,editor.reincarnate_confirm?4:6);return false;
    }
    if(pressed&DOTR_CANCEL) {
        unsigned active=campaign_deck_active(SzData_GetData(0));
        if(campaign_deck_ready(SzData_GetData(0),active))return true;
        editor.notice="Finish the active deck or equip a complete deck";
        SzSound_PlaySE(0,6);return false;
    }
    if(pressed&(DOTR_PAGE_PREV|DOTR_PAGE_NEXT)) {
        unsigned step=(pressed&DOTR_PAGE_PREV)?CAMPAIGN_DECK_SLOTS-1:1;
        editor.slot=(editor.slot+step)%CAMPAIGN_DECK_SLOTS;
        editor.cursor[DECK]=0;editor.notice=NULL;update_deck();SzSound_PlaySE(0,3);
        return false;
    }
    if(pressed&(DOTR_LEFT|DOTR_RIGHT)) {
        editor.column=(pressed&DOTR_LEFT)?TRUNK:DECK;
        editor.notice=NULL;SzSound_PlaySE(0,3);return false;
    }
    if(count&&(repeat&(DOTR_UP|DOTR_DOWN))) {
        *position=(*position+((repeat&DOTR_UP)?count-1:1))%count;
        editor.notice=NULL;SzSound_PlaySE(0,3);return false;
    }
    bool ok=false;
    if(pressed&DOTR_START) {
        if(column==TRUNK) {
            ok=count&&replace_leader(editor.trunk[*position]);
            editor.notice=ok?"Deck leader assigned":"Leader needs a ranked monster with a free trunk copy";
        } else {
            ok=campaign_deck_ready(SzData_GetData(0),editor.slot)&&SzData_SetCurrentDeck(0,editor.slot);
            editor.notice=ok?"Active deck selected":"A usable deck needs 40 cards and a leader";
        }
    } else if(pressed&DOTR_CONFIRM) {
        if(column==TRUNK) {
            ok=count&&SzData_PushDeck(0,editor.slot,editor.trunk[*position]);
            editor.notice=ok?NULL:"Cannot add this card";
        } else {
            ok=count&&SzData_PullDeck(0,editor.slot,editor.deck_entries[*position]);
            editor.notice=ok?NULL:"Cannot remove this card";
        }
        if(ok)update_deck();
    } else return false;
    SzSound_PlaySE(0,ok?4:6);
    return false;
}
