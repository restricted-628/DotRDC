#include "common.h"
#include "dreamcast/duel_setup.h"
#include "dreamcast/duel_leader_base.h"
#include "dreamcast/duel_unit_draw.h"
#include "dreamcast/maple_controls.h"
#include "dreamcast/trade_frame.h"
#include "../graphics/field_marks.h"
#include "../graphics/field_stage_models.h"

extern u8 gSzDuel_MapData[][7][7];
static volatile unsigned cases, failures, first_bad;
static u8 offers[2][854];
static u16 lists[2][854];
int dotr_pad_gallery_held(int port) { return port == 1; }
#define expect(ok) do { ++cases; if (!(ok)) { ++failures; if (!first_bad) first_bad = __LINE__; } } while (0)

static unsigned held, popped, cue;
s32 SzPad_Check(s32 side, s32 mode, s32 mask) {
    (void)mode;
    return side ? 0 : held & mask;
}
s32 SzSound_PlaySE(s32 channel, s32 effect) { cue = channel ? 0 : effect; return 0; }
void SzGame_Pop(void) { ++popped; }
static int pushed, chosen, param;
s32 SzFile_InqRequestEx(void) { return 0; }
s32 SzText_LoadMerge(s32 set, s32 mode) { (void)set; (void)mode; return 0; }
s32 SzText_Free(s32 category, s32 id) { (void)category; (void)id; return 0; }
void SzGame_Push(s32 mode,s32 arg) { pushed=mode==1 ? -1 : mode; param=arg; }
void dotr_game_push_duel(int keep) { pushed=1; param=keep; }
s32 SzGame_SetMenuNum(s32 item,s32 value) { if(item==1) chosen=value; return value; }
void SzGame_InitMemCardProc(s32 job) { (void)job; }
s32 SzGame_ActMemCardProc(void) { return 0; }

static void editor_actions(void) {
    u8 *work = dotr_custom_duel;
    u8 *maps = (u8 *)SzData_GetData(0) + 0xfea3;
    u8 *other = (u8 *)SzData_GetData(1) + 0xfea3;
    DuelState *d = &duelState.s;
    work[0x8f] = work[0x90] = 3;
    work[0x91] = 0;
    d->hold = d->wave1 = d->wave2 = 0;
    d->dirs.dir1 = d->dirs.dir2 = 1;
    for (unsigned i = 1; i <= 128; ++i) {
        SzDuel_ActMapEdit();
        unsigned t = i % 32;
        expect(d->wave1 == 512 * (i > 64 ? 128-i : i));
        expect(d->wave2 == 2048 * (t > 16 ? 32-t : t));
    }
    boardSquares[3][3].field = 0;
    held = DOTR_KEY_L;
    SzDuel_ActMapEdit();
    expect(boardSquares[3][3].field == 9 && cue == 3);
    held = DOTR_KEY_R;
    SzDuel_ActMapEdit();
    expect(boardSquares[3][3].field == 0);
    __builtin_memset(other, 7, 245);
    work[0x8d] = 5;
    for (unsigned slot = 0; slot < 5; ++slot) {
        work[0x8c] = (slot+3)%5;
        __builtin_memset(maps, 8, 245);
        for (unsigned i=0; i<49; ++i) boardSquares[i/7][i%7].field = i%10;
        held = slot == 0 ? DOTR_KEY_START : slot&1 ? DOTR_KEY_A : DOTR_KEY_X;
        SzDuel_ActMapEdit();
        expect(popped == slot+1 && cue == 4);
        for (unsigned i=0; i<245; ++i)
            expect(other[i] == 7 && maps[i] == (i/49 == slot ? i%49%10 : 8));
    }
    __builtin_memset(maps, 8, 245);
    boardSquares[6][6].field = 10;
    SzDuel_ActMapEdit();
    expect(popped == 5 && maps[4*49] == 8);
    boardSquares[6][6].field = 1;
    work[0x8c] = 5;
    SzDuel_ActMapEdit();
    expect(popped == 5 && maps[2*49] == 8);
    work[0x8c] = 0;
    held = DOTR_KEY_B;
    SzDuel_ActMapEdit();
    expect(popped == 6 && cue == 5 && maps[2*49] == 8);
    held = 0;
}

