/* Memory card: save, load, check, trade files (TkMc_*, TakuSave_*, TakuLoad_*, TakuTrade_*). */

#include "common.h"
#include "dreamcast/save.h"
#include "dreamcast/vmu_load_menu.h"
#include "dreamcast/vmu_save_menu.h"

#include "campaign.h"

typedef struct State_0023C170 {
    u8 pad00[0x8];
    s32 field08;
    s32 field0C;
    s32 field10;
    s32 field14;
    s32 field18;
    s32 field1C;
    s32 field20;
    s32 field24;
    u8 pad28[4];
    s16 field2C;
    s16 field2E;
    s16 field30;
    u8 pad32[2];
    s16 field34;
    s16 field36;
    s16 field38;
    s16 field3A;
    s16 field3C;
    s16 field3E;
    s16 field40;
    s16 field42;
    u8 pad44[4];
    s32 field48;
    s32 field4C;
    s16 field50;
    s16 field52;
    s16 field54;
    s16 field56;
    u8 pad58[4];
    s32 field5C;
    s32 field60;
    s32 field64;
    s32 field68;
    u8 pad6C[0x214];
    s16 field280;
    u8 pad282[2];
    s32 field284;
    s32 field288;
    s32 field28C;
    s32 field290;
    s16 field294;
    s16 field296;
    u8 pad298[0x10];
    s16 field2A8;
    s16 field2AA;
    s16 field2AC;
    s16 field2AE;
    s16 field2B0;
    s16 field2B2;
    s16 field2B4;
    s16 field2B6;
    s16 field2B8;
    u8 pad2BA[4];
    s16 field2BE;
    u8 pad2C0[0x580];
} State_0023C170;

typedef struct State_0023C3F0 {
    u8 pad0[0x30];
    s16 mode;
    u8 pad32[2];
    s16 field34;
    u8 pad36[0xA];
    s16 field40;
    u8 pad42[0x27C];
    s16 result;
} State_0023C3F0;

typedef struct State_0023E610 {
    s32 result;
    u8 pad04[0x1C];
    s32 command;
    s32 status;
    u8 pad28[8];
    s16 field30;
    u8 pad32[2];
    s16 field34;
    u8 pad36[0xA];
    s16 field40;
} State_0023E610;

extern struct State_0023E610 D_0034FB00;

static s32 dc_file_step(State_0023C170 *s, int check, int load);
static int dc_replace;
static unsigned dc_loaded_pair;
static s32 dc_pair_load(State_0023C170 *s);
static s32 dc_trade_write(State_0023C170 *s);

/* Runs one frame of the memory-card check (`start` 1 starts it); returns its status, 0x100 when it is done. */
s32 TkMc_Check_Main(s32 start) {
    State_0023C3F0 *state = (State_0023C3F0 *)&D_0034FB00;
    s32 result;

    result = 0;
    if (start == 1) {
        TakuCard_init(0);
        state->result = 0;
    }
    switch (state->mode) {
    case 0:
    case 14:
    case 11:
        result = TakuSave_card_watch(1);
        break;
    case 1:
    case 3:
        result = dc_file_step((State_0023C170 *)state, 1, 0);
        break;
    }
    if (start == 1) {
        state->field34 = 0;
        state->field40 = 0;
        state->mode = 0;
    }
    switch (result) {
    case 2:
    case 3:
    case 14:
    case 6:
    case 8:
    case 10:
        result = 0x100;
        break;
    case 0:
        break;
    }
    if (result != 0) {
        state->result = result;
    }
    if (result == 0x100) {
        return 0x100;
    }
    return state->result;
}

/* Runs one frame of saving the game to the memory card (`start` 1 starts it, 2 = the player confirmed); returns
   its status (0x100 when done). */
