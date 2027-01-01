/* The slot-machine reels (ShSlot_*). */

#include "common.h"

#include "dreamcast/slot_frame.h"
#include <errno.h>
#define SLOT_VIEW(type,local,symbol) extern type local __asm__("_" #symbol)
/* 280bf0..bf8 sends a1=line. The 2514f0 callee reads only a0=card. */
#define SLOT_FEVER(card,line) TaSlot_GetFeverGain(card)


typedef struct Particle_00280060 {
    u8 age;
    u8 padding1;
    u8 duration;
    u8 padding3;
    u8 flags;
    u8 padding5[2];
    u8 divisions;
    u8 b, g, r, paddingB;
    u8 centerB, centerG, centerR, alpha;
    f32 radius;
    f32 speed;
    u8 padding18[8];
    f32 x, y;
    u8 padding28[8];
} Particle_00280060;


typedef struct {
    u8 state;
    u8 padding01[5];
    u16 frame;
    s16 limit;
    u8 enabled;
    u8 countdown;
    u8 padding0C[6];
    s16 position;
    s16 angle;
    s16 velocity;
    u16 center;
    u16 symbols[16];
} Flags_00280670;

typedef struct {
    u8 padding00[4];
    u8 intensity;
    u8 padding05[2];
    u8 mode;
    u8 field08;
    u8 field09;
    u8 field0A;
    u8 padding0B;
    u8 red;
    u8 green;
    u8 blue;
    u8 alpha;
    f32 width;
    f32 height;
    u8 padding18[8];
    f32 x;
    f32 y;
    u8 padding28[8];
} Object_00280670;

extern Object_00280670 slotFlares[]; /* original: gSh_Flear */
extern Flags_00280670 slotReels[]; /* original: gSh_SlotInfo */
extern u8 D_00351241;
extern u8 CanStillGet3InARow;
extern u16 D_00351246;

/* Starts the slot machine's three reels spinning, with their flares and sound. */
void ShSlot_Start(void) {

    s32 i;

    for (i = 0; i < 3; i++) {
        slotReels[i].enabled = 1;
    }
    slotReels[0].state = 1;
    SzSound_PlaySE(0, 0x1E);
    for (i = 0; i < 3; i++) {
        ShFx_initTimer(&slotFlares[i], 0x28, 0, 0xFF);
        slotFlares[i].intensity = 0x80;
        slotFlares[i].mode = 9;
        slotFlares[i].width = 40.0f;
        slotFlares[i].height = 0.0f;
        slotFlares[i].blue = slotFlares[i].green = slotFlares[i].red = slotFlares[i].alpha = 0xF0;
        slotFlares[i].field0A = 0x40;
        slotFlares[i].field09 = 0x10;
        slotFlares[i].field08 = 0x80;
        slotFlares[i].x = (f32)(206 + i * 112);
        slotFlares[i].y = 425.0f;
    }
    CanStillGet3InARow = D_00351241;
    D_00351246 = 0;
}

typedef struct Reel_00280920 {
    u8 count;
    u8 pad1[0x85];
    u16 stops[5];
} Reel_00280920;

typedef struct Board_00280920 {
    u8 pad[4];
    u8 slots[5];
} Board_00280920;

/* Asks for the card shown on the stopped reels. */
void ShSlot_HitCardRequest(void) {
    SLOT_VIEW(Board_00280920, flashHits, slotFlash);
    SLOT_VIEW(Reel_00280920 *, rewardDeck, slotReelCards);
    extern s32 D_002B8780[];
    extern s16 SquareSlotReelImageOffset;
    extern u16 SquareSlotCardID;
    extern u16 D_00351292;

    extern u8 nextSlotDropNumber;
    extern u16 nextSlotDrop;
    u16 id;
    s32 slot;
    s32 base;

    nextSlotDrop = 0xFFFF;
    while (nextSlotDropNumber < 8) {
        /* Rewards 3..7 are line bonuses, not additional live reels. */
        id = nextSlotDropNumber < 3 ? slotReels[nextSlotDropNumber].center : 0xffff;
        switch (nextSlotDropNumber) {
        case 0:
            if (id != 0xFFFF) {
                nextSlotDrop = slotReels[nextSlotDropNumber].center;
                nextSlotDropNumber++;
                return;
            }
            break;
        case 1:
            if (id != 0xFFFF && id != SquareSlotCardID) {
                nextSlotDrop = slotReels[nextSlotDropNumber].center;
                nextSlotDropNumber++;
                return;
            }
            break;
        case 2:
            if (id != 0xFFFF && id != SquareSlotCardID && id != D_00351292) {
                nextSlotDrop = slotReels[nextSlotDropNumber].center;
                nextSlotDropNumber++;
                return;
            }
            break;
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
            slot = nextSlotDropNumber - 3;
            if (flashHits.slots[slot]) {
                if (rewardDeck->stops[slot] == 0xFFFE) {
                    base = SquareSlotReelImageOffset / 0x70;
                    nextSlotDrop = SLOT_FEVER(slotReels[0].symbols[(base + D_002B8780[slot]) % rewardDeck->count], slot);
                } else {
                    nextSlotDrop = rewardDeck->stops[nextSlotDropNumber - 3];
                }
                nextSlotDropNumber++;
                return;
            }
            break;
        }
        nextSlotDropNumber++;
    }
}