static int game_mode=13;
s64 SzGame_GetMode(s32 which) { (void)which; return game_mode; }
s32 SzModel_GetDrawFlag(s32 slot) { return slot<5 || slot==30 || slot==31 || (slot>=74 && slot<84); }
s32 SzModel_IsModelDisp(s32 slot) { return SzModel_GetDrawFlag(slot); }
u8 SzEffect_GetBlackOutForDuel(void) { return 128; }
s32 SzModel_GetIntensityOnly(s32 slot, f32 *gain) {
    expect(game_mode==1 && slot==74);
    *gain=1;
    return 1;
}
s32 func_001A23B0(f32 value) { expect(game_mode==1); return (s32)value; }
void SzEffect_SetIntensityOnly(s32 slot, f32 gain) {
    expect((slot==0 || slot==1 || slot==8 || slot==4 || slot==5) && gain==1.0f);
}
u8 SzEffect_GetBlackOutForMonster(void) { return 128; }
s8 SzModel_GetModelType(s32 index) { (void)index; return -1; }
f32 SzModel_GetAnimFrame(s32 index) { (void)index; return 0; }
s32 SzModel_SetAnimDir(s32 index, s64 dir) { (void)index; (void)dir; return 1; }
s32 SzModel_SetFilter(s32 index,s32 mode,void *color) {
    (void)index; (void)mode; (void)color; return 1;
}
s32 SzModel_GetRot(s32 index,void *out) {
    (void)index; __builtin_memset(out,0,16); return 1;
}
void RhGeom_GetRotXYZMatrix(void *dst,void *src) { (void)dst; (void)src; }
void RhGeom_MulMatrixVectorArray(void *dst,void *mat,void *src,s32 count) {
    (void)mat; expect(dst==src && count==4); /* controlled zero yaw */
}
s32 SzView_GetCP(s32 view) { (void)view; expect(0); return 0; }
void *SzView_InqRequest(s32 owner,s32 target) { (void)owner; (void)target; expect(0); return NULL; }

/* A leader selection must not fall through to the ordinary card path. */
int __wrap_dotr_duel_card_world(void *node,int clip) {
    (void)node; (void)clip; expect(0); return 0;
}
int __wrap_dotr_duel_capture_card_draw(const void *src,const void *node,dotr_duel_card_draw_t *out) {
    (void)src; (void)node; (void)out; expect(0); return -1;
}

/* Match the game-side anchors. The model slot supplies its own origin;
 * neither the cursor nor the actor offset is an extra rose elevation. */
static int actor(void *context,unsigned slot,const float pos[3],const int rot[3],uint32_t flags) {
    int *count=context;
    expect(slot==30u+(*count) && rot && flags==0x80fffff6u);
    expect(pos && pos[0]==0 && pos[2]==0);
    int rate=SzDuel_GetFieldRate(3,4);
    expect(pos && pos[1]==(slot==30 && rate>0 ? (float)rate*35/128 : 0));
    ++*count;
    return 0;
}

