/* The 3D model system (84 model slots; SzModel_*). */

#include "common.h"
#ifdef DOTR_DREAMCAST
#include "dreamcast/duel_unit_draw.h"
#include "dreamcast/file_disc.h"
#include "dreamcast/model_draw_inputs.h"
#include "dreamcast/campaign_opening_slots.h"
#include "dreamcast/viewer_models.h"
#include "dreamcast/model_placement.h"
#include "dreamcast/model_motion_state.h"
#include "dreamcast/model_frame.h"
#include "dreamcast/practice_model_groups.h"
#include "model_pack_dc.h"
#include "dreamcast/title_rose.h"
#include "dotr_resident_aliases.generated.h"
#include "dreamcast/title_state.h"
#ifdef DOTR_DREAMCAST_PRACTICE_ACTORS
#include "dreamcast/practice_actor_game_bridge.h"
#include "dreamcast/matrix_math.h"
#include "dreamcast/practice_mode.h"
#endif
#define __errno dotr_newlib_errno_declaration
#include <errno.h>
#undef __errno
/* The request carries one 32-bit private word, including on SH-4. */
#define MODEL_RANGE(owner,path,addr,size,offset,length,cb,arg) \
    dotr_file_queue_model((const char *)(path),owner,(void *)(addr),size,offset,length,cb,(s32)(arg))
#define MODEL_READ(owner,path,addr,size,cb,arg) MODEL_RANGE(owner,path,addr,size,0,-1,cb,arg)
#define MODEL_FREE_PTR(p) SzMem_Free((s32)(p))
#define MODEL_LOG func_00199B50
#define MODEL_COMPARE strcmp
#define MODEL_EE_DECL(...)
#else
#define MODEL_LOG scePrintf
#define MODEL_COMPARE func_0019BC90
#define MODEL_READ SzFile_ReadRequest
#define MODEL_RANGE(owner,path,addr,size,offset,length,cb,arg) \
    SzFile_ReadRequestParam(owner,0,(s32)path,addr,size,offset,length,(s32)cb,arg)
#define MODEL_ENV getenv
#define MODEL_FILE_ENV func_001FFF90_b
#define MODEL_FREE_PTR SzMem_Free
#define MODEL_EE_DECL(...) __VA_ARGS__
#define MODEL_PACK_DEST(ee_addr) (ee_addr)
#endif

#include "model_blur_layout.h"
#ifdef DOTR_DREAMCAST
#include "model_blur_pool.inc"
#include "model_trail_capture.inc"
static u32 order_hints[(0x54 + 31) / 32];
static const void *map_owner;
static unsigned map_set;
static int map_owns(int slot) {
    return map_owner && (unsigned)slot - DOTR_MAP_FIRST < 40;
}
#else
typedef struct Entry_001E7A60 {
    u8 padding[0x68];
    s32 id : 27;
    u32 flags : 5;
    u32 padding_6C;
} Entry_001E7A60;

extern Entry_001E7A60 motionBlurs[]; /* original: gSzModel_aBlur */
#endif
extern s32 motionBlurMode; /* original: gSzModel_nBlurMode */
#ifndef DOTR_DREAMCAST
extern s32 modelUsePackedFiles; /* original: gSzModel_fPacking */
extern u8 D_002CF9D0[];
extern u8 D_002CF9D5[];
#endif

/* Clears the 84 model slots, the blur and packing settings. */
s32 SzModel_Init(void) {
    MODEL_EE_DECL(extern u8 *getenv();)
    s32 i;
#ifdef DOTR_DREAMCAST
    if (map_owner || dotr_szmodel_battle_stage() >= 0)
        return 0;
#endif
#ifndef DOTR_DREAMCAST
    Entry_001E7A60 *entry;
    s32 j;
#endif

    for (i = 0; i < 0x54; i++) {
        modelSlots[i] = NULL;
    }
#ifdef DOTR_DREAMCAST
    reset_model_blurs();
    order_hints[0] = order_hints[1] = order_hints[2] = 0;
#else
    entry = motionBlurs;
    for (j = 0; j < 0x20; j++) {
        entry->id = -1;
        entry++;
    }
#endif
    motionBlurMode = 0;
#ifndef DOTR_DREAMCAST
    if (MODEL_ENV(D_002CF9D0) != NULL || MODEL_ENV(D_002CF9D5) != NULL) {
        modelUsePackedFiles = 1;
    }
#endif
    return 1;
}

typedef struct ObjInit_001E7B20 {
    u8 pad000[0x30];
    f32 v[4];
    u8 pad040[0xE0];
    f32 f120;
    f32 f124;
    f32 f128;
    u8 rgba[4];
    u8 c130[4];
    u8 pad134[0xB8];
    s32 f1EC;
    u8 pad1F0;
    s8 f1E1_dummy;
    s8 f1F2;
    u8 pad1F3;
    s16 f1F4;
    u8 pad1F6;
    s8 pad1F7 : 6;
    s8 mode1F7 : 2;
    u8 pad1F8a : 2;
    u8 kind1F8 : 2;
    u8 pad1F8b : 4;
    u8 pad1F9[0x13];
    s8 b0 : 1;
    s8 b1 : 1;
    s8 b2 : 1;
    s8 b3 : 1;
    s8 b4 : 1;
    s8 b5 : 1;
    s8 b6 : 1;
    s8 b7 : 1;
} ObjInit_001E7B20;

/* Allocates model slot `index` (0..83) and clears it. */
s32 SzModel_Create(s32 index) {
    ObjInit_001E7B20 *obj;
    s32 off;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
#ifdef DOTR_DREAMCAST
    /* Completion addresses its owner by slot, not by object pointer. */
    if (modelSlots[index] != NULL) return 0;
#endif
    if ((obj = (ObjInit_001E7B20 *)SzMem_Alloc(0x210)) == NULL) {
        return 0;
    }
    modelSlots[index] = (Obj_0031ABB0 *)obj;
    RhMem_FillMemory4(obj, 0, 0x84);
    ((s8 *)obj)[0x1E1] = -1;
    obj->mode1F7 = 1;
    obj->f1F2 = -1;
    obj->f1F4 = -1;
    obj->f1EC = -1;
    obj->v[0] = 1.0f;
    obj->v[1] = 1.0f;
    obj->v[2] = 1.0f;
    obj->v[3] = 1.0f;
    obj->f120 = 0.8f;
    obj->f124 = 0.8f;
    obj->f128 = 1.0f;
    obj->rgba[2] = 0x80;
    obj->rgba[1] = 0x80;
    obj->rgba[0] = 0x80;
    obj->rgba[3] = 0x80;
    obj->kind1F8 = 1;
    obj->c130[2] = 0;
    obj->c130[1] = 0;
    obj->c130[0] = 0;
    obj->c130[3] = 0;
    off = 0;
    obj->b0 = 1;
    obj->b1 = 1;
    obj->b2 = off;
    obj->b3 = off;
    obj->b4 = off;
    obj->b5 = off;
    obj->b6 = 1;
    obj->b7 = 1;
    lSzModel_Clean(index);
    return 1;
}

typedef struct {
    s8 bit0 : 1;
    s8 bit1 : 1;
    s8 bits2_4 : 3;
    s8 bit5 : 1;
    s8 bits6_7 : 2;
} Flags_001E7D00;

/* Resets model slot `index` to its defaults: position, rotation, scale, colour, animation. */
s32 lSzModel_Clean(s32 index) {
    Obj_0031ABB0 *object;

    if ((index < 0) || (index >= 0x54)) {
        return 0;
    }
    object = modelSlots[index];
    if (object == NULL) {
        return 0;
    }
    *(f32 *)((u8 *)object + 0x198) = 1.0f;
    *(f32 *)((u8 *)object + 0x19C) = 1.0f;
    *(f32 *)((u8 *)object + 0x1A0) = 1.0f;
    *(f32 *)((u8 *)object + 0x1A4) = 1.0f;
    *(f32 *)((u8 *)object + 0x1A8) = 1.0f;
    *(f32 *)((u8 *)object + 0x1AC) = 0.0f;
    object->lv[1] = -1;
    object->lv[0] = 0;
    ((Flags_001E7D00 *)((u8 *)object + 0x20D))->bit1 = 0;
    *(s8 *)((u8 *)object + 0x200) = 0;
    *(s16 *)((u8 *)object + 0x20A) = 0;
    *(s8 *)((u8 *)object + 0x1FB) = 6;
    *(s8 *)((u8 *)object + 0x1FC) = 0;
    *(s8 *)((u8 *)object + 0x1FD) = 0;
    ((Flags_001E7D00 *)((u8 *)object + 0x20C))->bit5 = 0;
    SzModel_SetRefID(index, -1, 1);
    *(s16 *)((u8 *)object + 0x1F0) = 0x7FFF;
    return 1;
}

/* Frees model slot `index` and its model. */
s32 SzModel_Destroy(s32 index) {
    s32 lSzModel_FreeModel(s32);
    MODEL_EE_DECL(void SzMem_Free(void *);)
    Obj_0031ABB0 *obj;
    Obj_0031ABB0 **slot;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    slot = &modelSlots[index];
    obj = *slot;
    if (obj == NULL) {
        return 0;
    }
    if (lSzModel_FreeModel(index) == 0) {
        return 0;
    }
    MODEL_FREE_PTR(obj);
    *slot = NULL;
    return 1;
}

typedef struct {
    s8 unused0 : 2;
    s8 pending : 1;
    s8 busy : 1;
    s8 unused4 : 4;
} Flags_001E7E70;

#ifdef DOTR_DREAMCAST
#ifdef DOTR_DREAMCAST_PRACTICE_ACTORS
/* A tutorial wait can precede the scripted reveal. Remember that demand
 * for this booking only; the ordinary loader still owns all I/O. */
static unsigned board_requests;

void dotr_szmodel_request_board_actor(int slot) {
    if (slot >= 20 && slot < 30)
        board_requests |= 1u << (slot - 20);
}

int dotr_szmodel_board_wanted(int slot, const Unit *unit) {
    /* A face-down card can have ctlGoalM=128 with no actual fade. */
    return slot < 20 || slot >= 30 || unit->status.fOpen || unit->status.fOpenF ||
           unit->SomeStatusBitfield.nOpenFlip > 0 || unit->ctlRateM ||
           (board_requests & (1u << (slot - 20))) || !dotr_practice_mode_active();
}
#endif

/* Inspect the live pending bit used by Preset and the native reservations.
 * Don't build a second list that would need synchronizing with callbacks. */
int dotr_szmodel_next_pending(int first) {
    for (unsigned i = (unsigned)first; i < 0x54; ++i) {
        const Obj_0031ABB0 *obj = modelSlots[i];
        if (obj && ((const Flags_001E7E70 *)((const u8 *)obj + 0x20C))->pending)
            return (int)i;
    }
    return -1;
}
#endif

/* Whether a model slot is still loading. */
static inline s64 busy_001E7E70(Obj_0031ABB0 *obj) {
    return (s64) ((u64) obj->lv[0x2C] << 60) >> 63;
}

#ifdef DOTR_DREAMCAST
static unsigned viewer_claim; /* XAX + 1, including card zero */
static const void *battle_owner;
static unsigned battle_stage;
static unsigned battle_board_draw;
static int battle_owns(int slot) {
    /* A field borrows the board's visibility but never its backing. */
    return battle_owner && ((unsigned)slot < 20 || (unsigned)slot - 74u < 10);
}
static float viewer_pivot[3];
static int viewer_owns(int slot) {
    return viewer_claim && (slot == 29 || (slot >= 34 && slot < 74));
}
#endif

/* Frees model slot `index`'s model (waiting for its load) and books what it will hold: `kind` and `number`. */
s32 SzModel_Preset(s32 index, s32 kind, s32 number) {
    Obj_0031ABB0 *obj;

#ifdef DOTR_DREAMCAST
    if (viewer_owns(index) || battle_owns(index) || map_owns(index))
        return 0;
#endif

    if ((index < 0) || (index >= 0x54)) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (busy_001E7E70(obj)) {
        while (busy_001E7E70(obj)) {
            SzFile_DoRequestS();
        }
    }
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_PRACTICE_ACTORS)
    if (dotr_practice_actor_game_owns(index)) {
        if (!lSzModel_FreeModel(index))
            return 0;
    } else
#endif
    lSzModel_FreeModel(index);
    *(s8 *) ((u8 *) obj + 0x1F2) = -1;
    if (kind >= 0) {
        *(s8 *) ((u8 *) obj + 0x1F3) = (s8) kind;
    }
    *(s16 *) ((u8 *) obj + 0x1F4) = (s16) number;
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_PRACTICE_ACTORS)
    if (index >= 20 && index < 30)
        board_requests &= ~(1u << (index - 20));
#endif
    ((Flags_001E7E70 *) &obj->lv[0x2C])->pending = 1;
    return 1;
}

typedef struct {
    s16 *values[9];
} Sources_001E7F70;

typedef struct {
    s32 values[9];
} Table_001E7F70;

typedef struct {
    s32 file;
    u16 base;
    u16 mask;
} File_001E7F70;

typedef struct {
    s8 unused0 : 2;
    s8 pending : 1;
    s8 active : 1;
    s8 unused4 : 4;
} Flags_001E7F70;

#ifdef DOTR_DREAMCAST
static int title_state_status = -ENOENT;
static void title_state_complete(void *request, int ok);
#endif

/* Loads model group `group` set `set` (stage, leaders, monsters...) from the merged model file into its slots. */
#ifdef DOTR_DREAMCAST
static s32 load_model_merge(s32 group, s32 set, s32 force,
                            int (*native_begin)(void *), void *context) {
#else
s32 SzModel_LoadMerge(s32 group, s32 set, s32 force) {
#endif
    s32 *start;
    s32 value;
    s32 id;
    Sources_001E7F70 sources;
    extern s32 SzFile_ReadRequestParam();
    MODEL_EE_DECL(extern s32 SzModel_GetModelNo();)
    extern s32 modelFileOffsets[];
    extern s32 D_00292A54[];
    extern File_001E7F70 modelGroupInfo[];
    extern u16 D_00292BA4[];
    extern Sources_001E7F70 D_00292BE0;
    extern Table_001E7F70 D_00292C10;
    extern Table_001E7F70 D_00292C40;
    extern Table_001E7F70 D_00292C70;
    extern u8 gSzDuel_DuelData[];
    extern s16 gSzDuel_RingData[];
    extern u8 gSzDuel_StageData[];
    extern u8 gSzDuel_EventData[];
    extern u8 gSzDuel_FieldData[];
    extern u16 gSzModel_awIgnore[];
    extern u8 D_002CF9DD[];
    extern u8 D_002CF9F0[];
    s32 fileIndex;
    s32 offset;
    s32 length;
    s32 file;
    Table_001E7F70 types;
    Table_001E7F70 counts;
    Table_001E7F70 starts;
    u8 *path;
#ifndef DOTR_DREAMCAST
    u8 name[128];
#endif
#ifdef DOTR_DREAMCAST
    extern const File_001E7F70 dotr_model_groups[7];
    const File_001E7F70 *info;
#else
    File_001E7F70 *info;
#endif
    s16 *commonSource;
    s32 i;

#ifdef DOTR_DREAMCAST
    if (viewer_claim || battle_owner || map_owner)
        return native_begin ? -EBUSY : 0;
#endif
    if (group < 0 || group >= 7) {
        return 0;
    }

#ifdef DOTR_DREAMCAST
    const int title_state = group == 5 && set == 3 && force == 1;
    if (title_state && title_state_status == -EAGAIN)
        return 1; /* The existing request already owns this group. */
    /* Only the selected view is used. Other groups have different strides
     * and computing all seven pointers can already exceed their objects. */
    static const u8 sets[7] = {22, 1, 10, 5, 5, 5, 1};
    if ((u32)set >= sets[group]) return 0;
    switch (group) {
        case 0: sources.values[group] = (s16 *)(gSzDuel_DuelData + 10 * set); break;
        case 1: sources.values[group] = gSzDuel_RingData + set; break;
        case 2: sources.values[group] = (s16 *)(gSzDuel_StageData + 24 * set); break;
        case 6: sources.values[group] = (s16 *)(gSzDuel_FieldData + 20 * set); break;
        default: sources.values[group] = (s16 *)(gSzDuel_EventData + 80 * set); break;
    }
#else
    sources = D_00292BE0;
    sources.values[0] = (s16 *)&gSzDuel_DuelData[set * 10];
    sources.values[1] = &gSzDuel_RingData[set];
    sources.values[2] = (s16 *)&gSzDuel_StageData[24 * set];
    commonSource = (s16 *)&gSzDuel_EventData[set * 80];
    sources.values[3] = commonSource;
    sources.values[4] = commonSource;
    sources.values[5] = commonSource;
    sources.values[6] = (s16 *)&gSzDuel_FieldData[set * 20];
#endif
    types = D_00292C10;
    counts = D_00292C40;
    starts = D_00292C70;
#ifdef DOTR_DREAMCAST
    info = &dotr_model_groups[group];
    fileIndex = set + info->base;
#else
    fileIndex = set + *(u16 *)((u8 *)D_00292BA4 + group * 8);
#endif
#ifndef DOTR_DREAMCAST
    offset = modelFileOffsets[fileIndex];
    length = D_00292A54[fileIndex] - offset;
    info = &modelGroupInfo[group];
    file = info->file;
    path = name;
    func_0019B648(path, D_002CF9DD, (s32)SzFile_GetEnv((s32)D_002CF9F0));
#endif
    if (4 != group) {
        if (SzText_GetItem(0, 0) != NULL) {
            SzText_Free(0, 0);
            SzText_Free(1, -1);
        }
    }
    if (3 != group) {
        SzText_Free(0, 5);
        SzText_Free(0, 6);
        SzText_Free(7, -1);
        SzText_Free(8, -1);
    }
    if (group == 4) {
        counts.values[7] = 9;
    }

    if (force == 0) {
        s32 j;
        s32 id;
        s32 count;
        s32 *start;
        s32 *amount;

        start = starts.values;
        amount = counts.values;
        i = 0;
        do {
            if ((1 << i) & info->mask) {
                id = *start;
                count = *amount;
                j = 0;
                goto test;
                body:
                    if (SzModel_IsModelStandby(id) != 0) {
                        force = 1;
                    }
                    id++;
                    j++;
                test:
                if (j < count) goto body;
            }
            i++;
            start++;
            amount++;
        } while (i < 9);

        {
            s32 *start;
            u16 *limit;
            s32 *amount;
            s16 *source;
            s32 i;

            source = sources.values[group];
            if (source != NULL) {
                i = 0;
                start = &starts.values[group];
                amount = &counts.values[group];
                limit = &gSzModel_awIgnore[types.values[group]];
                while (i < *amount) {
                    value = *source;
                    id = i + *start;
                    if (value < *limit && value != SzModel_GetModelNo(id)) {
                        force = 1;
                    }
                    source++;
                    i++;
                }
            }
        }
    }

    if (0 == force) {
        return 1;
    }

    {
        s32 *amount;
        s32 *type;
        s32 i;
        s32 j;

        start = starts.values;
        amount = counts.values;
        type = types.values;
        i = 0;
        do {
            if ((1 << i) & info->mask) {
                j = 0;
                while (j < *amount) {
                    SzModel_Preset(j + *start, -1, 999);
                    j++;
                }
                if (*type == 4) {
                    j = 1;
                    do {
                        SzDuel_DelUnit(0, j);
                        SzDuel_DelUnit(1, j);
                        j++;
                    } while (j < 11);
                }
            }
            i++;
            start++;
            amount++;
            type++;
        } while (i < 9);
    }

    {
        i = 0;
        while (i < counts.values[group]) {
            SzModel_Preset(starts.values[group] + i, -1, sources.values[group][i]);
            i++;
        }
#ifdef DOTR_DREAMCAST
        /* The native owner is polled by the mode gate, so these newly
         * booked slots stay hidden rather than occupying a SzFile busy bit. */
        if (native_begin)
            return native_begin(context);
        offset = modelFileOffsets[fileIndex];
        length = D_00292A54[fileIndex] - offset;
        file = info->file;
        path = (u8 *)"DATA/MODEL.MRG";
        if (title_state) {
            int status = length == DOTR_TITLE_STATE_BYTES
                ? dotr_file_read_exact_owned(DOTR_TITLE_STATE_FILE, length, group,
                                             title_state_complete, fileIndex)
                : -EINVAL;
            title_state_status = status ? (status == -EAGAIN ? -EBUSY : status) : -EAGAIN;
            if (status)
                return 0;
        } else
#endif
        if (MODEL_RANGE(group,path,file,length,offset,length,lSzModel_LoadMergeCB,fileIndex) == 0) {
            return 0;
        }
        i = 0;
        while (i < counts.values[group]) {
            Obj_0031ABB0 *obj = modelSlots[i + starts.values[group]];
            if (obj != NULL) {
                ((Flags_001E7F70 *)((u8 *)obj + 0x20C))->pending = 0;
                ((Flags_001E7F70 *)((u8 *)obj + 0x20C))->active = 1;
            }
            i++;
        }
    }
    return 1;
}

#ifdef DOTR_DREAMCAST
s32 SzModel_LoadMerge(s32 group, s32 set, s32 force) {
#ifdef DOTR_DREAMCAST_PRACTICE_ACTORS
    /* Reservations enter load_model_merge directly. An ordinary merge
     * here could invalidate the retained field before it even queues. */
    if (dotr_practice_mode_active())
        return 0;
#endif
    return load_model_merge(group, set, force, NULL, NULL);
}

int dotr_szmodel_opening_request(int (*begin)(void *), void *context) {
    if (!begin)
        return -EINVAL;
    /* The selected profile replaces the backing for these slots, including
     * when a previous owner left the same booked model numbers. */
    return load_model_merge(3, 4, 1, begin, context);
}

static int reserve_practice_merge(void *context) {
    (void)context;
    return 0;
}

static const unsigned practice_merge_groups[] = {6, 0};
static enum { BOARD_FREE, BOARD_DUEL, BOARD_EDITOR } board_reserved;
static unsigned board_live;
static s16 board_leaders[2];

int dotr_szmodel_practice_actor_hooks(void) {
#ifdef DOTR_DREAMCAST_PRACTICE_ACTORS
    return 1;
#else
    return 0;
#endif
}

static int reserve_board_groups(const int *leaders) {
    extern Table_001E7F70 D_00292C40, D_00292C70;
    if (board_reserved || board_live)
        return -EBUSY;
    if (leaders && ((unsigned)leaders[0] > 32767u || (unsigned)leaders[1] > 32767u))
        return -EINVAL;

    for (unsigned i = 0; i < 2; ++i) {
        const unsigned group = practice_merge_groups[i];
        const unsigned start = D_00292C70.values[group];
        const unsigned count = D_00292C40.values[group];
        if (start >= 84 || !count || count > 84 - start || (leaders && !modelSlots[5 + i]))
            return -EINVAL;
        for (unsigned slot = start; slot < start + count; ++slot)
            if (!modelSlots[slot])
                return -EINVAL;
    }

    for (unsigned i = 0; i < 2; ++i) {
        const unsigned group = practice_merge_groups[i];
        const unsigned start = D_00292C70.values[group];
        const unsigned count = D_00292C40.values[group];
        const int status = load_model_merge(group, 0, 1, reserve_practice_merge, NULL);
        if (status != 0)
            return status < 0 ? status : -EIO;
        /* Preset books slots for lMain_LoadModel. Only the admitted native
         * owner may fill these particular bookings. */
        for (unsigned slot = start; slot < start + count; ++slot)
            ((Flags_001E7E70 *)&modelSlots[slot]->lv[0x2C])->pending = 0;
    }
    for (unsigned i = 0; leaders && i < 2; ++i) {
        const unsigned slot = 5 + i;
        if (!SzModel_Preset(slot, -1, leaders[i]))
            return -EIO;
        ((Flags_001E7E70 *)&modelSlots[slot]->lv[0x2C])->pending = 0;
        board_leaders[i] = leaders[i];
    }
    board_reserved = leaders ? BOARD_DUEL : BOARD_EDITOR;
    return 0;
}

int dotr_szmodel_prepare_practice_groups(const int leaders[2]) {
    return leaders ? reserve_board_groups(leaders) : -EINVAL;
}

int dotr_szmodel_prepare_editor_groups(void) {
    return reserve_board_groups(NULL);
}

void dotr_szmodel_retire_practice_groups(void) {
    extern Table_001E7F70 D_00292C40, D_00292C70;
    if (!board_reserved || battle_owner)
        return;
    dotr_szmodel_retire_board();
    for (unsigned i = 0; i < 2; ++i) {
        const unsigned group = practice_merge_groups[i];
        const unsigned start = D_00292C70.values[group];
        const unsigned count = D_00292C40.values[group];
        if (start < 84 && count <= 84 - start)
            for (unsigned slot = start; slot < start + count; ++slot)
                SzModel_Preset(slot, -1, 999);
        if (board_reserved == BOARD_DUEL)
            SzModel_Preset(5 + i, -1, 999);
    }
    board_reserved = BOARD_FREE;
}
#endif

struct DotrMergeRecord {
    char unknown_00[0x14];
    char *data;
    int unknown_18;
    int user;
};
struct DotrMergeBits {
    signed char bit_0 : 1;
    signed char bit_1 : 1;
    signed char bit_2 : 1;
    signed char bit_3 : 1;
    signed char bit_4 : 1;
    signed char bit_5 : 1;
    signed char bit_6 : 1;
    signed char bit_7 : 1;
};
struct DotrMergeObject {
    unsigned char unknown_000[0x1f3];
    signed char kind;
    short number;
    unsigned char unknown_1f6[0x16];
    struct DotrMergeBits bits;
};
struct DotrMergeTable {
    int v[39];
};
struct DotrMergeOffsets {
    int *v[39];
};
extern struct DotrMergeTable D_00292CA0;
extern struct DotrMergeTable D_00292D40;
extern struct DotrMergeTable D_00292DE0;
extern struct DotrMergeOffsets D_00292E80;
extern unsigned short gSzModel_awIgnore[];
extern struct DotrMergeObject *D_0031ABB0_b[];

#ifdef DOTR_DREAMCAST
/* One queue-owned allocation backs several interior model addresses. A
 * callback holds one reference while binding and transfers one to each slot.
 * 84 distinct slot owners plus the currently serviced request is the maximum
 * (SzFile runs callbacks serially). No second copy of the packed file. */
struct DotrMergeOwner { void *base; unsigned refs; };
static struct DotrMergeOwner merge_owners[85], *merge_slot_owner[84];

static void merge_release(struct DotrMergeOwner *owner) {
    if (!--owner->refs) {
        SzMem_Free((s32)owner->base);
        owner->base = NULL;
    }
}

static void merge_detach(int slot) {
    struct DotrMergeOwner *owner = merge_slot_owner[slot];
    if (owner) {
        merge_slot_owner[slot] = NULL;
        merge_release(owner);
    }
}

/* Separate the file handoff from the model relocator so a probe can inspect
 * the exact member addresses without interpreting a synthetic RH0. */
void dotr_model_merge_finish(void *request, int ok, s32 (*bind)(s32, void *)) {
    u32 *record = request;
    unsigned row = record[7], len = dotr_model_read_span(record);
    u8 *data = (void *)record[5];
    extern s32 modelFileOffsets[];
    struct DotrMergeOwner *owner = NULL;
    if (ok && data && (record[3] & 0x80000000u)) {
        if (row < 39 && len == (unsigned)(modelFileOffsets[row+1]-modelFileOffsets[row])) {
            for (unsigned i=0; i<85; ++i) if (!merge_owners[i].refs) {
                owner = &merge_owners[i];
                owner->base = data;
                owner->refs = 1;
                break;
            }
        }
        record[5] = 0; /* Successful read: the queue no longer owns it. */
        if (!owner) SzMem_Free((s32)data);
    }
    /* A failed read still belongs to the queue, even if it allocated. */
    if (row >= 39) return;
    for (int j=0; j<D_00292D40.v[row]; ++j) {
        int slot = D_00292CA0.v[row]+j;
        struct DotrMergeObject *p = D_0031ABB0_b[slot];
        if (!p) continue;
        p->bits.bit_3 = 0;
        if (!owner || merge_slot_owner[slot] || (unsigned)p->kind >= 9 ||
            p->number >= gSzModel_awIgnore[(int)p->kind] || j >= D_00292DE0.v[row])
            continue;
        unsigned start = D_00292E80.v[row][j];
        unsigned end = j + 1 < D_00292DE0.v[row] ? (unsigned)D_00292E80.v[row][j+1] : len;
        if (start >= end || end > len) continue;
        u8 *member = data + start;
        if (!model_pack_span((const u32 *)member, end - start)) continue;
        lSzModel_Clean(slot);
        p->bits.bit_0 = 0; /* Never individually free an interior pointer. */
        merge_slot_owner[slot] = owner;
        ++owner->refs;
        if (!bind(slot, member)) merge_detach(slot);
    }
    if (owner) merge_release(owner);
}
#endif

/* A merged model file has loaded: binds each model it holds to its slot. */
void lSzModel_LoadMergeCB(void *req_v, int ok)
{
#ifdef DOTR_DREAMCAST
    dotr_model_merge_finish(req_v, ok, lSzModel_BindModelByAddr);
#else
    struct DotrMergeRecord * req = req_v;
    int user = req->user;
    struct DotrMergeTable first = D_00292CA0;
    struct DotrMergeTable count = D_00292D40;
    struct DotrMergeTable limit = D_00292DE0;
    struct DotrMergeOffsets offs = D_00292E80;
    int j;
    struct DotrMergeObject *p;

    if (!ok) {
        for (j = 0; j < count.v[user]; j++) {
            p = D_0031ABB0_b[first.v[user] + j];
            if (p) {
                p->bits.bit_3 = 0;
            }
        }
        return;
    }
    for (j = 0; j < count.v[user]; j++) {
        p = D_0031ABB0_b[first.v[user] + j];
        if (p) {
            p->bits.bit_3 = 0;
            if (p->number < gSzModel_awIgnore[p->kind] && j < limit.v[user] && *(int *)(req->data + offs.v[user][j]) == 0x304852) {
                p->bits.bit_0 = 0;
                lSzModel_Clean(first.v[user] + j);
                lSzModel_BindModelByAddr(first.v[user] + j, req->data + offs.v[user][j]);
            }
        }
    }
#endif
}

#ifdef DOTR_DREAMCAST
static int title_state_bound(void) {
    return merge_slot_owner[34] && merge_slot_owner[35] == merge_slot_owner[34] &&
           SzModel_GetModelType(34) == 7 && SzModel_GetModelNo(34) == 300 &&
           SzModel_GetModelType(35) == 7 && SzModel_GetModelNo(35) == 301;
}

int dotr_title_state_status(void) {
    return !title_state_status && !title_state_bound() ? -ESTALE : title_state_status;
}

static void title_state_complete(void *request, int ok) {
    u32 *record = request;
    int status = -EIO;
    if (ok && !dotr_title_state_matches((void *)record[5], record[4] & 0x7fffffffu)) {
        SzMem_Free(record[5]);
        record[5] = 0;
        status = -EILSEQ;
        ok = 0;
    }
    lSzModel_LoadMergeCB(request, ok);
    title_state_status = ok && title_state_bound() ? 0 : status;
}
#endif

typedef struct {
    Obj_0031ABB0 shared;
    u8 pad1E4[0x1F2 - sizeof(Obj_0031ABB0)];
    s8 state;
    s8 kind;
    s16 value;
    u8 pad1F6[0x16];
    s8 unused0 : 2;
    s8 loading : 1;
    s8 busy : 1;
    s8 unused4 : 4;
} Fields_001E8780;

typedef struct {
    s32 values[3];
} Table_001E8780;

extern s32 modelFolderNames[]; /* original: gSzModel_apchBase */
extern s32 modelFileOffsets[]; /* original: anOfs_MODEL */
extern s32 D_00292A54[];
extern Table_001E8780 D_00292F20;
extern Table_001E8780 D_00292F30;
extern u16 gSzModel_awIgnore[];
extern u8 D_002CF9DD[];
extern u8 D_002CF9F0[];
extern u8 D_002CF9F5[];
extern u8 D_002CFA0A[];
extern u8 D_002CFA17[];
extern u8 D_002CFA1D[];

#ifdef DOTR_DREAMCAST
#include "model_file_dc.inc"
#endif

/* Loads model `number` of `kind` into slot `index` (`packed` reads it from the packed file). */
s32 SzModel_Load(s32 slotIndex, s32 modelKind, s32 number, s32 packed) {
#ifndef DOTR_DREAMCAST
    u8 format[128];
    u8 path[128];
    Table_001E8780 slots;
    Table_001E8780 starts;
#endif
    Fields_001E8780 *obj;
#ifndef DOTR_DREAMCAST
    s32 slot;
    s32 base;
    u8 *root;
#endif
    s32 value;
#ifndef DOTR_DREAMCAST
    s32 id;
    s32 group;
    s32 index;
    s32 start;
    s32 size;
    s32 card;
    s32 leader;
    s32 kind;
    s32 tableIndex;
#endif

    MODEL_EE_DECL(extern void func_0019B648();)

    value = number;
    if (slotIndex < 0 || slotIndex >= 0x54) {
        return 0;
    }
#ifdef DOTR_DREAMCAST
    if (viewer_owns(slotIndex) || battle_owns(slotIndex) || map_owns(slotIndex))
        return 0;
#endif
    obj = (Fields_001E8780 *)modelSlots[slotIndex];
    if (obj == NULL) {
        return 0;
    }
    if (obj->busy) {
        while (obj->busy) {
            SzFile_DoRequestS();
        }
    }
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_PRACTICE_ACTORS)
    if (dotr_practice_actor_game_owns(slotIndex)) {
        /* A replacement must be booked through Preset and drained first. */
        if (!packed || (modelKind >= 0 && modelKind != obj->kind) ||
            (value >= 0 && value != obj->value))
            return 0;
        const int status = dotr_practice_actor_game_status(slotIndex);
        return status == 0 || status == -EAGAIN;
    }
    if (dotr_practice_mode_active() ||
        ((slotIndex == 30 || slotIndex == 31) && dotr_campaign_leader_active())) {
        /* A mode-1 duel is not necessarily a retained Practice scene.
         * While the scene owns the board, its Compact plan is exclusive.
         * Never retry an unclaimed actor as a 1 MiB pack or loose RH0. */
        const int kind = modelKind < 0 ? obj->kind : modelKind;
        const int xax = value < 0 ? obj->value : value;
        /* Consume the matching Preset even on refusal. lMain_LoadModel
         * otherwise resubmits the same unavailable model every frame. */
        if (kind == obj->kind && xax == obj->value)
            obj->loading = 0;
        const int summon = slotIndex == DOTR_SUMMON_SLOT && kind == 6 && xax == DOTR_SUMMON_XAX;
        if (!packed || (kind != 4 && kind != 5 && !summon) || (unsigned)xax >= gSzModel_awIgnore[kind])
            return 0;
        const int id = model_physical_id(xax);
        if ((unsigned)id >= 0x2ab || dotr_practice_actor_game_claim(slotIndex, kind, xax, id) < 0)
            return 0;
        obj->state = -1;
        obj->kind = kind;
        obj->value = xax;
        obj->loading = 0;
        return 1;
    }
#endif
#ifdef DOTR_DREAMCAST
    if ((unsigned)(modelKind < 0 ? obj->kind : modelKind) >= 9) return 0;
#endif
    obj->state = -1;
    if (modelKind >= 0) {
        obj->kind = modelKind;
    }
    if (value >= 0) {
        obj->value = value;
    } else {
        value = obj->value;
    }
    obj->loading = 0;
    if (value < 0 || value >= gSzModel_awIgnore[obj->kind]) {
        return 0;
    }
#ifdef DOTR_DREAMCAST
    return load_model_file(slotIndex, obj->kind, value, packed);
#else
    base = modelFolderNames[obj->kind];
    if (packed != 0 && modelUsePackedFiles != 0) {
        if (MODEL_ENV((s32)D_002CF9D5) != NULL) {
            root = SzFile_GetEnv((s32)D_002CF9F0);
            kind = obj->kind;
            card = 0;
            leader = 0;
            if (kind == 4) {
                goto card_kind;
            }
            if (kind == 5) {
                goto card_kind;
            }
            if (kind == 6) {
            card_kind:
                card = 1;
            }
            if (kind == 1) {
                leader = 1;
            }
            if (card) {
                if (value == 0x2E1) {
                    id = 0x29F;
                } else {
                    id = SzDuel_Xax2New(value);
                }
                if (id < 0x2AB) {
                    slot = obj->kind - 4;
                    slots = D_00292F20;
                    starts = D_00292F30;
                    func_0019B648(path, D_002CF9F5, root);
                    if (lSzModel_LoadModelPack(slotIndex, path, MODEL_PACK_DEST(starts.values[slot] + ((slotIndex - slots.values[slot]) << 20)), 0x100000, id << 20, 0x100000)) {
                        return 1;
                    }
                }
                return 0;
            } else if (leader) {
                group = value / 100;
                index = value % 100;
                if (group >= 0 && group < 2 && index >= 0 && index < 21) {
                    tableIndex = index + (group != 0 ? 0x3C : 0x27);
                    start = modelFileOffsets[tableIndex];
                    size = D_00292A54[tableIndex] - start;
                    func_0019B648(path, D_002CF9DD, root);
                    if (lSzModel_LoadModelPack(slotIndex, path, MODEL_PACK_DEST((s32)((s64)group * 0xA000 + 0x010AA800)), size, start, size)) {
                        return 1;
                    }
                }
                return 0;
            }
        }
        func_0019B648(format, D_002CFA0A, SzFile_GetEnv((s32)D_002CFA17), base, base);
        func_0019B648(path, format, value, value);
        if (lSzModel_LoadModelPack(slotIndex, path, 0, -1, 0, -1) == 0) {
            return 0;
        }
    } else {
        func_0019B648(format, D_002CFA1D, SzFile_GetEnv((s32)D_002CFA17), base, base);
        func_0019B648(path, format, value, value);
        if (lSzModel_LoadModel(slotIndex, path) == 0) {
            return 0;
        }
    }
    return 1;
#endif
}