/* Checks the slot machine's line `line` when a reel stops. */
void ShSlot_CheckLine(s32 line) {
    SLOT_VIEW(u8 *, reelBytes, slotReelCards);
    u16 symbols[3][3];
    s32 row;
    s32 column;
    s32 offset;
    s32 clear;

    for (row = 0; row < 3; row++) {
        if (slotReels[row].enabled != 4) {
            symbols[row][0] = symbols[row][1] = symbols[row][2] = 0xFFFF;
        } else {
            offset = slotReels[row].position / 0x70;
            for (column = 0; column < 3; column++) {
                symbols[row][column] = slotReels[row].symbols[(offset + column) % *reelBytes];
            }
        }
    }
    for (column = 0; column < 5; column++) {
        if (CanStillGet3InARow & (1 << column)) {
            clear = 0;
            switch (column) {
            case 0:
                if ((symbols[line][1]) == 0x334) {
                    clear = 1;
                }
                switch (line) {
                case 0:
                    if (((symbols[1][1]) != 0xFFFF) && ((symbols[0][1]) != (symbols[1][1]))) {
                        clear = 1;
                    }
                    if (((symbols[2][1]) != 0xFFFF) && ((symbols[0][1]) != (symbols[2][1]))) {
                        clear = 1;
                    }
                    break;
                case 1:
                    if (((symbols[0][1]) != 0xFFFF) && ((symbols[1][1]) != (symbols[0][1]))) {
                        clear = 1;
                    }
                    if (((symbols[2][1]) != 0xFFFF) && ((symbols[1][1]) != (symbols[2][1]))) {
                        clear = 1;
                    }
                    break;
                case 2:
                    if (((symbols[0][1]) != 0xFFFF) && ((symbols[2][1]) != (symbols[0][1]))) {
                        clear = 1;
                    }
                    if (((symbols[1][1]) != 0xFFFF) && ((symbols[2][1]) != (symbols[1][1]))) {
                        clear = 1;
                    }
                    break;
                }
                break;
            case 1:
                if ((symbols[line][2]) == 0x334) {
                    clear = 1;
                }
                switch (line) {
                case 0:
                    if (((symbols[1][2]) != 0xFFFF) && ((symbols[0][2]) != (symbols[1][2]))) {
                        clear = 1;
                    }
                    if (((symbols[2][2]) != 0xFFFF) && ((symbols[0][2]) != (symbols[2][2]))) {
                        clear = 1;
                    }
                    break;
                case 1:
                    if (((symbols[0][2]) != 0xFFFF) && ((symbols[1][2]) != (symbols[0][2]))) {
                        clear = 1;
                    }
                    if (((symbols[2][2]) != 0xFFFF) && ((symbols[1][2]) != (symbols[2][2]))) {
                        clear = 1;
                    }
                    break;
                case 2:
                    if (((symbols[0][2]) != 0xFFFF) && ((symbols[2][2]) != (symbols[0][2]))) {
                        clear = 1;
                    }
                    if (((symbols[1][2]) != 0xFFFF) && ((symbols[2][2]) != (symbols[1][2]))) {
                        clear = 1;
                    }
                    break;
                }
                break;
            case 2:
                if ((symbols[line][0]) == 0x334) {
                    clear = 1;
                }
                switch (line) {
                case 0:
                    if (((symbols[1][0]) != 0xFFFF) && ((symbols[0][0]) != (symbols[1][0]))) {
                        clear = 1;
                    }
                    if (((symbols[2][0]) != 0xFFFF) && ((symbols[0][0]) != (symbols[2][0]))) {
                        clear = 1;
                    }
                    break;
                case 1:
                    if (((symbols[0][0]) != 0xFFFF) && ((symbols[1][0]) != (symbols[0][0]))) {
                        clear = 1;
                    }
                    if (((symbols[2][0]) != 0xFFFF) && ((symbols[1][0]) != (symbols[2][0]))) {
                        clear = 1;
                    }
                    break;
                case 2:
                    if (((symbols[0][0]) != 0xFFFF) && ((symbols[2][0]) != (symbols[0][0]))) {
                        clear = 1;
                    }
                    if (((symbols[1][0]) != 0xFFFF) && ((symbols[2][0]) != (symbols[1][0]))) {
                        clear = 1;
                    }
                    break;
                }
                break;
            case 3:
                if ((symbols[line][2 - line]) == 0x334) {
                    clear = 1;
                }
                switch (line) {
                case 0:
                    if (((symbols[1][1]) != 0xFFFF) && ((symbols[0][2]) != (symbols[1][1]))) {
                        clear = 1;
                    }
                    if (((symbols[2][0]) != 0xFFFF) && ((symbols[0][2]) != (symbols[2][0]))) {
                        clear = 1;
                    }
                    break;
                case 1:
                    if (((symbols[0][2]) != 0xFFFF) && ((symbols[1][1]) != (symbols[0][2]))) {
                        clear = 1;
                    }
                    if (((symbols[2][0]) != 0xFFFF) && ((symbols[1][1]) != (symbols[2][0]))) {
                        clear = 1;
                    }
                    break;
                case 2:
                    if (((symbols[0][2]) != 0xFFFF) && ((symbols[2][0]) != (symbols[0][2]))) {
                        clear = 1;
                    }
                    if (((symbols[1][1]) != 0xFFFF) && ((symbols[2][0]) != (symbols[1][1]))) {
                        clear = 1;
                    }
                    break;
                }
                break;
            case 4:
                if ((symbols[line][line]) == 0x334) {
                    clear = 1;
                }
                switch (line) {
                case 0:
                    if (((symbols[1][1]) != 0xFFFF) && ((symbols[0][0]) != (symbols[1][1]))) {
                        clear = 1;
                    }
                    if (((symbols[2][2]) != 0xFFFF) && ((symbols[0][0]) != (symbols[2][2]))) {
                        clear = 1;
                    }
                    break;
                case 1:
                    if (((symbols[0][0]) != 0xFFFF) && ((symbols[1][1]) != (symbols[0][0]))) {
                        clear = 1;
                    }
                    if (((symbols[2][2]) != 0xFFFF) && ((symbols[1][1]) != (symbols[2][2]))) {
                        clear = 1;
                    }
                    break;
                case 2:
                    if (((symbols[0][0]) != 0xFFFF) && ((symbols[2][2]) != (symbols[0][0]))) {
                        clear = 1;
                    }
                    if (((symbols[1][1]) != 0xFFFF) && ((symbols[2][2]) != (symbols[1][1]))) {
                        clear = 1;
                    }
                    break;
                }
                break;
            }
            if (clear != 0) {
                CanStillGet3InARow &= (u8)~(1 << column);
            }
        }
    }
    slotReels[line].center = symbols[line][1];
}

