/* 3D battles (SzBattle_*). The first three functions are the duel screen's (SzDuel_*): the battle functions after them match only with them in front. Starts where it does for the compiler (see README, How the files are split). */

#include "common.h"
#include "dotr_resident_aliases.generated.h"
#include "dreamcast/file_disc.h"
/* The stage code takes byte and structured views of the same storage. */
extern u8 battleStageBytes[] __asm__("_battleStageParams");
extern s32 battleStateWords[] __asm__("_battleState");
static u32 camera_request_epoch;
static int camera_owned;

#ifdef DOTR_DATA_AFS
#include "dreamcast/practice_model_groups.h"
/* A track is borrowed by SzView across multiple ticks. Its storage belongs
 * to the encounter, never to the board's recyclable actor slots. */
static struct {
    unsigned physical;
    u32 *data;
} actor_camera[2];
static u32 actor_camera_epoch;

void dotr_battle_release_cameras(void) {
    actor_camera_epoch += 2;
    for (unsigned side = 0; side < 2; ++side) {
        if (actor_camera[side].data) SzMem_Free((s32)actor_camera[side].data);
        actor_camera[side].data = NULL;
    }
}

static void actor_camera_ready(void *request, s32 ok) {
    u32 token = ((const u32 *)request)[7];
    unsigned bytes;
    u32 *data = dotr_file_take_camera(request, ok, &bytes);
    if (!data) return;
    if ((token & ~1u) != actor_camera_epoch) {
        SzMem_Free((s32)data);
        return;
    }
    actor_camera[token & 1].data = data;
}

void dotr_battle_load_cameras(unsigned attacker, unsigned defender) {
    dotr_battle_release_cameras();
    actor_camera[0].physical = attacker;
    actor_camera[1].physical = defender;
    for (unsigned side = 0; side < 2; ++side)
        if (!side || attacker != defender)
            dotr_file_queue_actor_camera(actor_camera[side].physical, actor_camera_ready,
                                         (s32)(actor_camera_epoch | side));
}

void *dotr_battle_camera(unsigned side, unsigned physical, unsigned move) {
    if (side > 1 || move > 1 || actor_camera[side].physical != physical) return NULL;
    if (physical == actor_camera[0].physical) side = 0;
    u32 *pair = actor_camera[side].data;
    return pair && pair[move] ? (u8 *)pair + pair[move] : NULL;
}
#endif
#define BATTLE_ADDRESS(p) ((s32)(p))
#define BATTLE_CURSOR(c) (c)


/* Closes the hand cursor. */
void SzDuel_CloseHandCursor(void) {
    HandCursorState = 0x18;
}

typedef struct {
    s8 pad0 : 5;
    s8 flag : 1;
    s8 pad1 : 2;
} Flags;

extern Flags DisplayUIBitfield;

/* Turns the end-of-duel judgement off or on (the tutorial uses it). */
void SzDuel_SetIgnoreJudge(s64 on) {
    DisplayUIBitfield.flag = on;
}

typedef struct {
    s32 entries[2];
    s32 count;
} State_001E4E90;

/* Clears the battle state. */
void SzBattle_Initialize(void) {
    State_001E4E90 *state = (void *)battleStateWords;
    ++camera_request_epoch;
#ifdef DOTR_DATA_AFS
    dotr_battle_release_cameras();
#endif
    if (camera_owned) SzMem_Free(state->count);
    camera_owned = 0;
    s32 i;

    RhMem_FillMemory((s8 *)state, 0, 0xC);
    i = 0;
    do {
        state->entries[i] = -1;
        i++;
    } while (i < 2);
    state->count = 0;
}

typedef struct Vec3_001E4F00 {
    f32 x, y, z;
} Vec3_001E4F00;

