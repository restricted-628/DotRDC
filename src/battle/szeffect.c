/* Effects (24 slots) and their scene settings (SzEffect_*). */

#include "common.h"

typedef struct Table_001F3700 {
    s32 *values;
    s32 unused;
    s32 count;
} Table_001F3700;

extern Table_001F3700 effectKindTable[3]; /* original: gSzEffect_aEffFuncTbl */
#ifdef DOTR_DREAMCAST
#include "dreamcast/effect_entry.h"
#ifdef DOTR_SECTL_AFS
#include "dreamcast/file_disc.h"
#include "dreamcast/sectl_archive.h"
#endif
#ifdef DOTR_DCO_STOCK_PILOT
#include "dreamcast/campaign_effect_draw.h"
#include "dreamcast/campaign_clock.h"
#include "stock_scheduler.h"
#ifdef DOTR_DCO_SHARED_WINDOW
#include "shared_effect_window.h"
#endif
#include <errno.h>
#endif
/* Battle/campaign scratch is shared; common and monster slots are distinct.
 * Cache blocks retain the original file read size and queue lifecycle. */
_Alignas(32) u8 dotr_campaign_work[0x10000];
#ifdef DOTR_DCO_SHARED_WINDOW
#include "dreamcast/effect_dco_call.h"
_Alignas(32) u8 dotr_slot_work[DOTR_FIXED_EFFECT_SLOTS * DOTR_EFFECT_DCO_WORK_BYTES];
_Static_assert(sizeof dotr_slot_work >= 2 * 0x100f0 + 0x3fe8 * sizeof(s32),
               "VMU records and GAME_DATA_COPY_ADDR must fit together");
#else
_Alignas(32) u8 dotr_slot_work[24 * 0x8000];
#endif
#ifndef DOTR_DCO_STOCK_PILOT
static _Alignas(32) u8 module_blocks[32][0x8000];
#endif
static u8 bCachePos;
/* SzFile queues before it executes. A clear invalidates the publication,
 * not the queued write. Don't lend its destination to a new request. */
static struct { void *request; u8 discarded; } reads[32];
#ifdef DOTR_SECTL_AFS
static void *queue_sectl(unsigned card, unsigned slot) {
    unsigned offset, bytes;
    if (!dotr_sectl_member(card, &offset, &bytes))
        return NULL;
    return dotr_file_queue_named_range(dotr_sectl_path, dotr_sectl_file_bytes, offset, bytes,
        0xC00, lSzEffect_LoadSECtlCB, slot);
}

#endif
static void *work_for_slot(s32 group,s32 slot) {
#ifdef DOTR_DCO_SHARED_WINDOW
    if (group == 1) return dotr_campaign_work;
    if ((u32)slot >= DOTR_FIXED_EFFECT_SLOTS) return NULL;
    return dotr_slot_work + slot * DOTR_EFFECT_DCO_WORK_BYTES;
#else
    return group==1 ? dotr_campaign_work : dotr_slot_work+(u32)slot*0x8000;
#endif
}
_Alignas(16) DotrEffectState dotrEffectState;
#ifndef DOTR_DCO_STOCK_PILOT
static DotrEffectEntry loaded_play;
/* Retail copies only on a group/card change. A new model pointer alone
 * does not swap the executing image; failed selection preserves the old key. */
static DotrEffectEntry select_play(s32 group,s32 card,const void *image,int model) {
    if (loaded_play && dotrEffectState.loaded_group==group && dotrEffectState.loaded_card==card)
        return loaded_play;
    DotrEffectEntry play=dotr_effect_for_image(group,card,image,model);
    if (play) {
        dotrEffectState.loaded_group=group;
        dotrEffectState.loaded_card=card;
        loaded_play=play;
    }
    return play;
}
#endif
#define effectState dotrEffectState
/* The original link map named several views of the same bytes. Do not
 * allocate a second table for a per-function packed view on Dreamcast. */
#define EE_STATE_DECL(declaration)
#define MODULES_AS(T) ((T *)(void *)&dotrEffectState)
#define EFFECT_FILE_WORD(p) ((s32)(p))
#define SLOTS_AS(T) ((T *)(void *)dotrEffectState.slots)
#define STATE_AS(T) (*(T *)(void *)&dotrEffectState)
#define DISPATCH_AS(T) ((T *)(void *)effectKindTable)
#else
extern s8 effectState; /* original: gSzEffect_el */
#define EE_STATE_DECL(declaration) declaration
#define MODULES_AS(T) effectState_2
#define EFFECT_FILE_WORD(p) (p)
#define SLOTS_AS(T) D_0031BC50
#define STATE_AS(T) effectState_2
#define DISPATCH_AS(T) effectKindTable_2
#endif

/* Clears the effect slots and sets the default black-out, fog and light values for duels, battles and monsters. */
void SzEffect_Init(void) {
#ifndef DOTR_DREAMCAST
    s32 i;
    s32 *values;
    s32 *count;
    Table_001F3700 *table;

    table = effectKindTable;
    i = 0;
    do {
        values = table->values;
        count = &table->count;
        table->count = 0;
        while (*values++ != 0) {
            (*count)++;
        }
        i++;
        table++;
    } while (i < 3);
#endif
    RhMem_FillMemory((s8 *)&effectState, 0, 0x354);
    SzEffect_Clear();
    SzEffect_SetBlackOutForMonster(0x80);
    SzEffect_SetBlackOutForDuel(0x80);
    SzEffect_SetBlackOutForBattle(0x80);
}

typedef struct Entry_001F3790 {
    u64 state : 3;
    u64 unused : 29;
    s32 handle;
} Entry_001F3790;

typedef struct Slot_001F3790 {
    u64 state : 3;
    u64 rest : 61;
    u8 pad[0x10];
} Slot_001F3790;

typedef struct State_001F3790 {
    Entry_001F3790 entries[32];
    Slot_001F3790 slots[24];
    s32 group;
    s32 entry;
    s32 count;
    s32 pending;
} State_001F3790;

/* Clears the 24 effect slots and the loaded effect modules. */
void SzEffect_Clear(void) {
    EE_STATE_DECL(extern State_001F3790 effectState_2;)
    EE_STATE_DECL(extern Slot_001F3790 D_0031BC50[];)
    State_001F3790 *state;
    Entry_001F3790 *entry;
    Slot_001F3790 *slot;
    s32 i;

    state = &STATE_AS(State_001F3790);
    slot = SLOTS_AS(Slot_001F3790);
    entry = STATE_AS(State_001F3790).entries;
    for (i = 0; i < 24; i++, slot++) {
        slot->state = 0;
#ifdef DOTR_DCO_STOCK_PILOT
        /* Clear never delivers user completion. The executable/work is
         * still owned if an entry, draw, or callback is unwinding. */
        dotr_pilot_close(i, 0);
#endif
    }
    for (i = 0; (s64)i < 32; i++, entry++) {
#ifdef DOTR_DREAMCAST
        if (reads[i].request) reads[i].discarded=1;
#endif
        entry->state = 0;
        if (entry->handle != 0) {
            SzMem_Free(entry->handle);
            entry->handle = 0;
        }
    }
    state->count = 0;
    state->pending = 0;
    state->group = -1;
    state->entry = -1;
#if defined(DOTR_DREAMCAST) && !defined(DOTR_DCO_STOCK_PILOT)
    loaded_play=NULL;
#endif
}

typedef struct Entry_001F3870 {
    u64 state : 3;
    u64 source : 3;
    u64 target : 10;
    u64 reserved : 48;
} Entry_001F3870;

/* Frees the effect modules no running effect uses. */
void SzEffect_TrimModule(void) {
    EE_STATE_DECL(extern Entry_001F3870 effectState_2[];)
    Entry_001F3870 *entry;
    s32 i;

    entry = MODULES_AS(Entry_001F3870);
    for (i = 0; (s64)i < 32; i++, entry++) {
        if (entry->state == 2 && SzEffect_IsUse2(entry->source, entry->target) == 0) {
            entry->state = 3;
        }
    }
}

typedef struct {
    u8 state : 3;
    u8 kind : 3;
    u16 card : 10;
    u16 pad;
    s32 resource;
} Entry_001F3910;

#ifdef DOTR_DCO_SHARED_WINDOW
static void package_ready(void *request, s32 ok);

/* A cue can outlive an evicted package. Hold the same slot across the
 * asynchronous load and chain SECTL only when the cue is not resident. */
static s32 prepare_member(Entry_001F3910 *entry, unsigned slot) {
    unsigned kind = entry->kind, card = entry->card;
    int status = dotr_shared_effect_can_start(kind, card);
    void *request;
    if (status == -EAGAIN) {
        dotr_effect_range_t range;
        if (dotr_shared_effect_range(kind, card, &range) < 0) return 0;
        request = dotr_file_queue_named_range(range.path, range.file_bytes, range.offset,
                                              range.bytes, 0x800, package_ready, slot);
    } else if (status < 0) {
        return 0;
    } else if (kind || entry->resource) {
        entry->state = 2;
        return (s32)entry;
    } else {
        request = queue_sectl(card, slot);
    }
    if (!request) return 0;
    reads[slot].request = request;
    reads[slot].discarded = 0;
    entry->state = 1;
    return (s32)entry;
}
#endif

/* Loads the effect module for effect `card` of `kind` (0 common, 1 battle overlay, 2 monster overlay); returns
   where it sits, or 0. */