s16 TkMc_Save_Main(s32 start) {
    State_0023C170 *state = (State_0023C170 *)&D_0034FB00;
    s32 result;

    result = 0;
    if (dotr_vms_writing()) start = 0; /* finish the submitted request first */
    if (start == 1) {
        dc_replace = 0;
        TakuCard_init(0);
        state->field2BE = 0;
    }
    switch (state->field30) {
    case 0:
        result = TakuSave_card_watch(0);
        if (result == 2) {
            state->field30 = 0;
        }
        break;
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
        result = dc_file_step(state, 0, 0);
        break;
    case 10:
        result = TakuSave_card_format();
        break;
    case 15:
        result = TakuSave_card_unformat();
        break;
    case 11:
        result = TakuSave_card_watch(0);
        if (state->field2BE == 0xE && start == 2) {
            state->field30 = 0xA;
            state->field34 = 0;
            result = 0xB;
            state->field40 = 0;
        }
        break;
    case 13:
        result = 1; /* The selected file is revalidated at confirmed submit. */
        if (state->field2BE == 1 && start == 2) {
            state->field30 = 5;
            state->field34 = 0;
            result = 9;
            state->field40 = 0;
        }
        break;
    case 14:
        result = TakuSave_card_watch(0);
        if (result == 2) {
            result = 0xA;
        }
        if (start == 2) {
            state->field30 = 0;
            state->field34 = 0;
            result = 0x700;
            state->field40 = 0;
        }
        break;
    }
    if (start == 1) {
        state->field34 = 0;
        state->field40 = 0;
        state->field30 = 0;
    }
    if (result != 0) {
        state->field2BE = result;
    }
    if (result == 0x100) {
        return 0x100;
    }
    return state->field2BE;
}

typedef struct State_0023C770 {
    u8 pad_00[0x30];
    s16 state;
    u8 pad_32[2];
    s16 field_34;
    u8 pad_36[0xA];
    s16 field_40;
    u8 pad_42[0x27C];
    s16 result;
} State_0023C770;

/* Runs one frame of loading the game from the memory card (`start` 1 starts it); returns its status (0x100 when
   done). */
s32 TkMc_Load_Main(s32 start) {
    State_0023C770 *data = (State_0023C770 *)&D_0034FB00;
    s32 result;

    result = 0;
    if (start == 1) {
        TakuCard_init(0);
        data->result = 0;
    }
    switch (data->state) {
    case 0:
        result = TakuLoad_card_watch(start);
        if (result == 2) {
            data->state = 0;
        }
        break;
    case 1:
    case 2:
        result = dc_file_step((State_0023C170 *)data, 0, 1);
        break;
    case 3:
        result = TakuLoad_card_watch(start);
        if (result == 2) {
            result = 0xA;
        }
        break;
    }
    if (start == 1) {
        data->field_34 = 0;
        data->field_40 = 0;
        result = 0x10;
        data->state = 0;
    }
    if (result == 3) {
        result = 7;
    }
    if (result != 0) {
        data->result = result;
    }
    if (result == 0x100) {
        return 0x100;
    }
    return data->result;
}

typedef struct State_0023C8B0 {
    u8 pad0[8];
    s32 field8;
    s32 fieldC;
    u8 pad10[0x20];
    s16 field30;
    u8 pad32[2];
    s16 field34;
    u8 pad36[0xA];
    s16 field40;
    u8 pad42[0x27C];
    s16 field2BE;
} State_0023C8B0;

/* Runs one frame of loading a trade partner's save from the memory card; returns its status (0x100 when done). */
s32 TkMc_Trade_Load_Main(s32 start) {
    State_0023C8B0 *state = (State_0023C8B0 *)&D_0034FB00;
    s32 result;

    result = 0;
    if (start == 1) {
        dc_loaded_pair = 0;
        TakuCard_init(0);
        state->field2BE = 0;
    }
    switch (state->field30) {
    case 0:
        result = TakuLoad_card_watch(start);
        if (result == 2) {
            state->field30 = 0;
        }
        break;
    case 1:
    case 2:
        result = dc_pair_load((State_0023C170 *)state);
        break;
    case 3:
        result = TakuLoad_card_watch(start);
        if (result == 2) {
            result = 0xA;
        }
        break;
    }
    if (start == 1) {
        state->field34 = 0;
        state->field40 = 0;
        state->field30 = 0;
        result = 0x10;
        state->fieldC = 0;
    }
    if (result == 3) {
        result = 7;
    }
    if (result != 0) {
        state->field2BE = result;
    }
    if (result == 0x100) {
        return 0x100;
    }
    if (state->field8 == 1) {
        state->field2BE = state->field2BE | 0x80;
    }
    return state->field2BE;
}

typedef struct State_0023CA10 {
    u8 pad0[8];
    s32 field8;
    u8 padC[0x24];
    s16 field30;
    u8 pad32[2];
    s16 field34;
    u8 pad36[0xA];
    s16 field40;
    u8 pad42[0x16];
    s16 field58;
    u8 pad5A[0x264];
    s16 field2BE;
} State_0023CA10;

