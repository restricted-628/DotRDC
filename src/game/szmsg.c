/* Message boxes and their font (SzMsg_*). */

#include "common.h"

/* These recovered layouts are views of one resident object, not globals
 * that can be allocated independently when the executable is relinked. */
extern u8 textState[];
extern s32 textDefaultRect[], D_002D19D0[];
#define MSG_STATE(type, ptr) type *ptr = (type *)(void *)textState
#define MSG_RECT(type, dst) __builtin_memcpy(&(dst), textDefaultRect, sizeof(type))

/* Clears the message system. */
void SzMsg_Initialize(void) {
    extern u8 textState[];

    RhMem_FillMemory((s8 *)textState, 0, 0x27C);
}


/* Sets the depth messages are drawn at. */
void SzMsg_SetDefPrioZ(s32 z) {
    Msg_DefPrioZ = z;
}


struct DotrSlotTableEntry {
    unsigned int unknown_000 : 31;
    signed int flag : 1;
    int unknown_004[4];
};
typedef char DotrSlotTableEntrySizeMustBe20[(sizeof(struct DotrSlotTableEntry) == 20) ? 1 : -1];
struct DotrSlotTable {
    int words[7];
    struct DotrSlotTableEntry entries[30];
    int unknown_274;
    unsigned short unknown_278;
};
extern struct DotrSlotTable D_0031C070_1fdb90;
extern int D_002D19D0_1fdb90;
extern unsigned short D_002D49D4_1fdb90[];
/* Whether a character code is half width. */
static inline int narrow_p(unsigned short x) { return (x & 0x2000) ? 1 : 0; }

/* Lays out a message line by line: each character's width and code, and the line widths. */
int lSzMsg_FontTrace(unsigned short *p, char (*half)[53], short (*code)[53], unsigned short *cols, unsigned short *widths, unsigned short *line)
{
    struct DotrSlotTable *ml = &D_0031C070_1fdb90;
    unsigned short word = *p;
    unsigned short c = word & 0x1fff;
    unsigned char w = narrow_p(word) ? 12 : 22;
    int ret = 1;
    int n;
    int count;
    unsigned short *q;

    if (word & 0x4000) {
        word = *++p;
        count = c & 0x3f;
        q = &D_002D49D4_1fdb90[(&D_002D19D0_1fdb90)[word & 0x3fff]];
        q += (c >> 6) & 0x7f;
        while (count != 0) {
            n = lSzMsg_FontTrace(q, half, code, cols, widths, line);
            if (q[n - 1] & 0x8000) {
                break;
            }
            count -= n;
            q += n;
        }
        ret = 2;
    } else if (c == ml->unknown_278) {
        (*line)++;
    } else {
        widths[*line] += w;
        half[*line][cols[*line]] = w >> 1;
        code[*line][cols[*line]] = c;
        cols[*line]++;
    }
    return ret;
}


typedef struct Vec4_001FEA80 {
    f32 x, y, z, w;
} Vec4_001FEA80;


/* The default text rectangle into `out`. */
void SzMsg_GetDefRect(void *out) {
    __builtin_memcpy(out, textDefaultRect, 16);
}

/* Text slot `slot`'s record (its rectangle in words 3 and 4), or NULL. */
void *SzMsg_GetInfo(s32 slot) {
    extern u8 textState[];
    u8 *data = textState;
    void *result;

    if (slot >= 0) {
        result = NULL;
        if (slot < 0x1E) {
            result = data + (slot * 0x14) + 0x1C;
        }
    } else {
        result = NULL;
    }
    return result;
}

typedef struct {
    u8 pad00[0x13];
    s8 low_001FEAF0 : 7;
    s8 flag_001FEAF0 : 1;
} Entry_001FEAF0;

typedef struct {
    u8 pad00[0xC];
    Entry_001FEAF0 entries[30];
} Table_001FEAF0;


/* Frees text slot `slot`. */
void SzMsg_Free(s32 slot) {
    MSG_STATE(Table_001FEAF0, t);

    if (slot >= 0 && slot < 0x1E) {
        t->entries[slot].flag_001FEAF0 = 0;
    }
}

typedef struct {
    s8 pad0[3];
    s8 unused : 7;
    s8 active : 1;
    s8 pad4[16];
} Entry_001FEB40;

extern Entry_001FEB40 MessageArray[30];

/* Frees every text slot. */
void SzMsg_FreeAll(void) {
    Entry_001FEB40 *entry;
    s32 i;

    entry = MessageArray;
    i = 0;
    do {
        i += 1;
        entry->active = 0;
        entry++;
    } while (i < 30);
}