s32 SzEffect_LoadModule(s32 kind, s32 card, s32 mode, void *unused) {
    EE_STATE_DECL(extern Entry_001F3910 effectState_2[];)
    extern u8 bCachePos;
    extern char D_002CFBB0[];
    extern char D_002CFBC6[];
    extern void lSzEffect_LoadOverlayCB();
#ifndef DOTR_DREAMCAST
    extern s32 func_0019B648();
#endif
    extern s32 SzFile_ReadRequestParam();
    Entry_001F3910 *entries = MODULES_AS(Entry_001F3910);
    s32 count;
    s32 candidate;
    Entry_001F3910 *scan;
    Entry_001F3910 *entry;
    s32 index;
    s32 i;
    s64 destination;
    s8 letter;
    char path[128];

#ifdef DOTR_DCO_STOCK_PILOT
    if (!dotr_pilot_has_member(kind, card)) return 0;
#endif
    scan = MODULES_AS(Entry_001F3910);
    for (i = 0; i < 32L; i++, scan++) {
        if (scan->kind == kind && scan->card == card) {
#ifdef DOTR_DCO_SHARED_WINDOW
            if (!mode && (scan->state == 2 || scan->state == 3))
                return prepare_member(scan, i);
#endif
            if (scan->state == 2) {
                return (s32)scan;
            }
            if (scan->state == 3) {
                scan->state = 2;
                return (s32)scan;
            }
#ifdef DOTR_DCO_STOCK_PILOT
            if (scan->state == 1) return (s32)scan;
#endif
        }
    }

    entry = entries;
    for (index = 0; index < 32L; index++, entry++) {
#ifdef DOTR_DREAMCAST
        if (reads[index].request) continue;
#endif
        if (entry->state == 0) {
            break;
        }
    }
    if (index >= 32L) {
        count = 0;
        candidate = bCachePos + count;
        for (; count < 32L; candidate++, count++) {
            s32 slot = candidate % 32L;
            entry = &entries[slot];
            if (entry->state == 3) {
                index = slot;
                break;
            }
        }
        bCachePos = (bCachePos + 1) % 32L;
    }
    if (index < 32L) {
#ifdef DOTR_DCO_STOCK_PILOT
        if (mode != 0) return 0;
        /* Cue data stays separately owned. B/M have no common card cue. */
        if (entry->resource) SzMem_Free(entry->resource);
        entry->resource = 0;
        entry->kind = kind;
        entry->card = card;
#ifdef DOTR_DCO_SHARED_WINDOW
        entry->state = 0;
        return prepare_member(entry, index);
#else
        entry->state = 1;
#ifdef DOTR_SECTL_AFS
        reads[index].discarded = 0;
        reads[index].request = queue_sectl(card, index);
        if (!reads[index].request) {
            entry->state = 0;
            return 0;
        }
#else
        extern u8 D_002CFBCF[];
        func_0019B648(path, (const char *)D_002CFBCF, SzFile_GetEnv((s32)D_002CFBC6));
        reads[index].discarded = 0;
        reads[index].request = (void *)SzFile_ReadRequestParam(
            0xC00, 0, (s32)path, 0, 0x800, card << 11, 0x800,
            (s32)lSzEffect_LoadSECtlCB, index);
        if (!reads[index].request) entry->state = 3;
#endif
#endif
#else
#ifdef DOTR_DREAMCAST
        destination = (s32)module_blocks[index];
#else
        destination = (s64)(s32)(0x01EE0000 + (s64)index * 0x8000);
#endif
        letter = '?';
        if (entry->resource != 0) {
            SzMem_Free(entry->resource);
            entry->resource = 0;
        }
        switch (kind) {
        case 0: letter = 'C'; break;
        case 1: letter = 'B'; break;
        case 2: letter = 'M'; break;
        }
        if (mode != 0) {
            return 0;
        }
        if (card < 0 || card >= 0x356) {
            return 0;
        }
        func_0019B648(path, D_002CFBB0, SzFile_GetEnv((s32)D_002CFBC6), letter);
        if ((u32)kind < 3) {
            s32 offset = card << 15;
            if ((u32)(kind - 1) < 2) {
                s32 file = SzDuel_Xax2New(card);
                if (file >= 0x2AB) {
                    return 0;
                }
                offset = file << 15;
            }
#ifdef DOTR_DREAMCAST
            reads[index].discarded=0;
            reads[index].request=(void *)SzFile_ReadRequestParam(0x800,0,(s32)path,(s32)destination,0x8000,
                                              offset,0x8000,(s32)lSzEffect_LoadOverlayCB,index);
            if (!reads[index].request) {
#else
            if (SzFile_ReadRequestParam(0x800, 0, EFFECT_FILE_WORD(path), EFFECT_FILE_WORD(destination), 0x8000,
                             offset, 0x8000, EFFECT_FILE_WORD(lSzEffect_LoadOverlayCB), index) == 0) {
#endif
                return 0;
            }
            entry->kind = kind;
            entry->card = card;
            entry->state = 1;
        } else {
            return 0;
        }
#endif
        return (s32)entry;
    }
    return 0;
}

typedef struct Obj_001F3CB0 {
    u8 pad00[8];
    s32 value : 31;
    u32 flag : 1;
    u8 pad0C[3];
    u8 pad0F : 7;
    s8 hi : 1;
    u8 pad10[4];
    s32 f14;
    u8 pad18[4];
    s32 f1C;
} Obj_001F3CB0;

typedef struct Entry_001F3CB0 {
    u8 state : 3;
    u8 sub : 3;
    u16 big : 10;
    s16 h2;
    u8 pad4[4];
} Entry_001F3CB0;

/* An effect module has loaded (`ok`): relocates it and loads its sound-effect table. */
#ifndef DOTR_DCO_STOCK_PILOT
void lSzEffect_LoadOverlayCB(void *request, s32 ok) {
    extern s32 func_0019C100();
    extern s32 SzFile_ReadRequestParam();
#ifdef DOTR_DREAMCAST
    extern char D_002CFBC6[];
#else
    extern u8 D_002CFBC6[];
#endif
    extern u8 D_002CFBCB[];
    extern u8 D_002CFBCF[];
    EE_STATE_DECL(extern Entry_001F3CB0 effectState_2[];)
    Obj_001F3CB0 *obj;
    Entry_001F3CB0 *entry;
    u8 sp50[0x80];
    s32 size;

    obj = request;
#ifdef DOTR_DREAMCAST
    if ((u32)obj->f1C>=32 || reads[obj->f1C].request!=request) return;
    reads[obj->f1C].request=NULL;
    if (reads[obj->f1C].discarded) return; /* module_blocks is not heap memory */
#endif
    entry = &MODULES_AS(Entry_001F3CB0)[obj->f1C];
    if (ok != 0) {
#ifdef DOTR_DREAMCAST
        if ((void *)obj->f14 != module_blocks[obj->f1C] ||
            !dotr_effect_for_image(entry->sub,entry->big,(void *)obj->f14,0)) {
#else
        if (func_0019C100(obj->f14, D_002CFBCB, 3) != 0) {
#endif
            if (obj->hi != 0) {
                SzMem_Free(obj->f14);
            }
            ok = 0;
        }
        if (entry->state != 1) {
            ok = 0;
        }
    }
    if (ok == 0) {
        entry->state = 0;
        return;
    }
    entry->h2 = (s16)obj->value;
    if (entry->sub == 0) {
#if defined(DOTR_DREAMCAST) && defined(DOTR_SECTL_AFS)
        reads[obj->f1C].request = queue_sectl(entry->big, obj->f1C);
        if (!reads[obj->f1C].request)
            entry->state = 0;
#else
        size = entry->big << 11;
#ifdef DOTR_DREAMCAST
        func_0019B648((char *)sp50, (const char *)D_002CFBCF, SzFile_GetEnv((s32)D_002CFBC6));
#else
        func_0019B648(sp50, D_002CFBCF, (s32)SzFile_GetEnv((s32)D_002CFBC6));
#endif
        request = (void *)SzFile_ReadRequestParam(0xC00, 0, EFFECT_FILE_WORD(sp50), 0, 0x800, size, 0x800, EFFECT_FILE_WORD(lSzEffect_LoadSECtlCB),
                                     (s64)obj->f1C);
#ifdef DOTR_DREAMCAST
        reads[obj->f1C].request=request;
#endif
        if (request == NULL) {
            entry->state = 3;
        }
#endif
    } else {
        entry->state = 3;
    }
}
#endif

typedef struct Entry_001F3E40 {
    u64 state : 3;
    u64 unused : 29;
    s32 value;
} Entry_001F3E40;

typedef struct Input_001F3E40 {
#if defined(DOTR_DREAMCAST) && defined(DOTR_SECTL_AFS)
    u8 pad00[0x0C];
    u32 offset, length;
#else
    u8 pad00[0x14];
#endif
    s32 value;
    u8 pad18[4];
    s32 index;
} Input_001F3E40;

#ifdef DOTR_DCO_SHARED_WINDOW
static void package_ready(void *request, s32 ok) {
    const Input_001F3E40 *input = request;
    unsigned slot = input->index;
    if (slot >= 32 || reads[slot].request != request) return;
    reads[slot].request = NULL;
    Entry_001F3910 *entry = &MODULES_AS(Entry_001F3910)[slot];
    if (ok) {
        if (!reads[slot].discarded)
            ok = !dotr_shared_effect_publish(entry->kind, entry->card,
                (const void *)input->value, input->offset & 0x7fffffffu,
                input->length & 0x7fffffffu);
        SzMem_Free(input->value);
    }
    if (reads[slot].discarded) return;
    if (ok && (entry->kind || entry->resource)) {
        entry->state = 2;
        return;
    }
    if (ok && (reads[slot].request = queue_sectl(entry->card, slot))) return;
    if (entry->resource) SzMem_Free(entry->resource);
    entry->resource = 0;
    entry->state = 0;
}
#endif

/* An effect's sound-effect table has loaded (`ok`). */
void lSzEffect_LoadSECtlCB(void *request, s32 ok) {
    EE_STATE_DECL(extern Entry_001F3E40 effectState_2[];)
    Input_001F3E40 *input = request;
#ifdef DOTR_DREAMCAST
    if ((u32)input->index>=32 || reads[input->index].request!=request) return;
    reads[input->index].request=NULL;
    if (reads[input->index].discarded) {
        /* Successful allocated reads transfer ownership to the callback;
         * lSzFile_TermRequest frees failed allocations itself. */
        if (ok && input->value) SzMem_Free(input->value);
        return;
    }
#endif
    Entry_001F3E40 *entry = &MODULES_AS(Entry_001F3E40)[input->index];

#if defined(DOTR_DREAMCAST) && defined(DOTR_SECTL_AFS)
    /* This is the original cue-record key, not a DCo@ member number.
       SzFile frees failed requests; only a successful read transfers a buffer. */
    const Entry_001F3910 *key = &MODULES_AS(Entry_001F3910)[input->index];
    if (!ok || key->kind != 0 || entry->state != 1 ||
        !dotr_sectl_verify(key->card, (const void *)input->value, input->offset & 0x7fffffffu,
                     input->length & 0x7fffffffu)) {
        if (ok && input->value) SzMem_Free(input->value);
        entry->value = 0;
        entry->state = 0;
        return;
    }
#endif
    if (entry->state == 1) {
        entry->state = 3;
    }
    if (ok != 0) {
        entry->value = input->value;
    }
}

typedef struct {
    u8 unused : 3;
    u8 kind : 3;
} Flags_001F3EA0;

typedef struct {
    u16 unused : 6;
    u16 id : 10;
} Id_001F3EA0;

/* The loaded module record for effect `card` of `kind`, or NULL. */
u8 *SzEffect_GetModuleInfo(s32 kind, s32 card) {
    EE_STATE_DECL(extern u8 effectState_2[];)
    u8 *entry;
    s32 i;

    entry = MODULES_AS(u8);
    i = 0;
    while ((s64)i < 32) {
#ifdef DOTR_DCO_STOCK_PILOT
        if ((entry[0] & 7) != 0)
#endif
        if ((kind < 0 || ((Flags_001F3EA0 *)entry)->kind == kind) &&
            (card < 0 || ((Id_001F3EA0 *)entry)->id == card)) {
            return entry;
        }
        i++;
        entry += 8;
    }
    return NULL;
}

typedef struct Entry_001F3F20 {
    u64 kind : 3;
    u64 time : 13;
    u64 source : 3;
    u64 target : 10;
    u64 rest : 35;
    u8 pad[0x10];
} Entry_001F3F20;

typedef struct Link_001F3F20 {
    u64 status : 3;
    u64 from : 3;
    u64 to : 10;
    u64 extra : 48;
} Link_001F3F20;

typedef struct Cue_001F3F20 {
    u16 end : 4;
    u16 time : 12;
    u16 id;
} Cue_001F3F20;

/* The link between two effect slots, or NULL. */
static inline Link_001F3F20 *find_001F3F20(s32 source, s32 target) {
    EE_STATE_DECL(extern Link_001F3F20 effectState_2[];)
    Link_001F3F20 *slot;
    s32 i;

    slot = MODULES_AS(Link_001F3F20);
    for (i = 0; (s64)i < 32; i++, slot++) {
#ifdef DOTR_DCO_STOCK_PILOT
        if (slot->status == 0) continue;
#endif
        if ((source < 0 || slot->from == source) && (target < 0 || slot->to == target)) {
            return slot;
        }
    }
    return NULL;
}

/* Plays the sound effects the running effects ask for at this frame. */
void SzEffect_ReqSE(void) {
    EE_STATE_DECL(extern Entry_001F3F20 D_0031BC50[];)
#ifndef DOTR_DREAMCAST
    extern s32 SzGame_GetFrameSpeed();
#endif
    Entry_001F3F20 *entry;
    s32 i;
    s32 j;
    s32 start;
    s32 now;
    Link_001F3F20 *slot;
    s32 delta;
    Cue_001F3F20 *cue;

    entry = SLOTS_AS(Entry_001F3F20);
    for (i = 0; i < 24; i++, entry++) {
        if (entry->source != 0) {
            continue;
        }
        if (entry->kind != 1) {
            continue;
        }
        slot = find_001F3F20(entry->source, entry->target);
        if (slot == NULL || slot->status != 2) {
            continue;
        }
        cue = *(Cue_001F3F20 **)((u8 *)slot + 4);
        if (cue == NULL) {
            continue;
        }
        delta = SzGame_GetFrameSpeed();
        now = (u16)entry->time;
        start = (u16)(now - delta);
        for (j = 0; j < 64; j++) {
            if (cue[j].end == 0xF) {
                break;
            }
            if (cue[j].time >= start && cue[j].time < now) {
                SzSound_PlaySE(1, cue[j].id);
            }
        }
    }
}

typedef struct Entry_001F40D0 {
    u64 kind : 3;
    u64 time : 13;
    u64 source : 3;
    u64 target : 10;
    s64 noLoad : 1;
    s64 reload : 1;
    s64 started : 1;
    u16 model;
    u16 motion;
    u8 pad08[8];
    s32 result;
    u8 pad14[4];
} Entry_001F40D0;

typedef struct Link_001F40D0 {
    u64 status : 3;
    u64 from : 3;
    u64 to : 10;
    u64 extra : 48;
} Link_001F40D0;

typedef struct State_001F40D0 {
    Link_001F40D0 links[32];
    Entry_001F40D0 entries[24];
    s32 group;
    s32 entry;
} State_001F40D0;

typedef s32 (*Play_001F40D0)(void *, s32);

typedef struct Table_001F40D0 {
    Play_001F40D0 *plays;
    s32 unused;
    s32 count;
} Table_001F40D0;

/* The link between two effect slots, or NULL. */
static inline Link_001F40D0 *find_001F40D0(s32 source, s32 target) {
    EE_STATE_DECL(extern State_001F40D0 effectState_2;)
    Link_001F40D0 *link;
    s32 i;

    link = STATE_AS(State_001F40D0).links;
    for (i = 0; i < 32L; i++, link++) {
        if ((source < 0 || link->from == source) && (target < 0 || link->to == target)) {
            return link;
        }
    }
    return NULL;
}

/* Restarts a model's animation (looping or not). */
static inline void restart_001F40D0(s32 model, s32 loop) {
    SzModel_SetAnimSpeed(model, 0.0f);
    if (loop >= 0) {
        SzModel_SetAnimIntrReverse(model);
    } else {
        SzModel_SetAnimIntrParam(model, 0, 0x10);
    }
    SzModel_SetAnimSpeed(model, 1.0f);
}

#ifdef DOTR_DCO_STOCK_PILOT
enum effect_capture_route { CAPTURE_CAMPAIGN, CAPTURE_PRACTICE, CAPTURE_MAP };

struct practice_capture_plan {
    u32 drawable;
    u32 defeat, breakup;
    unsigned family;
};

static unsigned capture_selector(const Entry_001F40D0 *entry) {
    return ((unsigned)entry->source << 16) | (unsigned)entry->target;
}

#ifdef DOTR_DREAMCAST_BATTLE_POOL
unsigned dotr_battle_packet_needs(int *large) {
    EE_STATE_DECL(extern Entry_001F40D0 D_0031BC50[];)
    const Entry_001F40D0 *entry = SLOTS_AS(Entry_001F40D0);
    if (large) *large = 0;
    for (unsigned i = 0; i < 24; ++i) {
        if (entry[i].kind != 1 || entry[i].source > 1) continue;
        const unsigned mask = dotr_battle_pool_mask(capture_selector(&entry[i]));
        if (mask) {
            if (large) *large = 1;
            return mask; /* Only one pool owner passes preflight. */
        }
        /* Some C effects borrow opaque packet space without pool media.
         * Keep looking for a pool owner even after finding one of these. */
        if (!large || entry[i].source != 0) continue;
        switch (entry[i].target) {
            case 20: case 34:
#if defined(DOTR_DREAMCAST_PRACTICE_C612) || defined(DOTR_DREAMCAST_PRACTICE_C500)
            case 612: case 500:
#ifdef DOTR_DREAMCAST_PRACTICE_C523
            case 523:
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_HOMING
            case 509: case 547:
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_SEALS
            case 518: case 533:
#endif
#endif
                *large = 1;
                break;
        }
    }
    return 0;
}

unsigned dotr_battle_pool_needed(void) {
    return dotr_battle_packet_needs(NULL);
}
#endif

static unsigned practice_capture_family(unsigned card) {
#if defined(DOTR_DCO_SHARED_WINDOW) && defined(DOTR_DREAMCAST_PRACTICE_CLASH)
    if (card == DOTR_EFFECT_GRAVITY) return card;
#endif
#ifdef DOTR_DREAMCAST_BATTLE_POOL
    if (card == 20 || card == 34 || dotr_battle_pool_mask(card)) return card;
#endif
    switch (card) {
#ifdef DOTR_DREAMCAST_PRACTICE_FIELD_GLOW
        case 501: case 502: return card;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_HOMING
        case 509: case 547: return card;
#ifdef DOTR_DREAMCAST_PRACTICE_SEALS
        case 518: case 533: return card;
#endif
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_AFTERIMAGES
        case 538: case 615: return card;
#endif
#if defined(DOTR_DREAMCAST_PRACTICE_C557) && defined(DOTR_DREAMCAST_PRACTICE_FLAMES)
        case 503: case 545: return card;
#ifdef DOTR_DREAMCAST_PRACTICE_C523
        case 523: return card;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_AFTERIMAGES
        case 540: return card;
#endif
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_MARKERS
        case DOTR_EFFECT_M000: return card;
        case 606: case 607: case 608: return card;
#endif
        case 604:
        case 605: return 604;
#ifdef DOTR_DREAMCAST_PRACTICE_C601
        case 601: return 601;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C603
#ifdef DOTR_DREAMCAST_PRACTICE_C523
        case 603: return 523;
#else
        case 603: return 603;
#endif
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C513
        case 513: return 513;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_BOARDS
        case 531: case 532: return card;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C514
        case 514: return 514;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C500
        case 500: return 500;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C557
        case 557: return 557;
#endif
#if defined(DOTR_DREAMCAST_PRACTICE_C611) && defined(DOTR_DREAMCAST_PRACTICE_FIELD_GLOW)
        case 611: return 611;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C612
        case 612: return 612;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C613
        case 613: return 613;
#endif
        default: return 0;
    }
}

static int check_capture_slot(const Entry_001F40D0 *entry, unsigned slot,
                              enum effect_capture_route route) {
    if (entry->kind != 1 && entry->kind != 2)
        return 0;
#if defined(DOTR_DCO_SHARED_WINDOW) && defined(DOTR_DREAMCAST_BATTLE_POOL)
    if (route == CAPTURE_PRACTICE && entry->source == 1 &&
        dotr_battle_pool_mask(capture_selector(entry)))
        return dotr_shared_matches(slot, 1, entry->target) ? 0 : -ESTALE;
#endif
#if defined(DOTR_DCO_SHARED_WINDOW) && defined(DOTR_DREAMCAST_PRACTICE_MARKERS)
    if (route == CAPTURE_PRACTICE && entry->source == 2 && entry->target == 0)
        return dotr_shared_matches(slot, 2, 0) ? 0 : -ESTALE;
#endif
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
    if (route == CAPTURE_MAP) {
        if (entry->source != 0 || entry->target < 402 || entry->target > 404)
            return -ENOTSUP;
        return dotr_pilot_matches(slot, entry->target) ? 0 : -ESTALE;
    }
#endif
    const int supported = route == CAPTURE_CAMPAIGN
        ? (entry->target == 400 || entry->target == 401)
        : practice_capture_family(entry->target) != 0;
    if (entry->source != 0 || !supported)
        return -ENOTSUP;
    return dotr_pilot_matches(slot, entry->target) ? 0 : -ESTALE;
}

static int check_effect_capture(enum effect_capture_route route, struct practice_capture_plan *plan) {
    EE_STATE_DECL(extern Entry_001F40D0 D_0031BC50[];)
    if (SzGame_GetMode(1) != (route == CAPTURE_PRACTICE ? 1 : 11))
        return -ENOTSUP;
    const Entry_001F40D0 *entry = SLOTS_AS(Entry_001F40D0);
    unsigned family = 0, members = 0, drawable = 0, motes = 0, breakups = 0;
    for (unsigned i = 0; i < 24; ++i) {
        const int status = check_capture_slot(&entry[i], i, route);
        if (status)
            return status;
        if (route != CAPTURE_PRACTICE || (entry[i].kind != 1 && entry[i].kind != 2))
            continue;
        /* Each family owns its ordering and palette. Crush combines its
         * own matches into one checked packet span, including key-zero
         * ordering across slots. A different member still ends the batch. */
        const unsigned member = practice_capture_family(capture_selector(&entry[i]));
        if (family && member != family)
            return -ENOTSUP;
        family = member;
        if (family == 523 && (entry[i].target == 603 ? ++breakups > 1 : ++motes > 22))
            return -ENOTSUP;
        /* Ta_SetGravityEffect can reserve one move per unit on both sides.
         * These slots advance through the same pass, but emit no packets. */
        const unsigned draw_limit = family == DOTR_EFFECT_GRAVITY ? 22u :
                                    (family == 612 || family == 500 || family == 523) ? 24u :
                                    family == 513 ? 2u : 1u;
        if (++members > (family == 604 ? 24u : draw_limit))
            return -ENOTSUP;
        if (entry[i].kind == 1) {
            if (++drawable > draw_limit)
                return -ENOTSUP;
            if (plan) {
                plan->drawable |= 1u << i;
                if (entry[i].target == 603)
                    plan->breakup |= 1u << i;
                if (entry[i].target == 605)
                    plan->defeat |= 1u << i;
            }
        }
    }
    if (plan)
        plan->family = family;
    return 0;
}

int dotr_campaign_effects_check(void) {
    return check_effect_capture(CAPTURE_CAMPAIGN, NULL);
}

static int draw_effect_group(s32 group, const dotr_campaign_effect_capture_t *capture,
                             enum effect_capture_route route) {
    int capture_status = 0;
    struct practice_capture_plan practice = {0};
#else
/* Runs and draws the effects of draw group `group`. */
void SzEffect_Draw(s32 group) {
#endif
    EE_STATE_DECL(extern State_001F40D0 effectState_2;)
    EE_STATE_DECL(extern Entry_001F40D0 D_0031BC50[];)
    EE_STATE_DECL(extern Table_001F40D0 effectKindTable_2[];)
    extern void iFlushCache(s32);
#ifndef DOTR_DREAMCAST
    extern s32 SzModel_GetAnim(s32);
    extern s32 SzModel_GetAnimParam(s32, s32);
    extern s32 SzModel_GetAnimDir(s32);
    extern void SzView_ReqCamera(s32, s32, s32, u16, s32, void *);
#endif
    Entry_001F40D0 *entry;
    Link_001F40D0 *link;
    Link_001F40D0 *links;
    State_001F40D0 *state;
    s32 i;
    s32 flags;
    void *data;
    s32 source;
    s32 target;
    s32 result;
    s32 phase;
    s32 model;
    s32 current;
    s32 loop;
    s32 kind;
    s32 length;
    s32 go;
    s32 hi;
    s32 lo;
    void *addr;
    long base;
    f32 frame;
    f32 start;

    links = STATE_AS(State_001F40D0).links;
    entry = SLOTS_AS(Entry_001F40D0);
#ifdef DOTR_DCO_SHARED_WINDOW
    dotr_shared_effect_draw_scope(1);
#endif
#ifdef DOTR_DCO_STOCK_PILOT
    dotr_pilot_service_closes();
    if (capture && route == CAPTURE_PRACTICE &&
        (capture_status = check_effect_capture(route, &practice)) != 0) {
#ifdef DOTR_DCO_SHARED_WINDOW
        dotr_shared_effect_draw_scope(0);
#endif
        return capture_status;
    }
#endif
    SzGame_GetMode(1);
    RhGeom_PushMatrix(0);
    for (i = 0, base = SLOT_WORK_ADDR; i < 24; i++, entry++, base += 0x8000) {
#ifdef DOTR_DCO_STOCK_PILOT
        if (capture_status)
            break;
        if (capture && (capture_status = check_capture_slot(entry, i, route)) != 0)
            break;
#endif
        if (group >= 0 && entry->source != group) {
            continue;
        }
        flags = -1;
        addr = (void *)CAMPAIGN_WORK_ADDR;
        data = NULL;
        if (entry->kind != 1) {
            continue;
        }
        if (entry->noLoad) {
            flags = -2;
        }
        if (entry->reload) {
            flags = -3;
        }
#ifdef DOTR_DCO_STOCK_PILOT
        if (dotr_pilot_is_closing(i)) continue;
        const unsigned card = capture_selector(entry);
        const int record = capture && card != DOTR_EFFECT_GRAVITY;
        if (capture) {
            if (route == CAPTURE_PRACTICE) {
                const u32 bit = 1u << i;
                const unsigned selected = practice.defeat & bit ? 605u :
                    practice.breakup & bit ? 603u : practice.family;
                /* A close/invoke callback must not let a new body bypass
                 * the full-set admission and the selected frame batch. */
                if (!(practice.drawable & bit) || card != selected) {
                    capture_status = -ENOTSUP;
                    break;
                }
            }
            if (record) {
                capture_status = capture->before(capture->context, i, card);
                if (capture_status)
                    break;
            }
        }
        SzEffect_SetTarget(entry->model);
        SzEffect_SetFrom(entry->motion);
        int32_t play_result;
        if (capture && route == CAPTURE_CAMPAIGN && (card == 400 || card == 401))
            flags = dotr_opening_draw_code(flags, dotr_campaign_visual_ticks);
        int status = dotr_pilot_invoke(i, flags, &play_result);
        if (capture) {
            if (record)
                capture_status = capture->after(capture->context, i, card, status);
            if (status) {
                capture_status = status;
                break;
            }
        }
        if (status) dotr_pilot_fault(entry->source, entry->target, status);
        if (dotr_pilot_is_closing(i)) continue;
        entry->result = result = play_result;
#else
        switch (group) {
        case 1:
            data = (void *)SzModel_GetOverlayB(SzDuel_GetUnitModelID(entry->motion >> 8, entry->motion & 0xFF));
            break;
        case 2:
            data = (void *)SzModel_GetOverlayM(SzDuel_GetUnitModelID(entry->motion >> 8, entry->motion & 0xFF));
            break;
        }
#ifdef DOTR_DREAMCAST
        int from_model = data != NULL;
#endif
        if (data == NULL) {
            link = find_001F40D0(entry->source, entry->target);
            if (link == NULL || link->status != 2) {
                continue;
            }
#ifdef DOTR_DREAMCAST
            data = module_blocks[link - links];
#else
            data = (void *)(0x1EE0000 + (long)(link - links) * 0x8000);
#endif
        }
        state = &STATE_AS(State_001F40D0);
        target = entry->target;
        source = entry->source;
#ifdef DOTR_DREAMCAST
        DotrEffectEntry play = select_play(source,target,data,from_model);
        if (!play) continue;
#else
        if (state->group != source || state->entry != target) {
            RhMem_CopyMemory16((void *)OVERLAY_ADDR, data, 0x800);
            iFlushCache(0);
            mwOverlayInit(OVERLAY_ADDR, *(s32 *)(OVERLAY_ADDR + 0x1C) - OVERLAY_ADDR);
            state->group = source;
            state->entry = target;
        }
#endif
        SzEffect_SetTarget(entry->model);
        SzEffect_SetFrom(entry->motion);
#ifdef DOTR_DREAMCAST
        entry->result = result = play(work_for_slot(source,i),flags);
#else
        if (entry->source != 1) {
            addr = (void *)base;
        }
        entry->result = result = DISPATCH_AS(Table_001F40D0)[entry->source].plays[entry->target](addr, flags);
#endif
#endif
        entry->time++;
        if (entry->source == 1) {
            lo = entry->model;
            hi = lo >> 8;
            lo &= 0xFF;
            phase = SzEffect_GetPlayMotion(0);
            model = SzDuel_GetUnitModelID(hi, lo);
            current = SzModel_GetAnim(model);
            loop = SzModel_GetAnimParam(model, 1);
            kind = SzModel_GetAnimDir(model);
            frame = SzModel_GetAnimFrame(model);
            if (result == 1) {
                if (phase == 6) {
                    result = 6;
                } else {
                    result = 0;
                }
            }
            if (result == 3 || result == 4 || result == 8) {
                if (!entry->started) {
                    if (phase == current) {
                        start = SzModel_GetAnimFrame(model);
                    } else {
                        start = 0.0f;
                    }
                    length = SzModel_GetAnimFrameMax(model, phase) - (s32)start;
                    SzView_FreeRequest(0, 1);
                    if (length < 30) {
                        length = 30;
                    }
                    SzView_ReqCamera(0, 2, 0, length, 800, NULL);
                    SzView_ReqCamera(0, 2, 1, length, 0, NULL);
                    SzView_ReqCamera(0, 2, 6, length, model, NULL);
                    entry->started = 1;
                }
                if (result == 4) {
                    result = 0;
                }
            }
            if (phase == 4 && result == 5) {
                SzModel_SetStoneFlag(model, 1);
            }
            if (result == 2 || result == 3 || result == 5 || result == 6) {
                if (current == 3 || current == 4 || current == 6) {
                    if (phase == 6) {
                        SzModel_SetMotionDelay(model, 0);
                    }
                    if (result == 6 && kind == 1 && !(frame < 11.0f)) {
                        go = 0;
                        if (frame >= 16.0f) {
                            go = 1;
                        } else if ((s32)(3.0f * (func_0019A5C8() / 2147483648.0f)) != 0) {
                            go = 1;
                        }
                        if (go) {
                            SzModel_SetAnimFrame(model, frame - 2.0f);
                        }
                    }
                } else {
                    SzModel_SetAnimSpeed(model, 1.0f);
                    if (loop >= 0) {
                        SzModel_SetAnimIntrReverse(model);
                    } else {
                        if (phase == 3) {
                            phase = 4;
                        }
                        SzModel_SetAnimIntr(model, phase);
                    }
                    SzModel_SetAnimSpeed(model, 1.0f);
                }
            } else if (result == 7) {
                if (current == 3 || current == 4) {
                    restart_001F40D0(model, loop);
                }
            } else if (result == 0) {
                if (phase == 3 && current == 4 && !(frame < 16.0f)) {
                    restart_001F40D0(model, loop);
                }
            } else if (result == 8) {
                if (phase == 3 && current == 4) {
                    restart_001F40D0(model, loop);
                }
                SzEffect_Destroy(i);
            }
        } else if (flags == -2) {
            if (result == 8) {
                entry->kind = 2;
            }
        } else if (result == 8) {
            SzEffect_Destroy(i);
        }
    }
    RhGeom_PopMatrix();
#ifdef DOTR_DCO_STOCK_PILOT
    dotr_pilot_service_closes();
#ifdef DOTR_DCO_SHARED_WINDOW
    dotr_shared_effect_draw_scope(0);
#endif
    return capture_status;
#endif
}

#ifdef DOTR_DCO_STOCK_PILOT
/* The old draw caller does not participate in native capture. */
void SzEffect_Draw(s32 group) {
    (void)draw_effect_group(group, NULL, CAPTURE_CAMPAIGN);
}

static int capture_effect_group(enum effect_capture_route route,
                                const dotr_campaign_effect_capture_t *capture) {
    static int drawing;
    if (!capture || !capture->before || !capture->after)
        return -EINVAL;
    if (drawing)
        return -EBUSY;
    const int status = check_effect_capture(route, NULL);
    if (status)
        return status;
    drawing = 1;
    /* Practice preflight admits a single homogeneous family, including
     * the independent group-2 camera marker. Recheck each slot in-loop. */
    const int result = draw_effect_group(route == CAPTURE_PRACTICE ? -1 : 0, capture, route);
    drawing = 0;
    return result;
}

#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
int dotr_map_effects_draw(const dotr_campaign_effect_capture_t *capture) {
    return capture_effect_group(CAPTURE_MAP, capture);
}
#endif

int dotr_campaign_effects_draw(const dotr_campaign_effect_capture_t *capture) {
    return capture_effect_group(CAPTURE_CAMPAIGN, capture);
}

#ifdef DOTR_DREAMCAST_PRACTICE_CLASH
int dotr_practice_effects_draw(const dotr_campaign_effect_capture_t *capture) {
    return capture_effect_group(CAPTURE_PRACTICE, capture);
}
#endif
#endif

/* Starts effect `card` of `kind` from unit `from` on unit `target` (no callback). */
s32 SzEffect_Entry(s32 kind, s32 card, s32 mode, s32 from, s32 target) {
    return SzEffect_EntryCallback(kind, card, mode, from, target, 0, 0);
}

typedef struct Slot_001F4900 {
    u16 state : 3;
    u16 counter : 13;
    u16 group : 3;
    u16 entry : 10;
    s16 flagA : 1;
    s16 flagB : 1;
    s16 flagC : 1;
    s16 arg3;
    s16 arg4;
    s32 arg5;
    s32 arg6;
    s32 timer;
    s32 arg2;
} Slot_001F4900;

typedef struct Cache_001F4900 {
    u8 data[0x340];
    s32 group;
    s32 entry;
} Cache_001F4900;

typedef struct Dispatch_001F4900 {
    s32 (**handlers)(void *, s32);
    s32 unused;
    s32 count;
} Dispatch_001F4900;

EE_STATE_DECL(extern s32 effectRelated1;)
EE_STATE_DECL(extern Dispatch_001F4900 effectKindTable_2[];) /* original: gSzEffect_aEffFuncTbl */
EE_STATE_DECL(extern s32 D_00292FF8[];)

#ifdef DOTR_DCO_STOCK_PILOT
static void pilot_trim_cue(unsigned group, unsigned card) {
    if (SzEffect_IsUse2(group, card)) return;
    Entry_001F3910 *cue = (void *)SzEffect_GetModuleInfo(group, card);
    if (cue && cue->state == 2) cue->state = 3;
}
#endif

/* Starts effect `card` of `kind` (0..2) from unit `from` on unit `target` (units as (side << 8) | unit), calling
   `callback` with `callbackArg` when it ends. Returns its slot, or -1. */
s32 SzEffect_EntryCallback(s32 kind, s32 card, s32 mode, s32 from, s32 target, s32 callback, s32 callbackArg) {
    EE_STATE_DECL(extern Cache_001F4900 effectState_2;)
    EE_STATE_DECL(extern Slot_001F4900 D_0031BC50[];)
    Slot_001F4900 *slot;
    void *source;
    u8 *buffer;
    s32 index;
    void *destination;
    s32 result;
    extern s32 SzEffect_LoadModule();

    buffer = (u8 *)&STATE_AS(Cache_001F4900);
    slot = SLOTS_AS(Slot_001F4900);
    source = 0;
    if (kind < 0 || kind >= 3) {
        return -1;
    }
#ifdef DOTR_DCO_STOCK_PILOT
    if (!dotr_effect_valid_selector(kind, card)) return -1;
    if (!dotr_pilot_has_member(kind, card)) dotr_pilot_fault(kind, card, -ENOTSUP);
#ifdef DOTR_DCO_SHARED_WINDOW
    if ((kind == 1 && SzEffect_IsUse2(1, -1)) ||
        dotr_shared_effect_can_start(kind, card) < 0)
        return -1;
    Entry_001F3910 *cue = (void *)SzEffect_LoadModule(kind, card, 1, NULL);
#else
    Entry_001F3910 *cue = (void *)SzEffect_LoadModule(kind, card, 0, NULL);
#endif
    if (!cue || cue->state == 1) return -1;
    for (index = 0; index < 24; ++index, ++slot) {
        if (slot->state || dotr_pilot_is_owned(index)) continue;
#ifdef DOTR_DCO_SHARED_WINDOW
        int status = dotr_shared_begin(index, kind, card, work_for_slot(kind,index));
#else
        int status = dotr_pilot_begin(index, card, work_for_slot(kind,index));
#endif
        if (status == -EBUSY || status == -EAGAIN || status == -ENOMEM) return -1;
        if (status) dotr_pilot_fault(kind, card, status);
        SzEffect_SetTarget(from);
        SzEffect_SetFrom(target);
        RhGeom_PushMatrix(0);
        int32_t play_result;
        status = dotr_pilot_invoke(index, mode, &play_result);
        RhGeom_PopMatrix();
        if (status) dotr_pilot_fault(kind, card, status);
        if (dotr_pilot_is_closing(index)) {
            dotr_pilot_service_closes();
            return -1;
        }
        *slot = (Slot_001F4900){.state = 1, .group = kind, .entry = card,
            .arg2 = mode, .arg3 = from, .arg4 = target,
            .arg5 = callback, .arg6 = callbackArg};
        status = dotr_pilot_publish(index, (void (*)(int))(uintptr_t)callback,
                                    callbackArg, pilot_trim_cue);
        if (status) dotr_pilot_fault(kind, card, status);
        if (play_result == 8) {
            SzEffect_Destroy(index);
            return -1;
        }
        return index;
    }
    return -1;
#else
#ifdef DOTR_DREAMCAST
    if (!dotr_effect_valid_selector(kind,card)) {
#else
    if (card < 0 || card >= D_00292FF8[kind * 3]) {
#endif
        return -1;
    }
    if (kind == 1 && SzEffect_IsUse2(1, -1) != 0) {
        return -1;
    }
    switch (kind) {
    case 1:
        source = (void *)SzModel_GetOverlayB(SzDuel_GetUnitModelID(target >> 8, target & 0xFF));
        break;
    case 2:
        source = (void *)SzModel_GetOverlayM(SzDuel_GetUnitModelID(target >> 8, target & 0xFF));
        break;
    }
#ifdef DOTR_DREAMCAST
    int from_model = source != NULL;
#endif
    if (source == 0) {
#ifdef DOTR_DREAMCAST
        s32 allocation = SzEffect_LoadModule(kind, card, 1, NULL);
#else
        s32 allocation = SzEffect_LoadModule(kind, card, 1);
#endif
        if (allocation == 0) {
            return -1;
        }
#ifdef DOTR_DREAMCAST
        source = module_blocks[((u8 *)allocation-buffer)/8];
#else
        source = (void *)(((s64)(((u8 *)allocation - buffer) >> 3) << 15) + 0x01EE0000);
#endif
    }
    index = 0;
    do {
        destination = (void *)CAMPAIGN_WORK_ADDR;
        if (slot->state == 0) {
            Cache_001F4900 *cache = &STATE_AS(Cache_001F4900);
#ifdef DOTR_DREAMCAST
            DotrEffectEntry play = select_play(kind,card,source,from_model);
            if (!play) return -1;
#else
            if (effectRelated1 != kind || cache->entry != card) {
                RhMem_CopyMemory16((void *)OVERLAY_ADDR, (void *)source, 0x800);
                iFlushCache(0);
                mwOverlayInit(OVERLAY_ADDR, *(s32 *)(OVERLAY_ADDR + 0x1C) + 0xFE200000);
                cache->group = kind;
                cache->entry = card;
            }
#endif
            SzEffect_SetTarget(from);
            SzEffect_SetFrom(target);
            RhGeom_PushMatrix(0);
#ifdef DOTR_DREAMCAST
            result = play(work_for_slot(kind,index),mode);
#else
            if (kind != 1) {
                destination = (void *)(((s64)index << 15) + 0x01E10000);
            }
            result = DISPATCH_AS(Dispatch_001F4900)[kind].handlers[card](destination, mode);
#endif
            RhGeom_PopMatrix();
            slot->state = 1;
            slot->group = kind;
            slot->entry = card;
            slot->arg2 = mode;
            slot->arg3 = from;
            slot->arg4 = target;
            slot->flagA = 0;
            slot->flagB = 0;
            slot->flagC = 0;
            slot->counter = 0;
            slot->timer = 0;
            slot->arg5 = callback;
            slot->arg6 = callbackArg;
            if (result == 8) {
                SzEffect_Destroy(index);
                index = -1;
            }
            return index;
        }
        index++;
        slot++;
    } while (index < 24);
    return -1;
#endif
}

typedef struct {
    u64 state : 3;
    u64 source : 3;
    u64 target : 10;
    u64 reserved : 48;
} Entry_001F4CB0;

typedef struct {
    u8 state : 3;
    u8 : 5;
    u8 unk1;
    u16 kind : 3;
    u16 value : 10;
    u16 : 3;
    u16 unk4;
    u16 unk6;
    void (*callback)(s32);
    s32 arg;
    s32 unk10;
    s32 unk14;
} Slot_001F4CB0;

typedef struct {
    Entry_001F4CB0 entries[32];
    Slot_001F4CB0 slots[24];
} Data_001F4CB0;

/* The link between two effect slots, or NULL. */
static inline void *find_001F4CB0(s32 source, s32 target) {
    EE_STATE_DECL(extern Data_001F4CB0 effectState_2;)
    Entry_001F4CB0 *entry;
    s32 i;

    entry = STATE_AS(Data_001F4CB0).entries;
    for (i = 0; (s64)i < 32; i++, entry++) {
        if ((source < 0 || entry->source == source) && (target < 0 || entry->target == target)) {
            return entry;
        }
    }
    return NULL;
}

/* Stops effect slot `slot` at once. */
s32 SzEffect_Destroy(s32 effectSlot) {
    EE_STATE_DECL(extern Data_001F4CB0 effectState_2;)
#ifdef DOTR_DCO_STOCK_PILOT
    if (!dotr_pilot_is_owned(effectSlot) || dotr_pilot_is_closing(effectSlot))
        return 0;
    Slot_001F4CB0 *slot = &STATE_AS(Data_001F4CB0).slots[effectSlot];
    slot->state = 0;
    slot->callback = NULL;
    dotr_pilot_close(effectSlot, 1);
    return 1;
#else
    Slot_001F4CB0 *slot = &STATE_AS(Data_001F4CB0).slots[effectSlot];
    Entry_001F4CB0 *entry;

    if (effectSlot < 0 || effectSlot >= 24) {
        return 0;
    }
    if (slot->kind == 1 || slot->kind == 2) {
        SzEffect_ClearRefID2(slot->unk6, slot->kind);
        SzEffect_ClearRefID2(slot->unk4, slot->kind);
    }
    slot->state = 0;
    if (slot->callback != NULL) {
        slot->callback(slot->arg);
    }
    entry = find_001F4CB0(slot->kind, slot->value);
    if (entry == NULL) {
        return 1;
    }
    if (entry->state == 2 && SzEffect_IsUse2(entry->source, entry->target) == 0) {
        entry->state = 3;
    }
    return 1;
#endif
}

typedef struct Entry_001F4E50 {
    u8 pad0[2];
    u16 category : 3;
    u16 kind : 10;
    u16 reserved : 3;
    u8 pad4[0x14];
} Entry_001F4E50;

EE_STATE_DECL(extern struct Entry_001F5240 D_0031BC50[];)

/* Stops every effect of `kind` and `card` (-1 for any). Returns whether any was running. */
s32 SzEffect_Destroy2(s32 kind, s32 card) {
    Entry_001F4E50 *entry;
    s32 result;
    s32 slot;

    entry = (Entry_001F4E50 *)SLOTS_AS(Entry_001F4E50);
    result = 0;
    slot = 0;
    do {
#ifdef DOTR_DCO_STOCK_PILOT
        if (SzEffect_IsUse(slot))
#endif
        if ((kind < 0 || entry->category == kind) &&
            (card < 0 || entry->kind == card)) {
            result |= SzEffect_Destroy(slot);
        }
        slot += 1;
        entry++;
    } while (slot < 0x18);
    return result;
}

typedef struct Entry_001F4F10 {
    u8 state : 3;
    u8 unused0 : 5;
    u8 pad1[2];
    s8 unused3 : 5;
    s8 flag : 1;
    s8 unused4 : 2;
    u8 pad4[0x14];
} Entry_001F4F10;

/* Pauses (`on`) or resumes effect slot `slot`. */
s32 SzEffect_Sleep(s32 slot, s32 on) {
    EE_STATE_DECL(extern u8 effectState_2[];)
    Entry_001F4F10 *entry;
    s32 state;

    if ((slot < 0) || (slot >= 0x18)) {
        return 0;
    }
    entry = (Entry_001F4F10 *)(MODULES_AS(u8) + slot * 0x18 + 0x100);
    state = entry->state;
    if (state == 0) {
        return 0;
    }
    if (on != 0) {
        if (state != 1) {
            return 0;
        }
    } else {
        if (state != 2) {
            return 0;
        }
        entry->state = 1;
    }
    entry->flag = on;
    return 1;
}

typedef struct Entry_001F4FD0 {
    u16 unk0;
    u16 category : 3;
    u16 group : 10;
    u16 unused : 3;
    u8 unk4[0x14];
} Entry_001F4FD0;

/* Pauses (`on`) or resumes every effect of `kind` and `card` (-1 for any). */
s32 SzEffect_Sleep2(s32 kind, s32 card, s32 on) {
    Entry_001F4FD0 *entry;
    s32 result;
    s32 slot;

    entry = (Entry_001F4FD0 *)SLOTS_AS(Entry_001F4FD0);
    result = 0;
    slot = 0;
    do {
        if (kind < 0 || entry->category == kind) {
            if (card < 0 || entry->group == card) {
                result |= SzEffect_Sleep(slot, on);
            }
        }
        slot += 1;
        entry++;
    } while (slot < 0x18);
    return result;
}

typedef struct {
    u8 state : 3;
    u8 : 5;
    u8 unknown1;
    u16 category : 3;
    u16 variant : 10;
    u16 : 3;
    u8 unknown4[20];
} Entry_001F5090;

typedef struct {
    s8 : 6;
    s8 selected : 1;
    s8 : 1;
} Flags_001F5090;

/* Whether effect slot `index` is running. */
static inline s32 act_001F5090(s32 index) {
    EE_STATE_DECL(extern u8 effectState_2[];)
    Entry_001F5090 *entry = (Entry_001F5090 *)(MODULES_AS(u8) + 0x100 + index * 0x18);

    if (index < 0 || index >= 24) {
        return 0;
    }
    if (entry->state == 2) {
        return SzEffect_Destroy(index);
    } else if (entry->state != 1) {
        return 0;
    } else {
        ((Flags_001F5090 *)((u8 *)entry + 3))->selected = 1;
        return 1;
    }
}

/* Lets every effect of `kind` and `card` (-1 for any) end by itself. */
s32 SzEffect_Erase2(s32 kind, s32 card) {
    Entry_001F5090 *entry;
    s32 result;
    s32 index;

    entry = (Entry_001F5090 *)SLOTS_AS(Entry_001F5090);
    result = 0;
    index = 0;
    do {
        if (kind < 0 || entry->category == kind) {
            if (card < 0 || entry->variant == card) {
                result |= act_001F5090(index);
            }
        }
        index++;
        entry++;
    } while (index < 24);
    return result;
}

typedef struct Entry_001F51D0 {
    u8 flags;
    u8 pad[0x17];
} Entry_001F51D0;

typedef struct State_001F51D0 {
    u8 pad[0x100];
    Entry_001F51D0 entries[0x18];
} State_001F51D0;

/* Whether effect slot `slot` is running (1) or ending (2). */
s32 SzEffect_IsUse(s32 slot) {
    EE_STATE_DECL(extern State_001F51D0 effectState_2;)
    Entry_001F51D0 *entry;
    s32 state;
    s32 result;

    if ((slot < 0) || (slot >= 0x18)) {
        return 0;
    }
    entry = &STATE_AS(State_001F51D0).entries[slot];
    result = 0;
    state = entry->flags & 7;
    if (state == 1) {
        result |= 1;
    }
    if (state == 2) {
        result |= 2;
    }
    return result;
}

typedef struct Entry_001F5240 {
    u8 state : 3;
    u8 : 5;
    u8 unk1;
    u16 kind : 3;
    u16 value : 10;
    u16 : 3;
    u8 padding[0x14];
} Entry_001F5240;

EE_STATE_DECL(extern Entry_001F5240 D_0031BC50[];)

/* Whether any effect of `kind` and `card` (-1 for any) is running or ending. */
s32 SzEffect_IsUse2(s32 kind, s32 card) {
    Entry_001F5240 *entry;
    s32 result;
    s32 i;
    s32 state;

    entry = SLOTS_AS(Entry_001F5240);
    result = 0;
    i = 0;
    do {
        if (kind < 0 || entry->kind == kind) {
            if (card < 0 || entry->value == card) {
                state = entry->state;
                if (state == 1) {
                    result |= 1;
                }
                if (state == 2) {
                    result |= 2;
                }
            }
        }
        i++;
        entry++;
    } while (i < 0x18);
    return result;
}

typedef struct {
    u8 unk00[0x10];
    s32 unk10;
    s32 unk14;
} Entry_001F52D0;

typedef struct {
    u8 unk00[0x100];
    Entry_001F52D0 entries[0x18];
} Data_001F52D0;

EE_STATE_DECL(extern Data_001F52D0 effectState_2;) /* original: gSzEffect_el */

/* Effect slot `slot`'s status word, or -1. */
s32 SzEffect_GetStatus(s32 slot) {
    if ((slot < 0) || (slot >= 0x18)) {
        return -1;
    }
    return STATE_AS(Data_001F52D0).entries[slot].unk10;
}

typedef struct Bits_001F5320 {
    u16 state : 3;
    u16 value : 13;
} Bits_001F5320;

/* How many frames effect slot `slot` has run, or -1. */
s32 SzEffect_GetCount(s32 slot) {
    Entry_001F52D0 *entry;

    if ((slot < 0) || (slot >= 0x18)) {
        return -1;
    }
    entry = &STATE_AS(Data_001F52D0).entries[slot];
    return ((Bits_001F5320 *)entry)->value;
}

/* Sets the unit the running effect script targets. */
void SzEffect_SetTarget(s32 unit) {
    effectTarget = unit;
}

/* The target unit of effect slot `slot`. */
#ifdef DOTR_DREAMCAST
s32 SzEffect_GetTarget(void) {
#else
s32 SzEffect_GetTarget(u8 slot) {
#endif
    return effectTarget;
}

/* Sets the unit the running effect script starts from. */
void SzEffect_SetFrom(s32 unit) {
    effectSource = unit;
}

/* The starting unit of effect slot `slot`. */
#ifdef DOTR_DREAMCAST
s32 SzEffect_GetFrom(void) {
#else
s32 SzEffect_GetFrom(u8 slot) {
#endif
    return effectSource;
}

/* The position an effect uses for one of its units. */
void SzEffect_GetPos(s32 what, void *out) {
    SzEffect_GetPos2(what, effectTarget, out);
}

/* The position of unit `unit` ((side << 8) | unit) for an effect into `out`: its card (`what` 0), its model's
   centre (1), or the battle model (2). */
s32 SzEffect_GetPos2(s32 what, s32 unit, void *out) {
    s32 hi;
    s32 lo;
    f32 *vec;

    vec = (f32 *)out;
    hi = unit >> 8;
    lo = unit & 0xFF;
    vec[2] = 0.0f;
    vec[1] = 0.0f;
    vec[0] = 0.0f;
    vec[3] = 1.0f;
    if (hi < 0 || hi >= 3 || lo < 0 || lo >= 0xB) {
        return 0;
    }
    unit = SzDuel_GetUnitModelID(hi, lo);
    if (unit < 0) {
        return 0;
    }
    switch (what) {
    case 0:
        return SzDuel_GetCardPos(hi, lo, vec);
    case 1:
        return SzModel_GetCenter(unit, vec);
    case 2:
        return SzModel_GetPos(8, vec);
    }
    return 0;
}

/* How many references unit `unit`'s model has. */
s32 SzEffect_GetRefNum2(s32 unit) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 hi;
    s32 lo;

    hi = unit >> 8;
    lo = unit & 0xFF;
    if (hi < 0 || hi >= 3 || lo < 0 || lo >= 0xB) {
        return -1;
    }
    unit = SzDuel_GetUnitModelID(hi, lo);
    if (unit < 0) {
        return -1;
    }
    return SzModel_GetRefNum(unit);
}

typedef struct {
    u8 unk000[0x340];
    s32 unk340;
} State_001F5560;

/* Sets reference `ref` of unit `unit`'s model to `id`. */
s32 SzEffect_SetRefID2(s32 unit, s32 ref, s32 id) {
    extern s32 SzModel_SetRefID(s32, s32, s32);
    State_001F5560 *state = (State_001F5560 *)&STATE_AS(Data_001F52D0);
    s32 hi;
    s32 lo;

    hi = unit >> 8;
    lo = unit & 0xFF;
    if (hi < 0 || hi >= 3 || lo < 0 || lo >= 0xB) {
        return -1;
    }
    unit = SzDuel_GetUnitModelID(hi, lo);
    if (unit < 0) {
        return -1;
    }
    if (ref >= 0) {
        ref = ((state->unk340 << 8) & 0x7F00) | (ref & 0xFF);
    }
    return SzModel_SetRefID(unit, ref, id);
}

/* Initialize the output vector before looking up the effect unit and reference. */
#ifdef DOTR_DREAMCAST
s32 SzEffect_GetRef2(s32 unit, s32 ref, void *out) {
#else
s32 SzEffect_GetRef2(s32 unit, s32 ref, s32 out) {
#endif
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 hi = unit >> 8;
    s32 lo = unit & 0xFF;
    f32 *vec = (f32 *)out;

    vec[2] = 0.0f;
    vec[1] = 0.0f;
    vec[0] = 0.0f;
    vec[3] = 1.0f;
    if (hi < 0 || hi >= 3 || lo < 0 || lo >= 0xB) {
        return 0;
    }
    unit = SzDuel_GetUnitModelID(hi, lo);
    if (unit < 0) {
        return 0;
    }
    return SzModel_GetRef(unit, ref, out);
}

/* Clears reference id `id` of unit `unit`'s model. */
s32 SzEffect_ClearRefID2(s32 unit, s32 id) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 hi;
    s32 lo;
    s32 i;
    s32 value;

    hi = unit >> 8;
    lo = unit & 0xFF;
    if (hi < 0 || hi >= 3 || lo < 0 || lo >= 0xB) {
        return 0;
    }
    unit = SzDuel_GetUnitModelID(hi, lo);
    if (unit < 0) {
        return 0;
    }
    for (i = 0; i < 8; i++) {
        value = SzModel_InqRefID(unit, i);
        if (value >= 0 && value < 8 && ((value & 0x7F00) >> 8) == id) {
            SzModel_SetRefID_RefNo(unit, -1, i);
        }
    }
    return 1;
}

/* Sets the effects' deepest draw-order level. */
void SzEffect_SetMaxOT(s32 level) {
    SzEffect_SetMaxOT2(effectSource, level);
}

/* Sets the deepest draw-order level of unit `unit`'s model. */
s32 SzEffect_SetMaxOT2(s32 unit, s32 level) {
    s32 SzDuel_GetUnitModelID(s32, s32);
#ifndef DOTR_DREAMCAST
    s32 SzModel_SetMaxOT(s32, s32);
#endif
    s32 row;
    s32 column;

    row = unit >> 8;
    column = unit & 0xFF;
    if (row < 0 || row >= 3 || column < 0 || column >= 0xB) {
        return 0;
    }
    unit = SzDuel_GetUnitModelID(row, column);
    if (unit < 0) {
        return 0;
    }
    return SzModel_SetMaxOT(unit, level);
}

/* An effect target's bounding radius. */
#ifdef DOTR_DREAMCAST
/* Retail tail-jumps to the model-radius query, passing its float back to
 * the overlay. A void wrapper drops that result on the native ABI. */
f32 SzEffect_GetRadius(void) {
    return SzEffect_GetRadius2(effectTarget);
}
#else
void SzEffect_GetRadius(void) {
    SzEffect_GetRadius2(effectTarget);
}
#endif

/* The bounding radius of unit `unit`'s model. */
f32 SzEffect_GetRadius2(s32 unit) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 hi;
    s32 lo;

    hi = unit >> 8;
    lo = unit & 0xFF;
    if (hi < 0 || hi >= 3 || lo < 0 || lo >= 0xB) {
        return 0.0f;
    }
    unit = SzDuel_GetUnitModelID(hi, lo);
    if (unit < 0) {
        return 0.0f;
    }
    return SzModel_GetRadius(unit);
}

/* The camera distance used to show unit `unit`'s monster. */
s32 SzEffect_GetCamDist2(s32 unit) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
#ifndef DOTR_DREAMCAST
    extern s32 SzModel_GetModelNo(s32);
#endif
    s32 hi;
    s32 lo;

    hi = unit >> 8;
    lo = unit & 0xFF;
    if (hi < 0 || hi >= 3 || lo < 0 || lo >= 0xB) {
        return -1;
    }
    unit = SzDuel_GetUnitModelID(hi, lo);
    if (unit < 0) {
        return -1;
    }
    return SzDuel_GetCamDist(SzDuel_Xax2New(SzModel_GetModelNo(unit)));
}

/* Marks unit `unit` ((side << 8) | unit) busy or not. */
s32 SzEffect_SetBusyFlag2(s32 unit, s32 on) {
    s32 slot;
    s32 side;

    side = unit >> 8;
    slot = unit & 0xFF;
    if ((side < 0) || (side >= 3) ||
        (slot < 0) || (slot >= 0xB)) {
        return 0;
    }
    return SzDuel_SetBusyFlag(side, slot, on);
}

/* Marks unit `unit`'s card busy or not. */
s32 SzEffect_SetCardBusyFlag2(s32 unit, s32 on) {
    s32 column;
    s32 row;

    row = unit >> 8;
    column = unit & 0xFF;
    if (row < 0 || row >= 3 || column < 0 || column >= 11) {
        return 0;
    }
    return SzDuel_SetCardBusyFlag(row, column, on);
}

/* Marks unit `unit`'s card colour busy or not. */
s32 SzEffect_SetCardColBusyFlag2(s32 unit, s32 on) {
    s32 row;
    s32 column;

    row = unit >> 8;
    column = unit & 0xFF;
    if (row < 0 || row >= 3 || column < 0 || column >= 11) {
        return 0;
    }
    return SzDuel_SetCardColBusyFlag(row, column, on);
}

/* Marks unit `unit`'s model busy or not. */
s32 SzEffect_SetModelBusyFlag2(s32 unit, s32 on) {
    s32 column;
    s32 row;

    row = unit >> 8;
    column = unit & 0xFF;
    if (row < 0 || row >= 3 || column < 0 || column >= 11) {
        return 0;
    }
    return SzDuel_SetModelBusyFlag(row, column, on);
}

/* Whether unit `unit`'s card is idle. */
s32 SzEffect_IsCardStandby2(s32 unit) {
    s32 info;

    info = SzDuel_GetUnit(unit >> 8, unit & 0xFF);
    if (info == 0) {
        return 0;
    }
    return (*(s32 *)((u8 *)info + 4) != 0) ? 1 : 0;
}

/* A card request record for unit `unit`'s card. */
s32 SzEffect_GetCardRequest2(s32 unit) {
    s32 *request;

    request = (s32 *)SzDuel_GetUnit(unit >> 8, unit & 0xFF);
    if (request == 0) {
        return 0;
    }
    return request[1];
}

/* Sets unit `unit`'s card position offset. */
#ifdef DOTR_DREAMCAST
s32 SzEffect_SetCardPos2(s32 unit, const void *pos) {
#else
s32 SzEffect_SetCardPos2(s32 unit, s32 pos) {
#endif
    s32 slot;
    s32 side;

    side = unit >> 8;
    slot = unit & 0xFF;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return 0;
    }
    return SzDuel_SetCardPos(side, slot, pos);
}

typedef struct Vec4_001F5BD0 {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} Vec4_001F5BD0;

/* Unit `unit`'s card position offset into `out`. */
s32 SzEffect_GetCardPos2(s32 unit, void *outVec) {
    s32 index;
    s32 group;
    Vec4_001F5BD0 *out = outVec;

    group = unit >> 8;
    index = unit & 0xFF;
    out->z = 0.0f;
    out->y = 0.0f;
    out->x = 0.0f;
    out->w = 1.0f;
    if (group < 0 || group >= 3 || index < 0 || index >= 11) {
        return 0;
    }
    return SzDuel_GetCardPos(group, index, out);
}

/* Sets unit `unit`'s card rotation. */
s32 SzEffect_SetCardRot2(s32 unit, s32 rot) {
    s32 column;
    s32 row;

    row = unit >> 8;
    column = unit & 0xFF;
    if ((row < 0) || (row >= 3) || (column < 0) || (column >= 11)) {
        return 0;
    }
    return SzDuel_SetCardRot(row, column, rot);
}

/* Unit `unit`'s card rotation into `out`. */
s32 SzEffect_GetCardRot2(s32 unit, void *outVec) {
    s32 row = unit >> 8;
    s32 column = unit & 0xFF;
    s32 *out = outVec;

    out[3] = 0;
    out[2] = 0;
    out[1] = 0;
    out[0] = 0;
    if (row < 0 || row >= 3 || column < 0 || column >= 11) {
        return 0;
    }
    return SzDuel_GetCardRot(row, column, outVec);
}

/* Sets unit `unit`'s card scale. */
s32 SzEffect_SetCardScale2(s32 unit, s32 scale) {
    s32 slot;
    s32 side;

    side = unit >> 8;
    slot = unit & 0xFF;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return 0;
    }
    return SzDuel_SetCardScale(side, slot, scale);
}

typedef struct {
    f32 x, y, z, w;
} Vec4_001F5D70;

/* Unit `unit`'s card scale into `out`. */
s32 SzEffect_GetCardScale2(s32 unit, void *outVec) {
    Vec4_001F5D70 *out = (Vec4_001F5D70 *)outVec;
    s32 a = unit >> 8;
    s32 b = unit & 0xFF;

    out->z = 0.0f;
    out->y = 0.0f;
    out->x = 0.0f;
    out->w = 1.0f;
    if (a < 0 || a >= 3 || b < 0 || b >= 0xB) {
        return 0;
    }
    return SzDuel_GetCardScale(a, b, out);
}

/* Sets unit `unit`'s card colour. */
s32 SzEffect_SetCardRgba2(s32 unit, s32 rgba) {
    s32 row;
    s32 column;

    row = unit >> 8;
    column = unit & 0xFF;
    if (row < 0 || row >= 3 || column < 0 || column >= 11) {
        return 0;
    }
    return SzDuel_SetCardRgba(row, column, rgba);
}

/* Unit `unit`'s card colour into `out`. */
s32 SzEffect_GetCardRgba2(s32 unit, u8 *out) {
    s32 index;
    s32 bank;

    bank = unit >> 8;
    index = unit & 0xFF;
    out[3] = 0x80;
    out[0] = 0x80;
    out[1] = 0x80;
    out[2] = 0x80;
    if (bank < 0 || bank >= 3 || index < 0 || index >= 11) {
        return 0;
    }
    return SzDuel_GetCardRgba(bank, index, out);
}

/* Whether an effect target's model is idle. */
s32 SzEffect_IsModelStandby(void) {
    return SzEffect_IsModelStandby2(effectTarget);
}

/* Whether unit `unit`'s model is idle. */
s32 SzEffect_IsModelStandby2(s32 unit) {
    s32 model;

    model = SzDuel_GetUnit(unit >> 8, unit & 0xFF);
    if (model != 0) {
        return SzModel_IsModelDisp(*((u8 *)model + 0x46));
    }
    return 0;
}

/* Sets the position of unit `id`'s model ((side << 8) | unit; `id` then holds the model slot). */
s32 SzEffect_SetModelPos2(s32 id, void *pos) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 side;
    s32 slot;

    side = id >> 8;
    slot = id & 0xFF;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return 0;
    }
    id = SzDuel_GetUnitModelID(side, slot);
    if (id < 0) {
        return 0;
    }
    return SzModel_SetPos(id, pos);
}