/* Runs one frame of saving after a trade; returns its status (0x100 when done). */
s16 TkMc_Trade_Save_Main(s32 start) {
    State_0023CA10 *state = (State_0023CA10 *)&D_0034FB00;
    s32 result;

    result = 0;
    if (dotr_vms_writing()) start = 0;
    if (start == 1) {
        if (TakuCard_init(1) != 0) {
            state->field58 = 1;
            return 0x600;
        }
        state->field2BE = 0;
    }
    if (state->field58 != 0) {
        return 0x600;
    }
    switch (state->field30) {
    case 0:
        result = TakuTrade_Save_card_watch(start);
        if (result == 2) {
            state->field30 = 0;
        }
        break;
    case 1:
    case 2:
    case 3:
    case 4:
        /* A trade updates two previously loaded records; it never creates
           a missing replacement or borrows another title's file. */
        state->field30 = 14;
        result = 10;
        break;
    case 5:
        result = dc_trade_write((State_0023C170 *)state);
        break;
    case 10:
        result = TakuSave_card_format();
        break;
    case 11:
        result = TakuTrade_Save_card_watch(start);
        if (state->field2BE == 0xE && start == 2) {
            state->field30 = 0xA;
            state->field34 = 0;
            result = 0xB;
            state->field40 = 0;
        }
        break;
    case 13:
        result = TakuTrade_Save_card_watch(start);
        if (state->field2BE == 1 && start == 2) {
            state->field30 = 5;
            state->field34 = 0;
            result = 9;
            state->field40 = 0;
        }
        break;
    case 14:
        result = TakuTrade_Save_card_watch(start);
        if (result == 2) {
            result = 0xA;
        }
        if (start == 2) {
            state->field30 = 0;
            state->field34 = 0;
            result = 0x700;
            state->field40 = 0;
        }
        break;
    }
    if (start == 1) {
        state->field34 = 0;
        state->field40 = 0;
        state->field30 = 0;
    }
    if (result != 0) {
        state->field2BE = result;
    }
    if (result == 0x100) {
        return 0x100;
    }
    if (state->field8 == 1) {
        state->field2BE = state->field2BE | 0x80;
    }
    return state->field2BE;
}

/* Runs one frame of loading the custom-duel opponent's save; returns its status (0x100 when done). */
s16 TkMc_Custom_Main(s32 start) {
    extern struct State_0023E610 D_0034FB00;
    u8 *state = (u8 *)&D_0034FB00;
    s32 result;

    result = 0;
    if (start == 1) {
        dc_loaded_pair = 0;
        TakuCard_init(0);
        *(s16 *)(state + 0x2BE) = 0;
    }

    switch (*(s16 *)(state + 0x30)) {
    case 0:
        result = TakuCustom_card_watch(start);
        if (result == 2) {
            *(s16 *)(state + 0x30) = 0;
        }
        break;
    case 1:
    case 2:
        result = dc_pair_load((State_0023C170 *)state);
        break;
    case 3:
        result = TakuCustom_card_watch(start);
        if (result == 2) {
            result = 0xA;
        }
        break;
    }

    if (start == 1) {
        *(s16 *)(state + 0x34) = 0;
        *(s16 *)(state + 0x40) = 0;
        *(s16 *)(state + 0x30) = 0;
        result = 0x10;
        *(s32 *)(state + 0xC) = 0;
    }

    if (result != 0) {
        if (*(s32 *)(state + 8) == 1) {
            switch (result) {
            case 2:
                result = 0x200;
                break;
            case 3:
            case 5:
            case 6:
            case 8:
            case 10:
            case 7:
                result = 0x300;
                break;
            }
        } else if (result == 3) {
            result = 7;
        }
        *(s16 *)(state + 0x2BE) = result;
    }

    if (result == 0x100) {
        return 0x100;
    }
    if (*(s32 *)(state + 8) == 1) {
        *(s16 *)(state + 0x2BE) |= 0x80;
    }
    return *(s16 *)(state + 0x2BE);
}

/* Keep the game's menu statuses, not libmc command words or KiB quotas.
 * Pair loads change ports in dc_pair_load. A trade must see both VMUs
 * before dc_trade_write can submit either existing file. */
enum dc_card_job { DC_SAVE, DC_CHECK, DC_LOAD, DC_CUSTOM, DC_TRADE };

