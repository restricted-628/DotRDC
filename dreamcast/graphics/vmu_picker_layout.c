#include "vmu_picker_layout.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

static const char *card_status(enum dotr_vmu_picker_card_status status) {
    static const char *const labels[] = {
        "CHECKING", "READY", "DEGRADED", "UNFORMATTED", "CORRUPT",
        "UNSUPPORTED", "READ ERROR",
    };
    return (unsigned)status < sizeof(labels)/sizeof(*labels) ? labels[status] : "UNAVAILABLE";
}

static const char *row_status(enum dotr_vmu_picker_row_status status) {
    static const char *const labels[] = {
        "CHECKING", "EMPTY", "SAVED", "READY", "OTHER FILE", "CORRUPT",
        "UNSUPPORTED", "READ ERROR", "NO SPACE", "NO SLOT", "UNAVAILABLE",
    };
    return (unsigned)status < sizeof(labels)/sizeof(*labels) ? labels[status] : "UNAVAILABLE";
}

static void rect(dotr_vmu_picker_layout_t *out, int x, int y, int w, int h,
                 uint32_t color) {
    out->rects[out->rect_count++] = (dotr_picker_rect_t){x,y,w,h,color};
}

static void frame(dotr_vmu_picker_layout_t *out, int x, int y, int w, int h,
                  uint32_t highlight) {
    out->frames[out->frame_count++] = (dotr_picker_rect_t){x,y,w,h,highlight};
}

static char *label(dotr_vmu_picker_layout_t *out, int x, int y) {
    dotr_picker_label_t *next = &out->labels[out->label_count++];
    next->x = x;
    next->y = y;
    return next->text;
}

static const struct dotr_vmu_picker_row *file_row(const struct dotr_vmu_picker_view *view,
                                                   unsigned slot) {
    if(!view || slot >= DOTR_VMU_PICKER_SAVE_SLOTS || slot >= view->row_count ||
       view->row_count > DOTR_VMU_PICKER_MAX_ROWS || view->selected_card >= view->card_count)
        return NULL;
    const struct dotr_vmu_picker_row *file = &view->rows[slot];
    if(file->kind != DOTR_VMU_ROW_FILE || file->slot != slot+1)
        return NULL;
    if(view->mode == DOTR_VMU_PICKER_SAVE && file->status == DOTR_VMU_ROW_EMPTY && !file->key &&
       view->row_count == DOTR_VMU_PICKER_MAX_ROWS) {
        const struct dotr_vmu_picker_row *create = &view->rows[DOTR_VMU_PICKER_SAVE_SLOTS];
        if(create->kind == DOTR_VMU_ROW_NEW_SAVE && create->slot == file->slot)
            return create;
    }
    return file;
}

dotr_vmu_picker_key_t dotr_vmu_picker_slot_key(const struct dotr_vmu_picker_view *view,
                                              unsigned slot) {
    const struct dotr_vmu_picker_row *row = file_row(view, slot);
    if(!row || (unsigned)view->mode > DOTR_VMU_PICKER_SAVE) return 0;
    if(row->kind == DOTR_VMU_ROW_NEW_SAVE && row->status != DOTR_VMU_ROW_READY) return 0;
    return row->status == DOTR_VMU_ROW_READY || row->status == DOTR_VMU_ROW_CANDIDATE ||
           (view->mode == DOTR_VMU_PICKER_SAVE && row->status == DOTR_VMU_ROW_EMPTY) ?
           row->key : 0;
}

static void save_row(dotr_vmu_picker_layout_t *out, const struct dotr_vmu_picker_view *view,
                     unsigned slot, int y, int focused) {
    const struct dotr_vmu_picker_row *row = file_row(view, slot);
    frame(out, 76, y, 488, 72, focused ? 0xfff9dcd6 : 0xffcdd2dc);
    out->icons[out->icon_count++] = (dotr_picker_icon_t){88, y+4};
    snprintf(label(out, 166, y+11), sizeof(out->labels[0].text), "FILE %u", slot+1);
    const char *status = row ? row_status(row->status) : "CHECKING";
    if(row && row->kind == DOTR_VMU_ROW_NEW_SAVE && row->status == DOTR_VMU_ROW_READY && row->key)
        status = "NEW SAVE";
    strcpy(label(out, 166, y+41), status);
    if(row && row->stamp.year) {
        snprintf(label(out, 355, y+11), sizeof(out->labels[0].text), "%02u/%02u/%04u",
                 (unsigned)row->stamp.month, (unsigned)row->stamp.day, (unsigned)row->stamp.year);
    }
    if(row && row->blocks) {
        snprintf(label(out, 355, y+41), sizeof(out->labels[0].text), "%u BLOCKS", (unsigned)row->blocks);
    }
}