typedef struct {
    u8 pad[4];
    u8 slots[5];
    u8 cells[3][3];
} Board_002817C0;

/* Whether the slot machine's flash has finished. */
s32 ShSlot_IsFlashStop(void) {
    SLOT_VIEW(Board_002817C0, flashStop, slotFlash);
    s32 i;
    s32 j;

    for (i = 0; i < 5; i++) {
        if (flashStop.slots[i] > 1) {
            return 0;
        }
    }
    for (j = 0; j < 3; j++) {
        for (i = 0; i < 3; i++) {
            if (flashStop.cells[j][i] > 1) {
                return 0;
            }
        }
    }
    return 1;
}


typedef struct Timers_00284D30 {
    s32 enabled;
    u8 counters[5];
    u8 grid[3][3];
} Timers_00284D30;

extern u8 gSh_DlgInfo;
extern u8 VisualDelayTimer;
extern u8 nextSlotDropNumber;
extern u16 nextSlotDrop;
extern s16 D_00351248;

static void capture_reel(dotr_slot_reel_t *out, const Flags_00280670 *reel, unsigned count) {
    unsigned first = reel->position / 112;
    int scroll = reel->position % 112;
    out->angle = reel->angle;
    out->spinning = reel->enabled != 4;
    for (unsigned i = 0; i < 4; ++i) {
        int y = scroll + 288 - (int)i * 112;
        int start = y < 48 ? 48 : y;
        int end = y + 96 > 400 ? 400 : y + 96;
        dotr_slot_card_t *card = &out->cards[i];
        card->card = reel->symbols[(first + i) % count];
        if (end <= start) continue;
        card->y = start;
        card->height = end - start;
        card->top = (start - y) * 128 / 96;
        card->bottom = (end - y) * 128 / 96;
    }
}