static s32 dc_watch(enum dc_card_job job) {
    State_0023C170 *s = (void *)&D_0034FB00;
    int load = job == DC_LOAD || job == DC_CUSTOM;
    dotr_vms_status_t status = s->field0C ? DOTR_VMS_ERROR : dotr_vms_probe(s->field08);
    if (status == DOTR_VMS_PENDING) return 0;
    s->field40 = 0;
    if (status != DOTR_VMS_READY) {
        int silent = job == DC_CHECK && s->field30 == 14;
        s->field30 = load ? 3 : 14;
        s->field34 = 0;
        if (status == DOTR_VMS_UNFORMATTED)
            return job == DC_CUSTOM && s->field08 == 1 ? 0x400 : 4;
        if (status == DOTR_VMS_ERROR && job == DC_TRADE) {
            ((State_0023CA10 *)(void *)s)->field58 = 1;
            return 0x600;
        }
        return silent ? 0 : 2;
    }
    if (s->field30 == 11) return 14;
    if (s->field30 == 13) return 1;
    if (s->field30 != 0) return 0;
    if (job == DC_TRADE) {
        if (!s->field08) {
            s->field08 = 1;
            return 0;
        }
        s->field08 = 0;
        s->field30 = 5;
        return 9;
    }
    s->field30 = 1;
    if (load) s->field34 = 0;
    return load ? 0x10 : 0;
}

s32 TakuSave_card_watch(s32 checkOnly) { return dc_watch(checkOnly ? DC_CHECK : DC_SAVE); }
s32 TakuLoad_card_watch(s32 mode) { (void)mode; return dc_watch(DC_LOAD); }
s32 TakuCustom_card_watch(s32 mode) { (void)mode; return dc_watch(DC_CUSTOM); }
s32 TakuTrade_Save_card_watch(s32 mode) { (void)mode; return dc_watch(DC_TRADE); }

typedef struct Pair_0023DE90 {
    s32 first;
    s32 second;
} Pair_0023DE90;

typedef struct Header_0023DE90 {
    s16 first;
    s16 second;
} Header_0023DE90;

typedef struct Buffer_0023DE90 {
    Header_0023DE90 header;
    Pair_0023DE90 pairs[0x1FF4];
    s32 table[0x53];
} Buffer_0023DE90;

typedef struct Tail_0023DE90 {
    s32 words[0x53];
} Tail_0023DE90;

_Static_assert(sizeof(Buffer_0023DE90) == DOTR_SAVE_BYTES, "save layout");

static int dc_capture_picker_save(u8 *record) {
    extern Header_0023DE90 saveFileHeader;
    extern u8 dc_campaign_save[0x14c] __asm__("_campaignState");
    Buffer_0023DE90 *work=(void *)record;
    const void *profile=SzData_GetData(0);
    if(!profile) return 0;
    work->header=saveFileHeader;
    /* TakuCard_init writes this header byte on the ordinary save route. */
    record[0]=1;
    __builtin_memcpy(work->pairs,profile,sizeof(work->pairs));
    __builtin_memcpy(work->table,dc_campaign_save,sizeof(work->table));
    LkCheckData((u16 *)work);
    return 1;
}

static int dc_verify_picker_record(u8 *record) {
    return LkCheckData((u16 *)record);
}

void dotr_vmu_save_menu_frame(const struct dotr_vmu_save_input *input,
                              struct dotr_vmu_save_output *output) {
    if(input && input->action==DOTR_VMU_SAVE_BEGIN && !dotr_vms_writing())
        dc_loaded_pair=0; /* The ordinary job owns these two work records. */
    dotr_vmu_save_step(input,output,dotr_slot_work,dotr_slot_work+DOTR_SAVE_BYTES,
                       dc_capture_picker_save,dc_verify_picker_record);
}

static void dc_restore_campaign_save(const Buffer_0023DE90 *input,void *profile,s32 side) {
    extern Header_0023DE90 saveFileHeader;
    extern u8 dc_campaign_save[0x14c] __asm__("_campaignState");
    __builtin_memcpy(profile,input->pairs,sizeof(input->pairs));
    saveFileHeader=input->header;
    __builtin_memcpy(dc_campaign_save,input->table,sizeof(input->table));
    TakuLoad_Name_Set(side);
}