/* Starts a 3D battle on battle stage `stage`: its lights and fog, which models draw, and its camera file. */
void SzBattle_Init(s32 stage) {

    extern s32 battleLoadedStage;
#ifndef DOTR_DATA_AFS
    extern s32 stageCameraOffsets[];
    extern s32 D_00292174[];
#endif
    extern Vec3_001E4F00 D_002921A0;
    extern Vec3_001E4F00 D_002921B0;
    extern char D_002CF730[];
    extern char D_002CF746[];


    s32 * state;
#ifndef DOTR_DATA_AFS
    s32 begin;
#endif
    f32 * vec20;
    s32 j;
    f32 * range;
    f32 * vecC;
#ifndef DOTR_DATA_AFS
    s32 size;
#endif
    f32 * vecB8;
    s32 i;
    s64 enabled;
    u8 * base;

    /* The eleventh light preset has no camera interval. */
    if ((u32)stage >= 10) return;
    ++camera_request_epoch;
    state = battleStateWords;
    base = battleStageBytes + stage * 0xC0;
    vecC = (f32 *)(base + 0xC);
    vec20 = (f32 *)(base + 0x20);
    range = (f32 *)(base + 0xB0);
    vecB8 = (f32 *)(base + 0xB8);
    if (stage == 4) {
        enabled = 0;
    } else {
        enabled = 1;
    }
    SzView_SetStraightLight(0, 9, 1);
    i = 0;
    do {
        SzModel_SetDrawFlag(i, 0);
        i += 1;
    } while (i < 0x54);
    i = 0;
    do {
        SzModel_SetDrawFlag(i + 8, 1);
        i += 1;
    } while (i < 0xC);
    i = 0;
    do {
        SzModel_SetDrawFlag(i + 7, 1);
        i += 1;
    } while (i <= 0);
    SzEffect_SetFogColorForMonster((s32) vecB8);
    SzEffect_SetFogColorForBattle((s32) vecB8);
    SzEffect_SetFogParamZForMonster(0);
    SzEffect_SetFogParamZForBattle(0);
    if (range[0] == range[1]) {
        SzEffect_SetFogParamYForMonster(0);
        SzEffect_SetFogParamYForBattle(0);
    } else {
        SzEffect_SetFogParamYForMonster((s32) range);
        SzEffect_SetFogParamYForBattle((s32) range);
    }
    SzEffect_SetStraightLightForMonster((s32) vec20);
    SzEffect_SetStraightLightForBattle((s32) vec20);
    SzEffect_SetPointLightForMonster(0);
    SzEffect_SetPointLightForBattle(0);
    SzEffect_SetIntensityForMonster((s32) vecC);
    SzEffect_SetIntensityForBattle((s32) base);
    SzEffect_SetBlackOutForMonster(0x80);
    SzEffect_SetBlackOutForBattle(0x80);
    j = 0;
    do {
        SzModel_SetFogFlag(j + 8, enabled);
        j += 1;
    } while (j < 0xC);
    if (stage == 4) {
        Vec3_001E4F00 position = D_002921A0;
        Vec3_001E4F00 other;
        position.x = ((f32 *)base)[0];
        position.y = ((f32 *)base)[1];
        other = D_002921B0;
        SzModel_SetIntensity(8, &position.x);
        SzModel_SetFogFlag(9, 1);
        SzModel_SetIntensity(0xC, &other.x);
    }
    if (stage == 2) {
        SzModel_SetFogFlag(9, 0);
    }
    if (stage != battleLoadedStage) {
        battleLoadedStage = stage;
    }
    if (state[2] != 0) {
        SzMem_Free(state[2]);
        state[2] = 0;
        camera_owned = 0;
    }
#ifdef DOTR_DATA_AFS
    dotr_file_queue_stage_camera(stage, lSzBattle_CameraCB, camera_request_epoch);
#else
    begin = stageCameraOffsets[stage];
    size = D_00292174[stage] - begin;
    dotr_file_queue_camera("DATA/STAGECAM.MRG",begin,size,lSzBattle_CameraCB,camera_request_epoch);
#endif
}