static void capture_flare(dotr_slot_flare_t *out, Particle_00280060 *p) {
    if (!ShFx_isTimer(p)) return;
    p->radius += p->speed;
    unsigned alpha = p->alpha;
    if (!(p->flags & 0x40)) {
        unsigned elapsed = (u8)(p->duration - p->age);
        if (p->age < 8) alpha = (alpha >> 3) * p->age;
        else if (elapsed < 8) alpha = (alpha >> 3) * elapsed;
    }
    *out = (dotr_slot_flare_t){
        .x=p->x, .y=p->y, .radius=p->radius, .alpha=alpha,
        .red=p->centerR, .green=p->centerG, .blue=p->centerB,
        .edge_red=p->r, .edge_green=p->g, .edge_blue=p->b,
        .divisions=p->divisions > 9 ? 9 : p->divisions,
        .foreground=(p->flags & 0x80) != 0
    };
}

int dotr_slot_capture(dotr_slot_frame_t *out) {
    SLOT_VIEW(u8 *, reelBytes, slotReelCards);
    if (!out || !reelBytes || !*reelBytes || *reelBytes > 16) return -EINVAL;
    *out = (dotr_slot_frame_t){0};
    SLOT_VIEW(Timers_00284D30, flashTimers, slotFlash);
    s32 i;
    s32 j;
    s32 speed;
    s32 brakingSpeed;
    s32 segment;

    for (i = 0; i < 3; i++) {
        switch (slotReels[i].enabled) {
        case 0:
        case 4:
            break;
        case 1:
            if (slotReels[i].velocity < 32) {
                slotReels[i].velocity++;
            } else {
                slotReels[i].enabled = 2;
            }
        case 2:
            speed = slotReels[i].velocity;
            slotReels[i].position += (s16)speed;
            if (slotReels[i].position > D_00351248) {
                slotReels[i].position -= D_00351248;
            } else if (slotReels[i].position < 0) {
                slotReels[i].position += D_00351248;
            }
            slotReels[i].angle += (s16)speed;
            if (slotReels[i].angle > 351) {
                slotReels[i].angle -= 351;
            } else if (slotReels[i].angle < 0) {
                slotReels[i].angle += 351;
            }
            break;
        case 3:
            if (slotReels[i].countdown < 6) {
                switch (slotReels[i].countdown) {
                case 5:
                    segment = slotReels[i].position / 112;
                    slotReels[i].position = (s16)((segment + 1) * 112);
                    slotReels[i].velocity = 16;
                    break;
                case 4:
                case 3:
                    slotReels[i].velocity = -12;
                    break;
                case 2:
                case 1:
                    slotReels[i].velocity = 4;
                    break;
                }
            }
            brakingSpeed = slotReels[i].velocity;
            slotReels[i].position += (s16)brakingSpeed;
            if (slotReels[i].position > D_00351248) {
                slotReels[i].position -= D_00351248;
            } else if (slotReels[i].position < 0) {
                slotReels[i].position += D_00351248;
            }
            slotReels[i].angle += (s16)brakingSpeed;
            if (slotReels[i].angle > 351) {
                slotReels[i].angle -= 351;
            } else if (slotReels[i].angle < 0) {
                slotReels[i].angle += 351;
            }
            slotReels[i].countdown--;
            if (!slotReels[i].countdown) {
                slotReels[i].velocity = 0;
                slotReels[i].enabled = 4;
                ShSlot_CheckLine(i);
            }
            break;
        }
    }
    {
        out->tick = D_00351246;
        out->state = slotReels[0].state;
        out->available = D_00351241;
        out->possible = CanStillGet3InARow;
        for (j = 0; j < 3; ++j)
            capture_reel(&out->reels[j], &slotReels[j], *reelBytes);
        if (flashTimers.enabled != 0) {
            out->flashing = 1;
            __builtin_memcpy(out->lines, flashTimers.counters, sizeof(out->lines));
            __builtin_memcpy(out->cells, flashTimers.grid, sizeof(out->cells));
            for (i = 0; i < 5; i++) {
                if (flashTimers.counters[i] > 1) {
                    flashTimers.counters[i]--;
                }
            }
            for (j = 0; j < 3; j++) {
                for (i = 0; i < 3; i++) {
                    if (flashTimers.grid[j][i] > 1) {
                        flashTimers.grid[j][i]--;
                    }
                }
            }
        }
        if (slotReels[0].state == 3) {
            switch (gSh_DlgInfo) {
            case 1:
                ShSlot_HitCardRequest();
                if (nextSlotDrop != 0xFFFF) {
                    if (nextSlotDropNumber > 3) {
                        SzSound_PlaySE(0, 25);
                        SzDuel_OpenMsgPopup(3, 0, 0, nextSlotDrop);
                        gSh_DlgInfo = 2;
                        VisualDelayTimer = 0;
                    } else {
                        SzSound_PlaySE(0, 7);
                        SzDuel_OpenMsgPopup(2, 0, 0, nextSlotDrop);
                        gSh_DlgInfo = 2;
                        VisualDelayTimer = 0;
                    }
                } else {
                    SzDuel_CloseMsgPopup();
                    gSh_DlgInfo = 6;
                    VisualDelayTimer = 8;
                }
                break;
            }
        }
        if(slotReels[0].state==3 && gSh_DlgInfo==2 && nextSlotDrop!=0xffff) {
            out->dialog=nextSlotDropNumber>3 ? 13 : 12;
            out->reward=nextSlotDrop;
        }
        for (j = 0; j < 3; ++j)
            capture_flare(&out->flares[j], (Particle_00280060 *)&slotFlares[j]);
    }
    D_00351246++;
    return 0;
}