static int dc_publish_picker_load(const u8 *record) {
    extern s32 *memCardTrunkData;
    extern void *WhiteSaveData;
    void *profile=SzData_GetData(0);
    if(!profile) return 0;
    memCardTrunkData=profile;
    WhiteSaveData=SzData_GetData(1);
    dc_restore_campaign_save((const Buffer_0023DE90 *)record,profile,0);
    return 1;
}

void dotr_vmu_load_menu_frame(const struct dotr_vmu_load_input *input,
                             struct dotr_vmu_load_output *output) {
    if(input && input->action==DOTR_VMU_LOAD_BEGIN && !dotr_vms_writing())
        dc_loaded_pair=0; /* Loading borrows the ordinary scratch record. */
    dotr_vmu_load_step(input,output,dotr_slot_work,dc_verify_picker_record,
                      dc_publish_picker_load);
}

/* The first two aligned game work records are temporary. Neither slot is
 * live game data. Keep the exact confirmed record separate from the new one. */
static s32 dc_file_step(State_0023C170 *s, int check, int load) {
    extern s32 *memCardTrunkData;
    extern Header_0023DE90 saveFileHeader;
    /* The retail symbol is imported with its complete extent. Its generic
       game.h declaration names only the first byte. */
    extern u8 dc_campaign_save[0x14c] __asm__("_campaignState");
    Buffer_0023DE90 *work = (void *)dotr_slot_work;
    int r, error = 10;
    dc_loaded_pair = 0; /* ordinary I/O reuses the work records */
    if (s->field0C != 0 || !memCardTrunkData) goto fail;
    switch (s->field30) {
    case 1:
        r = dotr_vms_exists(s->field08);
        if (r < 0) goto fail;
        if (load && !r) { error = 7; goto fail; }
        if (r && check) { s->field30 = 0; return 0x100; }
        s->field30 = r ? 2 : 3;
        return r ? (load ? 9 : 0x10) : 0x11;
    case 2: {
        Buffer_0023DE90 *input = work + (load ? 0 : 1);
        if (!dotr_vms_load(s->field08, (u8 *)input) || !LkCheckData((u16 *)input))
            goto fail;
        if (!load) { dc_replace = 1; s->field30 = 13; return 1; }
        dc_restore_campaign_save(input,memCardTrunkData,s->field0C);
        s->field30 = 0;
        return 0x100;
    }
    case 4:
        s->field30 = 5; /* no directory, icon.sys or PS2 icon file */
        return 9;
    case 3:
    case 5:
        if (s->field30 == 5 && dotr_vms_writing()) {
            r = dotr_vms_finish(0);
            if (!r) return 9;
            if (r == 1) { dc_replace = 0; s->field30 = 0; return 0x100; }
        } else {
            work->header = saveFileHeader;
            __builtin_memcpy(work->pairs, memCardTrunkData, sizeof(work->pairs));
            __builtin_memcpy(work->table, dc_campaign_save, sizeof(work->table));
            LkCheckData((u16 *)work);
            if (s->field30 == 3) {
                dc_replace = 0;
                r = dotr_vms_fits(s->field08, (u8 *)work);
                if (r > 0) { s->field30 = check ? 0 : 4; return check ? 0x100 : 9; }
                if (!r) error = 5;
                goto fail;
            }
            r = dotr_vms_write(s->field08, (u8 *)work, dc_replace ? (u8 *)(work+1) : NULL);
            if (!r) return 9;
        }
        if (r == -2) error = 5;
    }
fail:
    dc_replace = 0;
    s->field30 = load ? 3 : 14;
    s->field34 = s->field40 = 0;
    return error;
}

static s32 dc_pair_load(State_0023C170 *s) {
    extern Header_0023DE90 saveFileHeader;
    extern u8 dc_campaign_save[0x14c] __asm__("_campaignState");
    int port = s->field08, error = 10;
    if ((unsigned)port > 1 || s->field0C != 0) goto fail;
    if (s->field30 == 1) {
        int exists = dotr_vms_exists(port);
        if (exists != 1) { error = exists ? 2 : 7; goto fail; }
        s->field30 = 2;
        return 9;
    }
    Buffer_0023DE90 *record = ((Buffer_0023DE90 *)(void *)dotr_slot_work) + port;
    if (!dotr_vms_load(port,(u8 *)record) || !LkCheckData((u16 *)record)) goto fail;
    __builtin_memcpy(SzData_GetData(port),record->pairs,sizeof(record->pairs));
    saveFileHeader = record->header;
    __builtin_memcpy(dc_campaign_save,record->table,sizeof(record->table));
    TakuLoad_Name_Set(port);
    ((s16 *)(void *)s->pad44)[port] = 1;
    dc_loaded_pair |= 1u << port;
    s->field30 = 0;
    s->field08 = 1;
    return port ? 0x100 : 0x10;
fail:
    dc_loaded_pair = 0;
    s->field30 = 3;
    return error;
}

