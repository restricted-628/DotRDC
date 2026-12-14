/* The game still decides which cards, sort keys and panes are visible.
 * Keep numeric state only: no DMA tags, framebuffer session or font upload. */
#include "dreamcast/deck_frame.h"
#include "dreamcast/trade_frame.h"
#include "dreamcast/maple_controls.h"

static int deck_row(dotr_deck_card_t *out, int player, unsigned card, bool leader, bool bag) {
    if(card >= 854 && card != 999)
        return -EBADMSG;
    const CardConstInfo *data = SzDuel_GetCardConstInfo(card);
    *out = (dotr_deck_card_t){.card=card, .leader=leader, .color=leader ? 6 : -1, .empty=!data};
    if(!data)
        return 0;
    const unsigned kind = data->kind >> 5;
    const int type = SzDuel_Kind2Type(kind);
    out->monster = !kind;
    out->kind_icon = kind ? kind + 20 : data->kind & 31;
    out->attr_icon = SzDuel_Type2Attr(type, data->lvAttr & 15);
    if(!leader)
        out->color = !type && data->effectId != 0xffff ? 11 : type + 7;
    out->message = SzDuel_GetMsgName(card);
    out->fresh = SzData_IsBagNew(player, card) != 0;
    if(!kind) {
        out->rank = SzData_GetRank(player, card);
        out->level = data->lvAttr >> 4;
        out->attack = data->apWithFlags & 0x1fff;
        out->defense = data->dpWithFlags & 0x1fff;
    }
    if(!leader) {
        out->cost = data->deckCost;
        out->total = SzData_GetBagCount(player, card, -1);
        for(unsigned i = 0; i < 4; ++i)
            out->copies[i] = SzData_GetBagCount(player, card, i);
        out->dim = bag && !out->copies[3];
    }
    return 0;
}

static unsigned deck_ability_flags(int player,int card);
static int capture_deck(dotr_deck_frame_t *out, bool secondary_sort, const int16_t *portraits);

static int extra_detail(dotr_deck_frame_t *f,int player,int id) {
    if(id<683 && !f->detail.empty) {
        if(f->detail_page==2) {
            int n=TaEnc_GetEnchantLst(id,f->equip);
            if((unsigned)n>12) return -EBADMSG;
            f->equip_count=n;
        } else if(f->detail_page==3) f->abilities=deck_ability_flags(player,id);
    }
    return 0;
}

/* The in-duel pane uses the right-hand tab and the inspected player's
 * rank and variant, not the last deck editor's active player. */
int dotr_duel_detail_capture(dotr_deck_frame_t *f,unsigned card,unsigned side) {
    if(!f || side>1 || duelState.b[0xcbd]>3 || (card>=854 && card!=999))
        return -ERANGE;
    *f=(dotr_deck_frame_t){.player=side,.mode=1,.scroll=-480,.detail_card=card,
        .detail_page=duelState.b[0xcbd],.depth=0xfffffe};
    if(card==999) return 0;
    int rc=deck_row(&f->detail,side,card,false,false);
    if(rc) return rc;
    rc=extra_detail(f,side,card);
    if(rc) return rc;
    f->has_picture=dotr_native_profile_detail_picture(card,f->scroll,1,side,&f->picture)!=0;
    if(f->has_picture) f->picture.top+=512-8*duelState.b[0xd3a];
    return 0;
}