/* The position of unit `id`'s model ((side << 8) | unit) into `out`. */
s32 SzEffect_GetModelPos2(s32 id, void *destination) {
    f32 *out = destination;
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 side = id >> 8;
    s32 slot = id & 0xFF;

    out[2] = 0.0f;
    out[1] = 0.0f;
    out[0] = 0.0f;
    out[3] = 1.0f;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return 0;
    }
    id = SzDuel_GetUnitModelID(side, slot);
    if (id < 0) {
        return 0;
    }
    return SzModel_GetPos(id, out);
}

/* Sets the rotation of unit `id`'s model ((side << 8) | unit; `id` then holds the model slot). */
s32 SzEffect_SetModelRot2(s32 id, void *rot) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 side;
    s32 slot;

    side = id >> 8;
    slot = id & 0xFF;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return 0;
    }
    id = SzDuel_GetUnitModelID(side, slot);
    if (id < 0) {
        return 0;
    }
    return SzModel_SetRot(id, rot);
}

/* Sets the rotation centre of the effect target's model. */
void SzEffect_SetModelRotC(s32 arg0) {
    SzEffect_SetModelRotC2(effectTarget, arg0);
}

/* Sets the rotation centre of unit `id`'s model ((side << 8) | unit; `id` then holds the model slot). */
s32 SzEffect_SetModelRotC2(s32 id, s32 mode) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 side;
    s32 slot;

    side = id >> 8;
    slot = id & 0xFF;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return 0;
    }
    id = SzDuel_GetUnitModelID(side, slot);
    if (id < 0) {
        return 0;
    }
    return SzModel_SetRotC(id, (void *)mode);
}