struct DotrModelLoadHeader {
    int node_offset;
    unsigned int flags;
    unsigned char unknown_08[80];
    int gnode_flag;
};
struct DotrModelLoadNode {
    unsigned char unknown_00[0x30];
    float x, y, z, radius;
};
struct DotrModelLoadObject {
    unsigned char unknown_000[0x90];
    float pos[4];
    unsigned char unknown_0a0[0x94];
    struct DotrModelLoadNode *node;
    char *base;
    struct DotrModelLoadHeader *desc;
    unsigned char unknown_140[0x38];
    int heads[8];
    unsigned char unknown_198[0x48];
    signed char motion[4];
    float radius;
    float scale;
    unsigned char unknown_1ec[6];
    signed char index;
    signed char kind;
    short id;
    unsigned short look : 14;
    unsigned char unknown_1f8[6];
    signed char level;
    unsigned char unknown_1ff[7];
    unsigned short loaded_id;
    unsigned char unknown_208[4];
    signed char unknown_bit_0 : 3;
    signed char loading : 1;
};
extern struct DotrModelLoadObject *D_0031ABB0_1e8bf0[84];
extern unsigned short gSzDuel_Camera[];
extern char D_002CFA17_1e8bf0[];
extern char D_002CFA2A[];
extern char *func_001FFF90_b(const char *label);
extern void func_001F3910_b(int a, int b, int c);

#ifdef DOTR_DREAMCAST
_Static_assert(__builtin_offsetof(struct DotrModelLoadObject, pos) == 0x90, "loaded root center");
_Static_assert(__builtin_offsetof(struct DotrModelLoadObject, radius) == 0x1E4, "loaded root radius");
_Static_assert(__builtin_offsetof(struct DotrModelLoadObject, scale) == 0x1E8, "loaded radius scale");

static void dotr_szmodel_set_load_bounds(struct DotrModelLoadObject *obj,
                                        const f32 center[3], f32 radius) {
    __builtin_memcpy(obj->pos, center, sizeof(f32) * 3);
    obj->pos[3] = 1.0f;
    obj->radius = radius;
    obj->scale = 40.0f / radius;
    if (obj->scale > 1.0f) obj->scale = 1.0f;
    if (obj->scale < 0.3f) obj->scale = 0.3f;
}

int dotr_szmodel_publish_retained_bounds(int slot, const dotr_model_node_sphere_t *root) {
    if (!root || slot < 0 || slot >= 84)
        return 0;
    struct DotrModelLoadObject *obj = (void *)modelSlots[slot];
    if (!obj || obj->base)
        return 0;
    dotr_szmodel_set_load_bounds(obj, root->center, root->radius);
    return 1;
}

int dotr_szmodel_publish_board(const dotr_board_slot_t board[DOTR_PRACTICE_BOARD_COUNT]) {
    extern u8 gSzDuel_DuelData[], gSzDuel_FieldData[];
    if (!board || !board_reserved || board_live)
        return -ESTALE;

    /* The game thread must see either the complete scene or no scene.
     * A pending ordinary booking must never acquire a Compact identity. */
    for (unsigned i = 0; i < DOTR_PRACTICE_BOARD_COUNT; ++i) {
        const unsigned slot = dotr_board_slot_number(i);
        if (board_reserved == BOARD_EDITOR && (slot == 5 || slot == 6)) {
            if (board[i].root || board[i].nodes)
                return -ESTALE;
            continue;
        }
        const struct DotrModelLoadObject *obj = (const void *)modelSlots[slot];
        const int kind = i < 5 ? 0 : i < 7 ? 1 : 8;
        const int id = i < 5 ? ((const s16 *)gSzDuel_DuelData)[i] :
                       i < 7 ? board_leaders[i - 5] : ((const s16 *)gSzDuel_FieldData)[i - 7];
        if (!obj || obj->base || obj->loading || obj->index >= 0 ||
            obj->kind != kind || obj->id != id || SzModel_IsModelReady(slot))
            return -ESTALE;
        if (!board[i].root || !(board[i].root->radius > 0.0f) ||
            !board[i].nodes || board[i].nodes > 255)
            return -EBADMSG;
    }
    for (unsigned i = 0; i < DOTR_PRACTICE_BOARD_COUNT; ++i) {
        const unsigned slot = dotr_board_slot_number(i);
        if (board_reserved == BOARD_EDITOR && (slot == 5 || slot == 6))
            continue;
        struct DotrModelLoadObject *obj = (void *)modelSlots[slot];
        const dotr_model_node_sphere_t *root = board[i].root;
        bool animated = false;
        lSzModel_Clean(slot);
        dotr_szmodel_set_load_bounds(obj, root->center, root->radius);
        obj->node = NULL;
        obj->desc = NULL;
        obj->level = board[i].nodes;
        for (unsigned j = 0; j < 8; ++j)
            animated |= board[i].frames[j] != 0;
        dotr_szmodel_set_retained_motion(slot, animated ? board[i].frames : NULL);
        obj->index = slot;
        board_live |= 1u << i;
    }
    return 0;
}

static void retire_board_slot(unsigned slot) {
    if (slot >= 7 && (slot < 74 || slot >= 84))
        return;
    const unsigned i = slot < 7 ? slot : slot - 74 + 7;
    if (!(board_live & (1u << i)))
        return;
    struct DotrModelLoadObject *obj = (void *)modelSlots[slot];
    if (obj)
        obj->index = -1;
    dotr_szmodel_set_retained_motion(slot, NULL);
    board_live &= ~(1u << i);
}

void dotr_szmodel_retire_board(void) {
    if (battle_owner)
        return;
    for (unsigned i = 0; i < DOTR_PRACTICE_BOARD_COUNT; ++i)
        retire_board_slot(dotr_board_slot_number(i));
}

int dotr_szmodel_battle_stage(void) {
    return battle_owner ? (int)battle_stage : -1;
}

int dotr_szmodel_publish_battle(const void *owner, unsigned stage,
                                const dotr_battle_slot_t slots[DOTR_BATTLE_COUNT]) {
    extern s16 gSzDuel_RingData[];
    extern u8 gSzDuel_StageData[];
    if (!owner || !slots || stage >= 10)
        return -EINVAL;
    if (battle_owner || viewer_claim || map_owner)
        return -EBUSY;
    if (board_reserved != BOARD_DUEL || board_live != (1u << DOTR_PRACTICE_BOARD_COUNT) - 1u)
        return -ESTALE;

    /* Compare the cooked identities with the game's own ordering. Neither
     * of the two packed merge masks may run: both invalidate board slots. */
    const s16 *numbers = (const s16 *)(gSzDuel_StageData + 24 * stage);
    for (unsigned i = 0; i < DOTR_BATTLE_COUNT; ++i) {
        unsigned slot = DOTR_BATTLE_FIRST + i;
        const struct DotrModelLoadObject *obj = (const void *)modelSlots[slot];
        const dotr_battle_slot_t *s = slots + i;
        if (!obj || obj->kind != (i ? 3 : 2) || obj->id != 999 ||
            s->number != (unsigned)(i ? numbers[i-1] : gSzDuel_RingData[0]))
            return -ESTALE;
        if (obj->loading || obj->base || obj->index >= 0)
            return -EBUSY;
        if (s->number == 999) {
            if (s->root || s->nodes || s->frames)
                return -EBADMSG;
            continue;
        }
        if (!s->root || !(s->root->radius > 0) || !__builtin_isfinite(s->root->radius) ||
            !s->nodes || s->nodes > 255 || s->frames > 65535)
            return -EBADMSG;
        for (unsigned axis = 0; axis < 3; ++axis)
            if (!__builtin_isfinite(s->root->center[axis]))
                return -EBADMSG;
    }

    /* No callback or file pump between validation and publication. */
    battle_board_draw = 0;
    for (unsigned i = 0; i < DOTR_PRACTICE_BOARD_COUNT; ++i)
        if (SzModel_GetDrawFlag(dotr_board_slot_number(i)))
            battle_board_draw |= 1u << i;
    for (unsigned i = 0; i < DOTR_BATTLE_COUNT; ++i) {
        unsigned slot = DOTR_BATTLE_FIRST + i;
        struct DotrModelLoadObject *obj = (void *)modelSlots[slot];
        const dotr_battle_slot_t *s = slots + i;
        ((Flags_001E7E70 *)&modelSlots[slot]->lv[0x2C])->pending = 0;
        if (s->number == 999)
            continue;
        lSzModel_Clean(slot);
        obj->id = s->number;
        obj->node = NULL;
        obj->desc = NULL;
        obj->level = s->nodes;
        dotr_szmodel_set_load_bounds(obj, s->root->center, s->root->radius);
        const uint32_t frames[8] = {s->frames};
        dotr_szmodel_set_retained_motion(slot, s->frames ? frames : NULL);
        obj->index = slot;
    }
    battle_stage = stage;
    battle_owner = owner;
    return 0;
}

int dotr_szmodel_retire_battle(const void *owner) {
    if (!owner || owner != battle_owner)
        return -ESTALE;
    for (unsigned i = 0; i < DOTR_BATTLE_COUNT; ++i) {
        unsigned slot = DOTR_BATTLE_FIRST + i;
        struct DotrModelLoadObject *obj = (void *)modelSlots[slot];
        SzModel_SetDrawFlag(slot, 0);
        obj->index = -1;
        obj->id = 999;
        obj->level = 0;
        dotr_szmodel_set_retained_motion(slot, NULL);
    }
    for (unsigned i = 0; i < DOTR_PRACTICE_BOARD_COUNT; ++i)
        SzModel_SetDrawFlag(dotr_board_slot_number(i), (battle_board_draw >> i) & 1u);
    battle_owner = NULL;
    return 0;
}

enum { OPENING_STONE_FIRST = DOTR_MAP_FIRST, OPENING_EVENT_SLOTS = 40 };
static unsigned opening_stones;

int dotr_szmodel_map_reserve(const void *owner) {
    return dotr_szmodel_event_reserve(owner, 2);
}

int dotr_szmodel_event_reserve(const void *owner, unsigned set) {
    if (!owner || (set != 0 && set != 2))
        return -EINVAL;
    if (map_owner || viewer_claim || opening_stones || battle_owner || board_reserved || board_live)
        return -EBUSY;
#ifdef DOTR_DREAMCAST_PRACTICE_ACTORS
    if (dotr_practice_mode_active())
        return -EBUSY;
#endif
    /* Group 3 clears the board and actor groups before booking events.
     * Do not pump files or evict a live actor midway through that reset. */
    for (int i = 0; i < 84; ++i) {
        if (i >= 30 && i < DOTR_MAP_FIRST)
            continue;
        if (!modelSlots[i] || busy_001E7E70(modelSlots[i]))
            return -EAGAIN;
#ifdef DOTR_DREAMCAST_PRACTICE_ACTORS
        if (dotr_practice_actor_game_owns(i))
            return -EBUSY;
#endif
    }
    int rc = load_model_merge(3, set, 1, reserve_practice_merge, NULL);
    if (rc)
        return rc < 0 ? rc : -EIO;
    for (int i = DOTR_MAP_FIRST; i < DOTR_MAP_FIRST + OPENING_EVENT_SLOTS; ++i)
        ((Flags_001E7E70 *)&modelSlots[i]->lv[0x2C])->pending = 0;
    map_set = set;
    map_owner = owner;
    return 0;
}

int dotr_szmodel_map_publish(const void *owner, const dotr_battle_slot_t slots[DOTR_MAP_COUNT]) {
    if (!slots || !owner || owner != map_owner)
        return -ESTALE;
    const unsigned count = map_set ? DOTR_MAP_COUNT : DOTR_LATE_STONE_COUNT;
    const unsigned first = map_set ? 200 : 0;
    for (unsigned i = 0; i < OPENING_EVENT_SLOTS; ++i) {
        const struct DotrModelLoadObject *obj = (const void *)modelSlots[DOTR_MAP_FIRST+i];
        if (!obj || obj->base || obj->loading || obj->index >= 0 || obj->kind != 7 ||
            obj->id != (i < count ? first+i : 999))
            return -ESTALE;
        if (i >= count)
            continue;
        const dotr_battle_slot_t *s = slots+i;
        unsigned frames = map_set ? (i == 6 ? 301 : i == 7 ? 601 : 0)
                                  : (i == 3 ? 501 : i == 4 ? 100 : 0);
        unsigned nodes = map_set ? (frames ? 3u : 1u) : (i == 3 ? 2u : 1u);
        if (s->number != first+i || !s->root || !(s->root->radius > 0.0f) ||
            s->frames != frames || s->nodes != nodes)
            return -EBADMSG;
    }
    for (unsigned i = 0; i < count; ++i) {
        int slot = DOTR_MAP_FIRST+i;
        const dotr_battle_slot_t *s = slots+i;
        struct DotrModelLoadObject *obj = (void *)modelSlots[slot];
        lSzModel_Clean(slot);
        obj->node = NULL;
        obj->desc = NULL;
        obj->level = s->nodes;
        dotr_szmodel_set_load_bounds(obj, s->root->center, s->root->radius);
        const uint32_t clips[8] = {s->frames};
        dotr_szmodel_set_retained_motion(slot, s->frames ? clips : NULL);
        obj->index = slot;
    }
    return 0;
}

int dotr_szmodel_map_retire(const void *owner) {
    if (!owner || owner != map_owner)
        return -ESTALE;
    const int count = map_set ? DOTR_MAP_COUNT : DOTR_LATE_STONE_COUNT;
    for (int i = DOTR_MAP_FIRST; i < DOTR_MAP_FIRST + count; ++i) {
        struct DotrModelLoadObject *obj = (void *)modelSlots[i];
        SzModel_SetDrawFlag(i, 0);
        obj->index = -1;
        obj->id = 999;
        obj->level = 0;
        dotr_szmodel_set_retained_motion(i, NULL);
    }
    map_owner = NULL;
    return 0;
}

/* Group 4/set 1 resets only nine ordinary actors (20..28). The viewer
 * monster is a separate booking. Keep the non-drawn sixth room number
 * and the other empty event slots hidden from lMain_LoadModel too. */
static const int viewer_slots[DOTR_VIEWER_VISIBLE] = {29,34,35,36,37,38};

int dotr_szmodel_viewer_supported(unsigned xax) {
    return xax < 0x356 && model_physical_id(xax) == 0;
}

int dotr_szmodel_viewer_reserve(unsigned xax) {
    if (!dotr_szmodel_viewer_supported(xax))
        return -ENOENT;
    if (viewer_claim || opening_stones || battle_owner || map_owner)
        return -EBUSY;
#ifdef DOTR_DREAMCAST_PRACTICE_ACTORS
    if (dotr_practice_mode_active())
        return -EBUSY;
#endif
    /* Check the full merge mask before any registry or model changes.
     * Don't enter Preset's synchronous file pump on a pending model. */
    for (int i = 0; i < 84; ++i) {
        if (i >= 30 && i < 34)
            continue;
        if (!modelSlots[i] || busy_001E7E70(modelSlots[i]))
            return -EAGAIN;
#ifdef DOTR_DREAMCAST_PRACTICE_ACTORS
        if (dotr_practice_actor_game_owns(i))
            return -EBUSY;
#endif
    }
    if (SzModel_GetModelType(29) != 4)
        return -ESTALE;
    int rc = load_model_merge(4, 1, 1, reserve_practice_merge, NULL);
    if (rc || !SzModel_Preset(29, -1, xax))
        return rc < 0 ? rc : -EIO;
    viewer_claim = xax + 1;
    for (int i = 29; i < 74; ++i)
        if (viewer_owns(i))
            ((Flags_001E7E70 *)&modelSlots[i]->lv[0x2C])->pending = 0;
    return 0;
}

int dotr_szmodel_viewer_publish(unsigned xax, const float pivot[3],
                                const dotr_model_node_sphere_t *const roots[DOTR_VIEWER_VISIBLE],
                                const uint32_t nodes[DOTR_VIEWER_VISIBLE],
                                const uint32_t frames[DOTR_VIEWER_VISIBLE]) {
    static const uint32_t expected[] = {61,0,601,151,4001,601};
    static const uint32_t references[] = {131,1,2,11,3,2};
    if (!viewer_claim || viewer_claim - 1 != xax)
        return -ESTALE;
    if (!pivot || !roots || !nodes || !frames)
        return -EINVAL;
    for (int i = 0; i < 3; ++i)
        if (!__builtin_isfinite(pivot[i]))
            return -EBADMSG;
    for (int i = 0; i < DOTR_VIEWER_VISIBLE; ++i) {
        const struct DotrModelLoadObject *obj = (const void *)modelSlots[viewer_slots[i]];
        if (!obj || obj->base || obj->loading || obj->index >= 0 ||
            obj->kind != (i ? 7 : 4) || obj->id != (i ? 99 + i : (int)xax))
            return -ESTALE;
        if (!roots[i] || !(roots[i]->radius > 0) || !__builtin_isfinite(roots[i]->radius) ||
            nodes[i] != references[i] || frames[i] != expected[i])
            return -EBADMSG;
        for (int j = 0; j < 3; ++j)
            if (!__builtin_isfinite(roots[i]->center[j]))
                return -EBADMSG;
    }
    /* This is the same module prefetch as the packed kind-4 callback.
     * No standby bit is visible if its owner refuses the request. */
    if (!SzEffect_LoadModule(1, xax, 0, NULL))
        return -EIO;
    __builtin_memcpy(viewer_pivot, pivot, sizeof(viewer_pivot));
    for (int i = 0; i < DOTR_VIEWER_VISIBLE; ++i) {
        const int slot = viewer_slots[i];
        struct DotrModelLoadObject *obj = (void *)modelSlots[slot];
        lSzModel_Clean(slot);
        dotr_szmodel_set_load_bounds(obj, roots[i]->center, roots[i]->radius);
        obj->node = NULL;
        obj->desc = NULL;
        obj->level = (s8)nodes[i]; /* SzModel_GetRefNum reads this byte unsigned. */
        if (!i) {
            obj->loaded_id = obj->id;
            obj->look = gSzDuel_Camera[AlternateCardIds[xax]] & 0x3fff;
        }
        const uint32_t clips[8] = {frames[i]};
        dotr_szmodel_set_retained_motion(slot, frames[i] ? clips : NULL);
        obj->index = slot;
    }
    return 0;
}

int dotr_szmodel_viewer_retire(unsigned xax) {
    if (!viewer_claim || viewer_claim - 1 != xax)
        return -ESTALE;
    viewer_claim = 0;
    for (int i = 0; i < DOTR_VIEWER_VISIBLE; ++i) {
        int slot = viewer_slots[i];
        struct DotrModelLoadObject *obj = (void *)modelSlots[slot];
        if (obj->index >= 0) {
            obj->index = -1;
            dotr_szmodel_set_retained_motion(slot, NULL);
            if (!i)
                SzView_FreeRequest(0, 1);
        }
    }
    SzModel_Preset(29, -1, 999);
    for (int slot = 34; slot < 74; ++slot)
        SzModel_Preset(slot, -1, 999);
    return 0;
}
static const s16 opening_ids[DOTR_OPENING_STONE_SLOTS] = {400,401,402,404,405,407,408,409};

int dotr_szmodel_opening_publish(const dotr_model_node_sphere_t *const roots[DOTR_OPENING_STONE_SLOTS],
                                 uint32_t motion_frames) {
    if (!roots || motion_frames != 501)
        return -EINVAL;
    if (opening_stones)
        return -EBUSY;
    for (unsigned i = 0; i < OPENING_EVENT_SLOTS; i++) {
        const int slot = OPENING_STONE_FIRST + i;
        const struct DotrModelLoadObject *obj = (const void *)modelSlots[slot];
        const bool live = i < DOTR_OPENING_STONE_SLOTS;
        if (!obj || obj->base || obj->loading || obj->index >= 0 || obj->kind != 7 ||
            obj->id != (live ? opening_ids[i] : 999))
            return -ESTALE;
        if (live && (!roots[i] || !(roots[i]->radius > 0.0f)))
            return -EBADMSG;
    }
    for (unsigned i = 0; i < DOTR_OPENING_STONE_SLOTS; i++) {
        const int slot = OPENING_STONE_FIRST + i;
        struct DotrModelLoadObject *obj = (void *)modelSlots[slot];
        lSzModel_Clean(slot);
        dotr_szmodel_set_load_bounds(obj, roots[i]->center, roots[i]->radius);
        obj->node = NULL;
        obj->desc = NULL;
        obj->level = i == 3 ? 2 : 1;
        for (unsigned clip = 0; clip < 8; clip++)
            modelSlots[slot]->vals[clip] = 1;
        if (i == 3) {
            const uint32_t clips[8] = {motion_frames};
            dotr_szmodel_set_retained_motion(slot, clips);
        } else {
            dotr_szmodel_set_retained_motion(slot, NULL);
        }
        obj->index = slot;
        opening_stones |= 1u << i;
    }
    for (unsigned i = 0; i < OPENING_EVENT_SLOTS; i++)
        ((Flags_001E7F70 *)((u8 *)modelSlots[OPENING_STONE_FIRST + i] + 0x20C))->pending = 0;
    return 0;
}

static void retire_opening_stone(int slot) {
    const unsigned i = (unsigned)slot - OPENING_STONE_FIRST;
    if (i >= DOTR_OPENING_STONE_SLOTS || !(opening_stones & (1u << i)))
        return;
    struct DotrModelLoadObject *obj = (void *)modelSlots[slot];
    if (obj)
        obj->index = -1;
    dotr_szmodel_set_retained_motion(slot, NULL);
    opening_stones &= ~(1u << i);
}

void dotr_szmodel_opening_retire(void) {
    for (unsigned i = 0; i < DOTR_OPENING_STONE_SLOTS; i++)
        retire_opening_stone(OPENING_STONE_FIRST + i);
}

int dotr_szmodel_battle_actor_ready(int slot, unsigned card) {
#ifdef DOTR_DREAMCAST_PRACTICE_ACTORS
    if (slot < 20 || slot > 31 || card >= 683)
        return -EINVAL;
    const struct DotrModelLoadObject *obj = (const void *)modelSlots[slot];
    if (!obj || obj->kind != (slot < 30 ? 4 : 5) ||
        model_physical_id(obj->id) != (int)card)
        return -ESTALE;
    /* lMain_LoadModel consumes Preset before the native owner takes over.
     * Visibility isn't readiness: battle init clears every draw flag. */
    if (((const Fields_001E8780 *)obj)->loading) {
        dotr_szmodel_request_board_actor(slot);
        return -EAGAIN;
    }
    const int status = dotr_practice_actor_game_status(slot);
    if (status) return status;
    return obj->index == slot && obj->loaded_id == obj->id ? 0 : -ESTALE;
#else
    (void)slot;
    (void)card;
    return -ENOTSUP;
#endif
}

#ifdef DOTR_DREAMCAST_PRACTICE_ACTORS
static float actor_pivot[DOTR_SUMMON_SLOT - 20 + 1][3];
_Static_assert(__builtin_offsetof(struct DotrModelLoadObject, level) == 0x1fe,
               "reference traversal count");

int dotr_szmodel_publish_practice_actor(int slot, unsigned xax,
                                        const dotr_model_node_sphere_t *root,
                                        size_t nodes, const float pivot[3],
                                        const uint32_t frame_counts[8]) {
    if (slot < 20 || slot > DOTR_SUMMON_SLOT || !pivot || nodes < 2 || nodes > 255 ||
        !dotr_practice_actor_game_owns(slot) || !modelSlots[slot])
        return 0;
    struct DotrModelLoadObject *obj = (void *)modelSlots[slot];
    const int summon = slot == DOTR_SUMMON_SLOT && obj->kind == 6 && xax == DOTR_SUMMON_XAX;
    if ((obj->kind != 4 && obj->kind != 5 && !summon) || obj->id != xax || obj->base || !frame_counts[0])
        return 0;
    if (!lSzModel_Clean(slot) || !dotr_szmodel_publish_retained_bounds(slot, root) ||
        !dotr_szmodel_set_retained_motion(slot, frame_counts))
        return 0;
    __builtin_memcpy(actor_pivot[slot - 20], pivot, sizeof(actor_pivot[0]));
    obj->level = (s8)nodes;
    obj->loaded_id = obj->id;
    obj->look = gSzDuel_Camera[AlternateCardIds[obj->id]] & 0x3fff;
    obj->loading = 0;
    obj->index = slot;
    SzEffect_LoadModule(1, obj->id, 0, NULL);
    return 1;
}

/* Only called on a held board slot. The center uses traversal node 1;
 * parents precede children, so the highest active request closes the prefix. */
size_t dotr_szmodel_actor_coordinate_nodes(int slot, size_t nodes) {
    const u8 *state = (const u8 *)modelSlots[slot];
    if (!(state[0x20c] & 0x40) || motionBlurMode)
        return 0;
    unsigned last = state[0x1f0];
    if (!last || last >= nodes)
        last = 1;
    for (unsigned i = 0; i < 8; ++i) {
        unsigned node = state[0x1b0 + 2*i];
        if (node > last && node < nodes)
            last = node;
    }
    return last + 1;
}

/* Match the normal draw's GetAnyCoordinate results without rewalking the
 * skeleton. IDs are traversal numbers, not palette joint indices. */
int dotr_szmodel_actor_coordinates(int slot, const dotr_model_pose_t *pose,
                                   size_t nodes, const float root_view[4], const float inverse[16]) {
    if (slot < 20 || slot > DOTR_SUMMON_SLOT || !dotr_practice_actor_game_owns(slot))
        return -ESTALE;
    struct DotrModelLoadObject *obj = (void *)modelSlots[slot];
    if (!obj || obj->index != slot || obj->loaded_id != obj->id || obj->base ||
        nodes < 2 || nodes != (u8)obj->level || !inverse || (!pose && !root_view))
        return -ESTALE;
    u8 *state = (u8 *)obj;
    if (!(state[0x20c] & 0x40) || motionBlurMode)
        return 0;
    float world[4];
    dotr_transform(inverse, pose ? pose[1].position_basis + 12 : root_view, world);
    world[3] = 1.0f;
    __builtin_memcpy(state + 0x80, world, sizeof(world));
    u16 *matrix = (u16 *)(state + 0x1f0);
    *matrix &= 0x7fff;
    unsigned node = (u8)*matrix;
    if (pose && node && node < nodes) {
        dotr_multiply(state + 0x40, inverse, pose[node].position_basis);
        *matrix |= 0x8000;
    }
    u16 *refs = (u16 *)(state + 0x1b0);
    for (unsigned i = 0; i < 8; ++i) {
        refs[i] &= 0x7fff;
        node = (u8)refs[i];
        if (!pose || !node || node >= nodes)
            continue;
        dotr_transform(inverse, pose[node].position_basis + 12, world);
        world[3] = 1.0f;
        __builtin_memcpy(state + 0xa0 + i * 16, world, sizeof(world));
        refs[i] |= 0x8000;
    }
    state[0x20c] |= 0x20;
    return 0;
}

void dotr_szmodel_retire_practice_actor(int slot) {
    if (!dotr_practice_actor_game_owns(slot) || !modelSlots[slot])
        return;
    struct DotrModelLoadObject *obj = (void *)modelSlots[slot];
    obj->index = -1;
    obj->level = 0;
    ((u8 *)obj)[0x20c] &= ~0x20;
    dotr_szmodel_set_retained_motion(slot, NULL);
    SzView_FreeRequest(0, 1);
    s32 *effect = (void *)((u8 *)obj + 0x1EC);
    if (*effect >= 0) {
        SzEffect_Destroy(*effect);
        *effect = -1;
    }
    SzModel_CancelMotionBlur(slot);
}
#endif
#endif

/* A model file has loaded into slot `index`: sets up its nodes, textures and animations. */
void lSzModel_LoadCB(int index)
{
    struct DotrModelLoadObject *obj;
    struct DotrModelLoadNode *node;
    int i;
    index &= 0x3ff;
    if (index < 0 || index >= 84) return;
    obj = D_0031ABB0_1e8bf0[index];
    if (obj == 0) return;
    obj->loading = 0;
    if (obj->base == 0) return;
    obj->index = index;
    

    if (obj->kind != 4) if (obj->kind != 5) if (obj->kind != 6) goto skip;
    {
        obj->loaded_id = obj->id;
        obj->look = gSzDuel_Camera[AlternateCardIds[obj->id]] & 0x3fff;
    }
skip:
    node = (struct DotrModelLoadNode *)(obj->base + obj->desc->node_offset);
    obj->node = node;
    obj->level = obj->desc->flags >> 6;
    lSzModel_GetGNode(index, -1, &obj->desc->gnode_flag);
#ifdef DOTR_DREAMCAST
    const f32 center[3] = {node->x, node->y, node->z};
    dotr_szmodel_set_load_bounds(obj, center, node->radius);
#else
    obj->pos[0] = node->x;
    obj->pos[1] = node->y;
    obj->pos[2] = node->z;
    obj->pos[3] = 1.0f;
    obj->radius = node->radius;
    obj->scale = 40.0f / obj->radius;
    if (obj->scale > 1.0f) obj->scale = 1.0f;
    if (obj->scale < 0.3f) obj->scale = 0.3f;
#endif
    if (obj->heads[obj->motion[0]] == 0) {
        obj->motion[0] = 0;
        for (i = 0; i < 8; i++) {
            if (obj->heads[i] != 0) {
                obj->motion[0] = i;
                break;
            }
        }
    }
    for (i = 1; i < 4; i++) {
        if (obj->motion[i] >= 0 && obj->heads[obj->motion[i]] == 0) {
            obj->motion[i] = obj->motion[0];
        }
    }
    if (obj->kind != 4) if (obj->kind != 5) if (obj->kind != 6) return;
    {
#ifndef DOTR_DREAMCAST
        MODEL_FILE_ENV(D_002CFA17_1e8bf0);
        MODEL_FILE_ENV(D_002CFA2A);
#endif
        ((struct DotrModelLoadHeader *)obj->base)->flags &= ~0x400;
#ifdef DOTR_DREAMCAST
        SzEffect_LoadModule(1, obj->id, 0, NULL);
#else
        func_001F3910_b(1, obj->id, 0);
#endif
    }
}