static int deck_overlay(dotr_deck_frame_t *f,const DuelState *d) {
    if(f->library) {
        if(d->digit[0]>76 || d->digit[1]>9 || d->digit[2]>9) return -ERANGE;
        for(unsigned i=0;i<3;++i) f->digits[i]=d->digit[i];
        for(unsigned i=0;i<100;++i) {
            unsigned id=10*d->digit[0]+i;
            if(id>=854) break;
            if(id==671) {
                if(SzData_GetLookFlag(d->player,id)) f->cells[i]=0x81;
                continue;
            }
            const CardConstInfo *card=SzDuel_GetCardConstInfo(id);
            if(!card) continue;
            int n=SzData_GetBagCount(d->player,id,-1);
            if(n<0 || (!n && !SzData_GetLookFlag(d->player,id))) continue;
            unsigned kind=SzDuel_Kind2Type(card->kind>>5);
            if(!kind && card->effectId!=0xffff) kind=4;
            f->cells[i]=(1+kind) | (n ? 0 : 0x80);
        }
    }
    int id=f->detail_card;
    if(id>=0 && id!=999) {
        if(f->detail_page>3 || id>=854) return -ERANGE;
        int rc=deck_row(&f->detail,d->player,id,false,false);
        if(rc) return rc;
        rc=extra_detail(f,d->player,id);
        if(rc) return rc;
    }
    if(d->mode<7) return 0;
    f->selection=d->sel;
    f->step=d->step;
    if(d->mode==7) {
        unsigned card=d->trunkList[d->trunkTop+d->trunkRow];
        if(card>=854 || d->sel>1) return -EBADMSG;
        f->rewards[0]=(dotr_native_picture_t){.row=card,.extent=128,.depth=f->depth,.left=256,.top=132};
    } else if(d->mode==8) {
        if(d->step>3 || d->sel>128 || dotr_native_reincarnation_pictures(0,0,f->rewards))
            return -EBADMSG;
        for(unsigned i=0;i<3;++i) if(f->rewards[i].row>=854) return -EBADMSG;
    } else if(d->mode==9) {
        if(d->sel>=8) return -EBADMSG;
        for(unsigned i=0;i<8;++i) {
            char c=d->code[i];
            if(!(c>='0' && c<='9') && !(c>='a' && c<='z')) return -EBADMSG;
            f->password[i]=c;
        }
    } else {
        f->prompt=((unsigned)SzGame_GetFrameCount()/5)%3;
        if(d->mode==10) {
            if(d->pick->ids[0]>=854) return -EBADMSG;
            f->rewards[0]=(dotr_native_picture_t){.row=d->pick->ids[0],.extent=128,
                                                 .depth=f->depth,.left=256,.top=181};
        }
    }
    return 0;
}

/* Trade reuses the card rules but never changes DeckBuildingSide. Both
 * players may open different detail pages on the same game tick. */
int dotr_trade_cards(const dotr_trade_frame_t *frame,dotr_deck_frame_t panes[2]) {
    if(!frame || !panes) return -EINVAL;
    const DuelState *d=&duelState.s;
    for(unsigned side=0;side<2;++side) {
        const dotr_trade_list_t *list=&frame->lists[side];
        const dotr_trade_controls_t *controls=&frame->prompts.ports[side];
        dotr_deck_frame_t *f=&panes[side];
        if(controls->row>=DOTR_DECK_ROWS) return -ERANGE;
        *f=(dotr_deck_frame_t){.depth=frame->prompts.depth,.player=side,.detail_card=-1,
            .scroll=list->detail_x,.pulse=d->wave2>>8,.bag_total=list->bag_total};
        dotr_deck_column_t *col=&f->columns[side];
        col->x=8+320*side;
        col->visible=true;
        col->secondary=controls->list && SzPad_Check(side,1,0x100);
        col->sort=list->sort[col->secondary];
        if(col->sort>=10) return -ERANGE;
        for(unsigned i=0;i<DOTR_DECK_ROWS;++i) {
            int rc=deck_row(&col->cards[i],side,list->rows[i].card,false,true);
            if(rc) return rc;
        }
        if(!f->scroll) continue;
        int id=list->rows[controls->row].card;
        if(id>=854) return -ERANGE;
        f->detail_card=id;
        f->detail_page=side ? d->sort4 : d->sort3;
        f->mode=6;
        f->has_picture=dotr_native_profile_detail_picture(id,f->scroll,side,side,&f->picture)!=0;
        if(f->detail_page>3) return -ERANGE;
        f->detail=col->cards[controls->row];
        int rc=extra_detail(f,side,id);
        if(rc) return rc;
    }
    return 0;
}

int dotr_deck_capture_live(dotr_deck_frame_t *out) {
    return dotr_deck_capture_panels(out,NULL);
}

int dotr_deck_capture_panels(dotr_deck_frame_t *out, const int16_t portrait_rows[2]) {
    const int rc = capture_deck(out,SzPad_Check(0,1,0x100)!=0,portrait_rows);
    if(!rc) {
        out->shortcuts = dotr_pad_gallery_held(0)!=0;
        if(out->mode==2 || out->mode==3) {
            const dotr_deck_column_t *bag=&out->columns[0];
            const dotr_deck_card_t *card=&bag->cards[bag->selected];
            out->can_reincarnate=bag->visible && !card->empty && card->copies[3] &&
                !SzFile_InqRequestEx() && Taku_Get_Duel5_flg()>=5 &&
                (lSzDuel_IsDeckReady(out->player,0) || lSzDuel_IsDeckReady(out->player,1) ||
                 lSzDuel_IsDeckReady(out->player,2));
        }
    }
    return rc;
}

int dotr_deck_capture(dotr_deck_frame_t *out, bool secondary_sort) {
    return capture_deck(out,secondary_sort,NULL);
}