/* The rotation of unit `id`'s model ((side << 8) | unit) into `out`. */
s32 SzEffect_GetModelRot2(s32 id, void *out) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 side = id >> 8;
    s32 slot = id & 0xFF;

    ((s32 *)out)[3] = 0;
    ((s32 *)out)[2] = 0;
    ((s32 *)out)[1] = 0;
    ((s32 *)out)[0] = 0;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return 0;
    }
    id = SzDuel_GetUnitModelID(side, slot);
    if (id < 0) {
        return 0;
    }
    return SzModel_GetRot(id, out);
}

/* The rotation centre of the effect target's model. */
void SzEffect_GetModelRotC(s32 arg0) {
    SzEffect_GetModelRotC2(effectTarget, arg0);
}

/* The rotation centre of unit `id`'s model ((side << 8) | unit) into `out`. */
s32 SzEffect_GetModelRotC2(s32 id, s32 out) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 side = id >> 8;
    s32 slot = id & 0xFF;

    ((s32 *)out)[3] = 0;
    ((s32 *)out)[2] = 0;
    ((s32 *)out)[1] = 0;
    ((s32 *)out)[0] = 0;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return 0;
    }
    id = SzDuel_GetUnitModelID(side, slot);
    if (id < 0) {
        return 0;
    }
    return SzModel_GetRotC(id, (void *)out);
}