typedef struct Deck_00285880 {
    u8 count;
    u8 flags;
    u8 pad2[6];
    u16 cards[3][21];
    u16 extra[5];
} Deck_00285880;

typedef struct Row_00285880 {
    u8 padding00[0x12];
    s16 field12;
    u8 padding14[2];
    s16 field16;
    u16 field18;
    u16 cards[21];
} Row_00285880;

typedef struct Counters_00285880 {
    s32 state;
    u8 pad4[5];
    u8 rows[3][3];
} Counters_00285880;

extern Counters_00285880 slotFlash; /* original: gSh_Flash */
extern u8 MiddleStraightLineHighlight;
extern u8 TopStraightLineHighlight;
extern u8 BottomStraightLineHighlight;
extern u8 TopLeftDiagonalHighlight;
extern u8 BottomLeftDiagonalLineHighlight;
extern Deck_00285880 *slotReelCards; /* original: gSh_SlotOrderPT */
extern u8 DeveloperMode;

/* Starts the slot machine on the reel cards at CAMPAIGN_WORK_ADDR (or, with `useTestReels`, a built-in set of 16 without
   starting the spin). */
void ShSlot_Init(s32 useTestReels) {
    s32 i;
    s32 j;
    s32 a;
    s32 b;
    u16 temp;
    Deck_00285880 *deck;
    s32 k;
    extern Flags_00280670 slotReels[];


    DeveloperMode = useTestReels;
    slotReelCards = (Deck_00285880 *)CAMPAIGN_WORK_ADDR;
    if (DeveloperMode) {
        deck = slotReelCards;
        deck->count = 0x10;
        deck->extra[0] = deck->extra[1] = deck->extra[2] = deck->extra[3] = deck->extra[4] = 0xFFFE;
        for (k = 0; k < deck->count; k++) {
            deck->cards[0][k] = (func_0019A5C8() >> 4) % 3 + 5;
        }
        deck->cards[0][deck->count >> 1] = 0x334;
        deck->flags = 2;
    }
    /* Input rows hold 21 IDs, but the three live reels have only 16 each. */
    if (!slotReelCards->count || slotReelCards->count > 16) {
        slotReelCards = NULL;
        return;
    }
    slotReelCards->extra[0] = 0xFFFE;
    D_00351241 = CanStillGet3InARow = 0;
    for (i = 0; i < 5; i++) {
        if (slotReelCards->extra[i] != 0xFFFF) {
            D_00351241 |= (u8)(1 << i);
        }
    }
    slotReels[0].state = 0;
    D_00351248 = slotReelCards->count * 0x70;
    D_00351246 = 0;
    slotFlash.state = 0;
    for (j = 0; j < 3; j++) {
        slotFlash.rows[j][0] = slotFlash.rows[j][1] = slotFlash.rows[j][2] = 0;
    }
    MiddleStraightLineHighlight = TopStraightLineHighlight = BottomStraightLineHighlight = TopLeftDiagonalHighlight = BottomLeftDiagonalLineHighlight = 0;
    for (j = 0; j < 3; j++) {
        ((Row_00285880 *)&slotReels[j])->field12 = 0;
        ((Row_00285880 *)&slotReels[j])->field16 = 0;
        ((Row_00285880 *)&slotReels[j])->field18 = 0xFFFF;
        slotReels[j].enabled = 0;
        switch (j) {
        case 0:
            for (i = 0; i < slotReelCards->count; i++) {
                ((Row_00285880 *)&(&slotReels[0].state)[i * 2])->cards[0] = slotReelCards->cards[0][i];
            }
            break;
        case 1:
        case 2:
            if (slotReelCards->flags & 1) {
                for (i = 0; i < slotReelCards->count; i++) {
                    ((Row_00285880 *)&(&slotReels[j].state)[i * 2])->cards[0] = slotReelCards->cards[j][i];
                }
            } else {
                for (i = 0; i < slotReelCards->count; i++) {
                    ((Row_00285880 *)&(&slotReels[j].state)[i * 2])->cards[0] = ((Row_00285880 *)&(&slotReels[0].state)[i * 2])->cards[0];
                }
                for (i = 0; i < slotReelCards->count * 2; i++) {
                    a = (func_0019A5C8() >> 4) % slotReelCards->count;
                    b = (func_0019A5C8() >> 4) % slotReelCards->count;
                    temp = ((Row_00285880 *)&(&slotReels[j].state)[a * 2])->cards[0];
                    ((Row_00285880 *)&(&slotReels[j].state)[a * 2])->cards[0] = ((Row_00285880 *)&(&slotReels[j].state)[b * 2])->cards[0];
                    ((Row_00285880 *)&(&slotReels[j].state)[b * 2])->cards[0] = temp;
                }
            }
            break;
        }
    }
    if (!DeveloperMode) {
        ShSlot_Start();
    }
}