typedef struct {
    u8 pad0[0xC];
    u16 count;
} Res_001E8E90;

typedef struct {
    u8 pad0[4];
    u32 flags;
} Sub_001E8E90;

typedef struct {
    u8 pad000[0x138];
    Sub_001E8E90 *sub;
    u8 pad13C[0x30];
    Res_001E8E90 *res0;
    Res_001E8E90 *res1;
    u8 pad174[0x8E];
    u16 cur;
    u16 last;
} Obj_001E8E90;

typedef struct {
    u8 pad0[0x14];
    Res_001E8E90 *res;
    u8 pad18[4];
    u32 bits;
} Req_001E8E90;

/* A model's camera file has loaded. */
void lSzModel_LoadCameraCB(void *request, s32 arg1) {
    Req_001E8E90 *req = request;
    s32 second;
    Obj_001E8E90 *obj;
    s32 index;

    index = req->bits & 0x7F;
    second = req->bits & 0x80;
#ifdef DOTR_DREAMCAST
    obj = index < 84 ? (Obj_001E8E90 *)modelSlots[index] : NULL;
    if (!obj || !obj->sub || (arg1 && (!req->res ||
        dotr_model_read_span(request) < sizeof(*req->res) || !req->res->count))) {
        if (arg1) dotr_model_discard_payload(request);
        if (!obj) return;
        arg1 = 0;
    }
#else
    if (index < 0 || index >= 0x54) {
        return;
    }
    obj = (Obj_001E8E90 *)modelSlots[index];
    if (obj == NULL) {
        return;
    }
    if (obj->sub == NULL) {
        SzMem_Free((s32)req->res);
        arg1 = 0;
    }
#endif
    if (arg1 == 0) {
        if (second) {
            obj->res1 = NULL;
        } else {
            obj->res0 = NULL;
        }
        return;
    }
    if (second) {
        obj->res1 = req->res;
        obj->sub->flags &= ~0x100000;
    } else {
        obj->res0 = req->res;
        obj->cur = obj->last = obj->res0->count - 1;
        obj->sub->flags &= ~0x80000;
    }
}

typedef struct {
    s32 data;
    s32 unk04;
    s32 additional;
    s32 resolved;
} Entry_001E8FA0;

/* Binds model slot `index`'s texture file to its model. */
s32 SzModel_BindTextureFile(s32 index) {
    Obj_0031ABB0 *obj;
    Entry_001E8FA0 *entry;
    s32 count;
    s32 i;
    void *directory;
    s32 base;
    u8 *table;

    if ((index < 0) || (index >= 0x54)) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    base = *(s32 *)&obj->pad040[0xF8];
    if (base == 0) {
        return 1;
    }
    directory = *(void **)&obj->pad040[0xFC];
    if (*(s32 *)((u8 *)directory + 0x2C) == 0) {
        return 1;
    }
    i = 0;
    table = (u8 *)(base + *(s32 *)((u8 *)directory + 0x28));
    count = *(s32 *)table;
    entry = (Entry_001E8FA0 *)(table + 0x10);
    for (; i < count; i++, entry++) {
        if (entry->data != 0) {
#ifdef DOTR_DREAMCAST
            /* This member passed model_pack_span before any relocation. */
            entry->data = (u32)base + (u32)entry->data;
            rh2_bind_validated((u32 *)entry->data);
            if (entry->additional) entry->additional = (u32)base + (u32)entry->additional;
#else
            entry->data = *(s32 *)&obj->pad040[0xF8] + entry->data;
            RhText_BindAddress(entry->data);
            if (entry->additional != 0) {
                entry->additional = *(s32 *)&obj->pad040[0xF8] + entry->additional;
            }
#endif
            entry->resolved = 0;
        }
    }
    return 1;
}

typedef int DotrObjectWord;
struct DotrObjPackEntry { DotrObjectWord a; DotrObjectWord b; DotrObjectWord c; DotrObjectWord d; };
struct DotrObjPackDesc { unsigned char unknown_00[0x28]; DotrObjectWord unknown_28; DotrObjectWord unknown_2c; };
struct DotrObjPackTable { int count; int pad[3]; struct DotrObjPackEntry entries[1]; };
struct DotrObjPackView { unsigned char unknown_00[0x138]; DotrObjectWord base; struct DotrObjPackDesc *desc; };
struct DotrResourceSubmitRecord;
struct DotrLoadObject {
    unsigned char unknown_000[312];
    int unknown_138;
    int unknown_13c;
    int main_part;
    int parts[8];
    unsigned char unknown_164[143];
    signed char kind;
    short number;
};
extern struct DotrLoadObject *D_0031ABB0_1e90b0[84];
extern char *D_00292480_1e90b0[];
extern char D_002CFA17_1e90b0[];
extern char D_002CFA30[];
extern char D_002CFA3A[];
extern char D_002CFA3F[];
struct DotrResourceQueueRecord {
    int status;
    short selector;
    short priority;
    unsigned char unknown_008[28];
};
typedef char DotrResourceRecordSizeMustBe36[(sizeof(struct DotrResourceQueueRecord) == 36) ? 1 : -1];
char *func_001FFF90_b(const char *label);
typedef void (*DotrResourceSubmitCallback)(struct DotrResourceSubmitRecord *record, int completed);
struct DotrResourceSubmitRecord {
    int status;
    short selector;
    short priority;
    signed int byte_size : 31;
    signed int flag_008 : 1;
    signed int byte_offset : 31;
    signed int flag_00c : 1;
    signed int unknown_010 : 31;
    signed int sector_mode : 1;
    int unknown_014;
    DotrResourceSubmitCallback callback;
    int unknown_01c;
    int handle;
};
struct DotrResourceQueueRecord *func_001FEC70_b(int type, char *name, int unknown_014, int byte_size,
                                              DotrResourceSubmitCallback callback, int unknown_01c);

/* Loads model slot `index`'s texture file. */
int SzModel_LoadTextureFile(int index)
{
#ifdef DOTR_DREAMCAST
    if ((unsigned)index >= 84 || !modelSlots[index]) return 0;
    struct DotrObjPackView *view = (void *)modelSlots[index];
    struct DotrLoadObject *obj = (void *)view;
    if (!view->base || !view->desc->unknown_2c) return 1;
    char path[64];
    unsigned dir = model_folder(path, sizeof(path), obj->kind, obj->number);
    if (!dir || dir + 16 + 5 > sizeof(path)) return 0;
    u8 *table = (u8 *)view->base + view->desc->unknown_28;
    unsigned count = *(const u32 *)table;
    for (unsigned i = 0; i < count; ++i) {
        struct DotrObjPackEntry *row = (void *)(table + 16 + i * 16);
        const char *name = (const char *)row;
        unsigned n = 0;
        while (n < sizeof(*row) && name[n]) {
            path[dir + n] = name[n];
            ++n;
        }
        row->a = row->c = row->d = 0;
        if (!n) continue;
        __builtin_memcpy(path + dir + n, ".rh2", 5);
        MODEL_READ(index, path, 0, -1, lSzModel_LoadTextureFileCB, row);
        __builtin_memcpy(path + dir + n, ".anm", 5);
        MODEL_READ(index, path, 0, -1, lSzModel_LoadTexAnimFileCB, row);
    }
    return 1;
#else
    char format[128];
    char name[128];
    char anim[128];
    struct DotrLoadObject *obj;
    struct DotrObjPackView *view;
    struct DotrObjPackTable *table;
    struct DotrObjPackEntry *entry;
    char *base;
    int number;
    int count;
    int i;
    char *kind;
    

    if (index < 0 || index >= 84) {
        return 0;
    }
    obj = D_0031ABB0_1e90b0[index];
    if (obj == 0) {
        return 0;
    }
    base = MODEL_FILE_ENV(D_002CFA17_1e90b0);
    number = obj->number;
    view = (struct DotrObjPackView *)obj;
    if (view->base == 0) {
        return 1;
    }
    if (view->desc->unknown_2c == 0) {
        return 1;
    }
    kind = D_00292480_1e90b0[obj->kind];
    table = (struct DotrObjPackTable *)(view->base + view->desc->unknown_28);
    count = table->count;
    entry = table->entries;
    func_0019B648(format, D_002CFA30, base, kind);
    for (i = 0; i < count; i++) {
        func_0019B648(name, format, number, &entry[i]);
        func_0019B9D0(name, D_002CFA3A);
        func_0019B648(anim, format, number, &entry[i]);
        func_0019B9D0(anim, D_002CFA3F);
        entry[i].a = 0;
        entry[i].c = 0;
        entry[i].d = 0;
        func_001FEC70_b(index, name, 0, -1, lSzModel_LoadTextureFileCB, ((unsigned int)(DotrObjectWord)entry & 0x3ffffff) | ((i & 0x3f) << 26));
        func_001FEC70_b(index, anim, 0, -1, lSzModel_LoadTexAnimFileCB, ((unsigned int)(DotrObjectWord)entry & 0x3ffffff) | ((i & 0x3f) << 26));
    }
    return 1;
#endif
}

typedef struct Object_001E9280 {
    u8 pad_00[0x14];
    s32 value;
    u8 pad_18[4];
    s32 packed;
} Object_001E9280;

#ifdef DOTR_DREAMCAST
static void model_texture_complete(u32 *r, int ok) {
    if (!ok) return; /* Failed transfer: still owned by the queue. */
    s32 *dest = (s32 *)r[7];
    if (!dest || !rh2_bind((u32 *)r[5], dotr_model_read_span(r))) {
        dotr_model_discard_payload(r);
        return;
    }
    *dest = (s32)r[5];
}
#endif

/* A texture file has loaded (`ok`): binds it. */
void lSzModel_LoadTextureFileCB(void *request, s32 ok) {
#ifdef DOTR_DREAMCAST
    model_texture_complete(request, ok);
#else
    Object_001E9280 *object = request;
    s32 packed = object->packed;
    s32 *entry = (s32 *)(packed & 0x03FFFFFF);

    packed >>= 26;
    if (ok != 0) {
        entry = (s32 *)((u8 *)entry + packed * 0x10);
        *entry = object->value;
        RhText_BindAddress(*entry);
    }
#endif
}

typedef struct Slot_001E92C0 {
    s32 key;
    s32 unk04;
    u8 *data;
    s32 unk0C;
} Slot_001E92C0;

typedef struct State_001E92C0 {
    u8 unk00[8];
    signed int length : 31;
    unsigned int flag : 1;
#ifdef DOTR_DREAMCAST
    u8 unk0C[4];
    signed int transferred : 31;
    unsigned int sector : 1;
#else
    u8 unk0C[8];
#endif
    u8 *data;
    u8 unk18[4];
    s32 packed;
} State_001E92C0;

#ifdef DOTR_DREAMCAST
static u8 *model_texanim_span(s32 key, const u8 *text, u32 length);
#endif

/* A texture animation file has loaded (`ok`): converts it. */
void lSzModel_LoadTexAnimFileCB(void *request, s32 ok) {
    MODEL_EE_DECL(void SzMem_Free(u8 *);)
    Slot_001E92C0 *slot;
    u8 *buffer;
    s32 index;
    State_001E92C0 *state = request;

#ifdef DOTR_DREAMCAST
    slot = (Slot_001E92C0 *)state->packed;
    /* The file queue owns a failed request. On success this callback owns
     * the payload, including when the companion texture did not load. */
    if (!ok) return;
    buffer = state->data;
    if (slot) slot->data = state->transferred > 0 && state->transferred <= state->length ?
        model_texanim_span(slot->key, buffer, (u32)state->transferred) : NULL;
    if (buffer) MODEL_FREE_PTR(buffer);
#else
    slot = (Slot_001E92C0 *)(state->packed & 0x3FFFFFF);
    index = state->packed >> 26;
    if (ok != 0) {
        slot += index;
        slot->data = state->data;
        buffer = slot->data;
        if (buffer != NULL) {
            buffer[state->length - 1] = 0;
            slot->data = lSzModel_TexAnimConv(slot->key, buffer);
            MODEL_FREE_PTR(buffer);
        }
    }
#endif
}

typedef union B3_001E9340 {
    u8 raw;
    struct {
        s8 a : 2;
        s8 b : 6;
    } s;
    struct {
        u8 c : 1;
        u8 : 7;
    } u;
} B3_001E9340;

typedef union V6_001E9340 {
    u16 w;
    struct {
        u8 lo;
        u8 hi;
    } b;
} V6_001E9340;

typedef struct Entry_001E9340 {
    u8 last : 1;
    u8 plain : 1;
    u8 kind : 3;
    u8 align : 3;
    u8 mask;
    u8 lo : 4;
    u8 hi : 4;
    B3_001E9340 b3;
    u16 v4;
    V6_001E9340 v6;
    u16 x8;
    u16 xA;
    u16 xC;
    u16 xE;
    u16 x10;
    u16 x12;
    s32 x14;
} Entry_001E9340;

typedef struct Hdr_001E9340 {
    u8 pad[0x44];
    u16 w;
    u16 h;
} Hdr_001E9340;

#define MAX_001E9340(a, b) ((a) > (b) ? (a) : (b))
#define MIN_001E9340(a, b) ((a) < (b) ? (a) : (b))
#define CLAMP_001E9340(x, lo, hi) MIN_001E9340(MAX_001E9340(x, lo), hi)

extern char D_002CFA72[];
extern char D_002CFA75[];
extern char D_002CFAA2[];
extern char D_002CFAC2[];
extern char D_002CFAF2[];
extern char D_002CFB16[];
extern char D_002CFB18[];
extern char D_002CFB32[];
extern char D_002CFB34[];
extern char D_002CFB3A[];
extern char D_002CFB3C[];
extern char D_002CFB40[];
extern char D_002CFB45[];
extern char D_002CFB4B[];
extern char D_002CFB4D[];
extern char *texAnimModeNames[]; /* original: apchMode */

/* All four animation formats use only %d and %[^:]. Use Newlib's
 * integer scanner on SH-4 so loose scripts don't pull in strtod. */
#if defined(DOTR_DREAMCAST) && defined(__sh__)
extern int siscanf(const char *, const char *, ...);
#define TEXANIM_SCAN siscanf
#else
#define TEXANIM_SCAN sscanf
#endif

/* Converts a texture animation text file into the game's table (its key words: mode, frames, loops...). */
#ifdef DOTR_DREAMCAST
/* Split CR/LF records in the actual request span. Ignore padding past NUL.
 * Bound each scanset before handing the line to the retail format strings. */