static s32 dc_trade_write(State_0023C170 *s) {
    int port = s->field08, r = -1;
    Buffer_0023DE90 *old = (void *)dotr_slot_work;
    if ((unsigned)port > 1 || s->field0C || dc_loaded_pair != (port ? 2u : 3u)) goto fail;
    if (dotr_vms_writing()) {
        r = dotr_vms_finish(0);
        if (!r) return 9;
        if (r < 0) goto fail;
        dc_loaded_pair &= ~(1u << port);
        s->field08 = !port;
        if (port) s->field30 = 0;
        return port ? 0x100 : 9;
    }
    /* Preflight BOTH original cards before the first commit, then validate
       the selected original again at each submission. Separate cards cannot
       be committed atomically; a partial failure requires reloading both. */
    Buffer_0023DE90 *next = __builtin_malloc(sizeof(*next));
    if (!next) goto fail;
    for (int i = 1; i >= port; --i) {
        if (!dotr_vms_load(i,(u8 *)next) ||
            __builtin_memcmp(next,old+i,sizeof(*next)) || !LkCheckData((u16 *)next)) break;
        __builtin_memcpy(next->pairs,SzData_GetData(i),sizeof(next->pairs));
        LkCheckData((u16 *)next);
        int fits = dotr_vms_fits(i,(u8 *)next);
        if (fits <= 0) { r = fits ? -1 : -2; break; }
        if (i == port) r = dotr_vms_write(i,(u8 *)next,(u8 *)(old+i));
    }
    __builtin_free(next);
    if (!r) return 9;
fail:
    dc_loaded_pair = 0;
    s->field30 = 14;
    return r == -2 ? 5 : 10;
}


extern State_0023E610 D_0034FB00;
extern s32 D_0034FB04;
extern s32 D_0034FB08;
extern s32 D_0034FB0C;
extern s32 D_0034FB20;
extern s32 D_0034FB24;

/* Formats the memory card. */
s32 TakuSave_card_format(void) {
    State_0023E610 *state = &D_0034FB00;
    state->field30 = 14;
    return 13; /* report failure; never erase a whole VMU from the game */
}

/* Unformats the memory card (debug). */
s32 TakuSave_card_unformat(void) {
    State_0023E610 *state = &D_0034FB00;
    state->field30 = 14;
    return 13;
}


/* Copies the loaded player name into side `side`'s profile. */
void TakuLoad_Name_Set(s32 side) {
    extern volatile s32 playerNameOffset;
    extern s32 D_002D19E0;
    extern u16 StringBlob[];
    s16 i;
    u16 *dest;
    s32 offset;
    u8 *src;
    u16 v;
    s32 off2;

    src = (u8 *)&campaignState;
    if (side == 0) {
        i = 0;
        offset = 0;
        while (i < 12) {
            if (i == 0) {
                dest = (u16 *)((u8 *)&StringBlob[playerNameOffset] + offset);
                *dest = *(u16 *)(src + 0x24);
            }
            v = *(u16 *)(src + 0x24);
            dest = (u16 *)((u8 *)&StringBlob[playerNameOffset] + offset + 4);
            offset += 2;
            *dest = v;
            src += 2;
            i++;
        }
    } else {
        i = 0;
        off2 = 0;
        while (i < 12) {
            v = *(u16 *)(src + 0x24);
            dest = (u16 *)((u8 *)&StringBlob[D_002D19E0] + off2);
            off2 += 2;
            *dest = v;
            src += 2;
            i++;
        }
    }
}


/* Checks a save file's checksum. */
s32 LkCheckData(u16 *data) {
    u16 checksum;
    u16 saved;
    u16 i;
    u16 *p;

    saved = data[1];
    checksum = 0;
    i = 0;
    p = data;
    data[1] = 0;
    while (i < 0x8078) {
        checksum ^= *p++;
        i++;
    }
    checksum ^= 0x4C6B;
    data[1] = checksum;
    if (checksum == saved) {
        return 1;
    }
    return 0;
}