static void leader_planes(void) {
    dotr_field_placement_t cells[49];
    dotr_field_selection_t tile;
    dotr_duel_leader_layer_t roses;
    game_mode=1;
    __builtin_memset(&duelState,0,sizeof duelState);
    __builtin_memset(boardSquares,0,sizeof boardSquares);
    __builtin_memset(duelUnits,0xff,sizeof duelUnits);
    duelState.b[0xd57]=0x15;
    duelState.b[0xd34]=128;
    duelState.b[0x33d]=3;
    duelState.b[0x33e]=4;
    for(int i=0;i<2;++i) {
        Unit *u=&duelUnits[i][0];
        *u=(Unit){.team=i,.slot=0,.modelId=30+i,.locCol=3,.locRow=4-2*i,.CardHighlight=128};
        boardSquares[u->locRow][3].unit=u;
    }
    for(int rate=-128;rate<=128;rate+=64) {
        expect(SzDuel_SetFieldRate(3,4,rate)==rate);
        expect(dotr_duel_capture_practice_stage(cells,49,&tile)==48 && tile.active);
        expect(tile.placement.position[1]==rate*35.0f/128 && tile.placement.position[2]==50);
        int count=0;
        expect(!dotr_duel_capture_units(actor,&count) && count==2);
        expect(!dotr_duel_capture_leader_layer(&roses) && roses.count==2);
        for(unsigned i=0;i<2;++i) {
            const float (*v)[3]=roses.bases[i].corners;
            expect(v[0][0]>0 && v[0][0]==-v[2][0]);
            expect(v[0][2]+v[2][2]==(i ? -100.0f : 100.0f));
            for(int j=0;j<4;++j) expect(v[j][1]==0.0f);
        }
    }
}

/* Check every board with the real mode-1 base capture before selection.
 * Successive nonuniform maps also exercise the placement cache. */
static void duel_maps(void) {
    dotr_field_placement_t cells[49];
    dotr_field_selection_t tile;
    game_mode=1;
    duelState.s.turnOwner=0;
    duelState.b[0xd57]=0;
    for(int map=0; map<56; ++map) {
        u8 expected[49];
        if(map<46) {
            __builtin_memcpy(expected,gSzDuel_MapData[map],sizeof(expected));
        } else {
            for(int i=0;i<49;++i) expected[i]=(i+map)%10;
            u8 *save=SzData_GetData((map-46)/5);
            __builtin_memcpy(save+0xfea3+49*((map-46)%5),expected,sizeof(expected));
        }
        SzDuel_SetupMap(map);
        SzDuel_InitFieldRate();
        expect(dotr_duel_capture_practice_stage(cells,49,&tile)==49 && !tile.active);
        int at=0;
        for(int kind=0;kind<10;++kind) for(int i=0;i<49;++i) {
            if(expected[i]!=kind) continue;
            const dotr_field_placement_t *cell=&cells[at++];
            expect(SzDuel_GetField(i%7,i/7)==kind && cell->model_slot==74+kind &&
                   cell->position[0]==(i%7-3)*50 && cell->position[2]==(i/7-3)*50);
        }
        expect(at==49);
    }
    game_mode=13;
}

static void editor_stage(void) {
    dotr_field_placement_t cells[49];
    dotr_stage_model_placement_t models[DOTR_STAGE_MODEL_CAPACITY];
    dotr_field_selection_t tile;
    dotr_editor_frame_t view;
    dotr_duel_mark_t marks[DOTR_DUEL_MARK_CAPACITY];
    expect(dotr_duel_capture_stage_models(models,7)==3);
    expect(models[0].slot==0 && models[1].slot==1 && models[2].slot==2);
    expect(dotr_duel_capture_stage_walls(models,4)==4);
    expect(models[0].slot==3 && models[1].slot==3 && models[2].slot==4 && models[3].slot==4);
    for(unsigned i=0;i<49;++i) {
        MapInfo *cell=&boardSquares[i/7][i%7];
        __builtin_memset(cell,0,sizeof(*cell));
        cell->field=i%10;
    }
    dotr_custom_duel[0x8f]=2;
    dotr_custom_duel[0x90]=4;
    for(unsigned pass=0;pass<2;++pass) {
        /* A single edit must invalidate the cached group and elevation. */
        boardSquares[4][2].field=pass ? 9 : 0;
        boardSquares[4][2].fieldRate=pass ? 64 : 0;
        expect(dotr_duel_capture_practice_stage(cells,49,&tile)==49 && !tile.active);
        unsigned at=0;
        for(unsigned kind=0;kind<10;++kind) for(int i=0;i<49;++i) {
            MapInfo *cell=&boardSquares[i/7][i%7];
            if(cell->field!=kind) continue;
            expect(cells[at].model_slot==74+kind && cells[at].height==cell->fieldRate);
            expect(cells[at].position[0]==(i%7-3)*50 && cells[at].position[2]==(i/7-3)*50);
            expect(cells[at].position[1]==(pass && i==30 ? 17.5f : 0.0f));
            ++at;
        }
        for(int i=0;i<16;++i) expect(!dotr_editor_capture(&view));
        expect(view.selected==(pass ? 9 : 0));
        expect(dotr_duel_capture_field_marks(marks,DOTR_DUEL_MARK_CAPACITY)==13);
        for(int i=0;i<13;++i)
            expect(marks[i].kind==DOTR_DUEL_MARK_HIGHLIGHT &&
                   (marks[i].position[0]==-50 || marks[i].position[2]==50));
    }
}