static const u8 *texanim_line(const u8 **at, const u8 *end, u32 *length) {
    const u8 *s = *at;
    while (s < end && *s) {
        const u8 *start = s;
        u32 field = 0;
        int fits = 1;
        while (s < end && *s && *s != '\r' && *s != '\n') {
            if (*s++ == ':') field = 0;
            else if (++field >= 0x80) fits = 0;
        }
        *length = (u32)(s - start);
        while (s < end && (*s == '\r' || *s == '\n')) ++s;
        *at = s;
        if (*length && *length < 0x400 && *start != '#' && fits) return start;
    }
    return NULL;
}
u8 *lSzModel_TexAnimConv(s32 out, u8 *text) {
    return text ? model_texanim_span(out,text,func_0019BEF0((char *)text)) : NULL;
}
static u8 *model_texanim_span(s32 out, const u8 *text, u32 length) {
    const u8 *at = text, *row, *end;
    u32 rowlen;
#else
u8 *lSzModel_TexAnimConv(s32 out, u8 *text) {
#endif
    char buf[0x400];
    char name[0x80];
    char flags[0x80];
    char place[0x80];
    char size[0x80];
    s32 x8;
    s32 xA;
    s32 xC;
    s32 xE;
    s32 x10;
    s32 x12;
    s32 a4;
    s32 b4;
    s32 b6;
    s32 c4;
    s32 c6;
    s32 d4;
    s32 d6;
    s32 e4;
    s32 e6;
    s32 sizeX;
    s32 sizeY;
    s32 count;
    s32 i;
    s32 kind;
    char **names;
    char *c;
    char *line;
    Entry_001E9340 *e;
    char *p;
    Entry_001E9340 *entries;
    char *tok;
    Hdr_001E9340 *hdr;

    line = buf;
#ifdef DOTR_DREAMCAST
    if (!out || !text || !length) return NULL;
    end = text + length;
    hdr = (Hdr_001E9340 *)((u8 *)out + 0x10);
    if (!hdr->w || !hdr->h) return NULL;
    count = 0;
    while (texanim_line(&at,end,&rowlen)) {
        if (count == 0x7fffffff / sizeof(*entries)) return NULL;
        ++count;
    }
    if (!count || !(entries = (Entry_001E9340 *)SzMem_Alloc(count * sizeof(*entries)))) return NULL;
    at = text;
#else
    hdr = (Hdr_001E9340 *)(out + 0x10);
    p = line;
    count = 0;
    tok = func_0019D430((char *)text, D_002CFA72);
    while (tok != NULL) {
        if (*(u8 *)tok != '#') {
            func_0019BDD8(p, tok);
            p += func_0019BEF0(tok) + 1;
            count++;
        }
        tok = func_0019D430(NULL, D_002CFA72);
    }
    entries = count > 0 ? (Entry_001E9340 *)SzMem_Alloc(count * 24) : NULL;
    if (entries == NULL) {
        e = (Entry_001E9340 *)text;
        e->last = 1;
        e->lo = 0;
        e->hi = 0;
        return 0;
    }
#endif
    e = entries;
    for (i = 0; i < count; i++) {
#ifdef DOTR_DREAMCAST
        row = texanim_line(&at,end,&rowlen);
        if (!row) break;
        __builtin_memcpy(buf,row,rowlen);
        buf[rowlen] = 0;
        *e = (Entry_001E9340){0};
        name[0] = 0;
        size[0] = '1'; size[1] = 0; /* SHOT records have no grid field. */
#endif
        e->last = 1;
        e->lo = 0;
        e->hi = 0;
        kind = 0;
        names = texAnimModeNames;
        do {
            if (strncasecmp(line, *names, func_0019BEF0(*names)) == 0) {
                break;
            }
            kind++;
            names++;
        } while (kind < 7);
        switch (kind) {
        case 0:
        case 1:
            if (TEXANIM_SCAN(line, D_002CFA75, name, flags, place, size, &a4, &x8, &xA, &xC, &xE, &x10, &x12) < 11) {
                MODEL_LOG(D_002CFAA2, name);
                goto next;
            }
            e->b3.raw = 0;
            e->v4 = CLAMP_001E9340(a4, 1, 0xFFFF);
            break;
        case 2:
        case 3:
            if (TEXANIM_SCAN(line, D_002CFAC2, name, flags, place, size, &b4, &b6, &x8, &xA, &xC, &xE, &x10, &x12) < 12) {
                MODEL_LOG(D_002CFAA2, name);
                goto next;
            }
            e->b3.s.a = 1;
            e->b3.s.b = 0;
            e->v4 = CLAMP_001E9340(b4, 1, 0xFFFF);
            e->v6.w = CLAMP_001E9340(b6, 1, 0xFFFF);
            break;
        case 6:
            if (TEXANIM_SCAN(line, D_002CFAF2, name, flags, &c4, &c6, &x8, &xA, &xC, &xE, &x10, &x12) < 10) {
                MODEL_LOG(D_002CFAA2, name);
                goto next;
            }
            func_0019BDD8(place, D_002CFB16);
            e->b3.u.c = 0;
            e->v4 = CLAMP_001E9340(c4, 1, 0xFFFF);
            e->v6.b.lo = CLAMP_001E9340(c6, 0, 0xFF);
            e->v6.b.hi = 0;
            break;
        case 5:
            if (TEXANIM_SCAN(line, D_002CFAF2, name, flags, &d4, &d6, &x8, &xA, &xC, &xE, &x10, &x12) < 10) {
                MODEL_LOG(D_002CFAA2, name);
                goto next;
            }
            func_0019BDD8(place, D_002CFB16);
            e->b3.u.c = 0;
            e->v4 = CLAMP_001E9340(d4, 1, 0xFFFF);
            e->v6.b.lo = CLAMP_001E9340(d6, 0, 0xFF);
            e->v6.b.hi = 0;
            break;
        case 4:
            if (TEXANIM_SCAN(line, D_002CFAF2, name, flags, &e4, &e6, &x8, &xA, &xC, &xE, &x10, &x12) < 10) {
                MODEL_LOG(D_002CFAA2, name);
                goto next;
            }
            func_0019BDD8(place, D_002CFB16);
            e->v4 = CLAMP_001E9340(e4, 1, 0xFFFF);
            e->v6.w = CLAMP_001E9340(e6, 1, 0xFFFF);
            break;
        default:
            MODEL_LOG(D_002CFB18);
            goto next;
        }
        e->kind = kind;
        e->align = 0;
        if (strcasecmp(place, D_002CFB16) == 0) {
            e->align = 0;
        } else if (strcasecmp(place, D_002CFB32) == 0) {
            e->align = 1;
        } else if (strcasecmp(place, D_002CFB34) == 0) {
            e->align = 2;
        } else if (strcasecmp(place, D_002CFB34 + 3) == 0) {
            e->align = 3;
        } else if (strcasecmp(place, D_002CFB3A) == 0) {
            e->align = 0;
        } else if (strcasecmp(place, D_002CFB3C) == 0) {
            e->align = 1;
        } else if (strcasecmp(place, D_002CFB3C + 2) == 0) {
            e->align = 2;
        } else if (strcasecmp(place, D_002CFB40) == 0) {
            e->align = 3;
        } else if (strcasecmp(place, D_002CFB40 + 2) == 0) {
            e->align = 4;
        }
        e->lo = 1;
        e->hi = 1;
        switch (e->align) {
        case 0:
        case 2:
            e->lo = CLAMP_001E9340(atoi(size), 1, 0xF);
            break;
        case 1:
        case 3:
            e->hi = CLAMP_001E9340(atoi(size), 1, 0xF);
            break;
        case 4:
            sizeX = 1;
            sizeY = 1;
            TEXANIM_SCAN(size, D_002CFB45, &sizeX, &sizeY);
            e->lo = CLAMP_001E9340(sizeX, 1, 0xF);
            e->hi = CLAMP_001E9340(sizeY, 1, 0xF);
            break;
        }
        e->mask = 0;
        e->plain = 1;
        if (MODEL_COMPARE(flags, D_002CFB4B) == 0) {
            e->mask = 0xFF;
            e->plain = 0;
        } else if (MODEL_COMPARE(flags, D_002CFB4D) == 0) {
            e->mask = 0xFF;
        } else {
            kind = 0;
            if (kind < (u32)func_0019BEF0(flags)) {
                c = flags;
                do {
                    if (*c >= 'A' && *c < 'I') {
                        e->mask |= 1 << (*(u8 *)c - 'A');
                        e->plain = 0;
                    } else if (*c >= 'a' && *c < 'i') {
                        e->mask |= 1 << (*(u8 *)c - 'a');
                    }
                    c++;
                    kind++;
                } while (kind < (u32)func_0019BEF0(flags));
            }
        }
        e->last = (i + 1 >= count) ? 1 : 0;
        e->x8 = CLAMP_001E9340(x8, 1, hdr->w);
        e->xA = CLAMP_001E9340(xA, 1, hdr->h);
        e->xC = CLAMP_001E9340(xC, 0, hdr->w - 1);
        e->xE = CLAMP_001E9340(xE, 0, hdr->h - 1);
        e->x10 = CLAMP_001E9340(x10, 0, hdr->w - 1);
        e->x12 = CLAMP_001E9340(x12, 0, hdr->h - 1);
        e->x14 = 0;
        e++;
    next:
#ifndef DOTR_DREAMCAST
        line += func_0019BEF0(line) + 1;
#else
        ;
#endif
    }
#ifdef DOTR_DREAMCAST
    if (e == entries) {
        MODEL_FREE_PTR(entries);
        return NULL;
    }
    e[-1].last = 1;
#endif
    return (u8 *)entries;
}
#undef TEXANIM_SCAN

/* Loads model slot `index`'s two effect texture files. */
s32 SzModel_LoadEffectTextureFile(s32 index) {
#ifdef DOTR_DREAMCAST
    if ((unsigned)index >= 84 || !modelSlots[index]) return 0;
    struct DotrLoadObject *obj = (void *)modelSlots[index];
    if (!obj->unknown_138) return 1;
    char path[64];
    unsigned dir = model_folder(path, sizeof(path), obj->kind, obj->number);
    if (!dir || dir + sizeof("TEX/B000_0.rh2") > sizeof(path) ||
        (unsigned)obj->number >= 1000) return 0;
    char *leaf = path + dir;
    __builtin_memcpy(leaf, "TEX/M000.rh2", sizeof("TEX/M000.rh2"));
    unsigned number = obj->number;
    for (int i = 7; i >= 5; --i, number /= 10) leaf[i] = '0' + number % 10;
    obj->main_part = 0;
    MODEL_READ(index, path, 0, -1, lSzModel_LoadEffectTextureFileCB, &obj->main_part);
    leaf[4] = 'B';
    __builtin_memcpy(leaf + 8, "_0.rh2", sizeof("_0.rh2"));
    for (unsigned i = 0; i < 8; ++i) {
        obj->parts[i] = 0;
        leaf[9] = '0' + i;
        MODEL_READ(index, path, 0, -1, lSzModel_LoadEffectTextureFileCB, &obj->parts[i]);
    }
    return 1;
#else
    extern u8 D_002CFA17[];
    extern u8 D_002CFB4F[];
    extern u8 D_002CFB64[];
    extern s32 modelFolderNames[];
    MODEL_EE_DECL(extern void func_0019B648();)
    extern s32 SzFile_ReadRequest();
    u8 buf1[0x80];
    u8 buf2[0x80];
    s32 s0;
    s32 s1;
    u8 *obj;
    s32 s4;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = (u8 *)modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    s0 = (s32)SzFile_GetEnv((s32)D_002CFA17);
    s1 = *(s16 *)(obj + 0x1F4);
    if (*(s32 *)(obj + 0x138) == 0) {
        return 1;
    }
    s4 = modelFolderNames[*(s8 *)(obj + 0x1F3)];
    *(s32 *)(obj + 0x140) = 0;
    func_0019B648(buf1, D_002CFB4F, s0, s4);
    func_0019B648(buf2, buf1, s1, s1);
    MODEL_READ(index, buf2, 0, -1, lSzModel_LoadEffectTextureFileCB, (s32)(obj + 0x140));
    func_0019B648(buf1, D_002CFB64, s0, s4);
    s0 = 0;
    do {
        *(s32 *)(obj + 0x144) = 0;
        func_0019B648(buf2, buf1, s1, s1, s0);
        MODEL_READ(index, buf2, 0, -1, lSzModel_LoadEffectTextureFileCB, (s32)(obj + 0x144));
        s0 += 1;
        obj += 4;
    } while (s0 < 8);
    return 1;
#endif
}

/* An effect texture file has loaded (`ok`): binds it. */
void lSzModel_LoadEffectTextureFileCB(void *request, s32 ok) {
#ifdef DOTR_DREAMCAST
    model_texture_complete(request, ok);
#else
    s32 *dest;

    dest = *(s32 **)((u8 *)request + 0x1C);
    if (ok != 0) {
        *dest = *(s32 *)((u8 *)request + 0x14);
        RhText_BindAddress(*dest);
    }
#endif
}

#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_MODEL_REFERENCE)
typedef struct {
    s32 id;
    s32 unused;
    s32 enabled;
    s32 count;
} Entry_001EA2A0;

typedef struct {
    u8 unused[0x28];
    s32 offset;
    s32 present;
} Header_001EA2A0;

/* Loads a model's textures into GS memory at `current` (and its texture animation's current frame). */
s32 SzModel_LoadTexture_Pipe(s32 current, s32 object, void *data, s32 *size) {
    MODEL_EE_DECL(extern s32 SzText_InitClutManage();)
    s32 cursor;
    s32 count;
    s32 index;
    Entry_001EA2A0 *entry;
    s32 base;
    s32 entry_size;
    s32 *table;
    Header_001EA2A0 *header;

    if (size != NULL) {
        *size = 0;
    }
    if (data == NULL) {
        return current;
    }
    header = (Header_001EA2A0 *)((u8 *)data + 0x10);
    if (header->present == 0) {
        return current;
    }
    table = (s32 *)((u8 *)data + header->offset);
    count = *table;
    entry = (Entry_001EA2A0 *)((u8 *)table + 0x10);
    base = cursor = RhBase_GetUserGsAddress();
    cursor += SzText_InitClutManage(cursor, 2);
    for (index = 0; index < count; index++, entry++) {
        if (entry->id != 0) {
            current = SzText_Load_Pipe(current, entry->id, cursor, (s32)&entry_size);
            if (entry->enabled != 0 && SzModel_GetPauseFlag(object) == 0 && SzModel_GetStoneFlag(object) == 0) {
                current = SzModel_LoadTexAnim_Pipe(current, object, cursor, entry);
                entry->count++;
            }
            cursor += entry_size;
        }
    }
    if (size != NULL) {
        *size = cursor - base;
    }
    return RhText_SetTextureFlush(current);
}

typedef int DotrTexAnimWord;
#ifdef DOTR_DREAMCAST
typedef u64 DotrTexAnimLong;
#else
typedef unsigned long DotrTexAnimLong;
#endif
struct DotrTexAnimTexture {
    char unknown_00[0x40];
    unsigned short psm;         
    unsigned short unknown_42;
    unsigned short width;       
};
struct DotrTexAnimHead {
    char unknown_00[16];
    struct DotrTexAnimTexture tex;
};
struct DotrTexAnimEntry {
    unsigned char last : 1;     
    unsigned char count : 1;    
    unsigned char type : 3;     
    unsigned char mode : 3;     
    unsigned char mask;         
    unsigned char cols : 4;     
    unsigned char rows : 4;
    union {
        signed char cell;       
        struct {
            signed char dir : 2;
            signed char pos : 6;
        } swing;                
        struct {
            unsigned char on : 1;
        } gate;                 
    } u3;                       
    union {
        struct {
            unsigned short a, b;
        } h;
        struct {
            unsigned short a;
            unsigned char limit, time;
        } b;
    } u4;                       
    unsigned short w, h;        
    unsigned short sx, sy;      
    unsigned short dx, dy;      
    int counter;                
};
struct DotrTexAnimRecord {
    struct DotrTexAnimHead *head;
    int unknown_4;
    struct DotrTexAnimEntry *entries;
};
extern int func_001F13F0_b(int index);

/* Loads the current frame of a model's texture animation. */
int SzModel_LoadTexAnim_Pipe(int cursor, int index, int position, void *record_v)
{
    struct DotrTexAnimRecord * record = record_v;
    struct DotrTexAnimEntry *e;
    DotrTexAnimLong *p = (DotrTexAnimLong *)cursor;
    DotrTexAnimLong *start;
    struct DotrTexAnimTexture *tex;
    int n;
    int step;
    int last;
    int cells;
    int anim;
    unsigned int frame;
    int cell;

    tex = &record->head->tex;
    e = record->entries;
    n = tex->width >> 6;
    start = p;
    n = (n > 1) ? n : 1;
    step = SzModel_GetPauseFlag(index) ? 0 : 1;
    for (last = 0; !last; e++) {
        cells = e->cols * e->rows;
#ifdef DOTR_DREAMCAST
        anim = SzModel_GetAnim(index);
#else
        anim = func_001F13F0_b(index);
#endif
        frame = func_001A23B0(SzModel_GetAnimFrame(index));
        cell = 0;
        if (e->count) {
            frame = e->counter;
            e->counter = frame + step;
        }
        if (e->last) {
            last = 1;
        }
        if (cells == 0) {
            continue;
        }
#ifdef DOTR_DREAMCAST
        if (!(e->mask & (1u << ((u32)anim & 31)))) {
#else
        if (!(e->mask & (1 << anim))) {
#endif
            continue;
        }
        if (e->type == 0 || e->type == 2) {
            cells++;
        }
        switch (e->type) {
        case 0:
        case 1:
        {
            unsigned short span = e->u4.h.a;
            cell = e->u3.cell;
            if (step && frame && frame % span == 0) {
                cell = (cell + 1) % cells;
                e->u3.cell = cell;
            }
            break;
        }
        case 2:
        case 3: {
            unsigned short span;
            int dir = e->u3.swing.dir;
            if (dir > 0) {
                span = e->u4.h.a;
            } else {
                span = e->u4.h.b;
            }
            cell = e->u3.swing.pos;
            if (step && frame && frame % span == 0) {
                cell += dir;
                cell = ((cell > 0 ? cell : 0) < cells - 1) ? (cell > 0 ? cell : 0) : cells - 1;
                e->u3.swing.pos = cell;
                if (cell <= 0 || cell >= cells - 1) {
                    e->u3.swing.dir = -e->u3.swing.dir;
                    e->counter = 1;
                }
            }
            break;
        }
        case 6:
            if (e->u3.gate.on) {
                e->u4.b.time += step;
                if (e->u4.b.time < e->u4.b.limit) {
                    break;
                }
                e->u3.gate.on = 0;
                continue;
            }
            if (frame % e->u4.h.a) {
                continue;
            }
            if (step && e->u4.b.limit) {
                e->u3.gate.on = 1;
                e->u4.b.time = 0;
            }
            break;
        case 5:
            if (e->u3.gate.on) {
                if (frame == e->u4.h.a) {
                    break;
                }
                e->u4.b.time += step;
                if (e->u4.b.time < e->u4.b.limit) {
                    break;
                }
                e->u3.gate.on = 0;
                continue;
            }
            if (frame != e->u4.h.a) {
                continue;
            }
            if (step && e->u4.b.limit) {
                e->u3.gate.on = 1;
                e->u4.b.time = 0;
            }
            break;
        case 4:
            if (frame < e->u4.h.a) {
                continue;
            }
            if (frame > e->u4.h.b) {
                continue;
            }
            break;
        }
        if (e->type == 0 || e->type == 2) {
            if (cell == 0) {
                continue;
            }
            cell--;
        }
        if (e->sx == e->dx && e->sy == e->dy) {
            if (cell == 0) {
                continue;
            }
        }
        if (e->mode == 2 || e->mode == 3) {
            cell = -cell;
        }
        p[1] = 0;
        p[0] = 0;
        ((unsigned char *)p)[3] = 0x10;
        p[2] = 0x1000000000008004;
        p[3] = 0xe;
        p[4] = (DotrTexAnimLong)position | ((DotrTexAnimLong)n << 16) | ((DotrTexAnimLong)tex->psm << 24) | ((DotrTexAnimLong)position << 32) |
               ((DotrTexAnimLong)n << 48) | ((DotrTexAnimLong)tex->psm << 56);
        p[5] = 0x50;
        p[6] = (DotrTexAnimLong)(e->sx + e->w * (cell % e->cols)) | ((DotrTexAnimLong)(e->sy + e->h * (cell / e->cols)) << 16) |
               ((DotrTexAnimLong)e->dx << 32) | ((DotrTexAnimLong)e->dy << 48);
        p[7] = 0x51;
        p[8] = (DotrTexAnimLong)e->w | ((DotrTexAnimLong)e->h << 32);
        p[9] = 0x52;
        p[10] = 2;
        p[11] = 0x53;
        p += 12;
    }
    if (p != start) {
        unsigned short q = ((p - start) >> 1) - 1;
        *(unsigned short *)start = q;
        ((int *)start)[2] = 0x11000000;
        ((int *)start)[3] = q | 0x51000000;
    }
    return (DotrTexAnimWord)p;
}
#endif

/* Debug viewer controls for one object slot: the pad drives animation, camera, light and fog settings
   depending on the viewer page (func_00205150). */

typedef struct DbgFlags_001EAA60 {
    u8 pad[4];
    s32 flags;
} DbgFlags_001EAA60;

typedef struct Digits4_001EAA60 {
    s32 d0, d1, d2, d3;
} Digits4_001EAA60;

typedef struct Digits3_001EAA60 {
    s32 d0, d1, d2;
} Digits3_001EAA60;

typedef struct DbgObj_001EAA60 {
    f32 pos[3];                       /* 0x000 */
    u8 pad00C[0x14];
    s32 rot[3];                       /* 0x020 */
    u8 pad02C[4];
    Vec4f v;                          /* 0x030 */
    u8 pad040[0xE0];
    f32 light[3];                     /* 0x120 */
    u8 col0[4];                       /* 0x12C */
    u8 col1[4];                       /* 0x130 */
    u8 pad134[4];
    DbgFlags_001EAA60 *model;         /* 0x138 */
    u8 pad13C[8];
    s32 parts[8];                     /* 0x144 */
    u8 pad164[8];
    void *anim;                       /* 0x16C */
    u8 pad170[8];
    ObjSlot_0031ABB0 *slots[8];       /* 0x178 */
    f32 speed;                        /* 0x198 */
    f32 frame;                        /* 0x19C */
    u8 pad1A0[0x20];
    u32 vals[8];                      /* 0x1C0 */
    s8 lv[4];                         /* 0x1E0 */
    u8 pad1E4[8];
    s32 sound;                        /* 0x1EC */
    u8 pad1F0[2];
    s8 page;                          /* 0x1F2 */
    s8 kind;                          /* 0x1F3 */
    u8 pad1F4[2];
    u16 num : 14;                     /* 0x1F6 */
    s16 loop : 2;
    u8 fog0 : 2;                      /* 0x1F8 */
    u8 fog1 : 2;
    u8 pad1F8 : 4;
    u8 pad1F9[5];
    u8 count;                         /* 0x1FE */
    u8 pad1FF[3];
    u16 f202;                         /* 0x202 */
    u8 pad204[2];
    u16 f206;                         /* 0x206 */
    u16 f208;                         /* 0x208 */
} DbgObj_001EAA60;

extern u8 icolF[4];
extern u8 icolT[4];
extern u16 wFrame;
extern s32 nCameraCur;
extern s32 nEffCur;
extern Digits4_001EAA60 D_00292F90;
extern Digits4_001EAA60 D_00292FA0;
extern Digits3_001EAA60 D_00292FB0;
extern Digits3_001EAA60 D_00292FC0;
extern char D_002CFA17_2[];
extern char D_002CFB7D[];
extern s32 gSzModel_fRefLock;
extern s32 gSzModel_nRefLock;
extern u16 wAlphaMode;
extern s32 nBlurUse;
extern s32 nBlurCur;
extern s32 nEffCur2;

#define PAD_001EAA60(m, b) func_00203A40(0, m, b)

/* Debug: the model viewer for model slot `index`: moves, turns, scales and colours it, steps its motions, effects
   and camera with the pads. */
s32 SzModel_Act(s32 index) {
    MODEL_EE_DECL(extern s32 func_001EDCB0();)
    MODEL_EE_DECL(extern s32 func_001FECB0();)
    s64 mode;
    DbgObj_001EAA60 *obj;
    s32 page;
    f32 last;
    s32 i;
    s32 sel;
    s32 snd;
    s32 num;
    s32 newnum;
    s32 sub;
    s32 dir;
    s32 flag;
    s32 flag2;
    s32 n;
    f32 *anim;
    s32 pos;
    s8 *cur;
    s8 *lvp;
    void *ap;

    mode = func_001AAF60(1);
    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = (DbgObj_001EAA60 *)modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (obj->page == func_00205160()) {
        anim = &obj->speed;
        lvp = &obj->lv[0];
        if (index == 0) lvp = &obj->lv[0]; /* second definition: keeps lvp in its own register (s5) */
        cur = &obj->lv[2];
        page = func_00205150();
        last = dotr_u32_float(obj->vals[*lvp]) - 1.0f;
        if (page == 1) {
            if (obj->slots[*lvp] != NULL) {
                if (!(PAD_001EAA60(1, 3) & 0xFFFF)) {
                    if (PAD_001EAA60(2, 8) != 0) {
                        do {
                            *cur = (*cur + 9) % 8;
                        } while (obj->slots[*cur] == NULL);
                    }
                    if (PAD_001EAA60(2, 4) != 0) {
                        do {
                            *cur = (*cur + 7) % 8;
                        } while (obj->slots[*cur] == NULL);
                    }
                }
                if (PAD_001EAA60(1, 0x10) != 0) {
                    if (PAD_001EAA60(0, 0x10) != 0) {
                        func_001F1480(index, *cur);
                    } else {
                        if (PAD_001EAA60(2, 2) != 0) {
                            func_001F1A80(index, anim[0] + 0.1f);
                        }
                        if (PAD_001EAA60(2, 1) != 0) {
                            func_001F1A80(index, anim[0] - 0.1f);
                        }
                    }
                }
                if (PAD_001EAA60(0, 0xF000) != 0) {
                    sel = 0;
                    if (PAD_001EAA60(0, 0x1000) != 0) {
                        sel = 0;
                    } else if (PAD_001EAA60(0, 0x2000) != 0) {
                        sel = 1;
                    } else if (PAD_001EAA60(0, 0x4000) != 0) {
                        sel = 2;
                    } else if (PAD_001EAA60(0, 0x8000) != 0) {
                        sel = 3;
                    }
                    if (PAD_001EAA60(1, 0x10) != 0) {
                        sel += 4;
                    }
                    func_001F1550(index, sel);
                }
                if (PAD_001EAA60(1, 0x40) != 0 || obj->loop == 0) {
                    if (PAD_001EAA60(2, 0x20) != 0) {
                        obj->loop = 1;
                        if (!(anim[1] < last)) {
                            anim[1] = 1.0f;
                        } else {
                            anim[1] += anim[0];
                            if (!(anim[1] <= last)) {
                                anim[1] = last;
                            }
                        }
                    }
                    if (PAD_001EAA60(2, 0x80) != 0) {
                        obj->loop = -1;
                        if (anim[1] <= 1.0f) {
                            anim[1] = last;
                        } else {
                            anim[1] -= anim[0];
                            if (anim[1] < 1.0f) {
                                anim[1] = 1.0f;
                            }
                        }
                    }
                    if (PAD_001EAA60(1, 0x40) != 0) {
                        obj->loop = 0;
                    }
                } else {
                    if (PAD_001EAA60(0, 0x20) != 0) {
                        obj->loop = 1;
                    }
                    if (PAD_001EAA60(0, 0x80) != 0) {
                        obj->loop = -1;
                    }
                }
            }
        }
        if (page == 2) {
            switch (nBlurCur) {
            case 0:
                flag = 0;
                flag2 = 0;
                if (PAD_001EAA60(0, 0x4000) != 0) {
                    wAlphaMode = 0;
                    wFrame = 6;
                }
                if (!(PAD_001EAA60(1, 3) & 0xFFFF)) {
                    if (PAD_001EAA60(1, 0x1000) != 0) {
                        if (PAD_001EAA60(2, 0xC) != 0) {
                            if (PAD_001EAA60(2, 4) != 0) {
                                wAlphaMode = (wAlphaMode + 3) % 4;
                            } else {
                                wAlphaMode = (wAlphaMode + 5) % 4;
                            }
                        }
                    } else if (PAD_001EAA60(2, 0xC) != 0) {
                        if (PAD_001EAA60(2, 4) != 0) {
                            n = wFrame - 1;
                            wFrame = (n > 1) ? n : 1;
                        } else {
                            n = wFrame + 1;
                            wFrame = (n < 0x63) ? n : 0x63;
                        }
                    }
                }
                if (PAD_001EAA60(1, 0x10) != 0) {
                    if (func_001A8720() & 1) {
                        flag = 1;
                        flag2 = 1;
                    }
                }
                if (PAD_001EAA60(1, 0x80) != 0) {
                    if (func_001A8720() & 1) {
                        flag2 = 1;
                    }
                }
                if (PAD_001EAA60(0, 0x20) != 0) {
                    flag2 = 1;
                }
                if (flag2 != 0) {
                    func_001EDCB0(index, wFrame, wAlphaMode, icolF, icolT, flag);
                }
                break;
            case 1:
                if (PAD_001EAA60(0, 0x4000) != 0) {
                    icolF[0] = 0x80;
                    icolF[1] = 0x80;
                    icolF[2] = 0x80;
                    icolF[3] = 0x40;
                }
                if (PAD_001EAA60(1, 0x1000) != 0) {
                    if (PAD_001EAA60(2, 0x80) != 0) {
                        if (icolF[3] > 0) {
                            icolF[3]--;
                        }
                    }
                    if (PAD_001EAA60(2, 0x20) != 0 && icolF[3] < 0xFF) {
                        icolF[3]++;
                    }
                } else {
                    if (PAD_001EAA60(2, 0x81) != 0) {
                        if (icolF[2] > 0) {
                            icolF[2]--;
                        }
                    }
                    if (PAD_001EAA60(2, 0x22) != 0) {
                        if (icolF[2] < 0xFF) {
                            icolF[2]++;
                        }
                    }
                    if (PAD_001EAA60(2, 0x41) != 0) {
                        if (icolF[1] > 0) {
                            icolF[1]--;
                        }
                    }
                    if (PAD_001EAA60(2, 0x12) != 0) {
                        if (icolF[1] < 0xFF) {
                            icolF[1]++;
                        }
                    }
                    if (PAD_001EAA60(2, 5) != 0) {
                        if (icolF[0] > 0) {
                            icolF[0]--;
                        }
                    }
                    if (PAD_001EAA60(2, 0xA) != 0 && icolF[0] < 0xFF) {
                        icolF[0]++;
                    }
                }
                break;
            case 2:
                if (PAD_001EAA60(0, 0x4000) != 0) {
                    icolT[0] = 0x80;
                    icolT[1] = 0x80;
                    icolT[2] = 0x80;
                    icolT[3] = 0;
                }
                if (PAD_001EAA60(1, 0x1000) != 0) {
                    if (PAD_001EAA60(2, 0x80) != 0) {
                        if (icolT[3] > 0) {
                            icolT[3]--;
                        }
                    }
                    if (PAD_001EAA60(2, 0x20) != 0 && icolT[3] < 0xFF) {
                        icolT[3]++;
                    }
                } else {
                    if (PAD_001EAA60(2, 0x81) != 0) {
                        if (icolT[2] > 0) {
                            icolT[2]--;
                        }
                    }
                    if (PAD_001EAA60(2, 0x22) != 0) {
                        if (icolT[2] < 0xFF) {
                            icolT[2]++;
                        }
                    }
                    if (PAD_001EAA60(2, 0x41) != 0) {
                        if (icolT[1] > 0) {
                            icolT[1]--;
                        }
                    }
                    if (PAD_001EAA60(2, 0x12) != 0) {
                        if (icolT[1] < 0xFF) {
                            icolT[1]++;
                        }
                    }
                    if (PAD_001EAA60(2, 5) != 0) {
                        if (icolT[0] > 0) {
                            icolT[0]--;
                        }
                    }
                    if (PAD_001EAA60(2, 0xA) != 0 && icolT[0] < 0xFF) {
                        icolT[0]++;
                    }
                }
                break;
            case 3:
                if (PAD_001EAA60(0, 0x4000) != 0) {
                    nBlurUse = 2;
                }
                if (PAD_001EAA60(0, 0x10) != 0) {
                    nBlurUse = 2;
                }
                if (PAD_001EAA60(0, 0xC0) != 0) {
                    nBlurUse = 1;
                }
                if (PAD_001EAA60(0, 0x40) != 0) {
                    nBlurUse = 0;
                }
                break;
            }
            if (PAD_001EAA60(2, 0xA000) != 0) {
                if (PAD_001EAA60(2, 0x8000) != 0) {
                    nBlurCur = (nBlurCur + 3) % 4;
                } else {
                    nBlurCur = (nBlurCur + 5) % 4;
                }
            }
        }
        if (page == 3) {
            Digits4_001EAA60 dig;
#ifndef DOTR_DREAMCAST
            char path[0x80];
#endif

            sub = index - 0x1E;
            num = obj->num;
            dig = D_00292F90;
            newnum = num;
            dig.d0 = num / 1000 % 10;
            dig.d1 = num / 100 % 10;
            dig.d2 = num / 10 % 10;
            dig.d3 = num % 10;
            if (PAD_001EAA60(0, 0xC0) != 0) {
                if (obj->anim != NULL) {
                    flag = PAD_001EAA60(1, 3) != 0 ? 1 : 0;
                    dir = PAD_001EAA60(0, 0x80) != 0 ? 1 : 0;
                    func_001FA810(0, 1);
                    snd = obj->sound;
                    if (snd >= 0) {
                        func_001F4CB0(snd);
                    }
                    func_001F1830(0x1E, 0);
                    func_001F1830(0x1F, 0);
                    func_001F1A00(0x1E, 1);
                    func_001F1A00(0x1F, 1);
                    func_001E1E70(sub ^ 1, 0, 5, dir);
                    func_001F0CD0(sub, 1, flag > 0);
                }
            }
            if (PAD_001EAA60(0, 0x600) != 0) {
                if (obj->anim != NULL) {
                    flag = PAD_001EAA60(0, 0x200) != 0 ? 1 : 0;
                    func_001FA810(0, 1);
                    func_001F1830(0x1E, 0);
                    func_001F1A00(0x1E, 1);
                    func_001F1550(index, 5);
                    ap = *(void *volatile *)&obj->anim; /* loaded before f202, as shipped */
                    func_001FA8A0(0, 1, flag + 8, obj->f202, index, ap);
                }
            }
            if (PAD_001EAA60(0, 0x20) != 0) {
                func_001FA810(0, 1);
                snd = obj->sound;
                if (snd >= 0) {
                    func_001F4CB0(snd);
                }
                func_001F1830(0x1E, 0);
                func_001F1830(0x1F, 0);
                func_001F1A00(0x1E, 1);
                func_001F1A00(0x1F, 1);
            }
            if (PAD_001EAA60(0, 0x10) != 0) {
                func_001FA810(0, 1);
                if (obj->model->flags & 0x80000) {
                    obj->anim = NULL;
                } else if (obj->anim != NULL) {
                    func_00217B50((s32)obj->anim);
                    obj->anim = NULL;
                }
                snd = obj->sound;
                if (snd >= 0) {
                    func_001F4CB0(snd);
                }
#ifdef DOTR_DREAMCAST
                dotr_file_queue_camera_number(num,lSzModel_LoadCameraCB,index);
#else
                func_0019B648(path, D_002CFB7D, func_001FFF90((s32)D_002CFA17_2), num, num);
                func_001FECB0(0x400, 1, (s32)path, 0, -1, 0, -1, (s32)lSzModel_LoadCameraCB, index);
#endif
            }
            if (PAD_001EAA60(2, 0x5000) != 0) {
                if (PAD_001EAA60(2, 0x1000) != 0) {
                    (&dig.d0)[nCameraCur] = ((&dig.d0)[nCameraCur] + 11) % 10;
                } else {
                    (&dig.d0)[nCameraCur] = ((&dig.d0)[nCameraCur] + 9) % 10;
                }
                newnum = (&dig.d0)[0] * 1000 + (&dig.d0)[1] * 100 + (&dig.d0)[2] * 10 + (&dig.d0)[3];
            }
            if (!(PAD_001EAA60(1, 3) & 0xFFFF)) {
                if (PAD_001EAA60(2, 8) != 0) {
                    if (obj->f202 < 0x3E7) {
                        obj->f202++;
                    }
                }
                if (PAD_001EAA60(2, 4) != 0) {
                    if (obj->f202 > 0) {
                        obj->f202--;
                    }
                }
            }
            if (PAD_001EAA60(2, 0x8000) != 0) {
                nCameraCur = (nCameraCur + 3) % 4;
            }
            if (PAD_001EAA60(2, 0x2000) != 0) {
                nCameraCur = (nCameraCur + 5) % 4;
            }
            if (newnum != num) {
                obj->num = newnum;
                func_001FA810(0, 1);
                if (obj->model->flags & 0x80000) {
                    obj->anim = NULL;
                } else if (obj->anim != NULL) {
                    func_00217B50((s32)obj->anim);
                    obj->anim = NULL;
                }
                snd = obj->sound;
                if (snd >= 0) {
                    func_001F4CB0(snd);
                }
            }
        }
        if (page == 4) {
            Digits4_001EAA60 dig2;
#ifndef DOTR_DREAMCAST
            char path2[0x80];
#endif
            s32 num;
            s32 i;
            s32 flag;
            s32 newnum;

            num = obj->num;
            dig2 = D_00292FA0;
            newnum = num;
            dig2.d0 = num / 1000 % 10;
            dig2.d1 = num / 100 % 10;
            dig2.d2 = num / 10 % 10;
            dig2.d3 = num % 10;
            if (PAD_001EAA60(0, 0xC0) != 0) {
                flag = PAD_001EAA60(1, 3) != 0 ? 1 : 0;
                PAD_001EAA60(0, 0x80);
                func_001FA810(0, 1);
                func_001F4E50(0, 0x3D);
                func_001F4E50(0, 0x3E);
                func_001F4E50(0, 0x3F);
                func_001F1830(0x20, 0);
                func_001F1A00(0x20, 1);
                func_00202D60(5, -1);
                for (i = 0; i < 8; i++) {
                    func_00202810(5, i, NULL, obj->parts[i]);
                }
                func_001F4900(0, 0x3D, 0, 0, 0, 0, 0);
                func_001F4900(0, 0x3E, 0, 0, 0, 0, 0);
                func_001F4900(0, 0x3F, 0, 0, 0, 0, 0);
                if (obj->anim != NULL) {
                    func_001FA8A0(0, 1, flag + 8, obj->f202, index, obj->anim);
                }
            }
            if (PAD_001EAA60(0, 0x20) != 0) {
                func_001FA810(0, 1);
                func_001F4E50(0, 0x3D);
                func_001F4E50(0, 0x3E);
                func_001F4E50(0, 0x3F);
                func_001F1830(0x20, 0);
                func_001F1A00(0x20, 1);
            }
            if (PAD_001EAA60(0, 0x10) != 0) {
                func_001FA810(0, 1);
                if (obj->model->flags & 0x80000) {
                    obj->anim = NULL;
                } else if (obj->anim != NULL) {
                    func_00217B50((s32)obj->anim);
                    obj->anim = NULL;
                }
                func_001F4E50(0, 0x3D);
                func_001F4E50(0, 0x3E);
                func_001F4E50(0, 0x3F);
#ifdef DOTR_DREAMCAST
                dotr_file_queue_camera_number(num,lSzModel_LoadCameraCB,index);
#else
                func_0019B648(path2, D_002CFB7D, func_001FFF90((s32)D_002CFA17_2), num, num);
                func_001FECB0(0x400, 1, (s32)path2, 0, -1, 0, -1, (s32)lSzModel_LoadCameraCB, index);
#endif
            }
            if (PAD_001EAA60(2, 0x5000) != 0) {
                if (PAD_001EAA60(2, 0x1000) != 0) {
                    (&dig2.d0)[nCameraCur] = ((&dig2.d0)[nCameraCur] + 11) % 10;
                } else {
                    (&dig2.d0)[nCameraCur] = ((&dig2.d0)[nCameraCur] + 9) % 10;
                }
                newnum = (&dig2.d0)[0] * 1000 + (&dig2.d0)[1] * 100 + (&dig2.d0)[2] * 10 + (&dig2.d0)[3];
            }
            if (!(PAD_001EAA60(1, 3) & 0xFFFF)) {
                if (PAD_001EAA60(2, 8) != 0) {
                    if (obj->f202 < 0x3E7) {
                        obj->f202++;
                    }
                }
                if (PAD_001EAA60(2, 4) != 0) {
                    if (obj->f202 > 0) {
                        obj->f202--;
                    }
                }
            }
            if (PAD_001EAA60(2, 0x8000) != 0) {
                nCameraCur = (nCameraCur + 3) % 4;
            }
            if (PAD_001EAA60(2, 0x2000) != 0) {
                nCameraCur = (nCameraCur + 5) % 4;
            }
            if (newnum != num) {
                obj->num = newnum;
                func_001FA810(0, 1);
                if (obj->model->flags & 0x80000) {
                    obj->anim = NULL;
                } else if (obj->anim != NULL) {
                    func_00217B50((s32)obj->anim);
                    obj->anim = NULL;
                }
                snd = obj->sound;
                if (snd >= 0) {
                    func_001F4CB0(snd);
                }
            }
        }
        if (page == 5) {
            Digits3_001EAA60 d3;
            Digits3_001EAA60 d3b;

            sub = index - 0x1E;
            d3 = D_00292FB0;
            d3.d0 = obj->f206 / 100 % 10;
            d3.d1 = obj->f206 / 10 % 10;
            d3.d2 = obj->f206 % 10;
            d3b = D_00292FC0;
            d3b.d0 = obj->f208 / 100 % 10;
            d3b.d1 = obj->f208 / 10 % 10;
            d3b.d2 = obj->f208 % 10;
            if (PAD_001EAA60(0, 0xC0) != 0) {
                dir = PAD_001EAA60(0, 0x80) != 0 ? 1 : 0;
                snd = obj->sound;
                if (snd >= 0) {
                    func_001F4CB0(snd);
                }
                func_001F1830(0x1E, 0);
                func_001F1830(0x1F, 0);
                func_001F1A00(0x1E, 1);
                func_001F1A00(0x1F, 1);
                func_001E1E70(sub ^ 1, 0, 5, dir);
                func_001F0CD0(sub, 0, 0);
            }
            if (PAD_001EAA60(0, 0x40) != 0) {
                snd = obj->sound;
                if (snd >= 0) {
                    func_001F4CB0(snd);
                }
                func_001F1830(0x1E, 0);
                func_001F1830(0x1F, 0);
                func_001F1A00(0x1E, 1);
                func_001F1A00(0x1F, 1);
            }
            if (PAD_001EAA60(0, 0x10) != 0) {
                while (func_001FF350(0x800) != 0) {
                    func_001FF420();
                }
                func_001F4E50(-1, -1);
                func_001F3790();
            }
            switch (nEffCur2) {
            case 0:
                if (PAD_001EAA60(2, 0x2000) != 0) {
                    if (++nEffCur > 2) {
                        nEffCur = 0;
                        nEffCur2 = 1;
                    }
                } else if (PAD_001EAA60(2, 0x8000) != 0) {
                    if (--nEffCur < 0) {
                        nEffCur2 = 1;
                        nEffCur = 2;
                    }
                } else if (PAD_001EAA60(2, 0x5000) != 0) {
                    if (PAD_001EAA60(2, 0x1000) != 0) {
                        (&d3.d0)[nEffCur] = ((&d3.d0)[nEffCur] + 11) % 10;
                    } else {
                        (&d3.d0)[nEffCur] = ((&d3.d0)[nEffCur] + 9) % 10;
                    }
                    obj->f206 = (&d3.d0)[0] * 100 + (&d3.d0)[1] * 10 + (&d3.d0)[2];
                }
                break;
            case 1:
                if (PAD_001EAA60(2, 0x2000) != 0) {
                    if (++nEffCur > 2) {
                        nEffCur2 = 0;
                        nEffCur = 0;
                    }
                } else if (PAD_001EAA60(2, 0x8000) != 0) {
                    if (--nEffCur < 0) {
                        nEffCur2 = 0;
                        nEffCur = 2;
                    }
                } else if (PAD_001EAA60(2, 0x5000) != 0) {
                    if (PAD_001EAA60(2, 0x1000) != 0) {
                        (&d3b.d0)[nEffCur] = ((&d3b.d0)[nEffCur] + 11) % 10;
                    } else {
                        (&d3b.d0)[nEffCur] = ((&d3b.d0)[nEffCur] + 9) % 10;
                    }
                    obj->f208 = (&d3b.d0)[0] * 100 + (&d3b.d0)[1] * 10 + (&d3b.d0)[2];
                }
                break;
            }
        }
        if (page == 6) {
            if (PAD_001EAA60(0, 0xC0) != 0) {
                gSzModel_fRefLock = 1;
            }
            if (PAD_001EAA60(0, 0x40) != 0) {
                gSzModel_fRefLock = 0;
            }
            if (PAD_001EAA60(2, 4) != 0) {
                gSzModel_nRefLock = (gSzModel_nRefLock + obj->count - 1) % obj->count;
            }
            if (PAD_001EAA60(2, 8) != 0) {
                gSzModel_nRefLock = (gSzModel_nRefLock + obj->count + 1) % obj->count;
            }
        }
        if (page == 7) {
            if (PAD_001EAA60(2, 0x8000) != 0) {
                obj->pos[0] -= 0.5f;
            }
            if (PAD_001EAA60(2, 0x2000) != 0) {
                obj->pos[0] += 0.5f;
            }
            if (PAD_001EAA60(2, 0x4000) != 0) {
                obj->pos[1] -= 0.5f;
            }
            if (PAD_001EAA60(2, 0x1000) != 0) {
                obj->pos[1] += 0.5f;
            }
            if (PAD_001EAA60(2, 4) != 0) {
                obj->pos[2] -= 0.5f;
            }
            if (PAD_001EAA60(2, 8) != 0) {
                obj->pos[2] += 0.5f;
            }
            if (PAD_001EAA60(2, 0x80) != 0) {
                obj->rot[1] = (obj->rot[1] + 0xFF00) % 0x10000;
            }
            if (PAD_001EAA60(2, 0x20) != 0) {
                obj->rot[1] = (obj->rot[1] + 0x10100) % 0x10000;
            }
            if (PAD_001EAA60(2, 0x40) != 0) {
                obj->rot[0] = (obj->rot[0] + 0xFF00) % 0x10000;
            }
            if (PAD_001EAA60(2, 0x10) != 0) {
                obj->rot[0] = (obj->rot[0] + 0x10100) % 0x10000;
            }
            if (PAD_001EAA60(2, 1) != 0) {
                obj->rot[2] = (obj->rot[2] + 0xFF00) % 0x10000;
            }
            if (PAD_001EAA60(2, 2) != 0) {
                obj->rot[2] = (obj->rot[2] + 0x10100) % 0x10000;
            }
        }
        if (page == 8) {
            if (PAD_001EAA60(0, 0x4000) != 0) {
                func_001F25D0(index, NULL);
            }
            if (PAD_001EAA60(2, 0x81) != 0) {
                obj->v.x -= 0.01f;
            }
            if (PAD_001EAA60(2, 0x22) != 0) {
                obj->v.x += 0.01f;
            }
            if (PAD_001EAA60(2, 0x41) != 0) {
                obj->v.y -= 0.01f;
            }
            if (PAD_001EAA60(2, 0x12) != 0) {
                obj->v.y += 0.01f;
            }
            if (PAD_001EAA60(2, 5) != 0) {
                obj->v.z -= 0.01f;
            }
            if (PAD_001EAA60(2, 0xA) != 0) {
                obj->v.z += 0.01f;
            }
        }
        if (page == 9) {
            if (PAD_001EAA60(0, 0x4000) != 0) {
                func_001F1EE0(index, NULL);
            }
            if (PAD_001EAA60(2, 0x81) != 0) {
                obj->light[0] -= 0.01f;
            }
            if (PAD_001EAA60(2, 0x22) != 0) {
                obj->light[0] += 0.01f;
            }
            if (PAD_001EAA60(2, 0x41) != 0) {
                obj->light[1] -= 0.01f;
            }
            if (PAD_001EAA60(2, 0x12) != 0) {
                obj->light[1] += 0.01f;
            }
            if (PAD_001EAA60(2, 4) != 0) {
                obj->light[2] -= 0.01f;
            }
            if (PAD_001EAA60(2, 8) != 0) {
                obj->light[2] += 0.01f;
            }
        }
        if (page == 10) {
            if (PAD_001EAA60(0, 0x4000) != 0) {
                func_001F26E0(index, 0, NULL);
            }
            if (PAD_001EAA60(2, 0x8000) != 0) {
                obj->fog0 = (obj->fog0 + 3) % 4;
            }
            if (PAD_001EAA60(2, 0x2000) != 0) {
                obj->fog0 = (obj->fog0 + 5) % 4;
            }
            if (PAD_001EAA60(1, 0x1000) != 0) {
                if (PAD_001EAA60(2, 0x80) != 0) {
                    if (obj->col0[3] > 0) {
                        obj->col0[3]--;
                    }
                }
                if (PAD_001EAA60(2, 0x20) != 0) {
                    if (obj->col0[3] < 0xFF) {
                        obj->col0[3]++;
                    }
                }
            } else {
                if (PAD_001EAA60(2, 0x81) != 0) {
                    if (obj->col0[2] > 0) {
                        obj->col0[2]--;
                    }
                }
                if (PAD_001EAA60(2, 0x22) != 0) {
                    if (obj->col0[2] < 0xFF) {
                        obj->col0[2]++;
                    }
                }
                if (PAD_001EAA60(2, 0x41) != 0) {
                    if (obj->col0[1] > 0) {
                        obj->col0[1]--;
                    }
                }
                if (PAD_001EAA60(2, 0x12) != 0) {
                    if (obj->col0[1] < 0xFF) {
                        obj->col0[1]++;
                    }
                }
                if (PAD_001EAA60(2, 5) != 0) {
                    if (obj->col0[0] > 0) {
                        obj->col0[0]--;
                    }
                }
                if (PAD_001EAA60(2, 0xA) != 0) {
                    if (obj->col0[0] < 0xFF) {
                        obj->col0[0]++;
                    }
                }
            }
        }
        if (page == 11) {
            if (PAD_001EAA60(0, 0x4000) != 0) {
                func_001F2860(index, 1, NULL);
            }
            if (PAD_001EAA60(2, 0x8000) != 0) {
                obj->fog1 = (obj->fog1 + 3) % 4;
            }
            if (PAD_001EAA60(2, 0x2000) != 0) {
                obj->fog1 = (obj->fog1 + 5) % 4;
            }
            if (PAD_001EAA60(1, 0x1000) != 0) {
                if (PAD_001EAA60(2, 0x80) != 0) {
                    if (obj->col1[3] > 0) {
                        obj->col1[3]--;
                    }
                }
                if (PAD_001EAA60(2, 0x20) != 0) {
                    if (obj->col1[3] < 0xFF) {
                        obj->col1[3]++;
                    }
                }
            } else {
                if (PAD_001EAA60(2, 0x81) != 0) {
                    if (obj->col1[2] > 0) {
                        obj->col1[2]--;
                    }
                }
                if (PAD_001EAA60(2, 0x22) != 0) {
                    if (obj->col1[2] < 0xFF) {
                        obj->col1[2]++;
                    }
                }
                if (PAD_001EAA60(2, 0x41) != 0) {
                    if (obj->col1[1] > 0) {
                        obj->col1[1]--;
                    }
                }
                if (PAD_001EAA60(2, 0x12) != 0) {
                    if (obj->col1[1] < 0xFF) {
                        obj->col1[1]++;
                    }
                }
                if (PAD_001EAA60(2, 5) != 0) {
                    if (obj->col1[0] > 0) {
                        obj->col1[0]--;
                    }
                }
                if (PAD_001EAA60(2, 0xA) != 0) {
                    if (obj->col1[0] < 0xFF) {
                        obj->col1[0]++;
                    }
                }
            }
        }
        if (mode == 5 && nBlurUse != 0 && (func_001A8720() & 1)) {
            func_001EDCB0(index, wFrame, wAlphaMode, icolF, icolT, nBlurUse == 1 ? 0 : 1);
        }
        if (func_00205170() == 0) {
            s8 kind = obj->kind;

            if (kind == 5 && mode == 5) {
                if (page == 3) {
                    pos = 1000;
                    i = nCameraCur;
                    while (i-- != 0) {
                        pos /= 10;
                    }
                }
                if (page == 5) {
                    pos = 100;
                    i = nEffCur;
                    while (i-- != 0) {
                        pos /= 10;
                    }
                }
            }
            if (kind == 6 && mode == 0 && page == 4) {
                pos = 1000;
                i = nCameraCur;
                while (i-- != 0) {
                    pos /= 10;
                }
            }
        }
    }
    return 1;
}

#undef PAD_001EAA60

/* An effect attached to model slot `index` has finished: clears the model's effect reference. */
void lSzModel_EffectCB(s32 index) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return;
    }
    obj = modelSlots[index];
    if (obj != NULL) {
        *(s32 *)((u8 *)obj + 0x1EC) = -1;
    }
}