/* Sets the scale of unit `id`'s model ((side << 8) | unit; `id` then holds the model slot). */
s32 SzEffect_SetModelScale2(s32 id, void *scale) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 side;
    s32 slot;

    side = id >> 8;
    slot = id & 0xFF;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return 0;
    }
    id = SzDuel_GetUnitModelID(side, slot);
    if (id < 0) {
        return 0;
    }
    return SzModel_SetScale(id, scale);
}

/* The scale of unit `id`'s model ((side << 8) | unit) into `out`. */
s32 SzEffect_GetModelScale2(s32 id, f32 *out) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 side = id >> 8;
    s32 slot = id & 0xFF;

    out[2] = 0.0f;
    out[1] = 0.0f;
    out[0] = 0.0f;
    out[3] = 1.0f;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return 0;
    }
    id = SzDuel_GetUnitModelID(side, slot);
    if (id < 0) {
        return 0;
    }
    return SzModel_GetScale(id, out);
}

#include "unit_model_color.inc"

/* Sets the colour filter of the effect target's model. */
void SzEffect_SetModelFilter(s32 arg0) {
    SzEffect_SetModelFilterX(effectTarget, -1, arg0);
}

/* Sets the colour filter of unit `id`'s model ((side << 8) | unit; `id` then holds the model slot). */
void SzEffect_SetModelFilter2(s32 id, s32 color) {
    SzEffect_SetModelFilterX(id, -1, color);
}