typedef struct {
    u8 padding[8];
    s32 field8;
} State_001E5210;

extern State_001E5210 battleState; /* original: gSzBattle_bl */

/* The battle camera file has loaded (`ok`): keeps its address. */
void lSzBattle_CameraCB(void *request, s32 ok) {
    State_001E5210 *state = &battleState;
    s32 address;

    u32 *record = request;
    if (record[7] != camera_request_epoch) {
        /* Success transfers the queue's allocation to us. On failure the
         * queue still owns it and frees it after returning from here. */
        if (ok && (record[3] >> 31) && record[5])
            SzMem_Free((s32)record[5]);
        return;
    }
    if (ok != 0) {
        address = *(s32 *)((u8 *)request + 0x14);
    } else {
        address = 0;
    }
    state->field8 = address;
    camera_owned = address != 0;
}

/* The battle camera data, or 0 while it loads. */
s32 SzBattle_InqCamera(void) {
    return D_0031AB90;
}

/* The unit ((side << 8) | unit) in battle slot `index`, or -1. */
s32 SzBattle_InqEntry(s32 index) {
    return *(s32 *)&battleState.padding[index * 4];
}

#ifndef GAME_H
/* The game translation unit already declares this global with its local type. */
typedef struct {
    unsigned char padding[8];
    int field8;
} State_001E5210;

extern State_001E5210 battleState; /* original: gSzBattle_bl */
#endif

typedef union {
    dotr_quadword value;
    s32 axis[4];
} Rotation_001E5260;

extern Rotation_001E5260 D_002921C0;

/* Brings unit `unitId` ((side << 8) | unit) into the 3D battle on battle side `side` (0 near, 1 far). */
void SzBattle_Entry(s32 side, s32 unitId) {

    s32 *states = (s32 *)&battleState;
    s32 unitSide = unitId >> 8;
    s32 unitIndex = unitId & 0xFF;
    void *card;
    s32 model;
    Rotation_001E5260 rotation;
    f32 position[4];
    f32 offset;

    card = (void *)SzDuel_GetUnit(unitSide, unitIndex);
    rotation = D_002921C0;
    rotation.axis[1] = (side != 0) ? 0 : 0x8000;
    if (card != NULL && *(s32 *)card != 0) {
        SzDuel_SetBusyFlag(unitSide, unitIndex, 1);
        model = *((u8 *)card + 0x46);
        SzSound_TransferSEGrp(side + 2, SzModel_GetModelNo(model), 0);
        SzModel_SetRot(model, &rotation);
        SzModel_GetPos(model, position);
        position[0] = 0.0f;
        if (side != 0) {
            offset = -80.0f;
        } else {
            offset = 80.0f;
        }
        position[2] = offset;
        SzModel_SetPos(model, position);
        SzModel_SetDrawFlag(model, 1);
        SzModel_SetDeform(model, 0);
        SzModel_SetDeformRatio(model, 0);
        SzModel_SetAnimDirect(model, 0);
        SzModel_SetAnimDir(model, 1);
        states[side] = unitId;
    }
}

typedef struct {
    s32 entries[2];
    s32 count;
} Slots_001E53C0;

typedef struct {
    s32 v[4];
} Rot_001E53C0 __attribute__((aligned(16)));

extern Rot_001E53C0 D_002921D0;