typedef struct {
    f32 speed;
    f32 frame;
    f32 blend;
} Animation_001ED4A0;

typedef struct {
    s8 b0 : 1;
    s8 b1 : 1;
    s8 b2 : 1;
    s8 b3 : 1;
    s8 b4 : 1;
    s8 b5 : 1;
    s8 b6 : 1;
    s8 b7 : 1;
} Flags_001ED4A0;

typedef struct {
    s8 reserved : 6;
    s8 direction : 2;
} Direction_001ED4A0;

/* View used only for fields absent from Obj_0031ABB0. */
typedef struct {
    u8 pad000[0x1F2];
    s8 status;
    u8 pad1F3[4];
    Direction_001ED4A0 control;
    u8 pad1F8[3];
    u8 duration;
    u8 progress;
    u8 pause;
    u8 pad1FE;
    u8 fade;
    u8 pad200[12];
    Flags_001ED4A0 flags;
    Flags_001ED4A0 options;
} Fields_001ED4A0;

#ifdef DOTR_DREAMCAST
static u8 retained_motion_masks[0x54];

int dotr_szmodel_set_retained_motion(int slot, const uint32_t frame_counts[8]) {
    if (slot < 0 || slot >= 0x54)
        return 0;
    if (!frame_counts) {
        retained_motion_masks[slot] = 0;
        return 1;
    }
    Obj_0031ABB0 *obj = modelSlots[slot];
    if (!obj || *(const void *const *)((const u8 *)obj + 0x138))
        return 0;

    unsigned mask = 0;
    for (unsigned i = 0; i < 8; ++i)
        if (frame_counts[i])
            mask |= 1u << i;
    if (!mask)
        return 0;
    for (unsigned i = 0; i < 8; ++i)
        obj->vals[i] = frame_counts[i];
    retained_motion_masks[slot] = mask;
    return 1;
}

static int dotr_szmodel_motion_mask(int slot, const Obj_0031ABB0 *obj) {
    const int mask = retained_motion_masks[slot];
    return mask && !*(const void *const *)((const u8 *)obj + 0x138) ? mask : -1;
}

static int dotr_szmodel_clip_ready(const Obj_0031ABB0 *obj, int clip, int mask) {
    if ((unsigned)clip >= 8)
        return 0;
    return mask < 0 ? obj->slots[clip] != NULL : (mask & (1u << clip)) != 0;
}
#endif

/* Advances model slot `index`'s animation by one game frame (speed, blending, loops, the end of a one-shot
   motion). */