/* Sets the colour filter of unit `id`'s model (side in the high byte, slot in the low byte). */
s32 SzEffect_SetModelFilterX(s32 id, s32 mode, s32 value) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 side;
    s32 slot;

    side = id >> 8;
    slot = id & 0xFF;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return 0;
    }
    id = SzDuel_GetUnitModelID(side, slot);
    if (id < 0) {
        return 0;
    }
    return SzModel_SetFilter(id, mode, (void *) value);
}

/* The animation of unit `id`'s model ((side << 8) | unit). */
s32 SzEffect_GetAnim2(s32 id) {
#ifndef DOTR_DREAMCAST
    extern s32 SzModel_GetAnim(s32);
#endif
    s32 side;
    s32 slot;

    side = id >> 8;
    slot = id & 0xFF;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return -1;
    }
    id = SzDuel_GetUnitModelID(side, slot);
    if (id < 0) {
        return -1;
    }
    return SzModel_GetAnim(id);
}

/* Sets the animation (blending in) of unit `id`'s model ((side << 8) | unit). */
s32 SzEffect_SetAnimIntr2(s32 id, s32 value) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 side;
    s32 slot;

    side = id >> 8;
    slot = id & 0xFF;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return 0;
    }
    id = SzDuel_GetUnitModelID(side, slot);
    if (id < 0) {
        return 0;
    }
    return SzModel_SetAnimIntr(id, value);
}