/* Sends side `side`'s monster back from the 3D battle to the board (`restore` puts its model back as it was). */
void SzBattle_Return(s32 side, s32 restore) {

    Slots_001E53C0 *state = (Slots_001E53C0 *)&battleState;
    s32 pos;
    s32 hi;
    s32 lo;
    Unit *card;
    s32 model;
    Rot_001E53C0 rot;
    f32 vecA[4];
    f32 vecB[4];

    pos = ((Slots_001E53C0 *)&battleState)->entries[side];
    hi = pos >> 8;
    lo = pos & 0xFF;
    card = (Unit *)SzDuel_GetUnit(hi, lo);
    rot = D_002921D0;
    rot.v[1] = (hi != 0) ? 0 : 0x8000;
    if (card != NULL) {
        model = card->modelId;
        SzEffect_ClearRefID2(pos, 1);
        SzDuel_SetBusyFlag(hi, lo, 0);
        SzModel_SetScale(model, NULL);
        SzModel_SetRot(model, &rot);
        SzModel_GetPos(model, vecA);
        SzDuel_CalcUnitPos(card->locCol, card->locRow, 0, vecB);
        vecA[0] = vecB[0];
        vecA[2] = vecB[2];
        SzModel_SetPos(model, vecA);
        SzModel_SetDeform(model, 1);
        SzModel_SetDeformRatio(model, 0x20);
        if (restore != 0) {
            SzDuel_SetUnitCtlRateM(hi, lo, 0, 0);
            SzDuel_SetUnitCtlGoalM(hi, lo, 0);
        } else {
            SzModel_SetAnimDirect(model, 0);
            SzModel_SetAnimDir(model, 1);
        }
        SzModel_SetRgba(model, 0, NULL);
        SzModel_SetFilter(model, 1, NULL);
        SzModel_CancelMotionBlur(model);
        SzSound_StopSE(side + 2, -1);
        state->entries[side] = -1;
    }
}

#include "dreamcast/battle_stage.h"
#include <errno.h>
typedef struct Vec3_001E55E0 {
    f32 x;
    f32 y;
    f32 z;
} Vec3_001E55E0;

typedef struct Camera_001E55E0 {
    f32 position[4];
    s32 rotation[4];
    f32 scale[4];
    u8 pad30[0x60];
} Camera_001E55E0;

typedef struct Stage_001E55E0 {
    Vec3_001E55E0 light;
    Vec3_001E55E0 ambient;
    u8 pad18[8];
    Camera_001E55E0 camera;
    u8 padB0[0x10];
} Stage_001E55E0;