static void editor(void) {
    dotr_editor_frame_t f = {0};
    for (unsigned i = 0; i < 49; ++i) boardSquares[i/7][i%7].field = i%10;
    for (unsigned n = 0; n < 49; ++n) {
        dotr_custom_duel[0x8f] = n%7;
        dotr_custom_duel[0x90] = n/7;
        expect(!dotr_editor_capture(&f));
        expect(f.selected == n%10 && duelState.s.depth == 0xfffff8);
        for (unsigned i = 0; i < 49; ++i) {
            MapInfo *cell = &boardSquares[i/7][i%7];
            expect(!!cell->TargetSelectionHighlight == (i/7 == n/7 || i%7 == n%7));
            expect(!__builtin_memcmp(&cell->Highlight, f.highlight_bgra[i], 4));
        }
        for (unsigned i = 0; i < 10; ++i) {
            unsigned count = i < 9 ? 5 : 4;
            expect(f.grid.count[i] == count && f.grid.width[i] == count*84/49);
        }
    }
    dotr_editor_frame_t old = f;
    dotr_custom_duel[0x8f] = 7;
    expect(dotr_editor_capture(&f) < 0 && !__builtin_memcmp(&f, &old, sizeof(f)));
    dotr_custom_duel[0x8f] = 0;
    boardSquares[6][6].field = 10;
    expect(dotr_editor_capture(&f) < 0 && !__builtin_memcmp(&f, &old, sizeof(f)));
}