static int capture_deck(dotr_deck_frame_t *out, bool secondary_sort, const int16_t *portraits) {
    const DuelState *d = &duelState.s;
    if(!out || !d->pick || !d->trunkList || !d->deckList)
        return -EINVAL;
    if(d->player > 1 || d->mode > 13 || d->trunkTop > 854 - DOTR_DECK_ROWS ||
       d->deckTop > 41 - DOTR_DECK_ROWS || d->trunkRow >= DOTR_DECK_ROWS ||
       d->deckRow >= DOTR_DECK_ROWS || d->trunkCount > 854 || d->deckCount > 41 ||
       d->scroll < -320 || d->scroll > 640)
        return -ERANGE;

    const int deck = SzData_GetCurrentDeck(d->player);
    if((unsigned)deck >= 3)
        return -ERANGE;
    dotr_deck_frame_t frame = {
        .player=d->player, .deck=deck, .mode=d->mode, .scroll=d->scroll,
        .depth=(unsigned)d->depth & 0xffffff, .library=d->scroll > 320,
        .deck_cost=SzData_GetDeckCost(d->player,deck), .deck_count=SzData_GetDeckCount(d->player,deck),
        .show_hints=!d->idleTimer, .detail_card=-1, .portrait_row=-1, .pulse=d->wave2>>8,
    };
    if(deck_bag_total<0) deck_bag_total=SzData_GetBagCountAll(d->player);
    frame.bag_total=deck_bag_total;
    for(unsigned side = 0; side < 2; ++side) {
        dotr_deck_column_t *column = &frame.columns[side];
        column->visible = side ? d->scroll < 320 : d->scroll > -320 && d->scroll < 640;
        if(!column->visible)
            continue;
        column->x = d->scroll + (side ? 328 : 8);
        column->first = side ? d->deckTop : d->trunkTop;
        column->count = side ? d->deckCount : d->trunkCount;
        column->selected = side ? d->deckRow : d->trunkRow;
        column->secondary = secondary_sort && (side ? d->mode == 4 || d->mode == 5 :
                                                       d->mode == 2 || d->mode == 3);
        column->sort = (side ? d->sort2 : d->sort)[column->secondary];
        if(column->sort>=10) return -ERANGE;
        if(side) {
            const int leader=SzData_GetLeader(d->player,deck);
            if(leader!=999) {
                const int replacement=SzData_ExchSpecial(d->player,leader);
                frame.portrait_row=replacement==leader ? leader : replacement-0xab;
                if(portraits && dotr_deck_portrait_visible(&frame) &&
                   frame.portrait_row!=portraits[0] && frame.portrait_row!=portraits[1])
                    return -ENOENT;
            }
        }
        const u16 *list = side ? d->deckList : d->trunkList;
        for(unsigned row = 0; row < DOTR_DECK_ROWS; ++row) {
            unsigned index = column->first + row;
            int rc = deck_row(&column->cards[row], d->player, list[index], side && !index, !side);
            if(rc)
                return rc;
        }
    }
    if(d->scroll) {
        const unsigned side = d->scroll < 0;
        frame.detail_card = deck_detail_card(d, side);
        frame.detail_page = side ? d->sort4 : d->sort3;
        frame.has_picture = dotr_native_basic_detail_picture(frame.detail_card, d->scroll,
                                                            side, &frame.picture) != 0;
    }
    int overlay=deck_overlay(&frame,d);
    if(overlay) return overlay;
    /* The eight entries share scratch with the reward IDs immediately
     * following them. Commit their draw clocks only after all rows validate. */
    _Static_assert(sizeof(Entry_001BA520) * DOTR_DECK_GHOSTS == sizeof(d->pick->pad00),
                   "deck ghost span");
    Entry_001BA520 *entries = (Entry_001BA520 *)d->pick->pad00;
    for(unsigned i = 0; i < DOTR_DECK_GHOSTS; ++i) {
        const Entry_001BA520 *entry = &entries[i];
        const unsigned progress = entry->state;
        if(!progress)
            continue;
        if(progress > 128)
            return -EBADMSG;
        dotr_deck_ghost_t *ghost = &frame.ghosts[frame.ghost_count++];
        int rc = deck_row(&ghost->card, d->player, entry->id, entry->flag6 != 0, false);
        if(rc)
            return rc;
        const int t = entry->flag5 ? 128 - progress : progress;
        ghost->x = d->scroll + 8 + (320*t >> 7);
        ghost->y = 112 + 54*entry->value;
        ghost->opacity = entry->flag7 ? 128 - progress : progress;
    }
    *out = frame;
    for(unsigned i = 0; i < DOTR_DECK_GHOSTS; ++i)
        if(entries[i].state)
            entries[i].state = entries[i].state > 16 ? entries[i].state - 16 : 0;
    return 0;
}