/* Sets the animation direction of unit `id`'s model ((side << 8) | unit). */
s32 SzEffect_SetAnimDir2(s32 id, s64 value) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 side;
    s32 slot;

    side = id >> 8;
    slot = id & 0xFF;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return 0;
    }
    id = SzDuel_GetUnitModelID(side, slot);
    if (id < 0) {
        return 0;
    }
    return SzModel_SetAnimDir(id, value);
}

/* The animation frame of unit `id`'s model ((side << 8) | unit). */
f32 SzEffect_GetAnimFrame2(s32 id, s32 value) {
    s32 SzDuel_GetUnitModelID();
    f32 SzModel_GetAnimFrame();
    s32 side = id >> 8;
    s32 slot = id & 0xFF;

    if (side < 0 || side >= 3 || slot < 0 || slot >= 11) {
        return 0.0f;
    }
    id = SzDuel_GetUnitModelID(side, slot);
    if (id < 0) {
        return 0.0f;
    }
    return SzModel_GetAnimFrame(id);
}

/* Sets the animation frame of unit `id`'s model ((side << 8) | unit). */
s32 SzEffect_SetAnimFrame2(s32 id, f32 value) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    extern s32 SzModel_SetAnimFrame(s32, f32);
    s32 side;
    s32 slot;

    side = id >> 8;
    slot = id & 0xFF;
    if (side < 0 || side >= 3 || slot < 0 || slot >= 0xB) {
        return 0;
    }
    id = SzDuel_GetUnitModelID(side, slot);
    if (id < 0) {
        return 0;
    }
    return SzModel_SetAnimFrame(id, value);
}

/* Sets the fog colour for the monster view. */
void SzEffect_SetFogColorForMonster(s32 value) {
    SzView_SetFogColor(0, 4, value);
    SzView_SetFogColor(0, 5, value);
}

/* Sets the fog colour for the duel board. */
void SzEffect_SetFogColorForDuel(s32 value) {
    SzView_SetFogColor(0, 0, value);
    SzView_SetFogColor(0, 1, value);
    SzView_SetFogColor(0, 8, value);
}

/* Sets the fog colour for 3D battles. */
void SzEffect_SetFogColorForBattle(s32 value) {
    SzView_SetFogColor(0, 2, value);
    SzView_SetFogColor(0, 3, value);
}

/* Sets the depth fog range for the monster view. */
void SzEffect_SetFogParamZForMonster(s32 value) {
    SzView_SetFogParamZ(0, 4, value);
    SzView_SetFogParamZ(0, 5, value);
}

/* Sets the depth fog range for the duel board. */
void SzEffect_SetFogParamZForDuel(s32 value) {
    SzView_SetFogParamZ(0, 0, value);
    SzView_SetFogParamZ(0, 1, value);
    SzView_SetFogParamZ(0, 8, value);
}

/* Sets the depth fog range for 3D battles. */
void SzEffect_SetFogParamZForBattle(s32 value) {
    SzView_SetFogParamZ(0, 2, value);
    SzView_SetFogParamZ(0, 3, value);
}

/* Sets the height fog range for the monster view. */
void SzEffect_SetFogParamYForMonster(s32 value) {
    SzView_SetFogParamY(0, 4, value);
    SzView_SetFogParamY(0, 5, value);
}

/* Sets the height fog range for the duel board. */
void SzEffect_SetFogParamYForDuel(s32 value) {
    SzView_SetFogParamY(0, 0, value);
    SzView_SetFogParamY(0, 1, value);
    SzView_SetFogParamY(0, 8, value);
}

/* Sets the height fog range for 3D battles. */
void SzEffect_SetFogParamYForBattle(s32 value) {
    SzView_SetFogParamY(0, 2, value);
    SzView_SetFogParamY(0, 3, value);
}

/* Sets the directional light for the monster view. */
void SzEffect_SetStraightLightForMonster(s32 value) {
    SzView_SetStraightLight(0, 4, value);
    SzView_SetStraightLight(0, 5, value);
}

/* Sets the directional light for the duel board. */
void SzEffect_SetStraightLightForDuel(s32 value) {
    SzView_SetStraightLight(0, 0, value);
    SzView_SetStraightLight(0, 1, value);
    SzView_SetStraightLight(0, 8, value);
}

/* Sets the directional light for 3D battles. */
void SzEffect_SetStraightLightForBattle(s32 value) {
    SzView_SetStraightLight(0, 2, value);
    SzView_SetStraightLight(0, 3, value);
}

/* Sets the point light for the monster view. */
void SzEffect_SetPointLightForMonster(s32 value) {
    SzView_SetPointLight(0, 4, value);
    SzView_SetPointLight(0, 5, value);
}

/* Sets the point light for the duel board. */
void SzEffect_SetPointLightForDuel(s32 value) {
    SzView_SetPointLight(0, 0, value);
    SzView_SetPointLight(0, 1, value);
    SzView_SetPointLight(0, 8, value);
}

/* Sets the point light for 3D battles. */
void SzEffect_SetPointLightForBattle(s32 value) {
    SzView_SetPointLight(0, 2, value);
    SzView_SetPointLight(0, 3, value);
}

/* Sets the black-out level for the monster view. */
void SzEffect_SetBlackOutForMonster(s32 value) {
    MonsterBlackOutEffect = value;
}