int dotr_vmu_picker_layout(dotr_vmu_picker_layout_t *out,
                            const struct dotr_vmu_picker_view *view, int focus_row) {
    if(!out || !view || (unsigned)view->mode > DOTR_VMU_PICKER_SAVE ||
       view->card_count > DOTR_VMU_PICKER_MAX_CARDS ||
       view->row_count > DOTR_VMU_PICKER_MAX_ROWS || focus_row < -1 ||
       focus_row >= DOTR_VMU_PICKER_SAVE_SLOTS ||
       (focus_row >= 0 && view->selected_card == DOTR_VMU_PICKER_NO_CARD) ||
       (view->selected_card == DOTR_VMU_PICKER_NO_CARD ? view->row_count != 0 :
        view->selected_card >= view->card_count) ||
       (view->mode == DOTR_VMU_PICKER_LOAD && view->row_count > DOTR_VMU_PICKER_SAVE_SLOTS))
        return -EINVAL;
    for(unsigned i = 0; i < view->card_count; ++i)
        if(view->cards[i].port > 3 || !view->cards[i].unit || view->cards[i].unit > 5)
            return -EINVAL;
    for(unsigned i = 0; i < view->row_count; ++i)
        if(view->rows[i].kind != (i < DOTR_VMU_PICKER_SAVE_SLOTS ?
                DOTR_VMU_ROW_FILE : DOTR_VMU_ROW_NEW_SAVE) ||
           (i < DOTR_VMU_PICKER_SAVE_SLOTS && view->rows[i].slot != i+1))
            return -EINVAL;

    *out = (dotr_vmu_picker_layout_t){0};
    if(focus_row >= 0) {
        for(unsigned i = 0; i < DOTR_VMU_PICKER_SAVE_SLOTS; ++i)
            save_row(out, view, i, 72 + 84*(int)i, focus_row == (int)i);
        frame(out, 108, 344, 424, 48, 0xffc8cad3);
        strcpy(label(out, 187, 357), view->mode == DOTR_VMU_PICKER_SAVE ?
               "CHOOSE A FILE TO SAVE" : "CHOOSE A FILE TO LOAD");
        return 0;
    }
    frame(out, 47, 59, 546, 362, 0xffccd0d3);
    strcpy(label(out, 65, 74), view->mode == DOTR_VMU_PICKER_SAVE ? "SAVE GAME" : "LOAD GAME");
    strcpy(label(out, 65, 118), "VMU");
    if(!view->card_count) strcpy(label(out, 136, 118), "NO VMU CONNECTED");

    enum { cards_per_page = 5 };
    unsigned first = view->selected_card == DOTR_VMU_PICKER_NO_CARD ? 0 :
                     view->selected_card / cards_per_page * cards_per_page;
    for(unsigned i = first; i < view->card_count && i < first+cards_per_page; ++i) {
        const struct dotr_vmu_picker_card *card = &view->cards[i];
        int x = 132 + (int)(i-first)*74;
        rect(out, x, 112, 66, 32, i == view->selected_card ? 0xff63412c : 0xff232932);
        snprintf(label(out, x+20, 118), sizeof(out->labels[0].text), "%c%u",
                 'A'+card->port, (unsigned)card->unit);
    }
    if(view->card_count > cards_per_page)
        snprintf(label(out, 504, 118), sizeof(out->labels[0].text), "%u/%u",
                 first/cards_per_page+1, (view->card_count+cards_per_page-1)/cards_per_page);

    if(view->selected_card != DOTR_VMU_PICKER_NO_CARD) {
        const struct dotr_vmu_picker_card *card = &view->cards[view->selected_card];
        strcpy(label(out, 65, 151), card_status(card->status));
        if(card->status == DOTR_VMU_CARD_READY || card->status == DOTR_VMU_CARD_DEGRADED)
            snprintf(label(out, 386, 151), sizeof(out->labels[0].text), "%u BLOCKS FREE",
                     (unsigned)card->free_blocks);
    }
    strcpy(label(out, 65, 386), view->card_count ? "CHOOSE A VMU" : "CONNECT A VMU");
    return 0;
}
