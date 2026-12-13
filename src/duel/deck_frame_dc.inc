/* The game still decides which cards, sort keys and panes are visible.
 * Keep numeric state only: no DMA tags, framebuffer session or font upload. */
#include "dreamcast/deck_frame.h"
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

static int capture_deck(dotr_deck_frame_t *out, bool secondary_sort, const int16_t *portraits);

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
        } else {
            if(deck_bag_total<0) deck_bag_total=SzData_GetBagCountAll(d->player);
            frame.bag_total=deck_bag_total;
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