static void custom(void) {
    dotr_custom_frame_t f = {0};
    u8 *work = dotr_custom_duel;
    work[2] = 0x40;
    work[0x8a] = 34;
    u16 keys[34];
    for (unsigned i = 0; i < 34; ++i) {
        if (i < 24) keys[i] = 0x200 + i;
        else {
            unsigned side = (i-24)/5, index = (i-24)%5;
            keys[i] = (side << 8) | index;
            __builtin_memset((u8 *)SzData_GetData(side) + 0xfea3 + index*49, i-24, 49);
        }
    }
    __builtin_memcpy(work+0x18, keys, sizeof(keys));
    work[0x89] = 32;
    held = DOTR_KEY_L;
    expect(!lSzDuel_ActCustomDuelProc(0) && work[0x89] == 27);
    held = DOTR_KEY_R;
    expect(!lSzDuel_ActCustomDuelProc(0) && work[0x89] == 32);
    held = DOTR_KEY_UP;
    expect(!lSzDuel_ActCustomDuelProc(0) && work[0x89] == 31);
    held = DOTR_KEY_DOWN;
    expect(!lSzDuel_ActCustomDuelProc(0) && work[0x89] == 32);
    for (unsigned i = 0; i < 34; ++i) {
        work[0x89] = (i+32)%34;
        expect(!dotr_custom_capture(&f) && f.choose_map && !f.edit_map);
        expect(f.choices[2] == keys[i]);
        for (unsigned k = 0; k < 49; ++k)
            expect(f.preview.field[k] == (i < 24 ? gSzDuel_MapData[i+22][k/7][k%7] : i-24));
        held = i&1 ? DOTR_KEY_A : DOTR_KEY_X;
        pushed = chosen = 0;
        expect(lSzDuel_ActCustomDuelProc(0) == 1 && pushed == 1 && param == 1 && chosen == i+22);
    }
    pushed = chosen = 0;
    work[0x18+33*2] = 5;
    expect(!lSzDuel_ActCustomDuelProc(0) && !pushed && !chosen);
    work[0x18+33*2] = 4;
    u8 *end = (u8 *)SzData_GetData(1)+0xfea3+244;
    *end = 10;
    expect(!lSzDuel_ActCustomDuelProc(0) && !pushed && !chosen);
    *end = 9;
    work[0x8a] = 35;
    expect(dotr_custom_capture(&f) < 0);
    work[2] = 0;
    work[3] = 0x17;
    work[0x8c] = 4;
    work[0x8d] = 5;
    expect(!dotr_custom_capture(&f) && !f.edit_map);
    work[3] = 0;
    work[0x88] = 1;
    work[2] = 0x17;
    expect(!dotr_custom_capture(&f) && f.edit_map && f.choices[2] == 1 && f.preview.width[1] == 84);
    expect(!lSzDuel_ActCustomDuelProc(0) && pushed == 13 && param == 2);
    for (unsigned i = 0; i < 49; ++i) expect(boardSquares[i/7][i%7].field == 1);
    held = 0;
    work[0x8d] = 0;
    expect(dotr_custom_capture(&f) < 0);
}

static void trade(void) {
    dotr_trade_frame_t f = {0};
    DuelState *d = &duelState.s;
    for (unsigned i = 0; i < 2; ++i) {
        u8 *offer = offers[i];
        __builtin_memcpy(duelState.b+0x6e0+4*i, &offer, 4);
        d->pstate[i] = 1;
        d->pstate[i+2] = i*2;
        for (unsigned k = 849; k < 854; ++k) lists[i][k] = 999;
        lists[i][853] = 37;
    }
    d->trunkList = lists[0]; d->deckList = lists[1];
    d->trunkTop = d->deckTop = 849;
    d->trunkCount = d->deckCount = 854;
    d->trunkRow = d->deckRow = 4;
    d->scroll = d->scrollTo = 320;
    offers[0][37] = 1;
    expect(SzData_AddBag2(0, 17, 111, 37));
    expect(!dotr_trade_capture(&f));
    expect(f.lists[0].offered_total==1 && f.lists[1].offered_total==0);
    expect(f.lists[0].rows[4].available == 1 && f.lists[1].rows[4].offered == 1);
    expect(f.lists[0].detail_x == 320 && f.lists[1].detail_x == -320 && f.lists[1].detail_alpha == 64);
    expect(f.prompts.ports[1].shortcuts && !f.prompts.ports[0].shortcuts);
    lists[0][853] = 999; offers[0][37] = 0;
    expect(f.lists[0].rows[4].card == 37 && f.lists[1].rows[4].offered == 1);
    d->pstate[0] = 6; d->pstate[1] = 8;
    expect(!dotr_trade_capture(&f) && f.confirm && f.notice && f.lists[0].ready);
    lists[1][849] = 900;
    expect(dotr_trade_capture(&f) < 0 && f.lists[1].rows[0].card == 999);
    d->deckTop = 850;
    expect(dotr_trade_capture(&f) < 0);
}

__attribute__((noinline)) int setup_result(void) { return failures != 0; }
int main(void) {
    SzData_SetRoseFlag(0);
    SzData_ClearData(0);
    SzData_ClearData(1);
    editor();
    custom();
    trade();
    editor_actions();
    editor_stage();
    duel_maps();
    leader_planes();
    return setup_result();
}