/* Sets the black-out level for the duel board. */
void SzEffect_SetBlackOutForDuel(s32 value) {
    blackOutForDuel = value;
}

/* Sets the black-out level for 3D battles. */
void SzEffect_SetBlackOutForBattle(s32 value) {
    blackOutForBattle = (s8) value;
}

/* The black-out level for the monster view. */
u8 SzEffect_GetBlackOutForMonster(void) {
    return MonsterBlackOutEffect;
}

/* The black-out level for the duel board. */
u8 SzEffect_GetBlackOutForDuel(void) {
    return (u8)blackOutForDuel;
}

/* The black-out level for 3D battles. */
u8 SzEffect_GetBlackOutForBattle(void) {
    return blackOutForBattle;
}

/* Sets the light intensity for the monster view. */
void SzEffect_SetIntensityForMonster(s32 value) {
    SzEffect_SetIntensity(4, value);
    SzEffect_SetIntensity(5, value);
}

/* Sets the light intensity for the duel board. */
void SzEffect_SetIntensityForDuel(s32 value) {
    SzEffect_SetIntensity(0, value);
    SzEffect_SetIntensity(1, value);
    SzEffect_SetIntensity(8, value);
}

/* Sets the light intensity for 3D battles. */
void SzEffect_SetIntensityForBattle(s32 value) {
    SzEffect_SetIntensity(2, value);
    SzEffect_SetIntensity(3, value);
}

/* Sets the light intensity of model slot `index` for the current scene. */
s32 SzEffect_SetIntensity(s32 index, s32 values) {
#ifndef DOTR_DREAMCAST
    extern s32 SzModel_GetModelType(s32);
#endif
    s32 i;

    i = 0;
    do {
        if (index < 0 || index == SzModel_GetModelType(i)) {
            SzModel_SetIntensity(i, (f32 *) values);
        }
        i += 1;
    } while (i < 0x54);
}

/* Sets the overall intensity of model slot `index`. */
void SzEffect_SetIntensityOnly(s32 index, f32 fparg0) {
#ifndef DOTR_DREAMCAST
    extern s32 SzModel_GetModelType(s32);
#endif
    s32 i;

    i = 0;
    do {
        if (index < 0 || index == SzModel_GetModelType(i)) {
            SzModel_SetIntensityOnly(i, fparg0);
        }
        i++;
    } while (i < 0x54);
}

/* The side the duel result is read for. */
static inline s32 player_001F6EF0(void) {
    return effectSource;
}

/* Whether the side being watched won the 3D battle (play motion 4). */
s32 SzEffect_InqDuelResult(void) {
    if (SzEffect_GetPlayMotion((SzBattle_InqEntry(0) == player_001F6EF0()) ? 0 : 1) == 4) {
        return 1;
    }
    return 0;
}

/* Which battle animation the monster in the 3D battle plays against its opponent (SzDuel_GetPlayMotion). */
s32 SzEffect_GetPlayMotion(s32 flag) {
    s32 attackerSide;
    s32 attackerUnit;
    s32 defenderSide;
    s32 defenderUnit;
    s32 entry;
    Unit *card;
    u8 x;
    u8 y;

    entry = SzBattle_InqEntry(1);
    card = (Unit *)SzDuel_GetUnit(entry >> 8, entry & 0xFF);
    defenderSide = (s32) effectTarget >> 8;
    defenderUnit = effectTarget & 0xFF;
    attackerSide = (s32) effectSource >> 8;
    attackerUnit = effectSource & 0xFF;
    if (card == 0) {
        return -1;
    }
    if ((attackerSide < 0) || (attackerSide >= 3) || (attackerUnit < 0) || (attackerUnit >= 0xB) || (defenderSide < 0) || (defenderSide >= 3) || (defenderUnit < 0) || (defenderUnit >= 0xB)) {
        return -1;
    }
    x = card->status.fPickup ? card->toMoveCol : card->locCol;
    y = card->status.fPickup ? card->toMoveRow : card->locRow;
    return SzDuel_GetPlayMotion(attackerSide, attackerUnit, defenderSide, defenderUnit, x, y, flag);
}

#if defined(DOTR_DREAMCAST)
#include "dreamcast/model_shot.h"
#include <errno.h>

static const dotr_model_shot_sink_t *shot_sink;
static u32 shot_serial;
static int shot_error, shot_recording;

int dotr_model_shots_begin(const dotr_model_shot_sink_t *sink) {
    if (!sink || !sink->record)
        return -EINVAL;
    if (shot_sink)
        return -EBUSY;
    shot_error = 0;
    shot_sink = sink;
    return 0;
}

int dotr_model_shots_end(const dotr_model_shot_sink_t *sink) {
    if (!sink || sink != shot_sink)
        return -EINVAL;
    if (shot_recording)
        return -EBUSY;
    shot_sink = NULL;
    return shot_error;
}

static int record_model_shot(s32 slot, s32 filter, s32 word, s32 bits, s32 pre, s32 post) {
    _Static_assert(sizeof(dotr_model_shot_key_t) == 16, "model shot ABI");
    if (!shot_sink || shot_error)
        return 0;
    if (shot_recording)
        shot_error = -EBUSY;
    else if (!word || !bits || (u32)slot >= 84 ||
             ((u32)word > (u32)bits ? (u32)word - (u32)bits : (u32)bits - (u32)word) < 8)
        shot_error = -EINVAL;
    else if (pre || post || (u32)filter > 1)
        shot_error = -ENOTSUP; /* Never invoke a packet writer on a TA buffer. */
    else if (shot_serial == UINT32_MAX)
        shot_error = -EOVERFLOW;
    if (shot_error)
        return 0;

    const dotr_model_shot_key_t key = { ++shot_serial, slot, filter, 0x53484f54u };
    shot_recording = 1;
    const int status = shot_sink->record(shot_sink->context, &key);
    shot_recording = 0;
    if (status && !shot_error)
        shot_error = status < 0 ? status : -EIO;
    if (shot_error)
        return 0;
    __builtin_memcpy((void *)word, &key, 8);
    __builtin_memcpy((void *)bits, (const u8 *)&key + 8, 8);
    return 1;
}
#endif

/* Renders unit `id`'s model into a texture. */
s32 SzEffect_ModelShotTexture2(s32 id, s32 arg1, s32 arg2, s32 arg3) {
    return SzEffect_ModelShotTextureWithFunc2(id, arg1, arg2, arg3, 0, 0);
}

/* Renders the effect target's model into a texture with a draw callback. */
void SzEffect_ModelShotTextureWithFunc(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4) {
    SzEffect_ModelShotTextureWithFunc2(effectSource, arg0, arg1, arg2, arg3, arg4);
}

/* Renders unit `id`'s model into a texture with a draw callback. */
s32 SzEffect_ModelShotTextureWithFunc2(s32 id, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 hi;
    s32 lo;

    hi = id >> 8;
    lo = id & 0xFF;
    if (hi < 0 || hi >= 3 || lo < 0 || lo >= 0xB) {
        return 0;
    }
    id = SzDuel_GetUnitModelID(hi, lo);
    if (id < 0) {
        return 0;
    }
#if defined(DOTR_DREAMCAST)
    return record_model_shot(id, arg1, arg2, arg3, arg4, arg5);
#else
    SzModel_ShotTextureWithFunc(id, arg1, arg2, arg3, arg4, arg5);
    return 1;
#endif
}

#include "effect_motion_blur.inc"

/* Pauses (`on`) or resumes the duel board's models while a 3D battle plays. */
void SzEffect_SetPauseFor3DBattle(s32 on) {
    SzEffect_SetModelPauseForType(4, on);
    SzEffect_SetModelPauseForType(5, on);
    SzEffect_SetModelPauseForType(2, on);
    SzEffect_SetModelPauseForType(3, on);
    SzView_PauseRequest(-1, -1, on);
}

/* Pauses (`on`) or resumes unit `id`'s model. */
s32 SzEffect_SetModelPause2(s32 id, s64 on) {
    extern s32 SzDuel_GetUnitModelID(s32, s32);
    s32 hi;
    s32 lo;

    hi = id >> 8;
    lo = id & 0xFF;
    if (hi < 0 || hi >= 3 || lo < 0 || lo >= 0xB) {
        return 0;
    }
    id = SzDuel_GetUnitModelID(hi, lo);
    if (id < 0) {
        return 0;
    }
    return SzModel_SetPauseFlag(id, on);
}

/* Pauses (`on`) or resumes every model of kind `type`. */
s32 SzEffect_SetModelPauseForType(s32 type, s32 on) {
#ifndef DOTR_DREAMCAST
    extern s32 SzModel_GetModelType(s32);
    extern s32 SzModel_SetPauseFlag(s32, s32);
#endif
    s32 i;

    i = 0;
    do {
        if (type < 0 || type == SzModel_GetModelType(i)) {
            SzModel_SetPauseFlag(i, on);
        }
        i += 1;
    } while (i < 0x54);
}

/* Advances the turn-to-stone effect of every model being petrified. */
void SzEffect_StoneProc(void) {
    s32 stoneRatio;
    s32 stoneRatio2;
    s32 i;
    s32 var_s0_2;
    s32 var_s1;
    s32 j;
    s32 var_v0;
    s32 var_v0_2;

    i = 0;
    do {
        var_s1 = i + 0x14;
        stoneRatio = SzModel_GetStoneRatio(var_s1);
        if ((stoneRatio >= 0) && (stoneRatio < 0xFF)) {
            var_v0 = stoneRatio + 1;
            var_v0 = var_v0 < 0xFF ? var_v0 : 0xFF;
            SzModel_SetStoneRatio(var_s1, var_v0 & 0xFF);
        }
        i += 1;
    } while (i < 0xA);
    j = 0;
    do {
        var_s0_2 = j + 0x1E;
        stoneRatio2 = SzModel_GetStoneRatio(var_s0_2);
        if ((stoneRatio2 >= 0) && (stoneRatio2 < 0xFF)) {
            var_v0_2 = stoneRatio2 + 1;
            var_v0_2 = var_v0_2 < 0xFF ? var_v0_2 : 0xFF;
            SzModel_SetStoneRatio(var_s0_2, var_v0_2 & 0xFF);
        }
        j += 1;
    } while (j < 2);
}

/* Starts the camera system (the one view). */
s32 SzView_Init(void) {
    return 1;
}

#ifdef DOTR_DREAMCAST
/* The retail loops advance modules by eight bytes and active slots by 24.
 * Check the packed views used to cross between loading, dispatch and queries. */
#define CHECK_STRIDE(T, n) _Static_assert(sizeof(T) == (n), #T " stride")
CHECK_STRIDE(Entry_001F3790, 8);
CHECK_STRIDE(Entry_001F3870, 8);
CHECK_STRIDE(Entry_001F3910, 8);
CHECK_STRIDE(Entry_001F3CB0, 8);
CHECK_STRIDE(Entry_001F3E40, 8);
CHECK_STRIDE(Link_001F3F20, 8);
CHECK_STRIDE(Link_001F40D0, 8);
CHECK_STRIDE(Entry_001F4CB0, 8);
CHECK_STRIDE(Slot_001F3790, 24);
CHECK_STRIDE(Entry_001F3F20, 24);
CHECK_STRIDE(Entry_001F40D0, 24);
CHECK_STRIDE(Slot_001F4900, 24);
CHECK_STRIDE(Slot_001F4CB0, 24);
CHECK_STRIDE(Entry_001F4E50, 24);
CHECK_STRIDE(Entry_001F4F10, 24);
CHECK_STRIDE(Entry_001F4FD0, 24);
CHECK_STRIDE(Entry_001F5090, 24);
CHECK_STRIDE(Entry_001F51D0, 24);
CHECK_STRIDE(Entry_001F5240, 24);
CHECK_STRIDE(Entry_001F52D0, 24);
_Static_assert(__builtin_offsetof(Entry_001F3790, handle) == 4 &&
               __builtin_offsetof(Entry_001F3910, resource) == 4 &&
               __builtin_offsetof(Entry_001F3CB0, h2) == 2 &&
               __builtin_offsetof(Entry_001F40D0, model) == 4 &&
               __builtin_offsetof(Entry_001F40D0, motion) == 6 &&
               __builtin_offsetof(Slot_001F4900, arg5) == 8 &&
               __builtin_offsetof(Entry_001F40D0, result) == 16 &&
               __builtin_offsetof(State_001F3790, group) == 0x340,
               "effect manager cross-view offsets");
#endif