/* Draws the battle stage for the field type of the battle square (wasteland, grass, sea or the normal stages). */
static void advance_stage(void) {
    extern Stage_001E55E0 battleStageParams[];
    extern Camera_001E55E0 D_002921F0;
    extern Vec3_001E55E0 D_00292280;
    extern Vec3_001E55E0 D_00292290;
    extern s32 battleLoadedStage;
    extern s8 chRate;
    extern s8 chFlip;
    extern u8 battleStageSoundOn;
    extern s32 lSzBattle_DrawGrass_Pipe(s32, s32, s32);


    Camera_001E55E0 camera;
    Vec3_001E55E0 ambient;
    Vec3_001E55E0 light;
    Camera_001E55E0 *stage;
    Camera_001E55E0 *toCamera;
    Camera_001E55E0 *fromCamera;
    Vec3_001E55E0 *toAmbient;
    Vec3_001E55E0 *fromAmbient;
    Vec3_001E55E0 *toLight;
    Vec3_001E55E0 *fromLight;
    f32 scale;
    f32 u;
    f32 t;
    s32 value;

    scale = (u8)SzEffect_GetBlackOutForBattle() / 128.0f;
    if (battleLoadedStage == 7) {
        if (chRate < 0x3C) {
            t = 0.0f;
        } else {
            t = (chRate - 0x3C) / 4.0f;
        }
        u = 1.0f - t;
        toCamera = &battleStageParams[10].camera;
        fromCamera = &battleStageParams[7].camera;
        toAmbient = &battleStageParams[10].ambient;
        fromAmbient = &battleStageParams[7].ambient;
        toLight = &battleStageParams[10].light;
        fromLight = &battleStageParams[7].light;
        camera = D_002921F0;
        camera.position[0] = toCamera->position[0] * t + fromCamera->position[0] * u;
        camera.position[1] = toCamera->position[1] * t + fromCamera->position[1] * u;
        camera.position[2] = toCamera->position[2] * t + fromCamera->position[2] * u;
        camera.position[3] = toCamera->position[3] * t + fromCamera->position[3] * u;
        camera.rotation[0] = (s32)((f32)toCamera->rotation[0] * t + (f32)fromCamera->rotation[0] * u);
        camera.rotation[1] = (s32)((f32)toCamera->rotation[1] * t + (f32)fromCamera->rotation[1] * u);
        camera.rotation[2] = (s32)((f32)toCamera->rotation[2] * t + (f32)fromCamera->rotation[2] * u);
        camera.rotation[3] = (s32)((f32)toCamera->rotation[3] * t + (f32)fromCamera->rotation[3] * u);
        camera.scale[0] = toCamera->scale[0] * t + fromCamera->scale[0] * u;
        camera.scale[1] = toCamera->scale[1] * t + fromCamera->scale[1] * u;
        camera.scale[2] = toCamera->scale[2] * t + fromCamera->scale[2] * u;
        camera.scale[3] = toCamera->scale[3] * t + fromCamera->scale[3] * u;
        ambient = D_00292280;
        ambient.x = toAmbient->x * t + fromAmbient->x * u;
        ambient.y = toAmbient->y * t + fromAmbient->y * u;
        ambient.z = toAmbient->z * t + fromAmbient->z * u;
        light = D_00292290;
        light.x = toLight->x * t + fromLight->x * u;
        light.y = toLight->y * t + fromLight->y * u;
        light.z = toLight->z * t + fromLight->z * u;
        SzModel_SetDrawFlag(0x10, t > 0.0f ? 1 : 0);
        SzEffect_SetStraightLightForMonster((s32)&camera);
        SzEffect_SetStraightLightForBattle((s32)&camera);
        SzEffect_SetIntensityForMonster((s32)&ambient);
        SzEffect_SetIntensityForBattle((s32)&light);
        if (SzModel_GetPauseFlag(8) == 0) {
            if ((s32)(60.0f * (func_0019A5C8() / 2147483648.0f)) == 0) {
                chFlip = 1;
            }
            chRate += chFlip;
            if (chRate < 0) {
                chRate = 0;
                chFlip = 0;
            }
            if (chRate < 0x20) {
                battleStageSoundOn = 1;
            }
            if (chRate > 0x40) {
                chRate = 0x40;
                chFlip = -1;
                if (battleStageSoundOn != 0) {
                    if ((s32)(2.0f * (func_0019A5C8() / 2147483648.0f)) != 0) {
                        SzSound_StereoPlaySE(0, 0x22, 0x23);
                    } else {
                        SzSound_StereoPlaySE(0, 0x24, 0x25);
                    }
                    battleStageSoundOn = 0;
                }
            }
        }
    }
    if (battleLoadedStage == 5 || battleLoadedStage == 6) {
        stage = &battleStageParams[battleLoadedStage].camera;
        if (SzModel_GetPauseFlag(8) == 0) {
            if (battleLoadedStage == 6) {
                stage->rotation[1] = (stage->rotation[1] + 0x200) % 0x10000;
            } else {
                stage->rotation[2] = (stage->rotation[2] + 0x200) % 0x10000;
            }
        }
        SzEffect_SetStraightLightForMonster((s32)stage);
        SzEffect_SetStraightLightForBattle((s32)stage);
    }
    if (battleLoadedStage == 8) {
        value = func_001A23B0(SzModel_GetAnimFrame(9));
        if (value == 0x14 || value == 0xDC) {
            SzSound_PlaySE(0, 0x28);
        }
    }
    SzEffect_SetIntensityOnly(2, scale);
    SzEffect_SetIntensityOnly(3, scale);
}
#include "native_stage.inc"
#include "native_mirror.inc"
/* Ends the 3D battle: sends both monsters back. */
void SzBattle_Term(void) {
    s32 i;

    i = 0;
    do {
        SzBattle_Return(i, 0);
        i += 1;
    } while (i < 2);
}