#ifdef DOTR_DREAMCAST
static s32 step_motion(s32 index, Obj_0031ABB0 *obj, f32 ticks)
#else
s32 SzModel_Motion(s32 index)
#endif
{
    Fields_001ED4A0 *fields;
#ifndef DOTR_DREAMCAST
    Obj_0031ABB0 *obj;
#endif
    Animation_001ED4A0 *animation;
    Animation_001ED4A0 *previous;
    s8 *current_slot;
    s8 *previous_slot;
    s8 *next_slot;
#ifndef DOTR_DREAMCAST
    f32 ticks;
    MODEL_EE_DECL(extern s32 SzGame_GetFrameSpeed();)

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
#endif
    fields = (Fields_001ED4A0 *)obj;
    animation = (Animation_001ED4A0 *)&obj->slots[8];
    previous = (Animation_001ED4A0 *)&obj->slots[11];
    current_slot = &obj->lv[0];
    previous_slot = &obj->lv[1];
    next_slot = &obj->lv[3];
#ifndef DOTR_DREAMCAST
    ticks = (f32)SzGame_GetFrameSpeed();
    if (fields->status < 0) {
        return 0;
    }
#endif
#ifdef DOTR_DREAMCAST
    const int clip_mask = dotr_szmodel_motion_mask(index, obj);
    if (clip_mask < 0 && ((s32 *)obj)[0x138 / 4] == 0) {
#else
    if (((s32 *)obj)[0x138 / 4] == 0) {
#endif
        return 0;
    }
    if (fields->flags.b3) {
        return 0;
    }
    if (!fields->flags.b1) {
        return 0;
    }
    if (fields->options.b0) {
        return 1;
    }

#ifdef DOTR_DREAMCAST
    if (dotr_szmodel_clip_ready(obj, *previous_slot, clip_mask)) {
#else
    if (*previous_slot >= 0 && obj->slots[*previous_slot] != NULL) {
#endif
        f32 end = dotr_u32_float(obj->vals[*previous_slot]) - 1.0f;
        f32 advance = previous->speed * ticks;
        s32 direction = fields->control.direction;
        if (direction == 1) {
            if (!(previous->frame < end)) {
                previous->frame = 1.0f;
            } else {
                previous->frame += advance;
                if (!(previous->frame <= end)) {
                    previous->frame = end;
                }
            }
        } else if (direction == -1) {
            if (previous->frame <= 1.0f) {
                previous->frame = end;
            } else {
                previous->frame -= advance;
                if (previous->frame < 1.0f) {
                    previous->frame = 1.0f;
                }
            }
        }
        animation->blend = (f32)(u32)fields->progress /
                           (f32)(u32)fields->duration;
        {
            u8 progress = (u32)fields->progress + 1;
            fields->progress = progress;
            if (progress >= (s32)fields->duration) {
                *previous_slot = -1;
                animation->blend = 1.0f;
                fields->progress = 0;
            }
        }
        previous->blend = 1.0f - animation->blend;
    }

#ifdef DOTR_DREAMCAST
    if (dotr_szmodel_clip_ready(obj, *current_slot, clip_mask)) {
#else
    if (obj->slots[*current_slot] != NULL) {
#endif
        f32 end = dotr_u32_float(obj->vals[*current_slot]) - 1.0f;
        f32 advance = animation->speed * ticks;
        if (fields->control.direction != 0) {
            switch (*current_slot) {
            case 6:
                if (!(animation->frame < 10.0f)) {
                    if (fields->pause < 15) {
                        ++fields->pause;
                        advance = 0.0f;
                    }
                }
                break;
            case 3:
            case 4:
                if (!(animation->frame < end)) {
                    fields->control.direction = 0;
                }
                break;
            }
        }
        if (fields->control.direction == 1) {
            if (!(animation->frame < end)) {
                animation->frame = 1.0f;
                if (*next_slot >= 0 && *current_slot != *next_slot) {
                    *previous = *animation;
                    *previous_slot = -1;
                    *current_slot = *next_slot;
                    fields->pause = 0;
                }
            } else {
                animation->frame += advance;
                if (!(animation->frame <= end)) {
                    animation->frame = end;
                }
            }
        } else if (fields->control.direction == -1) {
            if (animation->frame <= 1.0f) {
                animation->frame = end;
                if (*next_slot >= 0 && *current_slot != *next_slot) {
                    *previous = *animation;
                    *previous_slot = -1;
                    *current_slot = *next_slot;
                    animation->frame = dotr_u32_float(obj->vals[*current_slot]) - 1.0f;
                    fields->pause = 0;
                }
            } else {
                animation->frame -= advance;
                if (animation->frame < 1.0f) {
                    animation->frame = 1.0f;
                }
            }
        }
    }

    if (fields->flags.b4) {
        if (fields->fade < 32) {
            ++fields->fade;
        }
    } else if (fields->fade > 0) {
        --fields->fade;
    }
    return 1;
}

#ifdef DOTR_DREAMCAST
/* No callbacks in step_motion: all slots see the same game-frame clock.
 * A retained Compact clip can be live without a legacy model pointer. */
static inline int motion_bound(const Obj_0031ABB0 *obj) {
    return obj && ((const Fields_001ED4A0 *)obj)->status >= 0;
}

s32 SzModel_Motion(s32 index) {
    if ((unsigned)index >= 0x54 || !motion_bound(modelSlots[index]))
        return 0;
    return step_motion(index, modelSlots[index], (f32)SzGame_GetFrameSpeed());
}

void dotr_szmodel_advance_all(void) {
    const f32 ticks = (f32)SzGame_GetFrameSpeed();
    for (int i = 0; i < 0x54; ++i) {
        Obj_0031ABB0 *obj = modelSlots[i];
        if (motion_bound(obj))
            step_motion(i, obj, ticks);
    }
}
#endif

struct DotrObjectVector3 {
    float x, y, z;
};
struct DotrObjectVector4 {
    float x, y, z;
    float unknown_w;
};
struct DotrObjectLink {
    int unknown_00;
    int unknown_04;
};
struct DotrObjectPair {
    signed char unknown_bits_0_5 : 6;
    signed char unknown_bits_6_7 : 2;
};
struct DotrObjectBits {
    signed char unknown_bit_0 : 1;
    signed char unknown_bit_1 : 1;
    signed char unknown_bit_2 : 1;
    signed char unknown_bit_3 : 1;
    signed char unknown_bit_4 : 1;
    signed char unknown_bit_5 : 1;
    signed char unknown_bit_6 : 1;
    signed char unknown_bit_7 : 1;
};
struct DotrObjectLowPair {
    unsigned char unknown_bits_0_1 : 2;
    unsigned char unknown_bits_2_3 : 2;
    unsigned char unknown_bits_4_7 : 4;
};
struct DotrObjectQuad {
    unsigned char unknown_0;
    unsigned char unknown_1;
    unsigned char unknown_2;
    unsigned char unknown_3;
};
struct DotrObject {
    struct DotrObjectVector4 unknown_000;
    struct DotrObjectVector4 unknown_010;
    struct DotrObjectVector4 unknown_020;
    struct DotrObjectVector4 unknown_030;
    unsigned char unknown_040[0x40];
    struct DotrObjectVector4 unknown_080;
    unsigned char unknown_090[0x10];
    struct DotrObjectVector4 unknown_0a0[8];
    struct DotrObjectVector3 unknown_120;
    struct DotrObjectQuad unknown_12c;
    struct DotrObjectQuad unknown_130;
    int unknown_134;
    struct DotrObjectLink *unknown_138;
    unsigned char unknown_13c[8];
    unsigned char unknown_144[0x20];
    int unknown_164;
    int unknown_168;
    int unknown_16c;
    int unknown_170;
    unsigned char unknown_174[4];
    int unknown_178[8];
    

    struct DotrObjectVector3 unknown_198[2];
    unsigned short unknown_1b0[8];
    unsigned unknown_1c0[8];
    signed char unknown_1e0[4];
    float unknown_1e4;
    unsigned char unknown_1e8[8];
    short unknown_1f0;
    signed char unknown_1f2;
    signed char unknown_1f3;
    short unknown_1f4;
    unsigned char unknown_1f6;
    struct DotrObjectPair unknown_1f7;
    struct DotrObjectLowPair unknown_1f8;
    unsigned char unknown_1f9;
    unsigned char unknown_1fa;
    unsigned char unknown_1fb;
    unsigned char unknown_1fc;
    unsigned char unknown_1fd;
    unsigned char unknown_1fe;
    unsigned char unknown_1ff;
    unsigned char unknown_200;
    unsigned char unknown_201[9];
    unsigned short unknown_20a;
    struct DotrObjectBits unknown_20c;
    struct DotrObjectBits unknown_20d;
};
extern struct DotrObject *D_0031ABB0_b_2[];
struct DotrObjectCue {
    unsigned short kind : 4;
    unsigned short time : 12;
    unsigned short code;
};
extern int func_001A8760_b(void);

#ifdef DOTR_DREAMCAST_ACTOR_CUES
#include "dreamcast/sfx_device.h"
#include "actor_cues.inc"
_Static_assert(sizeof(actor_cue_offsets) / sizeof(*actor_cue_offsets) == 684,
               "one span per physical monster");

static int retained_cues(int channel, int xax, int kind, float previous, float now) {
    if ((unsigned)xax >= 854 || !dotr_sfx_device_ready(channel, xax))
        return 0;
    const unsigned physical = model_physical_id(xax);
    if (physical >= 683)
        return 0;
    unsigned cursor = actor_cue_offsets[physical];
    const unsigned end = actor_cue_offsets[physical + 1];
    while (cursor < end) {
        const unsigned header = actor_cues[cursor++];
        const unsigned next = cursor + (header & 255);
        if ((header >> 8) == (unsigned)kind) {
            for (; cursor < next; ++cursor) {
                const unsigned cue = actor_cues[cursor];
                const unsigned tick = cue >> 6;
                if (tick >= previous && tick < now)
                    SzSound_PlaySE(channel, (cue & 31) | ((cue & 32) << 10));
            }
            break;
        }
        cursor = next;
    }
    return 1;
}
#endif

/* Plays the sound effects model slot `index`'s current animation asks for at this frame, on `channel`. */
int SzModel_ReqSE(int channel, int index)
{
    struct DotrObject *p;
    int kind;
    struct DotrObjectCue *cue;
    int i;
    float previous;
    float now;

    if (channel != 2 && channel != 3) {
        return 0;
    }
    if (index < 0 || index >= 84) {
        return 0;
    }
    p = D_0031ABB0_b_2[index];
    if (p == 0) {
        return 0;
    }
    if (p->unknown_1f2 < 0) {
        return 0;
    }
#ifdef DOTR_DREAMCAST_ACTOR_CUES
    /* Viewer and combatants publish motion without a packed model pointer.
     * Never let a recycled slot play the previous occupant's bank. */
    const int retained = !p->unknown_138 && index >= 20 && index <= 31 &&
        retained_motion_masks[index] && p->unknown_1f2 == index &&
        ((const struct DotrModelLoadObject *)p)->loaded_id == p->unknown_1f4;
    if (!retained && !p->unknown_138)
        return 0;
#else
    if (p->unknown_138 == 0) {
        return 0;
    }
#endif
    if (p->unknown_20c.unknown_bit_3) {
        return 0;
    }
    if (!p->unknown_20c.unknown_bit_1) {
        return 0;
    }
    if (p->unknown_20d.unknown_bit_0) {
        return 0;
    }
    if (*(int *)&p->unknown_1e8[4] < 0 && p->unknown_1f7.unknown_bits_6_7 != 1) {
        return 0;
    }
#ifdef DOTR_DREAMCAST_ACTOR_CUES
    cue = retained ? NULL : *(struct DotrObjectCue **)p->unknown_174;
    if (retained || cue) {
#else
    cue = *(struct DotrObjectCue **)p->unknown_174;
    if (cue != 0) {
#endif
        kind = p->unknown_1e0[0];
#ifdef DOTR_DREAMCAST
        previous = SzGame_GetFrameSpeed();
#else
        previous = func_001A8760_b();
#endif
        now = p->unknown_198[0].y;
        if (*(int *)&p->unknown_1e8[4] >= 0) {
            kind = 2;
            now = SzEffect_GetCount(*(int *)&p->unknown_1e8[4]);
        }
        previous = now - previous;
#ifdef DOTR_DREAMCAST_ACTOR_CUES
        if (retained)
            return retained_cues(channel, p->unknown_1f4, kind, previous, now);
#endif
        for (i = 0; i < 64; i++, cue++) {
            if (cue->kind == 15) {
                break;
            }
            if (cue->kind == kind) {
                if (cue->time >= previous && cue->time < now) {
                    SzSound_PlaySE(channel, cue->code);
                }
            }
        }
        return 1;
    }
    return 0;
}

#ifndef DOTR_DREAMCAST
typedef struct {
    f32 x, y, z;
} Vec3_001EDCB0;

typedef struct {
    u8 r, g, b, a;
} Color_001EDCB0;

typedef struct {
    u8 unused : 3;
    u8 mode : 2;
    u8 unused2 : 2;
    s8 enabled : 1;
} Flags_001EDCB0;

typedef struct {
    u8 mode : 2;
    u8 unused : 6;
} ObjFlags_001EDCB0;

typedef struct {
    u8 pad00[0x40];
    Vec3_001EDCB0 position[2];
    s8 lv[2];
    Color_001EDCB0 color0, color1;
    s16 duration;
    s16 counter;
    u8 pad66[2];
    s32 owner : 27;
    u32 unused : 5;
    u8 pad6C[4];
} Entry_001EDCB0;

/* Starts a motion blur trail on model slot `index` for `duration` frames, fading from colour0 to colour1. */
s32 SzModel_ReqMotionBlur(s32 index, s16 duration, s32 mode, void *color0, void *color1, s32 enabled) {
    extern Entry_001EDCB0 D_0031AD70[];
    Obj_0031ABB0 *obj;
    Entry_001EDCB0 *entry;
    s32 i;
    s32 j;

    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (*(s8 *)((u8 *)obj + 0x1F3) != 4 && *(s8 *)((u8 *)obj + 0x1F3) != 5) {
        return 0;
    }
    i = 1;
    entry = D_0031AD70;
    for (; i < 32; i++, entry++) {
        if (entry->owner < 0) {
            u8 *source;
            u8 *destination;
            j = 0;
            source = (u8 *)obj;
            destination = (u8 *)entry;
            do {
                *(Vec3_001EDCB0 *)(destination + 0x40) = *(Vec3_001EDCB0 *)(source + 0x198);
                entry->lv[j] = obj->lv[j];
                source += sizeof(Vec3_001EDCB0);
                destination += sizeof(Vec3_001EDCB0);
                j++;
            } while (j < 2);
            RhMem_CopyMemory16(entry, obj, 4);
            if (color0 != NULL) {
                entry->color0 = *(Color_001EDCB0 *)color0;
            } else {
                entry->color0 = *(Color_001EDCB0 *)&obj->pad040[0xEC];
                entry->color1.a = 0x80;
            }
            if (color1 != NULL) {
                entry->color1 = *(Color_001EDCB0 *)color1;
            } else {
                entry->color1 = *(Color_001EDCB0 *)&obj->pad040[0xEC];
                entry->color1.a = 0;
            }
            ((Flags_001EDCB0 *)((u8 *)entry + 0x6B))->mode = mode >= 0
                ? mode
                : (mode = ((ObjFlags_001EDCB0 *)((u8 *)obj + 0x1F8))->mode);
            entry->duration = duration;
            entry->counter = 0;
            ((Flags_001EDCB0 *)((u8 *)entry + 0x6B))->enabled = enabled;
            entry->owner = index;
            return 1;
        }
    }
    return 0;
}

typedef struct Entry_001EDF20 {
    u8 padding[0x68];
    s32 id : 27;
    u32 flags : 5;
    u32 padding_6C;
} Entry_001EDF20;

extern Entry_001EDF20 D_0031AD70[];

/* Stops model slot `index`'s motion blur (-1: every model's). */
void SzModel_CancelMotionBlur(s32 index) {
    s32 i;
    Entry_001EDF20 *entry;
    s32 entryIndex;

    i = 1;
    entry = D_0031AD70;
    do {
        entryIndex = entry->id;
        if (entryIndex >= 0) {
            if (index < 0 || entryIndex == index) {
                entry->id = -1;
            }
        }
        i += 1;
        entry++;
    } while (i < 0x20);
}

#endif

#ifdef DOTR_DREAMCAST
int dotr_game_title_rose(unsigned side, dotr_title_rose_input_t *out) {
    if (side >= 2 || !out) return -1;
    int slot = 34 + (int)side;
    Obj_0031ABB0 *obj = modelSlots[slot];
    *out = (dotr_title_rose_input_t){0};
    if (!obj) return 0;
    const u8 *p = (const u8 *)obj;
    if (!(p[0x20c] & 2) || (p[0x20c] & 8) || (s8)p[0x1f2] < 0 ||
        !*(void *const *)(p+0x138) || !*(void *const *)(p+0x13c) || !p[0x12f])
        return 0;
    /* Group 5/set 3 binds event models 300/301 to these two slots. */
    if (SzModel_GetModelType(slot) != 7 || SzModel_GetModelNo(slot) != 300+(int)side)
        return -1;
    int clip = SzModel_GetAnim(slot);
    int secondary = SzModel_GetAnimParam(slot,1);
    if (clip > 0 || (secondary >= 0 && secondary != clip)) return -1;
    out->frame = clip < 0 || !obj->slots[0] ? -1.0f : SzModel_GetAnimFrame(slot);
    if (clip == 0 && obj->slots[0] && !(out->frame >= 0 && out->frame <= 200))
        return -1;
    __builtin_memcpy(out->position,p,sizeof(out->position));
    __builtin_memcpy(out->rotation,p+0x10,sizeof(out->rotation));
    __builtin_memcpy(out->local_rotation,p+0x20,sizeof(out->local_rotation));
    __builtin_memcpy(out->scale,p+0x30,sizeof(out->scale));
    float gain = *(const float *)(p+0x128);
    out->light_gain[0] = *(const float *)(p+0x120) * gain;
    out->light_gain[1] = *(const float *)(p+0x124) * gain;
    __builtin_memcpy(out->rgba,p+0x12c,4);
    out->fog_enabled = p[0x20c] >> 7;
    out->blend_modes = p[0x1f8];
    out->overlay_alpha = p[0x133];
    if (__builtin_fabsf(gain) <= 0.000001f ||
        (__builtin_fabsf(*(const float *)(p+0x120)) <= 0.000001f &&
         __builtin_fabsf(*(const float *)(p+0x124)) <= 0.000001f))
        return 0;
    return 1;
}
#endif

#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_MODEL_REFERENCE)
/* Draws the motion blur trails of model `index` (-1: all). */
void SzModel_DrawMotionBlur(s32 index) {
    RhBase_SetVifPacketArea(SzModel_DrawMotionBlur_Pipe(RhBase_GetVifPacketArea(), index));
}

#include "model_blur_draw.inc"

/* Sets the draw cache function used by the model drawing. */
void SzModel_SetDrawCache(s32 cache) {
    modelDrawCache = cache;
}

/* Draws model slot `index`, moved by `pos`, `rot` and `scale` if given (texture-animated kinds draw through their
   own function). */
s32 SzModel_Draw_Pipe(s32 packet, s32 index, s32 pos, s32 rot, s32 scale, s32 header, s32 flags) {
    Obj_0031ABB0 *obj;
    s8 kind;
    void *data;
    void (*callback)(void) = NULL;

    if ((index < 0) || (index >= 0x54)) {
        return packet;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return packet;
    }
    if (*(s32 *)((u8 *)obj + 0x138) == 0) {
        return packet;
    }
    data = *(void **)((u8 *)obj + 0x13C);
    if (data == NULL) {
        return packet;
    }
    kind = *(s8 *)((u8 *)obj + 0x1F3);
    if ((kind == 4) || (kind == 5U) || (kind == 6)) {
        if (*(s32 *)((u8 *)data + 0x1C) != 0) {
            callback = (void (*)(void))lSzModel_Draw_DefFunc;
        }
    }
    return SzModel_DrawWithFunc_Pipe(packet, index, pos, rot, scale, header, flags, callback, 0);
}

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Xyzf_001EE570;

typedef struct {
    u16 count;
    u16 kind;
    u32 flags;
    u64 regs;
} Header_001EE570;

typedef struct {
    u64 dmatag;
    Header_001EE570 header;
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    f32 s0;
    f32 t0;
    Xyzf_001EE570 v0;
    f32 s1;
    f32 t1;
    Xyzf_001EE570 v1;
    u64 extra[3];
} Packet_001EE570;

/* The default per-model draw callback: copies the frame buffer into a texture and draws it back masked. */
#ifdef DOTR_DREAMCAST
s32 lSzModel_Draw_DefFunc(s32 cursor) {
#else
void lSzModel_Draw_DefFunc(s32 cursor) {
#endif
    extern s32 ExFrameBuffer2Texture_Pipe();
    MODEL_EE_DECL(extern s32 RhBase_MaskFBuffer();)
    Packet_001EE570 packet;

    ((Header_001EE570 *)&packet.header)->kind = 0x26;
    ((Header_001EE570 *)&packet.header)->count = 5;
    ((Header_001EE570 *)&packet.header)->regs = 0x42421;
    ((Header_001EE570 *)&packet.header)->flags = 0;
    packet.r = 0x80;
    packet.g = 0x80;
    packet.b = 0x80;
    packet.a = 0x80;
    packet.q = 1.0f;
    packet.v0.x = 0x6BF8;
    packet.v0.y = 0x71F8;
    packet.v0.z = 0xFFFFFF;
    packet.v0.fog = 0;
    packet.v1.x = 0x93F8;
    packet.v1.y = 0x8DF8;
    packet.v1.z = 0xFFFFFF;
    packet.v1.fog = 0;
    packet.s0 = 0.0f;
    packet.t0 = 0.0f;
    packet.s1 = 0.625f;
    packet.t1 = 0.875f;
#ifdef DOTR_DREAMCAST
    cursor = RhText_SetTextureFlush(cursor);
    cursor = ExFrameBuffer2Texture_Pipe(cursor, -1, 0, &packet.extra[1], &packet.extra[2]);
    cursor = (s32)RhBase_MaskFBuffer((void *)RhText_SetTextureFlush(cursor), 0xFF000000);
    cursor = ExSortPrim_Pipe(RhBase_SetZBufferMode(cursor, 0), (s32)(&packet.dmatag + 1), 0, 0);
    return (s32)RhBase_MaskFBuffer((void *)RhBase_SetZBufferMode(cursor, 1), 0);
#else
    RhBase_MaskFBuffer(RhBase_SetZBufferMode(ExSortPrim_Pipe(RhBase_SetZBufferMode(RhBase_MaskFBuffer(RhText_SetTextureFlush(ExFrameBuffer2Texture_Pipe(RhText_SetTextureFlush(cursor), -1, 0, &packet.extra[1], &packet.extra[2])), 0xFF000000), 0), (s32)(&packet.dmatag + 1), 0, 0), 1), 0);
#endif
}

#endif

typedef union { __int128 q; f32 f[4]; } Vector_001EE6C0;
typedef union { __int128 q[4]; f32 f[16]; } Matrix_001EE6C0;
typedef union { __int128 q[9]; u8 bytes[0x90]; } Effect_001EE6C0;
typedef struct {
    s8 b0:1, b1:1, b2:1, b3:1, b4:1, b5:1, b6:1, b7:1;
} ObjectFlags_001EE6C0;
typedef struct {
    u8 b0:1, b1:1, b2:1, b3:1, b4:1, b5:1, b6:1, b7:1;
} Flags_001EE6C0;
typedef struct {
    u8 base:2, overlay:2, other:4;
} TextureFlags_001EE6C0;
typedef struct {
    Vector_001EE6C0 position;
    Vector_001EE6C0 extra;
    s32 rotation[4];
    Vector_001EE6C0 scale;
} Transform_001EE6C0;
typedef struct {
    s32 model;
    Flags_001EE6C0 flags0, flags1;
    u8 pad06[2];
    ObjSlot_0031ABB0 *slot0;
    f32 value0;
    ObjSlot_0031ABB0 *slot1;
    f32 value1, value2, value3;
    u8 pad20[0xC];
    s32 depth;
    f32 values[4];
    u8 pad40[0x10];
#ifdef DOTR_DREAMCAST
    Vector_001EE6C0 previous_view_center;
#endif
} Model_001EE6C0;

#ifdef DOTR_DREAMCAST
_Static_assert(__builtin_offsetof(Model_001EE6C0, previous_view_center) == 0x50,
               "RhModel_Draw previous-center argument");

static int dotr_szmodel_has_previous_center(const u8 *state) {
    const s8 kind = (s8)state[0x1F3];
    return kind >= 4 && kind <= 6 && state[0x1FE] && (state[0x20C] & 0x60) == 0x60;
}

static bool dotr_szmodel_suppress_base_draw(const u8 *state) {
    if (!((const Obj_0031ABB0 *)state)->pad040[0xEF])
        return true;
    const s8 kind = (s8)state[0x1F3];
    if (kind >= 4 && kind <= 6)
        return false;
    return __builtin_fabsf(*(const f32 *)(state + 0x128)) <= 0.000001f ||
        (__builtin_fabsf(*(const f32 *)(state + 0x120)) <= 0.000001f &&
         __builtin_fabsf(*(const f32 *)(state + 0x124)) <= 0.000001f);
}

static int dotr_szmodel_draw_lighting(const u8 *state, dotr_model_draw_lighting_t *out) {
    const f32 gain = *(const f32 *)(state + 0x128);
    if (!dotr_szview_capture_practice_light(&out->light, (s8)state[0x1F3], gain, state[0x20C] & 0x80))
        return 0;

    out->material_gain[0] = *(const f32 *)(state + 0x120) * gain;
    out->material_gain[1] = *(const f32 *)(state + 0x124) * gain;
    out->suppress_base_draw = dotr_szmodel_suppress_base_draw(state);
    out->has_previous_center = dotr_szmodel_has_previous_center(state);
    if (out->has_previous_center)
        __builtin_memcpy(out->previous_world_center, state + 0x80, sizeof(out->previous_world_center));
    else
        __builtin_memset(out->previous_world_center, 0, sizeof(out->previous_world_center));
    return 1;
}

int dotr_szmodel_capture_draw_lighting(int slot, dotr_model_draw_lighting_t *out) {
    if (!out || slot < 0 || slot >= 0x54)
        return 0;
    const u8 *state = (const u8 *)modelSlots[slot];
    if (!state || !*(const void *const *)(state + 0x138) ||
        !*(const void *const *)(state + 0x13C))
        return 0;
    return dotr_szmodel_draw_lighting(state, out);
}

static dotr_model_motion_state_t dotr_szmodel_motion(const Obj_0031ABB0 *obj, int mask) {
    dotr_model_motion_state_t result = {
        .kind = DOTR_MODEL_REST,
        .clip = {-1, -1},
        .weight = {1.0f, 0.0f},
    };
    const int first = obj->lv[0];
    if (!dotr_szmodel_clip_ready(obj, first, mask))
        return result;

    result.kind = DOTR_MODEL_FLOAT;
    result.clip[0] = first;
    __builtin_memcpy(&result.frame[0], &obj->slots[9], 4);
    __builtin_memcpy(&result.weight[0], &obj->slots[10], 4);
    const int second = obj->lv[1];
    if (second != first && dotr_szmodel_clip_ready(obj, second, mask)) {
        result.kind = DOTR_MODEL_BLEND;
        result.clip[1] = second;
        __builtin_memcpy(&result.frame[1], &obj->slots[12], 4);
        __builtin_memcpy(&result.weight[1], &obj->slots[13], 4);
    }
    return result;
}

#ifdef DOTR_DREAMCAST_PRACTICE_ACTORS
unsigned dotr_szmodel_actor_clips(int slot, bool trails) {
    if (slot < 20 || slot > DOTR_SUMMON_SLOT || !modelSlots[slot])
        return 0;
    const Obj_0031ABB0 *obj = modelSlots[slot];
    /* Same composite alpha as capture_unit. Don't page motion tracks for
     * a hidden board unit. Battle trails and leader previews still sample. */
    if (!trails && slot < 30 && !obj->pad040[0xEF])
        return DOTR_ACTOR_SKIP_SAMPLE;
    const int available = retained_motion_masks[slot];
    const dotr_model_motion_state_t motion = dotr_szmodel_motion(obj, available);
    unsigned needed = motion.kind == DOTR_MODEL_REST ? 1u : 1u << motion.clip[0];
    if (motion.kind == DOTR_MODEL_BLEND)
        needed |= 1u << motion.clip[1];
    if (trails) {
        /* A trail can outlast the live blend. Match capture_trail_inputs
         * without taking, aging or cancelling a single saved pose. */
        for (unsigned i = 1; i < 32; ++i) {
            const Slot_001EDFD0 *saved = &motionBlurs[i];
            if (saved->index != slot)
                continue;
            for (unsigned j = 0; j < 2; ++j) {
                int clip = saved->level[j];
                if (!dotr_szmodel_clip_ready(obj, clip, available))
                    break;
                needed |= 1u << clip;
            }
        }
    }
    return needed & available;
}
#endif

int dotr_szmodel_capture_motion(int slot, dotr_model_motion_state_t *out) {
    if (!out || slot < 0 || slot >= 0x54)
        return 0;
    const Obj_0031ABB0 *obj = modelSlots[slot];
    if (!obj)
        return 0;
    if (!*(const void *const *)((const u8 *)obj + 0x138) ||
        !*(const void *const *)((const u8 *)obj + 0x13C))
        return 0;
    *out = dotr_szmodel_motion(obj, -1);
    return 1;
}
#endif
typedef struct {
    u16 count, type;
    s32 pad04;
    u64 tag;
} Header_001EE6C0;
typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Xyzf_001EE6C0;
typedef struct {
    u16 low : 5;
    u16 flag : 1;
    u16 type : 3;
    u16 high : 7;
} PrimitiveFlags_001EE6C0;
typedef struct {
    Header_001EE6C0 header;
    u8 r, g, b, a;
    f32 q;
    f32 s0, t0;
    Xyzf_001EE6C0 v0;
    f32 s1, t1;
    Xyzf_001EE6C0 v1;
    u64 extra[4];
} Primitive_001EE6C0;
typedef struct {
    Header_001EE6C0 header;
    u8 r, g, b, a;
    f32 q;
    Xyzf_001EE6C0 v0;
    Xyzf_001EE6C0 v1;
    u8 tail[4];
} Sprite_001EE6C0;

extern Vector_001EE6C0 D_00292FD0;
extern Vector_001EE6C0 D_00292FE0;

#ifdef DOTR_DREAMCAST
static f32 dotr_szmodel_radius_scale(const f32 scale[3]) {
    f32 maximum = scale[0];
    const f32 vertical = 1.0638298f * scale[1];
    maximum = maximum > vertical ? maximum : vertical;
    if (maximum < scale[2])
        maximum = scale[2];
    return maximum;
}

static void dotr_szmodel_place(dotr_model_placement_t *out, const Obj_0031ABB0 *obj,
                                const Transform_001EE6C0 *transform, f32 radius_scale,
                                const f32 *root_center, const f32 *center_offset) {
    const u8 *state = (const u8 *)obj;
    const s8 type = *(const s8 *)(state + 0x1F3);
    out->recenter = type == 4 || type == 5 || type == 6;
    out->root_radius = *(const f32 *)(state + 0x1E4) * radius_scale;
    __builtin_memcpy(out->root_center, root_center, sizeof(out->root_center));
    __builtin_memcpy(out->position, transform->position.f, sizeof(out->position));
    __builtin_memcpy(out->local_rotation, &transform->extra, sizeof(out->local_rotation));
    __builtin_memcpy(out->rotation, transform->rotation, sizeof(out->rotation));
    __builtin_memcpy(out->scale, transform->scale.f, sizeof(out->scale));
    __builtin_memcpy(out->pivot_origin, D_00292FD0.f, sizeof(out->pivot_origin));
    __builtin_memcpy(out->pivot_offset, D_00292FE0.f, sizeof(out->pivot_offset));
    if (out->recenter) {
        if (center_offset) {
            for (int i = 0; i < 3; ++i) {
                const f32 offset = center_offset[i];
                out->pivot_offset[i] = offset;
                out->pivot_origin[i] = offset * -1.0f;
            }
        }
        if (state[0x1FF]) {
            const f32 blend = (f32)state[0x1FF] / 32.0f;
            const f32 factor = 1.0f + (*(const f32 *)(state + 0x1E8) - 1.0f) * blend;
            const f32 remainder = 1.0f - blend;
            out->root_radius *= factor;
            for (int i = 0; i < 3; ++i)
                out->scale[i] *= factor;
            out->pivot_offset[0] *= remainder;
            out->pivot_offset[2] *= remainder;
        }
    }
}

static void dotr_szmodel_placement_inputs(dotr_model_placement_t *out, int slot,
                                          const Obj_0031ABB0 *obj,
                                          const Transform_001EE6C0 *transform, f32 radius_scale) {
    const u8 *state = (const u8 *)obj;
    const u8 *node = *(const u8 *const *)(state + 0x134);
    const s8 kind = *(const s8 *)(state + 0x1F3);
    f32 offset[3];
    const f32 *pivot = NULL;
    if (kind >= 4 && kind <= 6) {
        const u8 *bounds = (const u8 *)lSzModel_GetGNode(slot, 1, NULL);
        if (bounds) {
            const u8 *data = *(const u8 *const *)(state + 0x13C);
            const f32 denominator = *(const f32 *)(data + 0x54);
            for (int i = 0; i < 3; ++i)
                offset[i] = ((const f32 *)(bounds + 0x20))[i] / denominator;
            pivot = offset;
        }
    }
    dotr_szmodel_place(out, obj, transform, radius_scale, (const f32 *)(node + 0x30), pivot);
}

int dotr_szmodel_capture_retained_draw(int slot, dotr_retained_draw_inputs_t *out,
                                       const dotr_retained_draw_source_t *source) {
    return dotr_szmodel_capture_scaled_draw(slot, out, source, NULL);
}

int dotr_szmodel_capture_scaled_draw(int slot, dotr_retained_draw_inputs_t *out,
                                    const dotr_retained_draw_source_t *source,
                                    const float scale[3]) {
    if (!out || !source || slot < 0 || slot >= 0x54)
        return 0;
    const Obj_0031ABB0 *obj = modelSlots[slot];
    if (!obj)
        return 0;

    if (!dotr_szmodel_draw_lighting((const u8 *)obj, &out->lighting))
        return 0;
    Transform_001EE6C0 transform;
    __builtin_memcpy(&transform, obj, sizeof(transform));
    if (scale)
        for (int i=0; i<3; ++i) transform.scale.f[i] *= scale[i];
    dotr_szmodel_place(&out->placement, obj, &transform, dotr_szmodel_radius_scale(transform.scale.f),
                       source->root_center, source->center_offset);
    out->motion = dotr_szmodel_motion(obj, source->motion_mask);
    return 1;
}

int dotr_szmodel_capture_retained_shot(int slot, dotr_retained_draw_inputs_t *out,
                                       const dotr_retained_draw_source_t *source) {
    if (slot < 0 || slot >= 0x54 || !modelSlots[slot])
        return 0;
    const u8 *state = (const u8 *)modelSlots[slot];
    /* As in the offscreen draw, require a present, active, nonpending
     * slot. Its held Compact asset replaces the legacy RH0 pointer. */
    if ((s8)state[0x1f2] < 0 || (state[0x20c] & 0x0a) != 0x02 ||
        !dotr_szmodel_capture_retained_draw(slot, out, source))
        return 0;
    out->lighting.suppress_base_draw = false;
    out->lighting.has_previous_center = false;
    return 1;
}

int dotr_szmodel_capture_reflection(int slot, dotr_retained_draw_inputs_t *out,
        const dotr_retained_draw_source_t *source, unsigned alpha, const float intensity[3]) {
    if (!dotr_szmodel_capture_retained_shot(slot, out, source))
        return 0;
    if (!intensity && alpha == 128)
        return 1;
    const u8 *state = (const u8 *)modelSlots[slot];
    const float *values = intensity ? intensity : (const float *)(state + 0x120);
    const float gain = intensity ? intensity[2] : (int)alpha / 128.0f;
    out->lighting.material_gain[0] = values[0] * gain;
    out->lighting.material_gain[1] = values[1] * gain;
    return dotr_szview_capture_practice_light(&out->lighting.light,
        (s8)state[0x1F3], gain, state[0x20C] & 0x80);
}

int dotr_szmodel_capture_trail_inputs(const dotr_model_trail_t *pose,
                                     const dotr_retained_draw_source_t *source,
                                     dotr_retained_draw_inputs_t *out,
                                     dotr_duel_unit_filter_t *filter) {
    if (!pose || !source || !out || !filter || pose->model >= 84 || pose->blend > 3)
        return 0;
    const Obj_0031ABB0 *obj = modelSlots[pose->model];
    if (!obj || !dotr_szmodel_draw_lighting((const u8 *)obj, &out->lighting) ||
        !dotr_szmodel_capture_unit_filter(pose->model, filter))
        return 0;

    Transform_001EE6C0 transform;
    _Static_assert(sizeof(transform) == sizeof(pose->transform), "trail placement");
    __builtin_memcpy(&transform, &pose->transform, sizeof(transform));
    const float radius_scale = dotr_szmodel_radius_scale(transform.scale.f);
    dotr_szmodel_place(&out->placement, obj, &transform, radius_scale,
                       source->root_center, source->center_offset);
    /* The original draw tests the saved radius scale before recentering it.
     * Alpha belongs to the saved pose, while visibility belongs to the slot. */
    const u8 *state = (const u8 *)obj;
    out->lighting.suppress_base_draw = !pose->rgba[3] || (s8)state[0x1f2] < 0 ||
        (state[0x20c] & 0x0a) != 2 || __builtin_fabsf(radius_scale) <= 0.000001f;
    __builtin_memcpy(filter->composite_rgba, pose->rgba, sizeof(pose->rgba));
    filter->composite_mode = pose->blend;
    out->motion = (dotr_model_motion_state_t){.kind=DOTR_MODEL_REST, .clip={-1,-1}, .weight={1,0}};
    for (int i=0; i<2; ++i) {
        int clip=pose->clip[i];
        if (!dotr_szmodel_clip_ready(obj,clip,source->motion_mask) || (i && clip==pose->clip[0]))
            break;
        out->motion.kind = i ? DOTR_MODEL_BLEND : DOTR_MODEL_FLOAT;
        out->motion.clip[i] = clip;
        out->motion.frame[i] = pose->motion[i].frame;
        out->motion.weight[i] = pose->motion[i].weight;
    }
    return 1;
}

int dotr_szmodel_capture_placement(int slot, dotr_model_placement_t *out,
                                   const float position[3], const int rotation[3],
                                   const float scale[3]) {
    if (!out || slot < 0 || slot >= 0x54 || !modelSlots[slot])
        return 0;
    const Obj_0031ABB0 *obj = modelSlots[slot];
    const u8 *state = (const u8 *)obj;
    if (!*(const void *const *)(state + 0x134) ||
        !*(const void *const *)(state + 0x138) || !*(const void *const *)(state + 0x13C))
        return 0;

    Transform_001EE6C0 transform;
    __builtin_memcpy(&transform, obj, sizeof(transform));
    for (int i = 0; i < 3; ++i) {
        if (position)
            transform.position.f[i] += position[i];
        if (rotation)
            transform.rotation[i] = (s32)((u32)transform.rotation[i] + (u32)rotation[i]);
        if (scale)
            transform.scale.f[i] *= scale[i];
    }
    dotr_szmodel_placement_inputs(out, slot, obj, &transform, dotr_szmodel_radius_scale(transform.scale.f));
    return 1;
}
#endif

/* Missing fields in the shared Obj_0031ABB0 declaration, accessed by casts:
 * needs shared field: modelSlots +0x080 f32[4]
 * needs shared field: modelSlots +0x090 f32[4]
 * needs shared field: modelSlots +0x0A0 f32[8][4]
 * needs shared field: modelSlots +0x120 f32
 * needs shared field: modelSlots +0x124 f32
 * needs shared field: modelSlots +0x128 f32
 * needs shared field: modelSlots +0x134 u8*
 * needs shared field: modelSlots +0x138 s32
 * needs shared field: modelSlots +0x13C u8*
 * needs shared field: modelSlots +0x19C f32
 * needs shared field: modelSlots +0x1A0 f32
 * needs shared field: modelSlots +0x1A8 f32
 * needs shared field: modelSlots +0x1AC f32
 * needs shared field: modelSlots +0x1B0 u16[8]
 * needs shared field: modelSlots +0x1E4 f32
 * needs shared field: modelSlots +0x1E8 f32
 * needs shared field: modelSlots +0x1F0 u16
 * needs shared field: modelSlots +0x1F2 s8
 * needs shared field: modelSlots +0x1F3 s8
 * needs shared field: modelSlots +0x1F8 TextureFlags_001EE6C0
 * needs shared field: modelSlots +0x1FE u8
 * needs shared field: modelSlots +0x1FF u8
 * needs shared field: modelSlots +0x20C ObjectFlags_001EE6C0
 */

#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_MODEL_REFERENCE)
/* Absolute value. */
static inline f32 abs_001EE6C0(f32 x) {
    return (x >= 0.0f) ? x : -x;
}
#pragma global_optimizer off

/* Draws model slot `index` with draw callback `func`: its transform (plus `pos`, `rot`, `scaleIn`), lights, fog,
   textures and render frame. */
s32 SzModel_DrawWithFunc_Pipe(s32 out, s32 index, s32 pos, s32 rot, s32 scaleIn,
                 s32 headerIn, s32 flags, void (*func)(void), s32 arg_sp0) {
    Matrix_001EE6C0 matrix;
    Vector_001EE6C0 origin;
    Vector_001EE6C0 offset;
    Transform_001EE6C0 transform;
    Effect_001EE6C0 effect0;
    Model_001EE6C0 model;
    Vector_001EE6C0 position;
    Effect_001EE6C0 effect1;
    Primitive_001EE6C0 primitive;
    s32 overlay;
    s32 enabled;
    Obj_0031ABB0 *obj;
    f32 scale;
    f32 scaledY;
    u32 depth;
    void *packet;
    s32 k;
    s32 draw;
    s32 i;
    u8 *p;
    Flags_001EE6C0 *fl;
    Flags_001EE6C0 *f0;
    f32 *sx;
    f32 *sy;
    f32 *sz;
    PrimitiveFlags_001EE6C0 *pflags;
    Xyzf_001EE6C0 *pv0;
    Xyzf_001EE6C0 *pv1;
    Xyzf_001EE6C0 *sv0;
    Xyzf_001EE6C0 *sv1;
    Sprite_001EE6C0 sprite __attribute__((aligned(8)));

    origin = D_00292FD0;
    offset = D_00292FE0;
    enabled = 1;
    overlay = 0;
    draw = 0;
    if (!(SzEffect_IsUse2(0, -1) & 1) && !(SzEffect_IsUse2(1, -1) & 1) &&
        !(SzEffect_IsUse2(2, -1) & 1)) {
        enabled = 0;
    }
    if (headerIn) {
        Header_001EE6C0 *header = (Header_001EE6C0 *)headerIn;
        header->type = 7;
        header->count = 0;
        header->tag = 0;
        header->pad04 = 0;
    }
    if (index < 0 || index >= 0x54) {
        return out;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return out;
    }
    if (*(s8 *)((u8 *)obj + 0x1F2) < 0) {
        return out;
    }
    if (*(s32 *)((u8 *)obj + 0x138) == 0) {
        return out;
    }
    if (((ObjectFlags_001EE6C0 *)((u8 *)obj + 0x20C))->b3) {
        return out;
    }
    if (!((ObjectFlags_001EE6C0 *)((u8 *)obj + 0x20C))->b1) {
        return out;
    }
#ifdef DOTR_DREAMCAST
    if (headerIn == 0 && dotr_szmodel_suppress_base_draw((const u8 *)obj)) {
        return out;
    }
#else
    if (headerIn == 0) {
        s32 type;
        if (obj->pad040[0xEF] == 0) {
            return out;
        }
        type = *(s8 *)((u8 *)obj + 0x1F3);
        if (type != 4 && type != 5 && type != 6) {
            if (abs_001EE6C0(*(f32 *)((u8 *)obj + 0x128)) <= 0.000001f) {
                return out;
            }
            if (abs_001EE6C0(*(f32 *)((u8 *)obj + 0x120)) <= 0.000001f &&
                abs_001EE6C0(*(f32 *)((u8 *)obj + 0x124)) <= 0.000001f) {
                return out;
            }
        }
    }
#endif
    RhMem_CopyMemory16(&transform, obj, 4);
    if (0 != pos) {
        transform.position.f[0] += ((f32 *)pos)[0];
        transform.position.f[1] += ((f32 *)pos)[1];
        transform.position.f[2] += ((f32 *)pos)[2];
    }
    if (rot != 0) {
        transform.rotation[0] += ((s32 *)rot)[0];
        transform.rotation[1] += ((s32 *)rot)[1];
        transform.rotation[2] += ((s32 *)rot)[2];
    }
    if (0 != scaleIn) {
        transform.scale.f[0] *= ((f32 *)scaleIn)[0];
        transform.scale.f[1] *= ((f32 *)scaleIn)[1];
        transform.scale.f[2] *= ((f32 *)scaleIn)[2];
    }
    sx = &transform.scale.f[0];
    sy = &transform.scale.f[1];
    sz = &transform.scale.f[2];
#ifdef DOTR_DREAMCAST
    scale = dotr_szmodel_radius_scale(transform.scale.f);
#else
    scale = *sx;
    scaledY = 1.0638298f * *sy;
    scale = (scale > scaledY) ? scale : scaledY;
    if (scale < *sz) {
        scale = *sz;
    }
#endif
    if (abs_001EE6C0(scale) <= 0.000001f) {
        return out;
    }
    if (((TextureFlags_001EE6C0 *)((u8 *)obj + 0x1F8))->overlay && obj->pad040[0xF3]) {
        overlay = 1;
    }
    if (headerIn || overlay || motionBlurMode || ((TextureFlags_001EE6C0 *)((u8 *)obj + 0x1F8))->base ||
        obj->pad040[0xEE] != 0x80 || obj->pad040[0xED] != 0x80 ||
        obj->pad040[0xEC] != 0x80 || obj->pad040[0xEF] != 0x80) {
        if (enabled) {
            draw = RhBase_AssignRenderFrame(0, 2, 0x32);
        } else {
            draw = RhBase_AssignRenderFrame(0, 0xA, 0x31);
        }
    }
    if (draw) {
        if (motionBlurMode != 1) {
            modelDrawCache = 0;
        }
        out = (s32)RhBase_EnableRenderFrame((void *)out);
        out = (s32)RhBase_ClearRenderFrame((u8 *)out, 0);
        if (enabled && RhView_PushStack()) {
            RhView_GetCurView(&effect0);
            RhView_SetClipZ(1.0f, 1024.0f);
            RhView_Modify(&effect0);
            out = RhView_SendViewParameters(out);
        }
        if (func) {
            out = ((s32 (*)(s32))func)(out);
        }
    }
    out = SzView_SetLight_Pipe((s32)SzView_SetFog_Pipe((void *)out, 0, *(s8 *)((u8 *)obj + 0x1F3),
                        *(f32 *)((u8 *)obj + 0x128)), 0, *(s8 *)((u8 *)obj + 0x1F3));
    if (modelDrawCache != *(s32 *)((u8 *)obj + 0x138)) {
        s32 result;
        out = SzModel_LoadTexture_Pipe(out, index, *(void **)((u8 *)obj + 0x138), &result);
        modelDrawCache = *(s32 *)((u8 *)obj + 0x138);
    }
    {
#ifdef DOTR_DREAMCAST
        const dotr_model_motion_state_t motion = dotr_szmodel_motion(obj, -1);
        RhMem_FillMemory4(&model, 0, 0x18);
        model.model = *(s32 *)((u8 *)obj + 0x138);
        if (motion.kind != DOTR_MODEL_REST) {
            model.flags0.b2 = 1;
            model.flags0.b4 = 1;
            model.slot0 = obj->slots[motion.clip[0]];
            model.value0 = motion.frame[0];
            model.value2 = motion.weight[0];
        }
        if (motion.kind == DOTR_MODEL_BLEND) {
            model.flags0.b3 = 1;
            model.slot1 = obj->slots[motion.clip[1]];
            model.value1 = motion.frame[1];
            model.value3 = motion.weight[1];
        }
#else
        s8 *lv = &obj->lv[0];
        s8 *lvNext = &obj->lv[1];
        f32 *slotpos = (f32 *)&obj->slots[8];
        f32 *slotpos2 = (f32 *)&obj->slots[11];
        RhMem_FillMemory4(&model, 0, 0x18);
        model.model = *(s32 *)((u8 *)obj + 0x138);
        if (*(ObjSlot_0031ABB0 **)((*lv << 2) + (u32)obj + 0x178) != NULL) {
            ((Flags_001EE6C0 *)&model.flags0)->b2 = 1;
            ((Flags_001EE6C0 *)&model.flags0)->b4 = 1;
            model.slot0 = *(ObjSlot_0031ABB0 **)((*lv << 2) + (u32)obj + 0x178);
            model.value0 = slotpos[1];
            model.value2 = slotpos[2];
            if (*lvNext >= 0 && *lvNext != *lv && *(ObjSlot_0031ABB0 **)((*lvNext << 2) + (u32)obj + 0x178) != NULL) {
                ((Flags_001EE6C0 *)&model.flags0)->b3 = 1;
                model.slot1 = *(ObjSlot_0031ABB0 **)((*lvNext << 2) + (u32)obj + 0x178);
                model.value1 = slotpos2[1];
                model.value3 = slotpos2[2];
            }
        }
#endif
    }
    if (((ObjectFlags_001EE6C0 *)((u8 *)obj + 0x20C))->b7) {
        model.flags0.b1 = SzView_IsFogZ(0, *(s8 *)((u8 *)obj + 0x1F3));
        model.flags1.b2 = SzView_IsFogY(0, *(s8 *)((u8 *)obj + 0x1F3));
    }
    fl = &model.flags1;
    if (!fl->b2 && SzView_InqPointLight(0, *(s8 *)((u8 *)obj + 0x1F3))) {
        model.flags0.b0 = 1;
    }
    fl->b3 = 1;
    f0 = (Flags_001EE6C0 *)&model.flags0;
    f0->b7 = 1;
    model.values[0] = *(f32 *)((u8 *)obj + 0x120) * *(f32 *)((u8 *)obj + 0x128);
    model.values[1] = *(f32 *)((u8 *)obj + 0x124) * *(f32 *)((u8 *)obj + 0x128);
    model.values[2] = 1.0f;
    if (*(s8 *)((u8 *)obj + 0x1F3) == 4 || *(s8 *)((u8 *)obj + 0x1F3) == 5 ||
        *(s8 *)((u8 *)obj + 0x1F3) == 6) {
        GetAnyCoordinateInit();
        if (*(u8 *)((u8 *)obj + 0x1FE) &&
            ((ObjectFlags_001EE6C0 *)((u8 *)obj + 0x20C))->b6) {
            BookingGetAnyCoordinate(1);
            if (0 == motionBlurMode) {
                if (*(u8 *)((u8 *)obj + 0x1F0) < 0xFF) {
                    BookingGetAnyCoordinate(*(u8 *)((u8 *)obj + 0x1F0));
                }
                *(u16 *)((u8 *)obj + 0x1F0) &= 0x7FFF;
                i = 0;
                p = (u8 *)obj;
                do {
                    if (*(u8 *)(p + 0x1B0) < 0xFF) {
                        BookingGetAnyCoordinate(*(u8 *)(0x1B0 + p));
                    }
                    *(u16 *)(p + 0x1B0) &= 0x7FFF;
                    p += 2;
                    i++;
                } while (i < 8);
            }
#ifdef DOTR_DREAMCAST
            if (dotr_szmodel_has_previous_center((const u8 *)obj)) {
                RhGeom_PushMatrix(0);
                RhGeom_MulMatrixVector(&model.previous_view_center, NULL, (u8 *)obj + 0x80);
                fl->b4 = 1;
                RhGeom_PopMatrix();
            }
#else
            if (((ObjectFlags_001EE6C0 *)((u8 *)obj + 0x20C))->b5) {
                RhGeom_PushMatrix(0);
                *(Vec4f *)&position = *(Vec4f *)((u8 *)obj + 0x80);
                RhGeom_MulMatrixVector(&position, NULL, &position);
                fl->b4 = 1;
                RhGeom_PopMatrix();
            }
#endif
            ((ObjectFlags_001EE6C0 *)((u8 *)obj + 0x20C))->b5 = 0;
        }
    }
    RhGeom_PushMatrix(0);
#ifdef DOTR_DREAMCAST
    dotr_model_placement_t placement;
    f32 parent[16];
    dotr_szmodel_placement_inputs(&placement, index, obj, &transform, scale);
    *(f32 *)(*(u8 **)((u8 *)obj + 0x134) + 0x3C) = placement.root_radius;
    RhGeom_GetMatrix(parent);
    dotr_model_to_view(matrix.f, parent, &placement);
    RhGeom_SetMatrix(&matrix);
#else
    *(f32 *)(*(u8 **)((u8 *)obj + 0x134) + 0x3C) =
        *(f32 *)((u8 *)obj + 0x1E4) * scale;
#endif
    if (*(s8 *)((u8 *)obj + 0x1F3) == 4 || *(s8 *)((u8 *)obj + 0x1F3) == 5 || *(s8 *)((u8 *)obj + 0x1F3) == 6) {
#ifndef DOTR_DREAMCAST
        s32 bounds;
        bounds = lSzModel_GetGNode(index, 1, NULL);
        if (bounds) {
            f32 denominator;
            f32 *o1 = &origin.f[1];
            f32 *o2 = &origin.f[2];
            denominator = *(f32 *)(*(u8 **)((u8 *)obj + 0x13C) + 0x54);
            origin.f[0] = *(f32 *)((u8 *)bounds + 0x20) / denominator;
            *o1 = *(f32 *)((u8 *)bounds + 0x24) / denominator;
            *o2 = *(f32 *)((u8 *)bounds + 0x28) / denominator;
            offset.f[0] = origin.f[0];
            offset.f[1] = *o1;
            offset.f[2] = *o2;
            origin.f[0] *= -1.0f;
            *o1 *= -1.0f;
            *o2 *= -1.0f;
        }
        if (*(u8 *)((u8 *)obj + 0x1FF)) {
            f32 blend = (f32)(u32)*(u8 *)((u8 *)obj + 0x1FF) / 32.0f;
            f32 factor;
            f32 remainder;
            factor = 1.0f + (*(f32 *)((u8 *)obj + 0x1E8) - 1.0f) * blend;
            *(f32 *)(*(u8 **)((u8 *)obj + 0x134) + 0x3C) *= factor;
            remainder = 1.0f - blend;
            *sx *= factor;
            *sy *= factor;
            *sz *= factor;
            offset.f[0] *= remainder;
            offset.f[2] *= remainder;
        }
        RhGeom_ScaleRotXYZTransMatrix(0, 0, (s32 *)&transform.extra, transform.position.f);
        RhGeom_GetScaleRotXYZTransMatrix(&matrix, (f32 *)&transform.scale, transform.rotation, offset.f);
        RhGeom_MulMatrix(0, &matrix);
        RhGeom_GetTransMatrix(&matrix, origin.f);
        RhGeom_MulMatrix(0, &matrix);
#endif
        packet = RhModel_Draw((void *)out, &model);
        if (*(u8 *)((u8 *)obj + 0x1FE) &&
            ((ObjectFlags_001EE6C0 *)((u8 *)obj + 0x20C))->b6) {
            if (f0->b2 && GetAnyCoordinate(1, &matrix)) {
                *(f32 *)((u8 *)obj + 0x80) = matrix.f[12];
                *(f32 *)((u8 *)obj + 0x84) = matrix.f[13];
                *(f32 *)((u8 *)obj + 0x88) = matrix.f[14];
                *(f32 *)((u8 *)obj + 0x8C) = 1.0f;
            } else {
                RhView_GetWorldViewMatrix(&matrix);
                RhGeom_InvertMatrix(&matrix, &matrix);
                RhGeom_MulMatrixRev(0, (s32)&matrix);
                RhGeom_MulMatrixVector(&obj->pad040[0x40], NULL, &obj->pad040[0x50]);
            }
            if (!motionBlurMode && f0->b2) {
                if (*(u8 *)((u8 *)obj + 0x1F0) < 0xFF &&
                    GetAnyCoordinate(*(u8 *)((u8 *)obj + 0x1F0), obj->pad040)) {
                    *(u16 *)((u8 *)obj + 0x1F0) |= 0x8000;
                }
                k = 0;
                i = (s32)obj;
                p = (u8 *)obj;
                do {
                    if (*(u8 *)(i + 0x1B0) < 0xFF &&
                        GetAnyCoordinate(*(u8 *)(i + 0x1B0), &matrix)) {
                        *(u16 *)(0x1B0 + i) |= 0x8000;
                        *(f32 *)(p + 0xA0) = matrix.f[12];
                        *(f32 *)(p + 0xA4) = matrix.f[13];
                        *(f32 *)(0xA8 + p) = matrix.f[14];
                        *(f32 *)(0xAC + p) = 1.0f;
                    }
                    k++;
                    i += 2;
                    p += 0x10;
                } while (k < 8);
            }
            ((ObjectFlags_001EE6C0 *)((u8 *)obj + 0x20C))->b5 = 1;
        }
    } else {
#ifndef DOTR_DREAMCAST
        RhGeom_ScaleRotXYZTransMatrix(0, 0, (s32 *)&transform.extra, transform.position.f);
        RhGeom_GetScaleRotXYZTransMatrix(&matrix, (f32 *)&transform.scale, transform.rotation, NULL);
        RhGeom_MulMatrix(0, &matrix);
#endif
        packet = RhModel_Draw((void *)out, &model);
        if (((ObjectFlags_001EE6C0 *)((u8 *)obj + 0x20C))->b6) {
            RhView_GetWorldViewMatrix(&matrix);
            RhGeom_InvertMatrix(&matrix, &matrix);
            RhGeom_MulMatrixRev(0, (s32)&matrix);
            RhGeom_MulMatrixVector(&obj->pad040[0x40], NULL, &obj->pad040[0x50]);
            ((ObjectFlags_001EE6C0 *)((u8 *)obj + 0x20C))->b5 = 1;
        }
    }
    RhGeom_PopMatrix();
    *(s32 *)&model.depth = depth = Ex3d_GetSampleZ(&obj->pad040[0x40], 0.0f);
    if (flags && !(flags & 0x80000000)) {
        *(s32 *)flags = *(s32 *)&model.depth;
        if (draw == 0 && *(s32 *)(*(u8 **)((u8 *)obj + 0x13C) + 0x1C) == 0) {
            *(s32 *)flags = 0;
        }
    }
    if (draw != 0) {
        if (0x80000000 & flags) {
            depth = flags & 0x7FFFFFFF;
        }
        if (overlay) {
            ((Header_001EE6C0 *)&sprite.header)->type = 6;
            ((Header_001EE6C0 *)&sprite.header)->count = 3;
            ((Header_001EE6C0 *)&sprite.header)->tag = 0x441;
            ((Header_001EE6C0 *)&sprite.header)->pad04 = 0;
            ExAssignAlpha(&sprite, ExGetAlphaVal(((TextureFlags_001EE6C0 *)((u8 *)obj + 0x1F8))->overlay));
            sprite.r = obj->pad040[0xF2];
            sprite.g = obj->pad040[0xF1];
            sprite.b = obj->pad040[0xF0];
            sprite.a = func_001A23B0((f32)(u32)obj->pad040[0xF3] *
                                         *(f32 *)((u8 *)obj + 0x128));
            sprite.q = 1.0f;
            (sv0 = (Xyzf_001EE6C0 *)&sprite.v0)->x = 0x6C00;
            sprite.v0.y = 0x7200;
            sv0->z = 0xFFFFFF;
            sprite.v0.fog = 0;
            (sv1 = (Xyzf_001EE6C0 *)&sprite.v1)->x = 0x9400;
            sprite.v1.y = 0x8E00;
            sv1->z = 0xFFFFFF;
            sprite.v1.fog = 0;
            packet = RhBase_MaskFBuffer((void *)ExSortPrim_Pipe((s32)RhBase_MaskFBuffer(packet, 0xFF000000), (s32)&sprite, 0, 0), 0);
        }
        if (arg_sp0) {
            packet = ((void *(*)(void *))arg_sp0)(packet);
        }
        ((Header_001EE6C0 *)&primitive.header)->type = 0x26;
        ((Header_001EE6C0 *)&primitive.header)->count = 5;
        ((Header_001EE6C0 *)&primitive.header)->tag = 0x42421;
        ((Header_001EE6C0 *)&primitive.header)->pad04 = 0;
        ExAssignAlpha(&primitive, ExGetAlphaVal(((TextureFlags_001EE6C0 *)((u8 *)obj + 0x1F8))->base));
        primitive.r = obj->pad040[0xEE];
        primitive.g = obj->pad040[0xED];
        primitive.b = obj->pad040[0xEC];
        primitive.a = obj->pad040[0xEF];
        primitive.q = 1.0f;
        (pv0 = (Xyzf_001EE6C0 *)&primitive.v0)->x = 0x6BF8;
        primitive.v0.y = 0x71F8;
        pv0->z = depth;
        primitive.v0.fog = 0;
        (pv1 = (Xyzf_001EE6C0 *)&primitive.v1)->x = 0x93F8;
        primitive.v1.y = 0x8DF8;
        pv1->z = depth;
        primitive.v1.fog = 0;
        primitive.s0 = 0.0f;
        primitive.t0 = 0.0f;
        primitive.s1 = 0.625f;
        primitive.t1 = 0.875f;
        pflags = (PrimitiveFlags_001EE6C0 *)&primitive.extra[2];
        RhBase_GetTextureInfoForRender(&primitive.extra[1], pflags);
        pflags->flag = pflags->type = 0;
        packet = (void *)RhText_SetTextureFlush((s32)RhBase_DisableRenderFrame(packet));
        if (enabled && RhView_PopStack()) {
            RhView_GetCurView(&effect1);
            RhView_Modify(&effect1);
            packet = (void *)RhView_SendViewParameters((s32)packet);
        }
        RhBase_FreeRenderFrame();
        if (headerIn != 0) {
            *(Primitive_001EE6C0 *)headerIn = primitive;
        } else {
            packet = ExDitherMode_Pipe((void *)RhBase_SetZBufferMode(ExSortPrim_Pipe(RhBase_SetZBufferMode((s32)ExDitherMode_Pipe(packet, 0), 0), (s32)&primitive, 0, 0), 1), 1);
        }
        if (1 != motionBlurMode) {
            modelDrawCache = 0;
        }
    }
    return (s32)packet;
}

struct DotrExSortVec {
    float x, y, z, w;
};
extern int D_0031BB00_1ef8a0;
extern long func_00208680_b(int, int);
extern int func_002084D0_b(int, long);
extern int func_00207500_b(void);
#pragma global_optimizer reset

/* Draws model slot `index` sorted by depth (with its motion blur), between anchors. */
int SzModel_ExSort_Pipe(int cursor, int index, int c, int d, int e, int f, int g)
{
    struct DotrExSortVec position;
    int chain;
    int depth;
    int packet;
    int out;
    float dz;
    float z;
    int result;

    modelDrawCache = 0;
    out = ExDitherMatrixEz_Pipe(ExSetAnchor_Pipe(cursor), 2);
    if (D_0031BB00_1ef8a0 == 0) {
        out = SzModel_DrawMotionBlur_Pipe(RhBase_SetZBufferMode(out, 0), index);
    }
    out = RhBase_SetZBufferMode(SzModel_Draw_Pipe(RhBase_SetZBufferMode(out, 1), index, c, d, e, f, g), 0);
    out = ExDitherMatrixEz_Pipe(out, 3);
#ifdef DOTR_DREAMCAST
    packet = ExClampMode_Pipe(out, ExGetRegVal(0, 4));
#else
    packet = func_002084D0_b(out, func_00208680_b(0, 4));
#endif
    if (SzModel_GetCenter(index, &position) != 0) {
        depth = SzModel_GetMaxOT(index);
        dz = 0.0f;
        if (depth < 0) {
            depth = 0;
        }
        if (D_0031BB00_1ef8a0 == 2) {
            dz = SzModel_GetRadius(index) / 2.0f;
        }
        z = Ex3d_GetSampleW(&position, dz);
#ifdef DOTR_DREAMCAST
        chain = (s32)ExGetMyOT();
#else
        chain = func_00207500_b();
#endif
        depth = z < (float)depth ? depth : func_001A23B0(z);
        result = ExSortAnchor_Pipe(packet, cursor, chain, depth);
    } else {
        return cursor;
    }
    return result;
}

/* Draws model slot `index` with its matrices left as they are (calculation turned off for this draw). */
s32 SzModel_DrawWithOutCalc_Pipe(s32 packet, s32 index, s32 pos, s32 rot, s32 scale, s32 header, s32 flags) {
    s32 saved;

    saved = SzModel_GetCalcFlag(index);
    SzModel_SetCalcFlag(index, 0);
    packet = SzModel_Draw_Pipe(packet, index, pos, rot, scale, header, flags);
    SzModel_SetCalcFlag(index, saved);
    return packet;
}

#endif

/* Finds node `node` of model slot `index`'s node tree; the tree's depth through `maxDepth`. */
s32 lSzModel_GetGNode(s32 index, s32 node, s32 *maxDepth) {
    s32 count;
    Obj_0031ABB0 *obj;
    s32 root;

    count = 0;
    if ((index < 0) || (index >= 0x54)) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (maxDepth != NULL) {
        *maxDepth = 1;
    }
    root = *(s32 *)((u8 *)obj + 0x134);
#ifdef DOTR_DREAMCAST
    if (!root)
        return 0; /* Compact owners have no relocatable RH0 tree. */
#endif
    return lSzModel_TraceGNode(node, root, root, &count, 0, maxDepth, 0);
}

typedef struct Node_001EFBD0 {
    u8 pad0[0x1C];
    s32 child;
    u8 pad20[0xC];
    s32 sibling;
} Node_001EFBD0;

/* Walks a model's node tree looking for node `target`. */
s32 lSzModel_TraceGNode(s32 target, s32 base, s32 node, s32 *index,
                  s32 depthAddress, s32 *maxDepth, s32 callbackAddress) {
    s32 nextDepth;
    s32 result;
    s32 currentDepth;

    if (maxDepth != NULL && depthAddress != 0) {
        if (*maxDepth < *(s32 *)depthAddress) {
            *maxDepth = *(s32 *)depthAddress;
        }
    }

    for (;;) {
        if (callbackAddress != 0) {
            ((void (*)(s32, s32))callbackAddress)(*index, node);
        }
        if (target >= 0 && *index == target) {
            return node;
        }
        *index += 1;
        if (*(s32 *)(node + 0x1C) != 0) {
            currentDepth = depthAddress != 0 ? *(s32 *)depthAddress : 1;
            nextDepth = currentDepth + 1;
            result = lSzModel_TraceGNode(target, base,
                base + (*(s32 *)(node + 0x1C) & 0x0FFFFFFF),
                index, (s32)&nextDepth, maxDepth, callbackAddress);
            if (result != 0) {
                if (depthAddress != 0) {
                    *(s32 *)depthAddress += 1;
                }
                return result;
            }
        }
        if (((Node_001EFBD0 *)node)->sibling == 0) {
            break;
        }
        node = base + (((Node_001EFBD0 *)node)->sibling & 0x0FFFFFFF);
    }
    return 0;
}

#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_MODEL_REFERENCE)
/* Renders model `index` into a texture (SzModel_ShotTextureWithFunc_Pipe). */
void SzModel_ShotTextureWithFunc(s32 index, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5) {
    RhBase_SetVifPacketArea(SzModel_ShotTextureWithFunc_Pipe(RhBase_GetVifPacketArea(), index, arg1, arg2, arg3, arg4, arg5));
}

typedef struct Bits_001EFDC0 {
    u64 low : 5;
    u64 flag : 1;
    u64 kind : 3;
    u64 rest : 55;
} Bits_001EFDC0;

typedef struct Word_001EFDC0 {
    u64 value;
} Word_001EFDC0;

typedef struct Info_001EFDC0 {
    u64 head;
    u8 data[0x40];
    Word_001EFDC0 word;
    Bits_001EFDC0 bits;
} Info_001EFDC0;

/* Renders model slot `index` into a texture of `size`, with draw callback `func` if given; the texture's words
   through outWord / outBits. */
s32 SzModel_ShotTextureWithFunc_Pipe(s32 packet, s32 index, s32 size, s32 outWord, s32 outBits, s32 func, s32 funcArg) {
    extern s32 SzModel_DrawWithFunc_Pipe();
    extern s32 ExClampMode_Pipe();
    Info_001EFDC0 info;
    s32 saved;
    s32 ret;

    saved = SzModel_GetCalcFlag(index);
    modelDrawCache = 0;
    packet = ExDitherMatrixEz_Pipe(packet, 2);
    packet = RhBase_SetZBufferMode(packet, 1);
    SzModel_SetCalcFlag(index, 0);
    if (func != 0 || funcArg != 0) {
        packet = SzModel_DrawWithFunc_Pipe(packet, index, 0, 0, 0, (s32)info.data, 0, (void (*)(void))func, funcArg);
    } else {
        packet = SzModel_Draw_Pipe(packet, index, 0, 0, 0, (s32)info.data, 0);
    }
    SzModel_SetCalcFlag(index, saved);
    ret = ExClampMode_Pipe(ExDitherMatrixEz_Pipe(RhBase_SetZBufferMode(packet, 0), 3), ExGetRegVal(0, 4));
    info.bits.flag = info.bits.kind = size;
#ifdef DOTR_DREAMCAST
    _Static_assert(sizeof(info.word)==8 && sizeof(info.bits)==8, "snapshot packet fields");
    __builtin_memcpy((void *)outWord, &info.word, sizeof(info.word));
    __builtin_memcpy((void *)outBits, &info.bits, sizeof(info.bits));
#else
    *(Word_001EFDC0 *)outWord = info.word;
    *(Bits_001EFDC0 *)outBits = info.bits;
#endif
    return ret;
}

#endif

typedef struct Flags_001EFF70 {
    s64 loaded : 1;
    s64 unused1 : 2;
    s64 pending : 1;
    s64 rest : 60;
} Flags_001EFF70;

/* Starts loading model file `path` into model slot `index`. */
s32 lSzModel_LoadModel(s32 index, void *path) {
#ifdef DOTR_DREAMCAST
    if (battle_owns(index) || map_owns(index)) return 0;
#endif
    MODEL_EE_DECL(extern void lSzModel_FreeModel(s32);)
    extern void lSzModel_LoadModelCB();
    extern s32 SzFile_ReadRequest();
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (((Flags_001EFF70 *)&obj->lv[0x2C])->pending) {
        return 0;
    }
    lSzModel_FreeModel(index);
    ((Flags_001EFF70 *)&obj->lv[0x2C])->loaded = 1;
    if (MODEL_READ(index, path, 0, -1, lSzModel_LoadModelCB, index) != 0) {
        ((Flags_001EFF70 *)&obj->lv[0x2C])->pending = 1;
    }
#ifdef DOTR_DREAMCAST
    else return 0; /* The queue retained neither the path nor a callback. */
#endif
    return 1;
}

typedef struct {
    u8 pad000[0x20C];
    s8 bit0 : 1;
    s8 : 2;
    s8 bit3 : 1;
} Obj_001F0060;

/* Starts loading part of packed model file `path` into model slot `index`. */
s32 lSzModel_LoadModelPack(s32 index, void *path, s32 address, s32 size, s32 offset, s32 readSize) {
#ifdef DOTR_DREAMCAST
    if (battle_owns(index) || map_owns(index)) return 0;
#endif
    MODEL_EE_DECL(extern void lSzModel_FreeModel(s32);)
    MODEL_EE_DECL(extern s32 lSzModel_LoadModelPackCB();)
    extern s32 SzFile_ReadRequestParam();
    Obj_001F0060 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = (Obj_001F0060 *)modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (obj->bit3) {
        return 0;
    }
    lSzModel_FreeModel(index);
    obj->bit0 = (address != 0) ? 0 : 1;
    if (MODEL_RANGE(index,path,address,size,offset,readSize,lSzModel_LoadModelPackCB,index) != 0) {
        obj->bit3 = 1;
    }
#ifdef DOTR_DREAMCAST
    else return 0;
#endif
    return 1;
}

typedef struct Fields_001F01A0 {
    u8 pad000[0x138];
    s32 *header;
    s32 *data;
    u8 pad140[0xB3];
    s8 kind;
    s16 value;
    u8 pad1F6[0x16];
    s8 loaded : 1;
    s8 unused1 : 2;
    s8 busy : 1;
    s8 unused4 : 4;
} Fields_001F01A0;

typedef struct Request_001F01A0 {
    u8 pad00[0x14];
    s32 *header;
    u8 pad18[4];
    s32 index;
} Request_001F01A0;

/* A model file has loaded (`ok`): binds it, then loads its textures, effect textures and motions. */
void lSzModel_LoadModelCB(void *request, s32 ok) {
    MODEL_EE_DECL(extern void func_0019B648();)
    extern void lSzModel_LoadCB(s32);
    extern s32 modelFolderNames[];
    extern u8 D_002CFA17[];
    extern u8 D_002CFB94[];
    s32 index;
    Fields_001F01A0 *obj;

    index = ((Request_001F01A0 *)request)->index;
#ifdef DOTR_DREAMCAST
    obj = (unsigned)index < 84 ? (Fields_001F01A0 *)modelSlots[index] : NULL;
    if (ok && (!obj || !model_body_span(((u32 **)request)[5], dotr_model_read_span(request), 0))) {
        dotr_model_discard_payload(request);
        ok = 0;
    }
#else
    if (index < 0 || index >= 0x54) {
        return;
    }
    obj = (Fields_001F01A0 *)modelSlots[index];
#endif
    if (obj != NULL) {
        if (ok == 0) {
            obj->busy = 0;
            return;
        }
        lSzModel_Clean(index);
        obj->header = ((Request_001F01A0 *)request)->header;
        obj->data = obj->header + 4;
        obj->header[1] = 0;
        RhModel_BindAddress(obj->header);
        SzModel_LoadTextureFile(index);
#ifdef DOTR_DREAMCAST
        if (obj->kind >= 4 && obj->kind <= 6) {
            queue_model_motions(index, obj->kind, obj->value, 8);
            SzModel_LoadEffectTextureFile(index);
        } else if (obj->kind == 0 || obj->kind == 3 || obj->kind == 7) {
            queue_model_motions(index, obj->kind, obj->value, 1);
        }
#else
        switch (obj->kind) {
        case 4:
        case 5:
        case 6: {
            u8 format[128];
            u8 path[128];
            s32 value;
            s32 base;
            s32 i;

            value = obj->value;
            base = modelFolderNames[obj->kind];
            func_0019B648(format, D_002CFB94, SzFile_GetEnv((s32)D_002CFA17), base, base);
            for (i = 0; i < 8; i++) {
                func_0019B648(path, format, value, value, i + 0x61);
                lSzModel_LoadMotion(index, i, (s32)path);
            }
            SzModel_LoadEffectTextureFile(index);
            break;
        }
        case 0:
        case 3:
        case 7: {
            u8 format[128];
            u8 path[128];
            s32 value;
            s32 base;

            value = obj->value;
            base = modelFolderNames[obj->kind];
            func_0019B648(format, D_002CFB94, SzFile_GetEnv((s32)D_002CFA17), base, base);
            func_0019B648(path, format, value, value, 0x61);
            lSzModel_LoadMotion(index, 0, (s32)path);
            break;
        }
        }
#endif
        SzFile_EntryGroup(index, (s32)lSzModel_LoadCB);
    }
}

typedef struct Fields_001F0390 {
    u8 pad000[0x1F3];
    s8 kind;
    s16 value;
    u8 pad1F6[0x16];
    s8 loaded : 1;
    s8 unused1 : 2;
    s8 busy : 1;
    s8 unused4 : 4;
} Fields_001F0390;

typedef struct Request_001F0390 {
    u8 pad00[0x14];
    s32 *header;
    u8 pad18[4];
    s32 index;
} Request_001F0390;

/* A packed model has loaded (`ok`): binds it, or falls back to the single model file. */
#ifdef DOTR_DREAMCAST
void lSzModel_LoadModelPackCB(void *request, s32 ok) {
#else
void lSzModel_LoadModelPackCB(s32 request, s32 ok) {
#endif
    MODEL_EE_DECL(extern void func_0019B648();)
    extern void lSzModel_LoadModelCB();
    extern s32 SzFile_ReadRequest();
    extern s32 modelFolderNames[];
    extern u8 D_002CFA17[];
    extern u8 D_002CFA1D[];
    u8 format[128];
    u8 path[128];
    s32 index;
    Fields_001F0390 *obj;
    s32 base;

    index = ((Request_001F0390 *)request)->index;
#ifdef DOTR_DREAMCAST
    obj = (unsigned)index < 84 ? (Fields_001F0390 *)modelSlots[index] : NULL;
    ok = dotr_model_accept_pack((void *)request, ok, obj != NULL);
    if (!obj) return;
#else
    if (index < 0 || index >= 0x54) {
        return;
    }
    obj = (Fields_001F0390 *)modelSlots[index];
#endif
    if (obj != NULL) {
#ifndef DOTR_DREAMCAST
        if (ok != 0 && *((Request_001F0390 *)request)->header != 0x304852) {
            ok = 0;
        }
#endif
        if (ok == 0) {
#ifdef DOTR_DREAMCAST
            if (!model_file_name((char *)path, sizeof(path), obj->kind, obj->value, 0)) {
                obj->busy = 0;
                return;
            }
#else
            base = modelFolderNames[obj->kind];
            func_0019B648(format, D_002CFA1D, SzFile_GetEnv((s32)D_002CFA17), base, base);
            func_0019B648(path, format, obj->value, obj->value);
#endif
            obj->loaded = 1;
            request = MODEL_READ(index, path, 0, -1, lSzModel_LoadModelCB, index);
            obj->busy = (request != 0) ? 1 : 0;
        } else {
            lSzModel_Clean(index);
            lSzModel_BindModelByAddr(index, ((Request_001F0390 *)request)->header);
        }
    }
}

typedef struct {
    u32 header[2];
    u8 data[0x7FF8];
} FixedBlock_001F0500;

/* Binds the model data at `address` to model slot `index`: its node tree, textures and up to eight motions. */
s32 lSzModel_BindModelByAddr(s32 index, void *address) {
    Obj_0031ABB0 *obj;
    u8 *motionData;
    s32 motion;
    Obj_0031ABB0 *objMotion;
    Obj_0031ABB0 *cur;
    s32 i;
    u8 *temp_v1;

    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    *(u8 **)&obj->pad040[0xF8] = address;
    *(u8 **)((u8 *)obj + 0x13C) = *(u8 **)&obj->pad040[0xF8] + 0x10;
    RhModel_BindAddress(*(u8 **)&obj->pad040[0xF8]);
    SzModel_BindTextureFile(index);
    temp_v1 = *(u8 **)&obj->pad040[0xF8];
    motion = 0;
    objMotion = obj;
    motionData = temp_v1 + *(s32 *)(temp_v1 + 0xC);
    do {
        if (*(s32 *)(*(u8 **)&obj->pad040[0xF8] + 4) & (1 << motion)) {
            objMotion->slots[0] = (ObjSlot_0031ABB0 *)motionData;
            NjaReloc_Adjust_M3DMOT(objMotion->slots[0]);
            objMotion->vals[0] = objMotion->slots[0]->f14->f4;
            motionData += *(s32 *)(motionData + 4);
        } else {
            objMotion->vals[0] = 1;
            objMotion->slots[0] = NULL;
        }
        motion += 1;
        objMotion = (Obj_0031ABB0 *)((u8 *)objMotion + 4);
    } while (motion < 8);
    if (*(s32 *)(*(u8 **)&obj->pad040[0xF8] + 4) & 0x100) {
        *(u8 **)((u8 *)obj + 0x164) = motionData;
        motionData = ((FixedBlock_001F0500 *)motionData)->data + 0x7FF8;
    } else {
        *(u8 **)((u8 *)obj + 0x164) = NULL;
    }
    if (*(s32 *)(*(u8 **)&obj->pad040[0xF8] + 4) & 0x200) {
#ifdef DOTR_DREAMCAST
        rh2_bind_validated((u32 *)motionData);
#else
        RhText_BindAddress((s32) motionData);
#endif
        *(u8 **)((u8 *)obj + 0x140) = motionData;
        motionData += *(s32 *)(motionData + 8);
    } else {
        *(u8 **)((u8 *)obj + 0x140) = NULL;
    }
    if (*(s32 *)(*(u8 **)&obj->pad040[0xF8] + 4) & 0x400) {
        *(u8 **)((u8 *)obj + 0x168) = motionData;
        motionData = ((FixedBlock_001F0500 *)motionData)->data + 0x7FF8;
    } else {
        *(u8 **)((u8 *)obj + 0x168) = NULL;
    }
    i = 0;
    cur = obj;
    do {
        if (*(s32 *)(*(u8 **)&obj->pad040[0xF8] + 4) & (1 << (i + 0xB))) {
#ifdef DOTR_DREAMCAST
            rh2_bind_validated((u32 *)motionData);
#else
            RhText_BindAddress((s32) motionData);
#endif
            *(u8 **)((u8 *)cur + 0x144) = motionData;
            motionData += *(s32 *)(motionData + 8);
        } else {
            *(u8 **)((u8 *)cur + 0x144) = NULL;
        }
        i += 1;
        cur = (Obj_0031ABB0 *)((u8 *)cur + 4);
    } while (i < 8);
    if (*(s32 *)(*(u8 **)&obj->pad040[0xF8] + 4) & 0x80000) {
        s32 size = (*(s32 *)(motionData + 8) + 0xF) & ~0xF;
        *(u8 **)((u8 *)obj + 0x16C) = motionData;
        motionData += size;
    }
    if (*(s32 *)(*(u8 **)&obj->pad040[0xF8] + 4) & 0x100000) {
        s32 size = (*(s32 *)(motionData + 8) + 0xF) & ~0xF;
        *(u8 **)((u8 *)obj + 0x170) = motionData;
        motionData += size;
    }
    if (*(s32 *)(*(u8 **)&obj->pad040[0xF8] + 4) & 0x200000) {
        *(u8 **)((u8 *)obj + 0x174) = motionData;
    } else {
        *(u8 **)((u8 *)obj + 0x174) = NULL;
    }
    lSzModel_LoadCB(index);
    return 1;
}

/* Starts loading motion file `path` into motion slot `motion` (0..7) of model slot `index`. */
s32 lSzModel_LoadMotion(s32 index, s32 motion, s32 path) {
    MODEL_EE_DECL(extern void SzFile_ReadRequest();)

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    if (motion < 0 || motion >= 8) {
        return 0;
    }
    if (modelSlots[index] == NULL) {
        return 0;
    }
    lSzModel_FreeMotion(index, motion);
    MODEL_READ(index, path, 0, -1, lSzModel_LoadMotionCB, (index << 8) | motion);
    return 1;
}

typedef struct {
    u8 pad00[0x14];
    ObjSlot_0031ABB0 *f14;
    u8 pad18[4];
    s32 f1C;
} Arg_001F0830;

/* A motion file has loaded (`ok`): relocates it and binds it to its model. */
void lSzModel_LoadMotionCB(void *request, s32 ok) {
    Arg_001F0830 *a = (Arg_001F0830 *)request;
    s32 v;
    s32 idx;
    s32 sub;
    Obj_0031ABB0 *base;

    v = a->f1C;
    idx = v >> 8;
    sub = v & 0xFF;
#ifdef DOTR_DREAMCAST
    if (!ok) return; /* Failed transfer: the queue still owns the payload. */
    if ((unsigned)idx >= 84 || sub >= 8 || !modelSlots[idx] ||
        !model_motion_span((const u32 *)a->f14, dotr_model_read_span(request))) {
        dotr_model_discard_payload(request);
        return;
    }
#endif
    if (idx < 0 || idx >= 0x54) {
        return;
    }
    base = modelSlots[idx];
    if (base != NULL && ok != 0) {
        base->slots[sub] = a->f14;
        NjaReloc_Adjust_M3DMOT(base->slots[sub]);
        base->vals[sub] = base->slots[sub]->f14->f4;
    }
}

typedef struct {
    s8 owns_data : 1;
    s8 reserved : 2;
    s8 busy : 1;
    s8 rest : 4;
} Flags_001F08D0;

/* Reads a word of a model record. */
static inline s32 read_001F08D0(void *obj, s32 offset) {
    return *(s32 *)((u8 *)obj + offset);
}

/* Clears a word of a model record. */
static inline void clear_001F08D0(void *obj, s32 offset) {
    *(s32 *)((u32)obj + offset) = 0;
}

/* Whether a model record is still loading. */
static inline s32 busy_001F08D0(void *obj) {
    return ((Flags_001F08D0 *)obj)[0x20C].busy;
}

/* Whether a model record owns its data. */
static inline s32 owns_001F08D0(void *obj) {
    return ((Flags_001F08D0 *)((u32)obj + 0x20C))->owns_data;
}
#pragma global_optimizer off

/* Frees model slot `index`'s model, motions, effects and camera requests. */
s32 lSzModel_FreeModel(s32 index) {
    u8 *data;
    Obj_0031ABB0 *obj;

#ifdef DOTR_DREAMCAST
    if (viewer_owns(index) || battle_owns(index) || map_owns(index))
        return 0;
#endif
    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_PRACTICE_ACTORS)
    if (dotr_practice_actor_game_owns(index))
        return dotr_practice_actor_game_release(index) == 0;
#endif
    data = (u8 *)read_001F08D0(obj, 0x138);
#ifdef DOTR_DREAMCAST
    /* A queued first read has a live callback but no bound data yet. */
    if (busy_001F08D0(obj)) return 0;
    retire_opening_stone(index);
    retire_board_slot(index);
#endif
    if (data == NULL) {
        return 1;
    }
#ifndef DOTR_DREAMCAST
    if (busy_001F08D0(obj)) {
        return 0;
    }
#endif

    if (*(s32 *)(data + 4) != 0) {
        s32 i;
        u8 *cursor;

        i = 0;
        cursor = (u8 *)obj;
        do {
            i++;
            *(s32 *)(cursor + 0x178) = 0;
            cursor += 4;
        } while (i < 8);
        clear_001F08D0(obj, 0x140);
        {
            u8 *clear_cursor;
            s32 j;

            j = 0;
            clear_cursor = (u8 *)obj;
            do {
                j++;
                *(s32 *)(clear_cursor + 0x144) = 0;
                clear_cursor += 4;
            } while (j < 8);
        }
    } else {
        s32 slot;
        u8 *metadata;
        s32 resource;

        metadata = (u8 *)read_001F08D0(obj, 0x13C);
        if (*(s32 *)(metadata + 0x2C) != 0) {
            s32 *table;
            s32 *resources;
            s32 count;
            s32 k;

            k = 0;
            table = (s32 *)(data + *(s32 *)(metadata + 0x28));
            count = table[0];
            resources = table + 4;
            if (0 < count) {
                do {
                    resource = resources[0];
                    if (resource != 0) {
                        SzMem_Free(resource);
                    }
                    resource = resources[2];
                    if (resource != 0) {
                        SzMem_Free(resource);
                    }
                    k++;
                    resources += 4;
                } while (k < count);
            }
        }
        slot = 0;
        do {
            lSzModel_FreeMotion(index, slot);
            slot++;
        } while (slot < 8);
        resource = read_001F08D0(obj, 0x140);
        if (resource != 0) {
            SzMem_Free(resource);
            clear_001F08D0(obj, 0x140);
        }
        {
            u8 *cursor;
            s32 l;

            l = 0;
            cursor = (u8 *)obj;
            do {
                resource = *(s32 *)(cursor + 0x144);
                if (resource != 0) {
                    SzMem_Free(resource);
                    *(s32 *)(cursor + 0x144) = 0;
                }
                l++;
                cursor += 4;
            } while (l < 8);
        }
    }

    clear_001F08D0(obj, 0x164);
    clear_001F08D0(obj, 0x168);
    SzView_FreeRequest(0, 1);
    if (*(s32 *)((u8 *)read_001F08D0(obj, 0x138) + 4) & 0x80000) {
        clear_001F08D0(obj, 0x16C);
    } else if (read_001F08D0(obj, 0x16C) != 0) {
        SzMem_Free(read_001F08D0(obj, 0x16C));
        clear_001F08D0(obj, 0x16C);
    }
    if (*(s32 *)((u8 *)read_001F08D0(obj, 0x138) + 4) & 0x100000) {
        clear_001F08D0(obj, 0x170);
    } else if (read_001F08D0(obj, 0x170) != 0) {
        SzMem_Free(read_001F08D0(obj, 0x170));
        clear_001F08D0(obj, 0x170);
    }
    if (*(s32 *)((u8 *)read_001F08D0(obj, 0x138) + 4) & 0x200000) {
        clear_001F08D0(obj, 0x174);
    } else if (read_001F08D0(obj, 0x174) != 0) {
        SzMem_Free(read_001F08D0(obj, 0x174));
        clear_001F08D0(obj, 0x174);
    }
    if (read_001F08D0(obj, 0x1EC) >= 0) {
        SzEffect_Destroy(read_001F08D0(obj, 0x1EC));
    }
    if (owns_001F08D0(obj)) {
        SzMem_Free((s32)(u8 *)read_001F08D0(obj, 0x138));
    }
#ifdef DOTR_DREAMCAST
    clear_001F08D0(obj, 0x138);
    merge_detach(index);
    SzModel_CancelMotionBlur(index);
#else
    {
        s32 n;
        Entry_001EDF20 *entry;

        n = 1;
        entry = D_0031AD70;
        clear_001F08D0(obj, 0x138);
        do {
            if (entry->id >= 0 && (index < 0 || entry->id == index)) {
                entry->id = -1;
            }
            n++;
            entry++;
        } while (n < 0x20);
    }
#endif
    return 1;
}
#pragma global_optimizer reset

/* Frees motion slot `motion` (0..7) of model slot `index`. */
s32 lSzModel_FreeMotion(s32 index, s32 motion) {
    MODEL_EE_DECL(void SzMem_Free(void *);)
    Obj_0031ABB0 *obj;
    ObjSlot_0031ABB0 *slot;

    if ((index < 0) || (index >= 0x54)) {
        return 0;
    }
    if ((motion < 0) || (motion >= 8)) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    slot = obj->slots[motion];
    if (slot == NULL) {
        return 1;
    }
    MODEL_FREE_PTR(slot);
    obj->slots[motion] = NULL;
    obj->vals[motion] = 1;
    return 1;
}

/* Starts side `side`'s battle motion (`start`) with its camera (`close` for the close one) and effects. */
s32 SzModel_BattleSeq(s32 side, s32 start, s32 close) {
    Obj_0031ABB0 *obj;
    s32 s1;
    s32 s2;
    s32 index;
    s32 i;
    Obj_0031ABB0 *ptr;
    extern s32 SzEffect_EntryCallback();

    s1 = SzBattle_InqEntry(side);
    s2 = SzBattle_InqEntry(side ^ 1);
    index = SzDuel_GetUnitModelID(s1 >> 8, s1 & 0xFF);
    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    SzModel_SetAnimIntr(index, 2);
    SzText_FreeRequest(5, -1);
    SzEffect_ClearRefID2(s1, 1);
    SzEffect_ClearRefID2(s2, 1);
    i = 0;
    ptr = obj;
    do {
        SzText_AddFile(5, i, NULL, *(s32 *)((u8 *)ptr + 0x144));
        i += 1;
        ptr = (Obj_0031ABB0 *)((u8 *)ptr + 4);
    } while (i < 8);
    *(s32 *)((u8 *)obj + 0x1EC) = SzEffect_EntryCallback(1, *(u16 *)((u8 *)obj + 0x206), *(u16 *)((u8 *)obj + 0x208), s2, s1, (s32)lSzModel_EffectCB, index);
    if (start != 0) {
        if (*(s32 *)((u8 *)obj + 0x16C) != 0) {
            SzView_ReqCamera(0, 1, ((close != 0) ? 1 : 0) + 8, *(u16 *)((u8 *)obj + 0x202), index, (void *)*(s32 *)((u8 *)obj + 0x16C));
        }
    }
    return 1;
}

/* Starts side `side`'s second battle motion with its camera. */
s32 SzModel_BattleSeq2(s32 side, s32 start, s32 close) {
    s32 index;
    Obj_0031ABB0 *obj;
    void *data;

    index = SzBattle_InqEntry(side);
    SzBattle_InqEntry(side ^ 1);
    index = SzDuel_GetUnitModelID(index >> 8, index & 0xFF);
    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    SzModel_SetAnimIntr(index, 5);
    if (start != 0) {
        data = *(void **)((u8 *)obj + 0x170);
        if (data != NULL) {
            SzView_ReqCamera(0, 1, (close != 0 ? 1 : 0) + 8, 0, index, data);
        }
    }
    return 1;
}

/* Model slot `index`'s bounding radius. */
f32 SzModel_GetRadius(s32 index) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return -1.0f;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return -1.0f;
    }
    return *(f32 *)((u8 *)obj + 0x1E4);
}

/* Model slot `index`'s second effect texture. */
u8 *SzModel_GetEffTextureB(s32 index) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return NULL;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return NULL;
    }
    return &obj->pad040[0x104];
}

/* Model slot `index`'s monster overlay (its module), or 0. */
s32 SzModel_GetOverlayM(s32 index) {
    Obj_0031ABB0 *obj;
    void *data;
    s32 ret;

    if (index < 0 || index >= 0x54) {
        ret = 0;
    } else {
        obj = modelSlots[index];
        if (obj == NULL) {
            ret = 0;
        } else {
            data = *(void **)((u8 *)obj + 0x138);
            if (data == NULL) {
                ret = 0;
            } else if (!(*(s32 *)((u8 *)data + 4) & 0x100)) {
                ret = 0;
            } else {
                ret = *(s32 *)((u8 *)obj + 0x164);
            }
        }
    }
    return ret;
}

/* Loads model slot `index`'s battle overlay module. Returns 1 if it started. */
s32 SzModel_LoadOverlayB(s32 index) {
    Obj_0031ABB0 *obj;
    s8 kind;
    void *data;

    if ((index < 0) || (index >= 0x54)) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    data = *(void **)((u8 *)obj + 0x138);
    if (data == NULL) {
        return 0;
    }
    kind = *(s8 *)((u8 *)obj + 0x1F3);
    if ((kind != 4) && (kind != 5) && (kind != 6)) {
        return 1;
    }
    *(s32 *)((u8 *)data + 4) &= ~0x400;
    return (SzEffect_LoadModule(1, *(s16 *)((u8 *)obj + 0x1F4), 0, data) != 0) ? 1 : 0;
}

/* Model slot `index`'s battle overlay (its module), or 0. */
s32 SzModel_GetOverlayB(s32 index) {
    Obj_0031ABB0 *obj;
    void *state;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    state = *(void **)((u8 *)obj + 0x138);
    if (state == NULL) {
        return 0;
    }
    if ((*(s32 *)((u8 *)state + 4) & 0x400) == 0) {
        return 0;
    }
    return *(s32 *)((u8 *)obj + 0x168);
}

/* Camera `which` (0 or 1) of model slot `index`, or 0. */
s32 SzModel_GetCamera(s32 index, s32 which) {
    s32 ret = 0;
    Obj_0031ABB0 *obj;

#ifdef DOTR_DREAMCAST_PRACTICE_ACTORS
    if (index == DOTR_SUMMON_SLOT && which == 19 && dotr_practice_actor_game_status(index) == 0)
        return (s32)dotr_practice_summon_camera();
#endif

    if ((index < 0) || (index >= 0x54)) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return ret;
    }
    if (*(s32 *)((u8 *)obj + 0x138) == 0) {
        return ret;
    }
    switch (which) {
    case 19:
        ret = *(s32 *)((u8 *)obj + 0x16C);
        break;
    case 20:
        ret = *(s32 *)((u8 *)obj + 0x170);
        break;
    }
    return ret;
}