/* A slot-machine reel object. */
static inline Object_00280670 *object_00285F20(s32 index) {
    return &slotFlares[index];
}

/* A slot-machine reel's flags. */
static inline Flags_00280670 *row_00285F20(s32 index) {
    return &slotReels[index];
}

/* Runs the slot machine: spins the reels, stops them on button presses, checks the line. */
void ShSlot_Act(void) {


    extern s32 SzSound_PlaySE();

    extern s32 ShSlot_IsFlashStop();


    s32 i;
    s32 remainder1;
    s32 remainder2;
    s32 remainder3;

    if (!slotReelCards) return;
    if (DeveloperMode) {
        if (SzPad_Check(0, 0, 0x800) != 0) {
            SzDuel_CloseMsgPopup();
            ShSlot_Init(1);
        }
        if (SzPad_Check(0, 0, 0x100) != 0) {
            SzGame_Pop();
        }
    }
    switch (slotReels[0].state) {
    case 0:
        if (SzPad_Check(0, 0, 0x4000) != 0 ||
            (SzPad_IsAnalog(0) != 0 && (SzPad_GetAnalogInfo(0, 3) & 0xFF) > 0xF0)) {
            SzSound_PlaySE(0, 0x20);
            ShSlot_Start();
        }
        break;
    case 1:
        if (slotReels[0].enabled == 2 && SzPad_Check(0, 0, 0x80) != 0) {
            SzSound_PlaySE(0, 0x21);
            ShFx_initTimer(object_00285F20(0), 0x10, 0, 0xFF);
            object_00285F20(0)->width = 40.0f;
            object_00285F20(0)->height = 1.0f;
            row_00285F20(0)->enabled = 3;
            remainder1 = row_00285F20(0)->position % 112;
            row_00285F20(0)->countdown = (u8)((0x70 - remainder1) / row_00285F20(0)->velocity + 5);
            if (slotReelCards->flags & 2) {
                row_00285F20(0)->countdown +=
                    (u8)((0x70 / row_00285F20(0)->velocity) * ((func_0019A5C8() >> 4) % 3));
            }
        }
        if (slotReels[1].enabled == 2 && SzPad_Check(0, 0, 0x10) != 0) {
            SzSound_PlaySE(0, 0x21);
            ShFx_initTimer(object_00285F20(1), 0x10, 0, 0xFF);
            object_00285F20(1)->width = 40.0f;
            object_00285F20(1)->height = 1.0f;
            row_00285F20(1)->enabled = 3;
            remainder2 = row_00285F20(1)->position % 112;
            row_00285F20(1)->countdown = (u8)((0x70 - remainder2) / row_00285F20(1)->velocity + 5);
            if (slotReelCards->flags & 2) {
                row_00285F20(1)->countdown +=
                    (u8)((0x70 / row_00285F20(1)->velocity) * ((func_0019A5C8() >> 4) % 3));
            }
        }
        if (slotReels[2].enabled == 2 && SzPad_Check(0, 0, 0x20) != 0) {
            SzSound_PlaySE(0, 0x21);
            ShFx_initTimer(object_00285F20(2), 0x10, 0, 0xFF);
            object_00285F20(2)->width = 40.0f;
            object_00285F20(2)->height = 1.0f;
            row_00285F20(2)->enabled = 3;
            remainder3 = row_00285F20(2)->position % 112;
            row_00285F20(2)->countdown = (u8)((0x70 - remainder3) / row_00285F20(2)->velocity + 5);
            if (slotReelCards->flags & 2) {
                row_00285F20(2)->countdown +=
                    (u8)((0x70 / row_00285F20(2)->velocity) * ((func_0019A5C8() >> 4) % 3));
            }
        }
        if (slotReels[0].enabled == 4 && slotReels[1].enabled == 4 && slotReels[2].enabled == 4) {
            slotReels[0].state = 2;
            SzSound_StopSE(0, 0x1E);
        }
        break;
    case 2:
        if (ShSlot_IsFlashStop() != 0) {
            if ((CanStillGet3InARow & 0x1F) == 0) {
                slotReels[0].state = 3;
                gSh_DlgInfo = 0;
                VisualDelayTimer = 0x10;
            } else {
                for (i = 0; i < 5; i++) {
                    if (CanStillGet3InARow & (1 << i)) {
                        switch (i) {
                        case 0:
                            slotFlash.state = 1;
                            MiddleStraightLineHighlight = slotFlash.rows[0][1] = slotFlash.rows[1][1] = slotFlash.rows[2][1] = 0x10;
                            break;
                        case 1:
                            slotFlash.state = 1;
                            TopStraightLineHighlight = slotFlash.rows[0][2] = slotFlash.rows[1][2] = slotFlash.rows[2][2] = 0x10;
                            break;
                        case 2:
                            slotFlash.state = 1;
                            BottomStraightLineHighlight = slotFlash.rows[0][0] = slotFlash.rows[1][0] = slotFlash.rows[2][0] = 0x10;
                            break;
                        case 3:
                            slotFlash.state = 1;
                            TopLeftDiagonalHighlight = slotFlash.rows[0][2] = slotFlash.rows[1][1] = slotFlash.rows[2][0] = 0x10;
                            break;
                        case 4:
                            slotFlash.state = 1;
                            BottomLeftDiagonalLineHighlight = slotFlash.rows[0][0] = slotFlash.rows[1][1] = slotFlash.rows[2][2] = 0x10;
                            break;
                        }
                        CanStillGet3InARow &= (u8)~(1 << i);
                        i = 5;
                    }
                }
            }
        }
        break;
    case 3:
        switch (gSh_DlgInfo) {
        case 0:
            if (VisualDelayTimer) {
                VisualDelayTimer--;
            } else {
                gSh_DlgInfo = 1;
                nextSlotDropNumber = 0;
                VisualDelayTimer = 8;
            }
            break;
        case 1:
            break;
        case 2:
            if (SzPad_Check(0, 0, 0xF0) != 0) {
                gSh_DlgInfo = 1;
                VisualDelayTimer = 8;
            }
            break;
        case 6:
            if (VisualDelayTimer) {
                VisualDelayTimer--;
            } else {
                slotReels[0].state = 4;
            }
            break;
        }
        break;
    case 4:
        if (!DeveloperMode) {
            SzGame_Pop();
        }
        break;
    }
}

/* Ends the slot machine (nothing to do). */
void ShSlot_Term(void) {

}