typedef struct {
    s8 : 2;
    s8 active : 1;
} Flags_001F1240;

/* Whether model slot `index` has a model bound. */
s32 SzModel_IsModelReady(s32 index) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    return ((Flags_001F1240 *)((u8 *)obj + 0x20C))->active ? 1 : 0;
}

typedef struct {
    s8 : 3;
    s8 active : 1;
} Flags_001F12A0;

/* Whether model slot `index` is still loading. */
s32 SzModel_IsModelLoading(s32 index) {
    Obj_0031ABB0 *obj;
    s32 ret;

#if defined(DOTR_DREAMCAST) && defined(DOTR_DREAMCAST_PRACTICE_ACTORS)
    if (dotr_practice_actor_game_owns(index))
        return dotr_practice_actor_game_loading(index);
#endif

    if (index < 0 || index >= 0x54) {
        ret = 0;
    } else {
        obj = modelSlots[index];
        if (obj == NULL) {
            ret = 0;
        } else {
            ret = ((Flags_001F12A0 *)((u8 *)obj + 0x20C))->active ? 1 : 0;
        }
    }
    return ret;
}

/* SzModel_IsModelStandby's body, which the compiler also wrote inline into this file's other functions. */
static inline s32 lSzModel_IsModelStandby(s32 index) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }

    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (*(s8 *)((u8 *)obj + 0x1F2) >= 0) {
        return 1;
    }
    return 0;
}

/* Whether model slot `index` has a model booked (SzModel_Preset) and ready. */
s32 SzModel_IsModelStandby(s32 index) {
    return lSzModel_IsModelStandby(index);
}

typedef struct {
    s8 unused : 1;
    s8 enabled : 1;
} Flags_001F1370;

/* Whether model slot `index` is shown. */
s32 SzModel_IsModelDisp(s32 index) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (*(s8 *)((u8 *)obj + 0x1F2) < 0) {
        return 0;
    }
    return ((Flags_001F1370 *)((u8 *)obj + 0x20C))->enabled ? 1 : 0;
}

/* Model slot `index`'s current animation. */
s8 SzModel_GetAnim(s32 index) {
    return SzModel_GetAnimParam(index, 0);
}

/* Animation parameter `which` (0..3) of model slot `index`. */
s8 SzModel_GetAnimParam(s32 index, s32 which) {
    Obj_0031ABB0 *base;

    if (index < 0 || index >= 0x54) {
        return -1;
    }
    if (which < 0 || which >= 4) {
        return -1;
    }
    base = modelSlots[index];
    if (base == NULL) {
        return -1;
    }
    return base->lv[which];
}

/* Starts animation `anim` on model slot `index`. */
s32 SzModel_SetAnim(s32 index, s32 anim) {
    return SzModel_SetAnimParam(index, anim, 3);
}

/* Sets animation parameter `which` (0..3) of model slot `index` to animation `anim`, if the model has it. */
s32 SzModel_SetAnimParam(s32 index, s32 anim, s32 which) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    if (which < 0 || which >= 4) {
        return 0;
    }
    if (anim < 0 || anim >= 8) {
        return 0;
    }

    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
#ifdef DOTR_DREAMCAST
    if (!dotr_szmodel_clip_ready(obj, anim, dotr_szmodel_motion_mask(index, obj))) {
#else
    if (obj->slots[anim] == NULL) {
#endif
        return 0;
    }

    obj->lv[which] = anim;
    return 1;
}

/* Blends model slot `index` into animation `anim` (over 6 frames). */
s32 SzModel_SetAnimIntr(s32 index, s32 anim) {
    return SzModel_SetAnimIntrParam(index, anim, 6);
}

typedef struct {
    f32 x, y, z;
} Vec3_001F1560;

typedef struct {
    s8 unused : 6;
    s8 direction : 2;
} Flags_001F1560;

/* Blends model slot `index` into animation `anim` over `frames` frames. */
s32 SzModel_SetAnimIntrParam(s32 index, s32 anim, s32 frames) {
    Obj_0031ABB0 *obj;
    Vec3_001F1560 *current;
    Vec3_001F1560 *previous;
    s8 *current_slot;
    s8 *previous_slot;
    f32 last_frame;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    if (anim < 0 || anim >= 8) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    current = (Vec3_001F1560 *)&obj->slots[8];
    previous = (Vec3_001F1560 *)&obj->slots[11];
    current_slot = &obj->lv[0];
    previous_slot = &obj->lv[1];
#ifdef DOTR_DREAMCAST
    if (dotr_szmodel_clip_ready(obj, anim, dotr_szmodel_motion_mask(index, obj))) {
#else
    if (obj->slots[anim] != NULL) {
#endif
        last_frame = dotr_u32_float(obj->vals[anim]) - 1.0f;
        *previous = *current;
        *previous_slot = *current_slot;
        *current_slot = anim;
        if ((s64)((Flags_001F1560 *)((u8 *)obj + 0x1F7))->direction == -1) {
            current->y = last_frame;
        } else {
            current->y = 1.0f;
        }
        current->z = 0.0f;
        previous->z = 1.0f - current->z;
        *(s8 *)((u8 *)obj + 0x1FB) = frames;
        *(s8 *)((u8 *)obj + 0x1FD) = 0;
    } else {
        return 0;
    }
    return 1;
}

/* Blends model slot `index` back out (over 6 frames). */
s32 SzModel_SetAnimIntrReverse(s32 index) {
    return SzModel_SetAnimIntrReverseParam(index, 6);
}

typedef struct {
    f32 x, y, z;
} Vec3_001F16C0;

/* Blends model slot `index` back out over `frames` frames. */
s32 SzModel_SetAnimIntrReverseParam(s32 index, s32 frames) {
    s8 oldLevel;
    s32 scaled;
    u8 * bytes;
    Vec3_001F16C0 temp;
    Obj_0031ABB0 * obj;
    Vec3_001F16C0 * first;
    Vec3_001F16C0 * second;
    s8 * firstLevel;
    s8 * secondLevel;
    if ((index < 0) || (index >= 0x54)) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    bytes = (u8 *)obj;
    first = (Vec3_001F16C0 *)&obj->slots[8];
    second = (Vec3_001F16C0 *)&obj->slots[11];
    firstLevel = &obj->lv[0];
    secondLevel = &obj->lv[1];
    if (*firstLevel >= 0 && (oldLevel = *secondLevel) >= 0) {
        temp = *second;
        *second = *first;
        *first = temp;
        *secondLevel = *firstLevel;
        *firstLevel = oldLevel;
        bytes[0x1FC] = (f32)(bytes[0x1FC] * frames) / (f32)(u32)bytes[0x1FB];
        bytes[0x1FB] = frames;
        bytes[0x1FC] = bytes[0x1FB] - bytes[0x1FC];
        bytes[0x1FD] = 0;
    } else {
        return 0;
    }
    return 1;
}

typedef struct {
    u8 unused : 6;
    s8 mode : 2;
} Flags_001F1830;

/* Switches model slot `index` to animation `anim` at once. */
s32 SzModel_SetAnimDirect(s32 index, s32 anim) {
    Obj_0031ABB0 *obj;
    f32 *state;
    s8 *next;
    s8 *selected;
    f32 value;
    f32 start;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    if (anim < 0 || anim >= 8) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    state = (f32 *)&obj->slots[8];
    next = &obj->lv[1];
    selected = &obj->lv[0];
#ifdef DOTR_DREAMCAST
    if (dotr_szmodel_clip_ready(obj, anim, dotr_szmodel_motion_mask(index, obj))) {
#else
    if (obj->slots[anim] != NULL) {
#endif
        value = dotr_u32_float(obj->vals[anim]);
        start = value - 1.0f;
        *next = -1;
        *selected = anim;
        if (((Flags_001F1830 *)((u8 *)obj + 0x1F7))->mode == -1) {
            state[1] = start;
        } else {
            state[1] = 1.0f;
        }
        state[2] = 1.0f;
        *(s8 *)((u8 *)obj + 0x1FD) = 0;
    } else {
        return 0;
    }
    return 1;
}

/* Sets model slot `index`'s motion delay in frames. */
s32 SzModel_SetMotionDelay(s32 index, s8 delay) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    *(s8 *)((u8 *)obj + 0x1FD) = delay;
    return 1;
}

typedef struct {
    s8 unused : 6;
    s8 value : 2;
} Flags_001F19A0;

/* Model slot `index`'s animation direction. */
s64 SzModel_GetAnimDir(s32 index) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return -1;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return -1;
    }
    return ((Flags_001F19A0 *)((u8 *)obj + 0x1F7))->value;
}

typedef struct {
    s8 low : 6;
    s8 mode : 2;
} Flags_001F1A00;

/* Sets model slot `index`'s animation direction (forwards, backwards, loop...). */
s32 SzModel_SetAnimDir(s32 index, s64 dir) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    } else {
        obj = modelSlots[index];
        if (obj == NULL) {
            return 0;
        }
        ((Flags_001F1A00 *)((u8 *)obj + 0x1F7))->mode = (s8)dir;
        return 1;
    }
}

/* Sets model slot `index`'s animation speed (for its current animation parameter). */
s32 SzModel_SetAnimSpeed(s32 index, f32 value) {
    return SzModel_SetAnimSpeedParam(index, 0, value);
}

typedef struct View_001F1A90 {
    u8 pad[0x198];
    f32 m[4][3];
} View_001F1A90;

/* Sets the speed of animation parameter `which` of model slot `index`. */
s32 SzModel_SetAnimSpeedParam(s32 index, s32 which, f32 value) {
    Obj_0031ABB0 *obj;
    View_001F1A90 *view;
    s32 slot;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    if (which < 0 || which >= 4) {
        return 0;
    }
    obj = modelSlots[index];
    view = (View_001F1A90 *)obj;
    if (obj == NULL) {
        return 0;
    }
    slot = obj->lv[which];
#ifdef DOTR_DREAMCAST
    if (!dotr_szmodel_clip_ready(obj, slot, dotr_szmodel_motion_mask(index, obj))) {
#else
    if (slot < 0) {
        return 0;
    }
    if (obj->slots[slot] == NULL) {
#endif
        return 0;
    }
    view->m[which][0] = value;
    return 1;
}

/* Model slot `index`'s current animation frame. */
f32 SzModel_GetAnimFrame(s32 index) {
    return SzModel_GetAnimFrameParam(index, 0);
}

typedef struct View_001F1B60 {
    u8 pad[0x19C];
    f32 m[4][3];
} View_001F1B60;

/* The current frame of animation parameter `which` of model slot `index`. */
f32 SzModel_GetAnimFrameParam(s32 index, s32 which) {
    Obj_0031ABB0 *obj;
    View_001F1B60 *view;
    s8 slot;

    if (index < 0 || index >= 0x54) {
        return -1.0f;
    }
    if (which < 0 || which >= 4) {
        return -1.0f;
    }
    obj = modelSlots[index];
    view = (View_001F1B60 *)obj;
    if (obj == NULL) {
        return -1.0f;
    }
    slot = obj->lv[which];
#ifdef DOTR_DREAMCAST
    if (!dotr_szmodel_clip_ready(obj, slot, dotr_szmodel_motion_mask(index, obj))) {
#else
    if (slot < 0) {
        return -1.0f;
    }
    if (obj->slots[slot] == NULL) {
#endif
        return -1.0f;
    }
    return view->m[which][0];
}

/* Sets model slot `index`'s current animation frame. */
s32 SzModel_SetAnimFrame(s32 index, f32 value) {
    return SzModel_SetAnimFrameParam(index, 0, value);
}

typedef struct View_001F1C50 {
    u8 pad[0x19C];
    f32 m[4][3];
} View_001F1C50;

/* Sets the current frame of animation parameter `which` of model slot `index`. */
s32 SzModel_SetAnimFrameParam(s32 index, s32 which, f32 value) {
    s32 slot;
    f32 maximum;
    Obj_0031ABB0 *obj;
    View_001F1C50 *view;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    view = (View_001F1C50 *)obj;
    if (obj == NULL) {
        return 0;
    }
#ifdef DOTR_DREAMCAST
    if ((unsigned)which >= 4) return 0;
    slot = obj->lv[which];
    if (!dotr_szmodel_clip_ready(obj, slot, dotr_szmodel_motion_mask(index, obj))) {
#else
    slot = obj->lv[which];
    if (slot < 0) {
        return 0;
    }
    if (obj->slots[slot] == NULL) {
#endif
        return 0;
    }
    maximum = dotr_u32_float(obj->vals[slot]) - 1.0f;
    if (value < 1.0f) {
        value = 1.0f;
    }
    if (!(value <= maximum)) {
        value = maximum;
    }
    view->m[which][0] = value;
    return 1;
}

/* How many frames animation `anim` of model slot `index` has (-1: the current one). */
s32 SzModel_GetAnimFrameMax(s32 index, s32 anim) {
    MODEL_EE_DECL(extern s32 SzModel_GetAnimParam();)
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return -1;
    }
    if (anim < 0) {
        anim = SzModel_GetAnimParam(index, 0);
    }
    if (anim < 0 || anim >= 8) {
        return -1;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return -1;
    }
#ifdef DOTR_DREAMCAST
    if (!dotr_szmodel_clip_ready(obj, anim, dotr_szmodel_motion_mask(index, obj))) {
#else
    if (obj->slots[anim] == NULL) {
#endif
        return -1;
    }
    return obj->vals[anim] - 1;
}

typedef struct {
    f32 x;
    f32 y;
    f32 z;
} Vec3_001F1E10;

/* Model slot `index`'s light intensity (four values) into `out`. */
s32 SzModel_GetIntensity(s32 index, f32 *out) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    *(Vec3_001F1E10 *)out = *(Vec3_001F1E10 *)((u8 *)obj + 0x120);
    return 1;
}

/* Model slot `index`'s overall intensity into `out`. */
s32 SzModel_GetIntensityOnly(s32 index, f32 *out) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    *out = *(f32 *)((u8 *)obj + 0x128);
    return 1;
}

typedef struct {
    f32 x, y, z;
} Vec3_001F1EE0;

/* Sets model slot `index`'s light intensity (four values). */
s32 SzModel_SetIntensity(s32 index, f32 *values) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (values != NULL) {
        *(Vec3_001F1EE0 *) ((u8 *) obj + 0x120) = *(Vec3_001F1EE0 *) values;
    } else {
        ((Vec3_001F1EE0 *) ((u8 *) obj + 0x120))->x = 0.8f;
        ((Vec3_001F1EE0 *) ((u8 *) obj + 0x120))->y = 0.8f;
        ((Vec3_001F1EE0 *) ((u8 *) obj + 0x120))->z = 1.0f;
    }
    return 1;
}

/* Sets model slot `index`'s overall intensity. */
s32 SzModel_SetIntensityOnly(s32 index, f32 fparg0) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    *(f32 *)((u8 *)obj + 0x128) = fparg0;
    return 1;
}

/* Model slot `index`'s position into `out`. */
s32 SzModel_GetPos(s32 index, void *out) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (out != NULL) {
        *(Vec4f *)out = *(Vec4f *)obj;
    }
    return 1;
}

typedef struct {
    s8 unused0 : 5;
    s8 ready : 1;
    s8 unused1 : 2;
} Flags_001F2050;

/* Model slot `index`'s centre in the world into `out`. */
s32 SzModel_GetCenter(s32 index, void *out) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (lSzModel_IsModelStandby(index) == 0) {
        return 0;
    }
    if ((s32)*(u8 *)((u8 *)obj + 0x1FE) <= 0) {
        return 0;
    }
    if (((Flags_001F2050 *)((u8 *)obj + 0x20C))->ready == 0) {
        return 0;
    }
    if (out != NULL) {
        *(Vec4f *)out = *(Vec4f *)((u8 *)obj + 0x80);
    }
    return 1;
}

/* Model slot `index`'s centre offset (from its centre node) into `out`. */
s32 SzModel_GetCenterOfs(s32 index, f32 *out) {
    s32 sp3C;
    Obj_0031ABB0 *obj;
    f32 temp_f1;
    s32 temp_a1;
    s32 temp_a1_2;
    s32 traceGNode;

    if ((index < 0) || (temp_a1 = index < 0x54, (temp_a1 == 0))) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (lSzModel_IsModelStandby(index) == 0) {
        return 0;
    }
    if ((s32)*(u8 *)((u8 *)obj + 0x1FE) <= 0) {
        return 0;
    }
#ifdef DOTR_DREAMCAST
#ifdef DOTR_DREAMCAST_PRACTICE_ACTORS
    if (index >= 20 && index <= DOTR_SUMMON_SLOT && dotr_practice_actor_game_owns(index)) {
        if (!out)
            return 0;
        __builtin_memcpy(out, actor_pivot[index - 20], sizeof(actor_pivot[0]));
        out[3] = 1.0f;
        return 1;
    }
#endif
    if (viewer_owns(index)) {
        if (index != 29 || !out)
            return 0;
        __builtin_memcpy(out, viewer_pivot, sizeof(viewer_pivot));
        out[3] = 1.0f;
        return 1;
    }
    if (!*(const void *const *)((const u8 *)obj + 0x134))
        return 0;
#endif
    sp3C = 0;
    if ((index < 0) || (index >= 0x54)) {
        traceGNode = 0;
    } else if (obj == NULL) {
        traceGNode = 0;
    } else {
        temp_a1_2 = *(s32 *)((u8 *)obj + 0x134);
        traceGNode = lSzModel_TraceGNode(1, temp_a1_2, temp_a1_2, &sp3C, 0, NULL, 0);
    }
    if (traceGNode != 0) {
        temp_f1 = *(f32 *)(*(u8 **)((u8 *)obj + 0x13C) + 0x54);
        out[0] = *(f32 *)((u8 *)traceGNode + 0x20) / temp_f1;
        out[1] = *(f32 *)((u8 *)traceGNode + 0x24) / temp_f1;
        out[2] = *(f32 *)((u8 *)traceGNode + 0x28) / temp_f1;
        out[3] = 1.0f;
    }
    return 1;
}

/* Sets model slot `index`'s position. */
s32 SzModel_SetPos(s32 index, void *src) {
    Obj_0031ABB0 *dst;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    dst = modelSlots[index];
    if (dst == NULL) {
        return 0;
    }
    if (src != NULL) {
        *(Vec4f *)dst = *(Vec4f *)src;
    }
    return 1;
}

/* Model slot `index`'s rotation into `out`. */
s32 SzModel_GetRot(s32 index, void *out) {
    s32 result;
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        result = 0;
    } else {
        obj = modelSlots[index];
        if (obj == NULL) {
            result = 0;
        } else {
            if (out != NULL) {
                *(Vec4f *)out = *(Vec4f *)((u8 *)obj + 0x10);
            }
            result = 1;
        }
    }
    return result;
}

/* Model slot `index`'s rotation centre into `out`. */
s32 SzModel_GetRotC(s32 index, void *out) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (out != NULL) {
        *(Vec4f *)out = *(Vec4f *)((u8 *)obj + 0x20);
    }
    return 1;
}

typedef struct {
    f32 x, y, z, w;
} Vec4_001F2430;

/* needs shared field: modelSlots +0x10 f32[4] */

/* Sets model slot `index`'s rotation. */
s32 SzModel_SetRot(s32 index, void *src) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (src != NULL) {
        *(Vec4_001F2430 *)((u8 *)obj + 0x10) = *(Vec4_001F2430 *)src;
    } else {
        *(f32 *)((u8 *)obj + 0x10) = 0.0f;
        *(f32 *)((u8 *)obj + 0x14) = 0.0f;
        *(f32 *)((u8 *)obj + 0x18) = 0.0f;
        *(f32 *)((u8 *)obj + 0x1C) = 0.0f;
    }
    return 1;
}

/* Sets model slot `index`'s rotation centre. */
s32 SzModel_SetRotC(s32 index, void *src) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (src != NULL) {
        *(Vec4f *)((u8 *)obj + 0x20) = *(Vec4f *)src;
    } else {
        ((Vec4f *)((u8 *)obj + 0x20))->x = 0.0f;
        ((Vec4f *)((u8 *)obj + 0x20))->y = 0.0f;
        ((Vec4f *)((u8 *)obj + 0x20))->z = 0.0f;
        ((Vec4f *)((u8 *)obj + 0x20))->w = 0.0f;
    }
    return 1;
}

/* Model slot `index`'s scale into `out`. */
s32 SzModel_GetScale(s32 index, void *out) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (out != NULL) {
        *(Vec4f *)out = obj->v;
    }
    return 1;
}

/* Sets model slot `idx`'s scale. */
s32 SzModel_SetScale(s32 idx, void *src) {
    Obj_0031ABB0 *obj;

    if (idx < 0 || idx >= 0x54) {
        return 0;
    }
    obj = modelSlots[idx];
    if (obj == NULL) {
        return 0;
    }
    if (src != NULL) {
        obj->v = *(Vec4f *)src;
    } else {
        obj->v.x = 1.0f;
        obj->v.y = 1.0f;
        obj->v.z = 1.0f;
        obj->v.w = 1.0f;
    }
    return 1;
}

#include "model_slot_color.inc"

/* Model slot `index`'s alpha. */
s32 SzModel_GetAlpha(s32 index) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return -1;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return -1;
    }
    return obj->pad040[0xEF];
}

/* Sets model slot `index`'s alpha. */
s32 SzModel_SetAlpha(s32 index, u8 value) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    obj->pad040[0xEF] = value;
    return 1;
}

typedef struct {
    u8 low : 2;
    u8 mode : 2;
    u8 high : 4;
} Flags_001F2860;

typedef struct {
    u8 r, g, b, a;
} Color_001F2860;

/* Sets model slot `index`'s colour filter (`mode` and its colour). */
s32 SzModel_SetFilter(s32 index, s32 filterMode, void *color) {
    Obj_0031ABB0 *obj;

    if ((index < 0) || (index >= 0x54)) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if ((filterMode >= 0) && (filterMode < 4)) {
        ((Flags_001F2860 *)((u8 *)obj + 0x1F8))->mode = filterMode;
    }
    if (color != NULL) {
        *(Color_001F2860 *)&obj->pad040[0xF0] = *(Color_001F2860 *)color;
    } else {
        obj->pad040[0xF0] = obj->pad040[0xF1] = obj->pad040[0xF2] = 0;
        obj->pad040[0xF3] = 0;
    }
    return 1;
}

#ifdef DOTR_DREAMCAST
bool dotr_szmodel_capture_unit_filter(int slot, dotr_duel_unit_filter_t *out) {
    if (!out || slot < 0 || slot >= 0x54 || !modelSlots[slot])
        return false;
    const Obj_0031ABB0 *obj = modelSlots[slot];
    const u8 *bytes = (const u8 *)obj;
    const Flags_001F2860 *filter = (const void *)(bytes + 0x1F8);
    const u8 overlay_mode = filter->mode;
    const u8 raw_alpha = obj->pad040[0xF3];
    u8 alpha = 0;
    if (overlay_mode && raw_alpha) {
        f32 gain;
        __builtin_memcpy(&gain, bytes + 0x128, sizeof(gain));
        alpha = (u8)func_001A23B0((f32)raw_alpha * gain);
    }
    *out = (dotr_duel_unit_filter_t) {
        .overlay_rgb = {obj->pad040[0xF2], obj->pad040[0xF1], obj->pad040[0xF0]},
        .overlay_raw_alpha = raw_alpha, .overlay_alpha = alpha, .overlay_mode = overlay_mode,
        .composite_rgba = {obj->pad040[0xEE], obj->pad040[0xED], obj->pad040[0xEC], obj->pad040[0xEF]},
        .composite_mode = filter->low,
    };
    return true;
}
#endif

/* The model number loaded in slot `index`. */
s16 SzModel_GetModelNo(s32 index) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return -1;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return -1;
    }
    return *(s16 *)((u8 *)obj + 0x1F4);
}

/* The kind of model loaded in slot `index`. */
s8 SzModel_GetModelType(s32 index) {
    Obj_0031ABB0 *obj;
    s8 ret;

    if (index < 0 || index >= 0x54) {
        ret = -1;
    } else {
        obj = modelSlots[index];
        if (obj == NULL) {
            ret = -1;
        } else {
            ret = *(s8 *)((u8 *)obj + 0x1F3);
        }
    }
    return ret;
}

typedef struct {
    u8 pad000[0x20C];
    s8 unused0 : 4;
    s8 enabled : 1;
    s8 unused1 : 3;
} ObjView_001F29E0;

/* Sets model slot `index`'s deform effect. */
s32 SzModel_SetDeform(s32 index, s32 value) {
    ObjView_001F29E0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = (ObjView_001F29E0 *) modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (obj->enabled != value) {
        obj->enabled = (s8) value;
    }
    return 1;
}

typedef struct {
    s8 : 4;
    s8 active : 1;
    s8 : 3;
} Flags_001F2A70;

/* Model slot `index`'s deform effect. */
s32 SzModel_GetDeform(s32 index) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    return ((Flags_001F2A70 *) ((u8 *) obj + 0x20C))->active ? 1 : 0;
}

/* Sets how strong model slot `index`'s deform effect is. */
s32 SzModel_SetDeformRatio(s32 index, s8 value) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }

    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }

    *(s8 *)((u8 *)obj + 0x1FF) = value;
    return 1;
}

/* Whether model slot `index` has a model bound. */
static inline s32 check_001F2B30(s32 index) {
    if (index < 0 || index >= 0x54) {
        return 0;
    }
    if (modelSlots[index] == NULL) {
        return 0;
    }
    if (*(s8 *)((u8 *)modelSlots[index] + 0x1F2) >= 0) {
        return 1;
    }
    return 0;
}

/* How many references model slot `index` has. */
s32 SzModel_GetRefNum(s32 index) {
    if (index < 0 || index >= 0x54) {
        return -1;
    }
    if (modelSlots[index] == NULL) {
        return -1;
    }
    if (check_001F2B30(index)) {
        return *(u8 *)((u8 *)modelSlots[index] + 0x1FE);
    }
    return -1;
}

/* Whether model slot `index` holds reference `id`. */
s32 SzModel_InqRefID(s32 index, s32 id) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return -1;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return -1;
    }
    if (id < 0 || id >= 8) {
        return -1;
    }
    return *(u16 *)((id << 1) + (s32)obj + 0x1B0);
}

typedef struct View_001F2C60 {
    u8 pad0[0x1B0];
    u16 slots[8];
    u8 pad1C0[0x39];
    u8 count;
    u8 pad1FA[4];
    u8 max;
} View_001F2C60;

/* Sets reference `ref` of model slot `index` to `id`. */
s32 SzModel_SetRefID(s32 index, s32 ref, s32 id) {
    View_001F2C60 *obj;
    s32 i;
    s32 group;
    s32 newGroup;
    u16 current;

    if (index < 0 || index >= 0x54) {
        return -1;
    }
    obj = (View_001F2C60 *) modelSlots[index];
    if (obj == NULL) {
        return -1;
    }
    if (id != 0) {
        if (ref >= 0) {
            group = (ref & 0x7F00) >> 8;
            for (i = 0; i < 8; i++) {
                if (((obj->slots[i] & 0x7F00) >> 8) == group) {
                    obj->slots[i] = 0x7FFF;
                }
            }
        } else {
            for (i = 0; i < 8; i++) {
                obj->slots[i] = 0x7FFF;
            }
        }
        obj->count = 0;
    }
    if (obj->count >= 8) {
        return -1;
    }
    if (ref >= 0) {
        newGroup = (ref & 0x7F00) >> 8;
        if ((ref & 0xFF) >= obj->max) {
            return -1;
        }
        current = obj->slots[obj->count];
        if ((current & 0x7FFF) < 0x7FFF && ((current & 0x7F00) >> 8) != newGroup) {
            return -1;
        }
    }
    obj->slots[obj->count] = (ref < 0) ? 0x7FFF : ref;
    return obj->count++;
}

/* Sets the reference numbered `refNo` of model slot `index` to `id`. */
s32 SzModel_SetRefID_RefNo(s32 index, s32 refNo, s32 id) {
    Obj_0031ABB0 *obj;
    s32 group;
    u16 current;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (id < 0 || id >= 8) {
        return 0;
    }
    if (refNo >= 0) {
        group = (refNo & 0x7F00) >> 8;
        if ((refNo & 0xFF) >= *(u8 *)((u8 *)obj + 0x1FE)) {
            return 0;
        }
        current = *(u16 *)((id << 1) + (s32)obj + 0x1B0);
        if ((current & 0x7FFF) < 0x7FFF && ((current & 0x7F00) >> 8) != group) {
            return 0;
        }
    }
    *(u16 *)((id << 1) + (s32)obj + 0x1B0) = (refNo < 0) ? 0x7FFF : refNo;
    return 1;
}

typedef struct {
    s8 unused : 5;
    s8 available : 1;
    s8 remaining : 2;
} Flags_001F2EC0;

typedef struct {
    f32 x, y, z, w;
} Vec4_001F2EC0;

/* Copy the selected model reference vector to the caller on success. */
#ifdef DOTR_DREAMCAST
s32 SzModel_GetRef(s32 index, s32 ref, void *out) {
#else
s32 SzModel_GetRef(s32 index, s32 ref, s32 out) {
#endif
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    if (!lSzModel_IsModelStandby(index)) {
        return 0;
    }
    if (!((Flags_001F2EC0 *)((u8 *)obj + 0x20C))->available) {
        return 0;
    }
    if (ref < 0 || ref >= 8) {
        return 0;
    }
    if (!(*(u16 *)((ref << 1) + (s32)obj + 0x1B0) & 0x8000)) {
        return 0;
    }
    *(Vec4_001F2EC0 *)out = *(Vec4_001F2EC0 *)((ref << 4) + (s32)obj + 0xA0);
    return 1;
}

/* Sets model slot `index`'s deepest draw-order level. */
s32 SzModel_SetMaxOT(s32 index, s16 value) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    *(s16 *)((u8 *)obj + 0x20A) = value;
#ifdef DOTR_DREAMCAST
    if (value)
        order_hints[index / 32] |= 1u << (index % 32);
#endif
    return 1;
}

#ifdef DOTR_DREAMCAST
void dotr_szmodel_clear_order_hints(void) {
    for (unsigned word = 0; word < sizeof(order_hints) / sizeof(*order_hints); ++word) {
        u32 bits = order_hints[word];
        if (!bits)
            continue;
        order_hints[word] = 0;
        /* Resolve slots now; a model may have retired since the effect ran. */
        for (unsigned i = word * 32; bits; ++i, bits >>= 1) {
            if ((bits & 1) && modelSlots[i])
                *(s16 *)((u8 *)modelSlots[i] + 0x20A) = 0;
        }
    }
}
#endif

/* Model slot `index`'s deepest draw-order level. */
s32 SzModel_GetMaxOT(s32 index) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return -1;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return -1;
    }
    return *(u16 *)((u8 *)obj + 0x20A);
}

typedef struct {
    s8 reserved : 1;
    s8 enabled : 1;
} Flags_001F30B0;

/* Shows or hides model slot `index`. */
s32 SzModel_SetDrawFlag(s32 index, s32 on) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }

    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }

    ((Flags_001F30B0 *)((u8 *)obj + 0x20C))->enabled = (s8)on;
    return 1;
}

typedef struct {
    s8 unused : 1;
    s8 enabled : 1;
} Flags_001F3130;

/* Whether model slot `index` is shown. */
s32 SzModel_GetDrawFlag(s32 index) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    return ((Flags_001F3130 *)((u8 *)obj + 0x20C))->enabled ? 1 : 0;
}

typedef struct {
    s8 low : 6;
    s8 flag : 1;
    s8 high : 1;
} Flags_001F3190;

/* Turns model slot `index`'s matrix calculation on or off. */
s32 SzModel_SetCalcFlag(s32 index, s32 on) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    ((Flags_001F3190 *)((u8 *)obj + 0x20C))->flag = on;
    return 1;
}

typedef struct {
    s8 : 6;
    s8 active : 1;
    s8 : 1;
} Flags_001F3210;

/* Whether model slot `index`'s matrices are calculated when it draws. */
s32 SzModel_GetCalcFlag(s32 index) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    return ((Flags_001F3210 *)((u8 *)obj + 0x20C))->active ? 1 : 0;
}

typedef struct {
    s8 : 7;
    s8 enabled : 1;
} Flags_001F3270;

/* Turns fog on or off for model slot `index`. */
s32 SzModel_SetFogFlag(s32 index, s64 on) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    ((Flags_001F3270 *)((u8 *)obj + 0x20C))->enabled = (s8)on;
    return 1;
}

typedef struct {
    s8 enabled : 1;
} Flags_001F32F0;

/* Pauses or resumes model slot `index`'s animation. */
s32 SzModel_SetPauseFlag(s32 index, s64 on) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    ((Flags_001F32F0 *)((u8 *)obj + 0x20D))->enabled = on;
    return 1;
}

typedef struct {
    s8 active : 1;
} Flags_001F3360;

/* Whether model slot `index`'s animation is paused. */
s32 SzModel_GetPauseFlag(s32 index) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    return ((Flags_001F3360 *)((u8 *)obj + 0x20D))->active ? 1 : 0;
}

typedef struct {
    s8 : 1;
    s8 enabled : 1;
} Flags_001F33C0;

/* Turns model slot `index` to stone or back. */
s32 SzModel_SetStoneFlag(s32 index, s64 on) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    ((Flags_001F33C0 *)((u8 *)obj + 0x20D))->enabled = (s8)on;
    return 1;
}

typedef struct {
    s8 bit0 : 1;
    s8 enabled : 1;
} Flags_001F3440;

/* Whether model slot `index` is stone. */
s32 SzModel_GetStoneFlag(s32 index) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return 0;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return 0;
    }
    return ((Flags_001F3440 *)((u8 *)obj + 0x20D))->enabled ? 1 : 0;
}
extern struct DotrObject *D_0031ABB0_b_3[];
struct DotrObjectShadeHeader {
    unsigned char unknown_00[0x1c];
    int unknown_1c;
    unsigned char unknown_20[8];
    int unknown_28;
    int unknown_2c;
};
struct DotrObjectShadeNode {
    unsigned char unknown_00[0x10];
    struct DotrObjectShadeInfo {
        int unknown_00;
        int unknown_04;
        int unknown_08;
        int unknown_0c;
    } unknown_10;
};
struct DotrObjectShadeSlot {
    struct DotrObjectShadeNode *node;
    int unknown_04[3];
};
extern int func_00241A00_b(float scale, unsigned short color, int e);

/* Sets how far model slot `index` has turned to stone. */
int SzModel_SetStoneRatio(int index, int value)
{
    struct DotrObject *p;
    struct DotrObjectLink *base;
    struct DotrObjectShadeHeader *header;
    int count;
    int i;
    unsigned short *words;
    int left;
    struct DotrObjectShadeSlot *slot;
    int level;
    struct DotrObjectShadeNode *node;
    int *list;
    struct DotrObjectShadeInfo *info;

    if (index < 0 || index >= 84) {
        return 0;
    }
    p = D_0031ABB0_b_3[index];
    if (p == 0) {
        return 0;
    }
    if (p->unknown_1f2 < 0) {
        return 0;
    }
    base = p->unknown_138;
    if (base == 0) {
        return 0;
    }
    if (p->unknown_20c.unknown_bit_3) {
        return 0;
    }
    if (base == 0) {
        return 0;
    }
    header = *(struct DotrObjectShadeHeader **)p->unknown_13c;
    if (header == 0) {
        return 0;
    }
    if (header->unknown_2c == 0) {
        return 0;
    }
    if (!p->unknown_20d.unknown_bit_1) {
        return 0;
    }
    level = value & 0xff;
    if (level < p->unknown_200) {
        return 0;
    }
    list = (int *)((char *)base + header->unknown_28);
    count = *list;
    slot = (struct DotrObjectShadeSlot *)(list + 4);
    for (i = 0; i < count; i++, slot++) {
        node = slot->node;
        if (node != 0 && (info = &node->unknown_10, node->unknown_10.unknown_0c != 0)) {
            words = (unsigned short *)((char *)node + info->unknown_08 + 96) + p->unknown_200;
            left = level - p->unknown_200 + 1;
            while (left-- != 0) {
#ifdef DOTR_DREAMCAST
                *words = SzColor_CLUT2SEP(*words, 6, 1.0f);
#else
                *words = func_00241A00_b(1.0f, *words, 6);
#endif
                words++;
            }
        }
    }
    p->unknown_200 = value;
    return 1;
}

typedef struct {
    s8 unused : 1;
    s8 active : 1;
} Flags_001F3690;

/* How far model slot `index` has turned to stone. */
s32 SzModel_GetStoneRatio(s32 index) {
    Obj_0031ABB0 *obj;

    if (index < 0 || index >= 0x54) {
        return -1;
    }
    obj = modelSlots[index];
    if (obj == NULL) {
        return -1;
    }
    if (((Flags_001F3690 *)((u8 *)obj + 0x20D))->active != 0) {
        return *(u8 *)((u8 *)obj + 0x200);
    }
    return -1;
}
