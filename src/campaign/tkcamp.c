/* Campaign map: start-up, drawing, the enemy models, clouds (TkCamp_*, Taku_*). */

#include "common.h"
#if defined(DOTR_DREAMCAST_CAMPAIGN_OPENING)
#include "dreamcast/campaign_opening_mode.h"
#include "dreamcast/campaign_opening_after.h"
#include "dreamcast/native_scene.h"
#endif
#include "campaign.h"

#if defined(DOTR_DC_FLYCAST_CLOUD_SFX)
#include "dreamcast/sfx_device.h"
extern int puts(const char *);
static int cloudPairStartError;
#endif

#include "dreamcast/campaign_draw.h"
#include "dreamcast/campaign_clock.h"
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
#include "dreamcast/campaign_map_mode.h"
#include "dreamcast/native_scene.h"
#include "dreamcast/practice_actor_game_bridge.h"
#include "map_panel.h"
#endif
#include "dreamcast/campaign_name.h"
#include "dreamcast/campaign_name_chrome.h"
#include "dreamcast/campaign_choice.h"
#include "dreamcast/campaign_starter_stats.h"
#include <errno.h>
#include <stdbool.h>
#define CAMP_DATA(name) __asm__("_" #name)
#define CAMP_PTR(value) ((void *)(value))
#define CAMP_WORD(value) ((s32)(value))
#define CAMP_RECT(p,slot,x,y,rect,col) SzMsg_DrawRect_Pipe(p,slot,x,y,(s32 *)(rect),(u8 *)(col))
/* 21c478..484 retains a3/t0/t2 (x/y/colour), not f12/f13.
 * 21c4ac..d8 supplies two new 1.0f operands to the actual ratio drawer. */
#define CAMP_TEXT(p,slot,msg,x,y,sx,sy,flags,col) Taku_Text_Set(p,slot,msg,(s16)(x),(s16)(y),flags,(s32)(col))
#define CAMP_RATIO(p,x,sx,sy,col) SzMsg_DrawRatioX_Pipe(p,1,x,0xb7,sx,sy,(s32)(col),(void (*)(void))SzMsg_DrawRect_Pipe)
#define func_001F3910_b(k,c,m) SzEffect_LoadModule(k,c,m,NULL)
#define func_00233F50_b Taku_Camp_CINEMA_Init
#define func_00195108_b func_00195108
#define func_00217980_b SzSound_PlayBGM
#define func_001F93F0_b SzView_SetStraightLightColor
#define func_001F48F0 SzEffect_Entry
#define func_00217980 SzSound_PlayBGM
#define func_00233F50 Taku_Camp_CINEMA_Init
#define func_00217710 SzSound_PlaySE
#define func_001E7F70 SzModel_LoadMerge
#define func_001F93F0 SzView_SetStraightLightColor
#define func_001F6E80 SzEffect_SetIntensityOnly
#define func_001FF300 SzFile_InqRequestEx
#define func_00217230 SzData_SetMapEditFlag
#define func_001AAFA0 SzGame_InitMemCardProc
#define func_001AB1D0 SzGame_ActMemCardProc
#define func_001A8360 SzGame_PlayMovieNo
#define func_001A8320 SzGame_SetMenuNum
#define func_001A8920 SzGame_Pop
#define func_0022C3C0 My_LeaderModel_a_set

/* From the dotr-decomp CC0 bundle (commit 88c32bb2), chatC/imp/conv.py. */

struct DotrCampEntryBoard {
    signed char side;               
    signed char done0;              
    signed char done1;              
    signed char seen[57];           
    short started;                  
    short unknown_3e[66];
    short ticks;                    
    short unknown_c4;
    signed char kind[3];            
    signed char byte_c9;            
    unsigned char unknown_ca[332 - 202];
};
extern struct DotrCampEntryBoard D_00299E10_b CAMP_DATA(campaignState);
struct DotrCampEntrySpot {
    float x;
    float y;
    float z;
    unsigned char unknown_0c[8];
    short list[8];                  
    short n;                        
    unsigned char unknown_26[14];
};
extern struct DotrCampEntrySpot D_00298BA0_21c510[] CAMP_DATA(campaignPlaces);
struct DotrCampEntryQuad {
    float f[4];
};
extern struct DotrCampEntryQuad D_0029A790;
extern struct DotrCampEntryQuad D_0029A7A0;
extern signed char D_0034F6F8_21c510 CAMP_DATA(campaignHelpFlag);
struct DotrCampEntryRow {
    unsigned short id;
    unsigned short more[5];
};
extern unsigned short D_00299CE0_21c510[] CAMP_DATA(campaignDeckChoiceSets);
extern struct DotrCampEntryRow D_00299D00_21c510[] CAMP_DATA(campaignDeckChoices);
#define DOTR_CAMP_ENTRY_MODULES() \
    func_001F3910_b(0, 400, 0); \
    func_001F3910_b(0, 401, 0); \
    func_001F3910_b(0, 402, 0); \
    func_001F3910_b(0, 403, 0); \
    func_001F3910_b(0, 404, 0)
#define DOTR_CAMP_ENTRY_CLEAR_SEEN() \
    for (i = 0; i < 32; i++) { \
        board->seen[i] = 0; \
    }

#if defined(DOTR_DREAMCAST_CAMPAIGN_OPENING)
static void load_opening_stones(void) {
    const int status = dotr_campaign_opening_mode_begin();
    if (status < 0)
        dotr_native_unsupported("opening stone request");
    if (!status)
        SzModel_LoadMerge(3, 4, 0);
}

static void load_direct_stones(int entry) {
    if (dotr_campaign_direct_stones(entry))
        load_opening_stones();
    else
        SzModel_LoadMerge(3, 4, 0);
}
#else
#define load_direct_stones(entry) SzModel_LoadMerge(3, 4, 0)
#endif

#if defined(DOTR_DREAMCAST_CAMPAIGN_MAP)
int dotr_map_entry_selected(int menu) {
    if(menu==20 || menu==30) return 1;
    const struct DotrCampEntryBoard *b=&D_00299E10_b;
    if(menu!=1 && menu!=2 && (menu<4 || menu>7)) return 0;
    return (b->done0 && b->done1) || (!practiceDuelEnd && b->started);
}

static int map_departure;
int dotr_map_departing(void) { return map_departure; }

static void book_player(int leader) {
    const int xax=SzDuel_New2Xax(leader);
    struct DotrCampEntryQuad pos=D_0029A790, rot=D_0029A7A0;
    if(!SzModel_Preset(30,5,xax)) dotr_native_unsupported("campaign leader preset");
    SzModel_SetPos(30,&pos);
    SzModel_SetRot(30,&rot);
    if(!SzModel_Load(30,-1,xax,1)) dotr_native_unsupported("campaign leader booking");
}

/* The departure does not call SetMode. Stay on the authored black frame
 * while the previous render tickets and the new field reads retire. */
static int start_map_departure(void) {
    map_departure=1;
    int rc=dotr_map_route_enter();
    if(rc==-EAGAIN) return 0;
    if(rc) {
        errno = rc < 0 ? -rc : EIO;
        dotr_native_unsupported("campaign departure retirement");
    }
    campaignWork.leaderCard=SzData_GetLeader(0,SzData_GetCurrentDeck(0));
    book_player(campaignWork.leaderCard);
    return 1;
}

static int departure_ready(void) {
    if(!map_departure) return 1;
    int rc=dotr_campaign_map_poll();
    if(rc==-EAGAIN) return 0;
    if(rc) {
        errno = rc < 0 ? -rc : EIO;
        dotr_native_unsupported("campaign departure readiness");
    }
    return 1;
}
static void load_campaign_map(void) {
    if (!dotr_campaign_map_request())
        SzModel_LoadMerge(3, 2, 0);
}
static void select_campaign_field(unsigned set) {
    if(dotr_campaign_map_select(set))
        dotr_native_unsupported("campaign group 3 selection");
}
#else
#define load_campaign_map() SzModel_LoadMerge(3, 2, 0)
#define select_campaign_field(set) func_001E7F70(3, set, 0)
#endif

/* Starts the campaign map (`mode` says from where): loads its models, places the castles, the leaders and the
   camera. */
void TkCamp_Init(int mode)
{

    struct DotrCampEntryQuad pos;
    struct DotrCampEntryQuad rot;
    CampaignWork *w = &campaignWork;
    struct DotrCampEntryBoard *board = &D_00299E10_b;
    int deck;
    int leader;
    int i;
    int j;
    short r;
    short n;
    short k;
    CampaignWork *p;
    int flag;
    short m;

    campaignMoveDone = 0;
    Taku_Camp_Data_Init();
    Taku_spline_init();
    Taku_Camp_3D_Poly_Init();
    func_00233F50_b(3);
    for (i = 0; i < 2; i++) {
        SzModel_SetDrawFlag(i + 30, 0);
    }
    if (board->done0 != 0 && board->done1 != 0) {
        campaignWork.unk018C = 1;
    } else {
        campaignWork.unk018C = 0;
    }
    Taku_Screen_Init();
    SzGame_SetMenuNum(11, 1);
    campaignWork.nameTable = 2;

    switch (mode) {
    case 0:
        func_00195108_b(board, 332);
#if defined(DOTR_DREAMCAST_CAMPAIGN_OPENING)
        const bool selected = dotr_campaign_opening_mode_selected();
        if(selected)
            dotr_campaign_opening_request_narration();
        load_opening_stones();
#else
        SzModel_LoadMerge(3, 4, 0);
        SzText_LoadMerge(10, 0);
#endif
        DOTR_CAMP_ENTRY_MODULES();
        board->side = 0;
        board->done0 = 0;
        board->done1 = 0;
        campaignWork.unk018C = 0;
        DOTR_CAMP_ENTRY_CLEAR_SEEN();
        board->ticks = 10020;
        board->started = 1;
        func_00233F50_b(3);
        campaignWork.cameraMode = 1;
        D_0034F6F8_21c510 = 0;
        practiceDuelFlag = 0;
        func_00217980_b(24, 0);
        break;
    case 1:
    case 2:
    case 4:
    case 5:
    case 6:
    case 7:
#if defined(DOTR_DREAMCAST_CAMPAIGN_MAP)
        if(dotr_map_route_active()) {
            campaignWork.leaderCard=SzData_GetLeader(0,SzData_GetCurrentDeck(0));
            book_player(campaignWork.leaderCard);
        } else
#endif
        if (SzModel_IsModelLoading(30) == 0) {
            pos = D_0029A790;
            rot = D_0029A7A0;
            deck = SzData_GetCurrentDeck(0);
            leader = SzData_GetLeader(0, deck);
            campaignWork.leaderCard = SzData_GetLeader(0, deck);
            SzModel_SetPos(30, &pos);
            SzModel_SetRot(30, &rot);
#if defined(DOTR_DREAMCAST_CAMPAIGN_OPENING) && \
    defined(DOTR_DREAMCAST_CAMPAIGN_STARTER)
            /* The resumed stone scene hides slot 30. The deck choice
             * books its selected leader at the original later caller. */
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
            if (!dotr_campaign_opening_mode_selected())
#else
            if (!practiceDuelEnd || campaignWork.unk018C || !dotr_campaign_opening_mode_selected())
#endif
#endif
                SzModel_Load(30, -1, SzDuel_New2Xax(leader), 1);
        }
        if (campaignWork.unk018C != 0) {
            load_campaign_map();
            func_001F93F0_b(0, 7, 0, 0);
            SzEffect_SetIntensityOnly(7, 1.0f);
            board->done0 = 1;
            board->done1 = 1;
            campaignWork.unk018C = 1;
            board->ticks = 0;
            if (campaignWork.unk018C != 0) {
                p = &campaignWork;
                for (i = 0; i < 32; i++) {
                    p->placeReached[i] = 0;
                    p->placeBlink[i] = 0;
                    board->seen[i] = 3;
                }
                p = &campaignWork;

                for (m = 0; m < 2; m++) {
                    for (i = 0; i < 16; i++) {
                        p->routes[m][i].state = 3;
                    }
                }
            }
            board->ticks = 0;
            func_00233F50_b(0);
            campaignWork.cameraMode = 0;
            func_00217980_b(4, 0);
            break;
        }
        flag = 0;
        if (practiceDuelEnd != 0) {
            practiceDuelEnd = 0;
#if defined(DOTR_DREAMCAST_CAMPAIGN_OPENING) && \
    defined(DOTR_DREAMCAST_CAMPAIGN_STARTER)
            if (dotr_campaign_opening_mode_selected()) {
                load_opening_stones();
            } else
#endif
            {
                SzModel_LoadMerge(3, 4, 0);
            }
            if (board->done0 != 0) {
                board->side = 1;
                board->done0 = 1;
                board->done1 = 0;
                campaignWork.unk018C = 0;
            } else if (board->done1 != 0) {
                board->side = 0;
                board->done0 = 0;
                board->done1 = 1;
                campaignWork.unk018C = 0;
            }
            DOTR_CAMP_ENTRY_CLEAR_SEEN();
            board->ticks = 10060;
            board->started = 1;
            func_00233F50_b(3);
            campaignWork.cameraMode = 3;
            func_00217980_b(25, 1);
            flag = 1;
        } else if (board->started != 0) {
            load_campaign_map();
            func_001F93F0_b(0, 7, 0, 0);
            SzEffect_SetIntensityOnly(7, 1.0f);
            if (board->side == 0) {

                n = 0;
                board->seen[0] = 1;
                for (j = 1; j <= 11; j++) {
                    if (board->seen[j] == 3) {
                        for (r = 0; r < D_00298BA0_21c510[j].n; r++) {
                            w->routes[0][D_00298BA0_21c510[j].list[r]].state = 3;
                        }
                    }
                }
                for (i = 2; i <= 10; i++) {
                    if (board->seen[i] >= 3) {
                        n++;
                        if (n >= 8) {
                            w->routes[0][12].state = 3;
                            w->routes[0][13].state = 3;
                            w->routes[0][11].state = 3;
                        }
                    }
                }
            } else {
                campaignWork.routes[1][0].state = 3;
                p = &campaignWork;

                for (j = 12, n = 1; j <= 21; j++, n++) {
                    if (board->seen[j] == 3) {
                        p->routes[1][n].state = 3;
                    }
                }
                if (board->seen[0] == 3) {
                    campaignWork.routes[1][11].state = 3;
                }
            }
            board->started = 1;
            func_00233F50_b(0);
            campaignWork.cameraMode = 0;

            campaignWork.cameraTarget[0] = D_00298BA0_21c510[board->kind[0]].x;
            campaignWork.cameraTarget[1] = 0.0f;
            campaignWork.cameraTarget[2] = D_00298BA0_21c510[board->kind[0]].z;
            campaignWork.cameraTarget[0] = D_00298BA0_21c510[board->kind[1]].x;
            campaignWork.cameraTarget[1] = 0.0f;
            campaignWork.cameraTarget[2] = D_00298BA0_21c510[board->kind[1]].z;
            campaignWork.cameraEye[0] = campaignWork.cameraTarget[0];
            campaignWork.cameraEye[1] = 96.0f + campaignWork.cameraTarget[1];
            campaignWork.cameraEye[2] = 96.0f + campaignWork.cameraTarget[2];
            campaignWork.cameraEye[3] = campaignWork.cameraTarget[3];
            SzView_SetCamera(0, (void *)&campaignWork.cameraEye[0], (void *)&campaignWork.cameraTarget[0]);
            func_00217980_b(4, 0);
        } else {
#if defined(DOTR_DREAMCAST_CAMPAIGN_MAP) && defined(DOTR_DREAMCAST_CAMPAIGN_STARTER)
            load_opening_stones();
#else
            SzModel_LoadMerge(3, 4, 0);
            SzText_LoadMerge(10, 0);
#endif
            if (board->done0 != 0) {
                board->side = 1;
                board->done0 = 1;
                board->done1 = 0;
                campaignWork.unk018C = 0;
                campaignWork.eventWindowChoice = 0;
                board->byte_c9 = 0;
            } else if (board->done1 != 0) {
                board->side = 0;
                board->done0 = 0;
                board->done1 = 1;
                campaignWork.unk018C = 0;
                campaignWork.eventWindowChoice = 1;
                board->byte_c9 = 2;
            }
            DOTR_CAMP_ENTRY_CLEAR_SEEN();
            board->ticks = 10090;
            board->started = 1;
            func_00233F50_b(3);
            campaignWork.cameraMode = 3;
        }
        DOTR_CAMP_ENTRY_MODULES();
        if (flag == 0) {
            func_00217980_b(26, 0);
        }
        break;
    case 3:
        load_direct_stones(mode);
        DOTR_CAMP_ENTRY_MODULES();
        board->side = 0;
        board->done0 = 0;
        board->done1 = 0;
        campaignWork.unk018C = 0;
        DOTR_CAMP_ENTRY_CLEAR_SEEN();
        board->ticks = 10040;
        board->started = 1;
        func_00233F50_b(2);
        func_00217980_b(24, 1);
        break;
    case 20:
#if defined(DOTR_DREAMCAST_CAMPAIGN_MAP)
        select_campaign_field(0);
#else
        SzModel_LoadMerge(3, 0, 0);
#endif
        DOTR_CAMP_ENTRY_MODULES();
        board->side = 0;
        board->done0 = 0;
        board->done1 = 0;
        campaignWork.unk018C = 0;
        DOTR_CAMP_ENTRY_CLEAR_SEEN();
        board->ticks = 11182;
        board->started = 1;
        func_00233F50_b(2);
        func_00217980_b(34, 1);
        break;
    case 30:
#if defined(DOTR_DREAMCAST_CAMPAIGN_MAP)
        select_campaign_field(0);
#else
        SzModel_LoadMerge(3, 0, 0);
#endif
        DOTR_CAMP_ENTRY_MODULES();
        board->side = 0;
        board->done0 = 0;
        board->done1 = 0;
        campaignWork.unk018C = 0;
        DOTR_CAMP_ENTRY_CLEAR_SEEN();
        board->ticks = 12154;
        board->started = 1;
        func_00233F50_b(2);
        func_00217980_b(38, 1);
        break;
    case 40:
        load_direct_stones(mode);
        DOTR_CAMP_ENTRY_MODULES();
        board->side = 0;
        board->done0 = 0;
        board->done1 = 0;
        campaignWork.unk018C = 0;
        DOTR_CAMP_ENTRY_CLEAR_SEEN();
        board->ticks = 11000;
        func_00217980_b(24, 1);
        break;
    case 50:
        load_direct_stones(mode);
        DOTR_CAMP_ENTRY_MODULES();
        board->side = 1;
        board->done0 = 0;
        board->done1 = 0;
        campaignWork.unk018C = 0;
        DOTR_CAMP_ENTRY_CLEAR_SEEN();
        board->ticks = 12000;
        func_00217980_b(24, 1);
        break;
    case 60:

        campaignWork.startingDeckSet = 0;
        p = &campaignWork;
        for (k = 0; k < 3; k++) {
            p->deckChoices[k] = (D_00299CE0_21c510[w->startingDeckSet] >> (k * 5)) & 0x1f;
            p->deckChoiceCards[k] = D_00299D00_21c510[p->deckChoices[k]].id & 0x3ff;
        }
        load_direct_stones(mode);
        DOTR_CAMP_ENTRY_MODULES();
        board->side = 0;
        board->done0 = 0;
        board->done1 = 0;
        campaignWork.unk018C = 0;
        DOTR_CAMP_ENTRY_CLEAR_SEEN();
        board->ticks = 10050;
        board->started = 1;
        func_00233F50_b(2);
        func_00217980_b(25, 1);
        break;
    case 10:
        campaignWork.startingDeckSet = 0;
        p = &campaignWork;
        for (k = 0; k < 3; k++) {
            p->deckChoices[k] = (D_00299CE0_21c510[w->startingDeckSet] >> (k * 5)) & 0x1f;
            p->deckChoiceCards[k] = D_00299D00_21c510[p->deckChoices[k]].id & 0x3ff;
        }
        load_direct_stones(mode);
        DOTR_CAMP_ENTRY_MODULES();
        board->side = 0;
        board->done0 = 0;
        board->done1 = 0;
        campaignWork.unk018C = 0;
        DOTR_CAMP_ENTRY_CLEAR_SEEN();
        board->ticks = 10070;
        board->started = 1;
        func_00233F50_b(2);
        func_00217980_b(25, 1);
        break;
    }
}
#undef DOTR_CAMP_ENTRY_MODULES
#undef DOTR_CAMP_ENTRY_CLEAR_SEEN
#undef load_direct_stones

typedef struct Buffer_0021D480 {
    u32 data[0x3FE8];
} Buffer_0021D480;

typedef struct Entry_0021D480 {
    u16 value;
    u16 other[5];
} Entry_0021D480;

extern u16 campaignDeckChoiceSets[]; /* original: DeckTab */
extern Entry_0021D480 campaignDeckChoices[]; /* original: DeckDat */
extern s8 campaignHelpFlag; /* original: HELP_flg */

/* Sets up the campaign state from the save: the decks, the places, the help flag. */
void Taku_Camp_Data_Init(void) {
    CampaignWork *base = &campaignWork;
    u8 *record = (u8 *)&campaignState;
    f32 groundPoint0[4];
    f32 groundPoint1[4];
    f32 groundPoint2[4];
    s32 i;
    s32 inner;
    s32 k;
    s16 *cell;
    u8 *row;
    s16 *count;
    s16 *block;
    u8 *rows;
    u8 *counts;
    u8 *data;
    s32 outer;
    s16 n;
    s32 total;
    u16 j;
    s32 shift;
    u32 *words;
    u16 *halves;

    func_00195108(base, sizeof(CampaignWork)); /* clears the whole work area */
    groundPoint0[0] = 0.0f;
    groundPoint0[1] = 8.65f;
    groundPoint0[2] = 100.0f;
    groundPoint1[0] = 0.0f;
    groundPoint1[1] = 8.65f;
    groundPoint1[2] = 0.0f;
    groundPoint2[0] = 100.0f;
    groundPoint2[1] = 8.65f;
    groundPoint2[2] = 0.0f;
    Ex3d_GetSurfaceC(groundPoint0, groundPoint1, groundPoint2, campaignWork.groundPlane);
    i = 0;
    do {
        base->nameLetterTable[i] = 0;
        base->nameLetterColumn[i] = 6;
        base->nameLetterRow[i] = 1;
        i++;
    } while (i < 12);
    campaignWork.leaderAlpha = 0x80;
    campaignWork.cursorX = 0x140;
    campaignWork.cursorY = 0xBE;
    *(s16 *)&campaignWork.unk0004 = 0;
    campaignWork.cinemaMode = 0;
    campaignWork.cinemaState = 0;
    campaignWork.cinemaCut[0] = 0;
    campaignWork.eventCutScene = *(s16 *)(record + 0xC2);
    campaignWork.eventStep = 0;
    campaignWork.unk5372 = 0;
    campaignWork.unk006E = 0;
    campaignWork.cameraTarget[0] = 0.0f;
    campaignWork.cameraTarget[1] = 0.0f;
    campaignWork.cameraTarget[2] = 0.0f;
    campaignWork.cameraTarget[3] = 0.0f;
    campaignWork.cameraEye[0] = campaignWork.cameraTarget[0];
    campaignWork.cameraEye[1] = 96.0f + campaignWork.cameraTarget[1];
    campaignWork.cameraEye[2] = 96.0f + campaignWork.cameraTarget[2];
    campaignWork.cameraEye[3] = campaignWork.cameraTarget[3];
    SzView_SetCamera(0, (void *)&campaignWork.cameraEye[0], (void *)&campaignWork.cameraTarget[0]);

    i = 0;
    words = (u32 *)&campaignWork; /* this loop clears placeScreenX[i] and placeScreenY[i] */
    do {
        words[0x8C / 4] = 0;
        words[0x10C / 4] = 0;
        words++;
        i++;
    } while (i < 32);
    campaignWork.shipT = 0;
    campaignWork.unk01AE = 0;
    campaignWork.shipPoint = 0;
    campaignWork.shipTo = 0;
    campaignWork.windowAlpha[0] = 0x80;
    rows = (u8 *)&campaignWork;
    campaignWork.windowAlpha[1] = 0x80;
    campaignWork.windowAlpha[2] = 0x80;
    outer = 0; /* these loops clear every route's state, routeDrawn and routePointRise */
    counts = (u8 *)&campaignWork;
    data = (u8 *)&campaignWork;
    do {
        inner = 0;
        row = rows;
        count = (s16 *)counts;
        block = (s16 *)data;
        do {
            *(s16 *)(row + 0x42E) = 0;
            count[0x42AC / 2] = 0;
            k = 0;
            cell = block;
            do {
                k++;
                cell[0x42EC / 2] = 0;
                cell++;
            } while (k < 64);
            inner++;
            row += 0x204;
            count++;
            block += 64;
        } while (inner < 16);
        outer++;
        rows += 0x2040;
        counts += 0x20;
        data += 0x800;
    } while (outer < 2);
    {
        u16 *clear;
        s32 clear_count = 0;
        clear = (u16 *)&campaignWork; /* clears placeReached[i] and placeBlink[i] */
        do {
            clear_count++;
            clear[0x52EC / 2] = 0;
            clear[0x532C / 2] = 0;
            clear++;
        } while (clear_count < 32);
    }

    if (campaignHelpFlag != 0) {
        *(Buffer_0021D480 *)SzData_GetData(0) = *(Buffer_0021D480 *)GAME_DATA_COPY_ADDR;
        campaignHelpFlag = 0;
    }
    n = 0;
    total = 0;
    for (; n < 12; n++) {
        total += (s32)*(u16 *)(record + 0x24) % 16;
        record += 2;
    }
    campaignWork.startingDeckSet = total & 0xF;
    j = 0;
    shift = 0;
    halves = (u16 *)&campaignWork; /* halves[0x53F8 / 2] is deckChoices[j], halves[0x53FE / 2] deckChoiceCards[j] */
    for (; j < 3; j++) {
        halves[0x53F8 / 2] = ((s32)campaignDeckChoiceSets[base->startingDeckSet] >> shift) & 0x1F;
        shift += 5;
        halves[0x53FE / 2] = campaignDeckChoices[halves[0x53F8 / 2]].value & 0x3FF;
        halves++;
    }
}

typedef struct Coord_0021D850 {
    f32 x;
    f32 y;
    f32 z;
} Coord_0021D850;

extern u8 campaignPlaces[]; /* original: model_data */
extern u8 D_00298BA8[];
extern s8 HighlightedArena;
extern s8 LastPlayedArena;
extern u8 campaignCoord; /* original: prim_data */

/* Points the camera at the current place and works out every place's screen position. */
void Taku_Screen_Init(void) {
    s16 place;
    u8 *placeData;
    s32 *screen;
    Coord_0021D850 pos;

    Taku_Coord_Set(&campaignCoord);
    campaignWork.cameraTarget[0] = *(f32 *)(campaignPlaces + HighlightedArena * 0x34);
    campaignWork.cameraTarget[1] = 0.0f;
    campaignWork.cameraTarget[2] = *(f32 *)(D_00298BA8 + HighlightedArena * 0x34);
    campaignWork.cameraTarget[0] = *(f32 *)(campaignPlaces + LastPlayedArena * 0x34);
    campaignWork.cameraTarget[1] = 0.0f;
    campaignWork.cameraTarget[2] = *(f32 *)(D_00298BA8 + LastPlayedArena * 0x34);
    campaignWork.cameraEye[0] = campaignWork.cameraTarget[0];
    campaignWork.cameraEye[1] = 96.0f + campaignWork.cameraTarget[1];
    campaignWork.cameraEye[2] = 96.0f + campaignWork.cameraTarget[2];
    campaignWork.cameraEye[3] = campaignWork.cameraTarget[3];
    SzView_SetCamera(0, (void *)&campaignWork.cameraEye[0], (void *)&campaignWork.cameraTarget[0]);
    placeData = campaignPlaces;
    place = 0;
    screen = (s32 *)&campaignWork; /* screen + 0x8C / 0x10C below are placeScreenX[place] and placeScreenY[place] */
    while (place <= 0x15) {
        pos.x = *(f32 *)placeData;
        pos.y = 8.65f + *(f32 *)(placeData + 4);
        pos.z = *(f32 *)(placeData + 8);
        Taku_3D_2D_Set((s32 *)((u8 *)screen + 0x8C), (s32 *)((u8 *)screen + 0x10C), (s32)&pos);
        placeData += 0x34;
        screen++;
        place++;
    }
    campaignWork.cursorX = 0x140;
    campaignWork.cursorY = 0xBE;
}

#if defined(DOTR_DREAMCAST_CAMPAIGN_MAP)
static int map_rival_view(MapPanel *p, dotr_map_opponent_t *o) {
    if(o->width <= 0 || o->width > 640 || o->height <= 0 || o->distance <= 0)
        return -ERANGE;
    const int half = ((o->width * 448) / o->height) >> 1;
    if(!half || half > 320) return -ERANGE;
    o->crop_left = 320 - half;
    o->crop_width = half * 2;

    _Alignas(16) Vec4f center;
    if(!SzModel_GetCenter(31, &center)) return -ENODATA;
    _Alignas(16) struct {
        f32 matrix[16], eye[4], direction[4], reserved[8];
        s32 roll[4];
    } camera;
    _Static_assert(sizeof camera == 0x90, "RhView camera record");
    if(!RhView_GetCurView(&camera) || !RhView_PushStack()) return -EBUSY;
    camera.eye[0] = 0;
    camera.eye[1] = center.y;
    camera.eye[2] = -(float)o->distance;
    camera.direction[0] = camera.direction[1] = 0;
    camera.direction[2] = 1;
    camera.roll[0] = 0;
    int rc = -EIO;
    if(RhView_SetClipZ(1, 512) && RhView_Modify(&camera) &&
       dotr_rhview_capture_model_view(&o->view) && SzModel_SetDrawFlag(31, 1)) {
        rc = p->ui->opponent(p->ui->quads.user, o);
        if(!rc) SzModel_Motion(31);
        if(!SzModel_SetDrawFlag(31, 0)) rc = -EIO;
    }
    /* Pop alone leaves the global inverse and geometry matrix on the
     * preview. The reward projection immediately following needs the map. */
    if(!RhView_PopStack() || !RhView_GetCurView(&camera) || !RhView_Modify(&camera))
        return -EIO;
    return rc;
}

static int map_opponent(MapPanel *p) {
    extern s16 teki_a_seru[];
    extern Vec4f D_0029A7B0, D_0029A7C0;
    CampaignWork *w = &campaignWork;
    const int x = w->unk5440 * -640 / 100, y = w->windowOpen - 256;
    if(w->unk5488) {
        panel_gradient(p, teki_a_seru, x, y, 0, 0);
        if(p->error) return p->error;
        w->unk5488 = 0;
    }
    if(w->unk5406 == 1 && !SzModel_IsModelLoading(31)) {
        const int leader = SzData_GetLeader(1, 0);
        const int xax = SzDuel_New2Xax(leader);
        /* Retire even a warm previous opponent before rebinding. Its
         * outstanding render leases keep the old generation alive. */
        if(!SzModel_Preset(31, 5, xax)) return -EBUSY;
        SzModel_SetPos(31, &D_0029A7B0);
        SzModel_SetRot(31, &D_0029A7C0);
        if(!SzModel_Load(31, -1, xax, 1)) return -ENODATA;
        w->leaderCard = leader;
        w->unk5406 = 2;
        w->unk543A = 0;
    }
    if(w->unk5406 != 2 || !SzModel_IsModelStandby(31)) return 0;
    int rc = dotr_practice_actor_game_status(31);
    if(rc) return rc;
    w->unk543A = w->unk543A < 120 ? w->unk543A + 8 : 128;
    dotr_map_opponent_t opponent = {
        .x=teki_a_seru[0]+x, .y=teki_a_seru[1]+y,
        .width=teki_a_seru[2]-teki_a_seru[0], .height=teki_a_seru[5]-teki_a_seru[1],
        .distance=SzDuel_GetCamDist(w->leaderCard), .alpha=w->unk543A, .leader=w->leaderCard
    };
    return map_rival_view(p, &opponent);
}

int dotr_campaign_map_after(const dotr_campaign_map_ui_t *ui) {
    extern u8 te_data[], D_002964C6[], D_002964EC[];
    CampaignWork *w = &campaignWork;
    const u8 *state = (const u8 *)&campaignState;
    if(campaignMoveDone) return 0;
    if(!ui || !ui->quads.emit || !ui->width || !ui->button || !ui->text ||
       !ui->event || !ui->dialogue || !ui->opponent || !ui->reward) return -EINVAL;
    if(!dotr_campaign_leader_active()) return -ENODEV;
    if(state[0] > 1 || state[0xc6] >= 22)
        return -ERANGE;
    const int angle = (w->unk5478 >> 2) - 512;
    MapPanel p = {.ui=ui};
    void *user = ui->quads.user;
    Taku_Camp_SYS_ICON(&p);
    if(!w->unk5374 && w->unk5481 && !SzEffect_IsUse2(-1,-1) && w->routesIdle && !w->placesReached) {
        panel_hand(&p, w->unk0004 ? D_002964C6 : te_data, w->cursorX, w->cursorY);
        if(w->unk0004 > 1) panel_hand(&p, D_002964EC, w->cursorX, w->cursorY);
    }
    if(p.error) return p.error;
    const int event = D_00299E10_b.ticks;
    if(event >= 0x2710) {
        int rc = ui->event(user, event);
        if(rc) return rc;
    }
    Taku_Camp_ST_WINDOW((s32)&p);
    if(!p.error) Taku_Camp_ENEMY_WINDOW((s32)&p);
    if(!p.error) Taku_Camp_TERRAIN_WINDOW((s32)&p);
    if(!p.error && w->iconUnderCursor == 3) Taku_Camp_Help_Window((s32)&p);
    if(p.error) return p.error;
    dotr_campaign_cinema_bar_t bars[2] = {0};
    dotr_campaign_cinema_capture(bars);
    int rc = ui->dialogue(user, bars);
    if(!rc && w->windowOpen) rc = map_opponent(&p);
    if(!rc && w->unk5472) rc = ui->reward(user, state[0]^1, angle, w->unk5474);
    if(!rc) w->unk5481 = 0;
    return rc;
}
#endif

static bool campaign_uses_stone(int scene, int event, int step) {
    if (scene < 0x2710)
        return false;
    switch (event) {
        case 0x2B98: return step >= 2;
        case 0x2B9A: return step < 9;
        case 0x2BAC: return step >= 2;
        case 0x2F64: return step < 10;
        case 0x2F76: return step > 1;
        case 0x2AF8:
        case 0x2BAE:
        case 0x2BB0:
        case 0x2EE0:
        case 0x2F62:
        case 0x2F78:
        case 0x2F7A:
        case 0x2F7C:
            return true;
        default:
            return event < 0x2AF8;
    }
}

static bool campaign_opening_event(unsigned event) {
    switch(event) {
    case 0x2724:
    case 0x2738:
    case 0x2739:
    case 0x2742:
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
    case 0x274c:
    case 0x2756:
    case 0x2757:
    case 0x2760:
    case 0x276a:
    case 0x2af8:
    case 0x2ee0:
#endif
        return true;
    default:
        return false;
    }
}

#if defined(DOTR_DREAMCAST_CAMPAIGN_OPENING)
int dotr_campaign_opening_windows(dotr_campaign_opening_after_t *out) {
    if(campaignMoveDone != 0)
        return 0;
    const unsigned event = *(u16 *)((u8 *)&campaignState + 0xc2);
    if(!campaign_opening_event(event))
        return -ENOTSUP;
    /* The campaign map, reward and large event-picture routes use
     * separate owners. Their live windows cannot enter this opening. */
    if(campaignWork.windowOpen || campaignWork.unk5472 || campaignWork.eventPictureState ||
       campaignWork.terrainWindowOn || campaignWork.terrainWindowOpen || campaignWork.unk018C)
        return -ENOTSUP;
    out->active = true;
    campaignWork.unk5436 = event != 0x2724 || campaignWork.talkPage >= 3;
    int status = 0;
    if(event == 0x2738)
        status = dotr_campaign_name_capture(&out->name);
    else if(event == 0x2742)
        status = dotr_campaign_choice_capture(&out->choice);
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
    else if(event == 0x2756)
        status = dotr_campaign_starter_stats_capture(&out->starter_stats);
    else if(event == 0x276a)
        status = dotr_campaign_choice_capture(&out->choice);
    else if((event == 0x2757 || event == 0x2760) &&
            campaignWork.eventWindowState == 4 && campaignWork.eventWindowOpen == 0)
        return 0;
#endif
    else if(campaignWork.eventWindowState)
        return -ENOTSUP;
    return status;
}

void dotr_campaign_opening_windows_finish(void) {
    campaignWork.unk5481 = 0;
}
#endif

#include "game.h"
#include "m2c_macros.h"

extern s16 D_00298C32;
extern s16 D_00298CD0;
extern f32 D_00298D0C;
extern f32 D_00298D14;
extern s16 D_00298D6A;
extern f32 D_00298DDC;
extern f32 D_00298DE4;
extern s16 CutSceneNumber;

/* Runs the campaign's events (ivent): the script of each place's story, the duels it starts and what they unlock. (original: Taku_Camp_Ivent) */
void Taku_Camp_Event(void) {
    u8 *ctx = (u8 *)&campaignState;
    s16 temp_a0;
    s16 temp_a0_2;
    s16 temp_a1;
    s16 temp_a1_2;
    s16 temp_a1_3;
    s16 temp_a1_4;
    s16 temp_a2;
    s16 temp_a2_2;
    s16 temp_a2_3;
    s16 temp_a2_4;
    s16 temp_a2_5;
    s16 temp_a2_6;
    s16 temp_a2_7;
    s16 temp_a2_8;
    s16 temp_a2_9;
    s16 temp_v1;
    s16 temp_v1_10;
    s16 temp_v1_11;
    s16 temp_v1_12;
    s16 temp_v1_13;
    s16 temp_v1_14;
    s16 temp_v1_15;
    s16 temp_v1_16;
    s16 temp_v1_17;
    s16 temp_v1_18;
    s16 temp_v1_19;
    s16 temp_v1_20;
    s16 temp_v1_21;
    s16 temp_v1_22;
    s16 temp_v1_23;
    s16 temp_v1_2;
    s16 temp_v1_3;
    s16 temp_v1_4;
    s16 temp_v1_5;
    s16 temp_v1_6;
    s16 temp_v1_7;
    s16 temp_v1_8;
    s16 temp_v1_9;

    switch (CutSceneNumber) {
        case 0x2724:                                /* switch 2 */
            temp_v1 = campaignWork.eventStep;
            switch (temp_v1) {                      /* switch 3 */
            case 0:                                 /* switch 3 */
#ifdef DOTR_DCO_STOCK_PILOT
                if (func_001F48F0(0, 0x190, 0, 0, 0) < 0) goto end_0021E330;
#else
                func_001F48F0(0, 0x190, 0, 0, 0);
#endif
                func_00217980(0x18, 1);
                campaignWork.cameraTarget[0] = 0;
                campaignWork.cameraTarget[2] = 0;
                *(s32 *)&campaignWork.cameraTarget[3] = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 2;
                campaignWork.cameraMode = 1;
                campaignWork.zoomMove = 0;
                campaignWork.zoom = 0x1000;
                campaignWork.cloudState = 1;
                campaignWork.cloudCover = 0x1000;
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.unk53B4 = 0;
                campaignWork.unk53B5 = 0;
                campaignWork.eventWindowState = 0;
                campaignWork.eventWindowOpen = 0;
                campaignWork.unk546C = 0;
                campaignWork.unk546D = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            case 1:                                 /* switch 3 */
                if (campaignWork.cinemaState == 2) {
                    campaignWork.talkStep = 1;
                    campaignWork.talkPage = 1;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
            default:                                /* switch 3 */
dflt_3:
                goto end_0021E330;
            case 2:                                 /* switch 3 */
                if (campaignWork.talkStep == 0xC) {
                    campaignWork.talkStep = 0;
                    campaignWork.talkPage = 0;
                    campaignWork.cloudState = 2;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
                break;
            case 3:                                 /* switch 3 */
                campaignWork.zoomMove = 2;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            case 4:                                 /* switch 3 */
                campaignWork.cloudState = 3;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            case 5:                                 /* switch 3 */
                if (campaignWork.zoom < 0x7D0) {
                    if (campaignWork.unk546C == 0) {
                        func_00217980(0x19, 0);
                        campaignWork.unk546C = 1;
                    }
                }
                if (campaignWork.zoom < 0x50) {
                    campaignWork.cloudState = 0xA;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
                break;
            case 6:                                 /* switch 3 */
                if (campaignWork.cloudState == 0xB) {
                    (*(s16 *)(ctx + 0xC2)) = 0x2738;
                    campaignWork.eventStep = 0;
                    goto end_0021E330;
                }
                break;
            }
            break;
        case 0x2738:                                /* switch 2 */
            temp_v1_2 = campaignWork.eventStep;
            switch (temp_v1_2) {                    /* switch 4 */
            case 0:                                 /* switch 4 */
#ifdef DOTR_DCO_STOCK_PILOT
                if (func_001F48F0(0, 0x191, 0, 0, 0) < 0) goto end_0021E330;
#endif
#if defined(DOTR_DC_FLYCAST_CLOUD_SFX)
                cloudPairStartError = 0;
#endif
#ifndef DOTR_DCO_STOCK_PILOT
                func_001F48F0(0, 0x191, 0, 0, 0);
#endif
                campaignWork.cameraTarget[0] = 0;
                campaignWork.cameraTarget[2] = 0;
                *(s32 *)&campaignWork.cameraTarget[3] = 0;
                func_00233F50(2);
                campaignWork.cameraMode = 2;
                campaignWork.zoomMove = 0;
                campaignWork.zoom = 0x1000;
                campaignWork.cloudState = 0x14;
                campaignWork.cloudCover = 0x1000;
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.eventWindowState = 0;
                campaignWork.eventWindowOpen = 0;
                campaignWork.unk546C = 0;
                campaignWork.eventPictureZoom = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            case 1:                                 /* switch 4 */
                if (campaignWork.cloudState == 0x15) {
#if defined(DOTR_DC_FLYCAST_CLOUD_SFX)
                    if (cloudPairStartError) break;
                    int admitted = dotr_sound_cloud_pair();
                    if (admitted < 0) {
                        cloudPairStartError = 1;
                        puts("dotr: campaign cloud cue start failed");
                    }
                    if (admitted != 1) break;
#else
                    func_00217710(0, 0x22);
                    func_00217710(0, 0x23);
#endif
                    campaignWork.zoomMove = 2;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
                break;
            case 2:                                 /* switch 4 */
                if (campaignWork.zoomMove == 0) {
                    campaignWork.cloudState = 0x1E;
                    campaignWork.cloudCover = 0;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
                break;
            case 3:                                 /* switch 4 */
                if (campaignWork.cloudState == 0x1F) {
                    campaignWork.cloudState = 0x20;
                    campaignWork.cloudCover = 0x1000;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
                break;
            case 4:                                 /* switch 4 */
                if (campaignWork.cloudState == 0x21) {
                    func_00217980(0x19, 1);
                    campaignWork.talkStep = 1;
                    campaignWork.talkPage = 1;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
                break;
            case 5:                                 /* switch 4 */
                if (campaignWork.talkStep == 0xC) {
                    campaignWork.talkStep = 0xD;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
                break;
            case 6:                                 /* switch 4 */
                if (campaignWork.talkStep == 0xE) {
                    campaignWork.cinemaState = 1;
                    campaignWork.cinemaMode = 0;
                    campaignWork.cameraMode = 3;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
                break;
            case 7:                                 /* switch 4 */
                if (campaignWork.cinemaState == 2) {
                    campaignWork.talkStep = 0;
                    campaignWork.talkPage = 0;
                    campaignWork.eventWindowState = 1;
                    campaignWork.eventWindowOpen = 0;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
                break;
            case 8:                                 /* switch 4 */
                if (campaignWork.eventWindowState == 4) {
                    campaignWork.eventWindowState = 0;
                    campaignWork.cinemaState = 1;
                    campaignWork.cinemaMode = 2;
                    campaignWork.cameraMode = 3;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
                break;
            case 9:                                 /* switch 4 */
                if (campaignWork.cinemaState == 2) {
                    campaignWork.talkStep = 0;
                    campaignWork.talkPage = 0;
                    campaignWork.eventWindowState = 0;
                    campaignWork.eventWindowOpen = 0;
                    (*(s16 *)(ctx + 0xC2)) = 0x2739;
                    campaignWork.eventStep = 0;
                    goto end_0021E330;
                }
                break;
            default:                                    /* switch 4 */
                goto dflt_3;
            }
            break;
        case 0x2739:                                /* switch 2 */
            temp_a0 = campaignWork.eventStep;
            switch (temp_a0) {                      /* switch 5; irregular */
            case 0:                                 /* switch 5 */
                func_00233F50(2);
                campaignWork.cameraMode = 3;
                campaignWork.zoomMove = 0;
                campaignWork.zoom = 0;
                campaignWork.cloudState = 0;
                campaignWork.cloudCover = 0;
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventWindowState = 0;
                campaignWork.eventWindowOpen = 0;
                campaignWork.eventPictureZoom = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            case 1:                                 /* switch 5 */
                if (campaignWork.talkStep == 0xC) {
                    campaignWork.talkStep = 0;
                    campaignWork.talkPage = 0;
                    campaignWork.eventWindowState = 0;
                    campaignWork.eventWindowOpen = 0;
                    (*(s16 *)(ctx + 0xC2)) = 0x2742;
                    campaignWork.eventStep = 0;
                    goto end_0021E330;
                }
                break;
            }
            break;
        case 0x2742:                                /* switch 2 */
            temp_v1_3 = campaignWork.eventStep;
            switch (temp_v1_3) {                    /* switch 6; irregular */
            case 0:                                 /* switch 6 */
                func_00233F50(2);
                campaignWork.cameraMode = 3;
                campaignWork.zoomMove = 0;
                campaignWork.zoom = 0;
                campaignWork.cloudState = 0;
                campaignWork.cloudCover = 0;
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventWindowState = 0;
                campaignWork.eventWindowOpen = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            case 1:                                 /* switch 6 */
                if (campaignWork.talkStep == 0xC) {
                    campaignWork.talkStep = 0;
                    campaignWork.talkPage = 0;
                    campaignWork.eventWindowState = 1;
                    campaignWork.eventWindowOpen = 0;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
                break;
            case 2:                                 /* switch 6 */
                if (campaignWork.eventWindowState == 4) {
                    campaignWork.eventWindowState = 0;
                    (*(s16 *)(ctx + 0xC2)) = 0x274C;
                    campaignWork.eventStep = 0;
                    goto end_0021E330;
                }
                break;
            }
            break;
        case 0x274C:                                /* switch 2 */
            temp_v1_4 = campaignWork.eventStep;
            switch (temp_v1_4) {                    /* switch 7; irregular */
            case 0:                                 /* switch 7 */
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 2;
                campaignWork.cameraMode = 3;
                campaignWork.zoomMove = 0;
                campaignWork.zoom = 0;
                campaignWork.cloudState = 0;
                campaignWork.cloudCover = 0;
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.eventWindowState = 0;
                campaignWork.eventWindowOpen = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            case 1:                                 /* switch 7 */
                if (campaignWork.cinemaState == 2) {
                    campaignWork.talkStep = 1;
                    campaignWork.talkPage = 1;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
                break;
            case 2:                                 /* switch 7 */
                if (campaignWork.talkStep == 0xC) {
                    campaignWork.talkStep = 0;
                    campaignWork.talkPage = 0;
                    (*(s16 *)(ctx + 0xC2)) = 0x2756;
                    campaignWork.eventStep = 0;
                    goto end_0021E330;
                }
                break;
            }
            break;
        case 0x2756:                                /* switch 2 */
            temp_v1_5 = campaignWork.eventStep;
            switch (temp_v1_5) {                    /* switch 8; irregular */
            case 0:                                 /* switch 8 */
                func_00233F50(2);
                campaignWork.cameraMode = 3;
                campaignWork.zoomMove = 0;
                campaignWork.zoom = 0;
                campaignWork.cloudState = 0;
                campaignWork.cloudCover = 0;
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventWindowState = 0;
                campaignWork.eventWindowOpen = 0;
                campaignWork.deckShowPhase = 0;
                campaignWork.deckShowDone = 0;
                campaignWork.deckCardSlide[0] = 0;
                campaignWork.deckCardSlide[1] = -0x64;
                campaignWork.deckCardSlide[2] = -0xC8;
                campaignWork.deckShowSound[0] = 0;
                campaignWork.deckShowSound[1] = 0;
                campaignWork.deckShowSound[2] = 0;
                campaignWork.eventWindowChoice = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            case 1:                                 /* switch 8 */
                if (campaignWork.talkStep == 0xC) {
                    campaignWork.talkStep = 0;
                    campaignWork.talkPage = 0;
                    campaignWork.eventWindowState = 1;
                    campaignWork.eventWindowOpen = 0;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
                break;
            case 2:                                 /* switch 8 */
                if (campaignWork.eventWindowState == 4) {
                    campaignWork.eventWindowState = 4;
                    (*(s16 *)(ctx + 0xC2)) = 0x2757;
                    campaignWork.eventStep = 0;
                    goto end_0021E330;
                }
                break;
            }
            break;
    case 0x2757:
        temp_a0_2 = campaignWork.eventStep;
        switch (temp_a0_2) {
        case 0:
            func_00233F50(2);
            campaignWork.cameraMode = 3;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 1;
            campaignWork.talkPage = 1;
            campaignWork.eventWindowState = 4;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                (*(s16 *)(ctx + 0xC2)) = 0x2760;
                campaignWork.eventStep = 0;
                func_00217980(0x1A, 0);
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2760:                                    /* switch 1 */
        temp_v1_6 = campaignWork.eventStep;
        switch (temp_v1_6) {                        /* switch 9; irregular */
        case 0:                                     /* switch 9 */
            func_00233F50(2);
            campaignWork.cameraMode = 3;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 1;
            campaignWork.talkPage = 1;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.unk546D = 0;
            campaignWork.unk546C = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 9 */
            if (campaignWork.talkPage == 3) {
                if ((campaignWork.talkStep == 5) && (campaignWork.unk546C == 0)) {
                    func_00217980(0x1A, 1);
                    campaignWork.unk546C = 1;
                }
            }
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.eventWindowChoice = 1;
                (*(s16 *)(ctx + 0xC2)) = 0x276A;
                campaignWork.eventStep = 0;
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x276A:                                    /* switch 1 */
        temp_a2 = campaignWork.eventStep;
        switch (temp_a2) {                          /* switch 10; irregular */
        case 0:                                     /* switch 10 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 2;
            func_00217980(0x1A, 1);
            campaignWork.cameraMode = 3;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            func_00217980(0x1A, 1);
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 10 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 10 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.eventWindowState = 1;
                campaignWork.eventWindowOpen = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 10 */
            if (campaignWork.eventWindowState == 4) {
                campaignWork.eventWindowState = 0;
                if (campaignWork.eventWindowChoice == 0) {
                    (*(s8 *)(ctx + 0)) = 1;
                    (*(s16 *)(ctx + 0xC2)) = 0x2EE0;
                    (*(s8 *)(ctx + 0xC9)) = 2;
                } else {
                    (*(s8 *)(ctx + 0)) = 0;
                    (*(s16 *)(ctx + 0xC2)) = 0x2AF8;
                    (*(s8 *)(ctx + 0xC9)) = 0;
                }
                campaignWork.eventStep = 0;
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2AF8:                                    /* switch 1 */
        temp_a1 = campaignWork.eventStep;
        switch (temp_a1) {                          /* switch 11; irregular */
        case 0:                                     /* switch 11 */
            func_00233F50(2);
            campaignWork.cameraMode = 3;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 1;
            campaignWork.talkPage = 1;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 11 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0xD;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 11 */
            if (campaignWork.talkStep == 0xE) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cloudState = 0x16;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 11 */
            if (campaignWork.cloudState == 0x17) {
#if defined(DOTR_DREAMCAST_CAMPAIGN_MAP)
                if(!start_map_departure()) goto end_0021E330;
#elif defined(DOTR_DREAMCAST_CAMPAIGN_STARTER)
                /* The standalone tutorial ends on the authored full-black
                 * departure frame, before the interactive map loads. */
                if (dotr_campaign_opening_mode_selected())
                    goto end_0021E330;
#endif
                func_00233F50(3);
                campaignWork.zoomMove = 0;
                campaignWork.zoom = 0;
                campaignWork.cloudState = 0;
                campaignWork.cloudCover = 0;
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.eventWindowState = 0;
                campaignWork.eventWindowOpen = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
#if defined(DOTR_DREAMCAST_CAMPAIGN_MAP)
                load_campaign_map();
#else
                func_001E7F70(3, 2, 0);
#endif
                func_001F93F0(0, 7, 0, NULL);
                func_001F6E80(7, 1.0f);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 11 */
#if defined(DOTR_DREAMCAST_CAMPAIGN_MAP)
            if(!departure_ready()) goto end_0021E330;
#endif
            if (func_001FF300() == 0) {
#if defined(DOTR_DREAMCAST_CAMPAIGN_MAP)
                map_departure=0;
#endif
                campaignWork.cameraMode = 0;
                campaignWork.cameraTarget[0] = D_00298DDC;
                campaignWork.cameraTarget[2] = D_00298DE4;
                campaignWork.eventStep = 0;
                (*(s16 *)(ctx + 0xC2)) = 0x64;
                func_00217980(4, 1);
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2B02:
        break;
    case 0x2B0C:                                    /* switch 1 */
        temp_v1_7 = campaignWork.eventStep;
        switch (temp_v1_7) {                        /* switch 12 */
        case 0:                                     /* switch 12 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 1;
            campaignWork.cameraMode = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = 0;
            campaignWork.eventPictureY = 0;
            campaignWork.eventPictureState = 1;
            campaignWork.eventPictureZoom = 0;
            func_00217980(0x1B, 1);
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 12 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.eventPictureX = (s16) (campaignWork.eventPictureX - 4);
                if (campaignWork.eventPictureX < -0x280) {
                    campaignWork.eventPictureX = -0x280;
                    if (campaignWork.eventPictureState < 3) {
                        campaignWork.eventPictureState = 2;
                        campaignWork.talkSpeaker = 2;
                    }
                }
                if (campaignWork.eventPictureState == 3) {
                    campaignWork.cinemaState = 1;
                    campaignWork.cinemaMode = 2;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
            }
            break;
        case 2:                                     /* switch 12 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 12 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0xD;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 12 */
            if (campaignWork.talkStep == 0xE) {
                func_00217980(4, 0);
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 3;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 5:                                     /* switch 12 */
            if (campaignWork.cinemaState == 2) {
                (*(s16 *)(ctx + 0xC2)) = 0x65;
                campaignWork.eventStep = 0;
                campaignWork.eventPictureState = 0;
                campaignWork.eventPictureX = 0;
                campaignWork.eventPictureY = 0;
                goto end_0021E330;
            }
            break;
        default:                                    /* switch 12 */
            goto dflt_3;
        }
        break;
    case 0x2B70:                                    /* switch 1 */
        temp_v1_8 = campaignWork.eventStep;
        switch (temp_v1_8) {                        /* switch 13; irregular */
        case 0:                                     /* switch 13 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 2;
            campaignWork.cameraMode = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.unk5483 = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            func_00217980(0x1C, 0);
            goto end_0021E330;
        case 1:                                     /* switch 13 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.unk5483 = 1;
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 13 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.unk5483 = 0;
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 3;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 13 */
            if (campaignWork.cinemaState == 2) {
                (*(s16 *)(ctx + 0xC2)) = 0x2B72;
                campaignWork.eventStep = 0;
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2B72:                                    /* switch 1 */
        temp_a2_2 = campaignWork.eventStep;
        switch (temp_a2_2) {                        /* switch 14; irregular */
        case 0:                                     /* switch 14 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 1;
            campaignWork.cameraMode = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.unk53B4 = 0;
            campaignWork.unk53B5 = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = 0;
            campaignWork.eventPictureY = -0x1C0;
            campaignWork.eventPictureState = 1;
            func_00217980(0x1C, 1);
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 14 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.eventPictureY = (s16) (campaignWork.eventPictureY + 4);
                if (campaignWork.eventPictureY > -0x50) {
                    campaignWork.eventPictureY = -0x50;
                    if (campaignWork.eventPictureState < 3) {
                        campaignWork.eventPictureState = 2;
                        campaignWork.talkSpeaker = 2;
                    }
                }
                if (campaignWork.eventPictureState == 3) {
                    campaignWork.cinemaState = 1;
                    campaignWork.cinemaMode = 2;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
            }
            break;
        case 2:                                     /* switch 14 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 14 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 3;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 14 */
            if (campaignWork.cinemaState == 2) {
                (*(s16 *)(ctx + 0xC2)) = 0x2B74;
                campaignWork.eventStep = 0;
                campaignWork.eventPictureState = 0;
                campaignWork.eventPictureX = 0;
                campaignWork.eventPictureY = 0;
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2B74:                                    /* switch 1 */
        temp_a2_3 = campaignWork.eventStep;
        switch (temp_a2_3) {                        /* switch 15; irregular */
        case 0:                                     /* switch 15 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 2;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = 0;
            campaignWork.eventPictureY = 0;
            campaignWork.cameraTarget[0] = D_00298D0C;
            campaignWork.cameraTarget[2] = D_00298D14;
            campaignWork.placeReached[7] = 0;
            campaignWork.unk5483 = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 15 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.unk5483 = 1;
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 15 */
            if (campaignWork.talkStep == 0xC) {
                func_00217980(4, 0);
                campaignWork.unk5483 = 0;
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 15 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.routes[0][12].state = D_00298C32;
                campaignWork.routes[0][13].state = D_00298CD0;
                campaignWork.routes[0][11].state = D_00298D6A;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 15 */
            if (campaignWork.placeReached[7] == 1) {
                (*(s16 *)(ctx + 0xC2)) = 0;
                campaignWork.eventStep = 0;
                campaignWork.unk5374 = 0;
                campaignWork.unk5375 = 0;
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.moveStep = 0;
                campaignWork.unk5372 = 0;
                campaignWork.leaderShow = 0;
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2B84:                                    /* switch 1 */
        temp_v1_9 = campaignWork.eventStep;
        switch (temp_v1_9) {                        /* switch 16 */
        case 0:                                     /* switch 16 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 2;
            campaignWork.cameraMode = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = 0;
            campaignWork.eventPictureY = 0;
            campaignWork.eventPictureZoom = 0;
            campaignWork.unk546C = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 16 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 16 */
            if (campaignWork.talkPage == 4) {
                if (campaignWork.unk546C == 0) {
                    func_00217980(0x1D, 0);
                    campaignWork.unk546C = 1;
                }
            }
            if (campaignWork.talkPage == 6) {
                if (campaignWork.unk546C < 2) {
                    func_00217980(0x1D, 1);
                    campaignWork.unk546C = 2;
                }
            }
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0xD;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 16 */
            if (campaignWork.talkStep == 0xE) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 3;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 16 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 3;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 5:                                     /* switch 16 */
            if (campaignWork.cinemaState == 2) {
                (*(s16 *)(ctx + 0xC2)) = 0x2B86;
                campaignWork.eventStep = 0;
                goto end_0021E330;
            }
            break;
        default:                                    /* switch 16 */
            goto dflt_3;
        }
        break;
    case 0x2B86:                                    /* switch 1 */
        temp_a2_4 = campaignWork.eventStep;
        switch (temp_a2_4) {                        /* switch 17; irregular */
        case 0:                                     /* switch 17 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 1;
            campaignWork.cameraMode = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.unk53B4 = 0;
            campaignWork.unk53B5 = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = 0;
            campaignWork.eventPictureY = 0;
            campaignWork.eventPictureState = 1;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 17 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.eventPictureY = (s16) (campaignWork.eventPictureY - 4);
                if (campaignWork.eventPictureY < -0x1C0) {
                    campaignWork.eventPictureY = -0x1C0;
                    if (campaignWork.eventPictureState < 3) {
                        campaignWork.eventPictureState = 2;
                        campaignWork.talkSpeaker = 2;
                    }
                }
                if (campaignWork.eventPictureState == 3) {
                    campaignWork.cinemaState = 1;
                    campaignWork.cinemaMode = 2;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
            }
            break;
        case 2:                                     /* switch 17 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 17 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 3;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 17 */
            if (campaignWork.cinemaState == 2) {
                (*(s16 *)(ctx + 0xC2)) = 0x2B87;
                campaignWork.eventStep = 0;
                campaignWork.eventPictureState = 0;
                campaignWork.eventPictureX = 0;
                campaignWork.eventPictureY = 0;
                func_00217980(0x1E, 0);
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2B87:                                    /* switch 1 */
        temp_v1_10 = campaignWork.eventStep;
        switch (temp_v1_10) {                       /* switch 18; irregular */
        case 0:                                     /* switch 18 */
            func_00233F50(3);
            campaignWork.cameraMode = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 1;
            campaignWork.talkPage = 1;
            campaignWork.unk53B4 = 0;
            campaignWork.unk53B5 = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = 0;
            campaignWork.eventPictureY = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 18 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                (*(s16 *)(ctx + 0xC2)) = 0x2B88;
                campaignWork.eventStep = 0;
                func_00217980(0x1E, 1);
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2B88:                                    /* switch 1 */
        temp_v1_11 = campaignWork.eventStep;
        switch (temp_v1_11) {                       /* switch 19 */
        case 0:                                     /* switch 19 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 1;
            campaignWork.cameraMode = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.unk53B4 = 0;
            campaignWork.unk53B5 = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = 0;
            campaignWork.eventPictureY = 0;
            campaignWork.eventPictureState = 1;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 19 */
            if (campaignWork.cinemaState == 2) {
                if (campaignWork.eventPictureState < 3) {
                    campaignWork.eventPictureState = 2;
                    campaignWork.talkSpeaker = 2;
                }
                if (campaignWork.eventPictureState == 3) {
                    campaignWork.cinemaState = 1;
                    campaignWork.cinemaMode = 2;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
            }
            break;
        case 2:                                     /* switch 19 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 19 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 1;
                campaignWork.eventPictureState = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 19 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.eventPictureFade = 1;
                campaignWork.eventPictureAlpha = 0x80;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 5:                                     /* switch 19 */
            if (campaignWork.eventPictureFade == 0xA) {
                if (campaignWork.eventPictureState < 3) {
                    campaignWork.eventPictureState = 2;
                    campaignWork.talkSpeaker = 2;
                }
            }
            if (campaignWork.eventPictureState == 3) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 3;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 6:                                     /* switch 19 */
            if (campaignWork.cinemaState == 2) {
                (*(s16 *)(ctx + 0xC2)) = 0x2B8A;
                campaignWork.eventStep = 0;
                campaignWork.eventPictureState = 0;
                campaignWork.eventPictureX = 0;
                campaignWork.eventPictureY = 0;
                campaignWork.eventPictureAlpha = 0x80;
                goto end_0021E330;
            }
            break;
        default:                                    /* switch 19 */
            goto dflt_3;
        }
        break;
    case 0x2B8A:                                    /* switch 1 */
        temp_a2_5 = campaignWork.eventStep;
        switch (temp_a2_5) {                        /* switch 20; irregular */
        case 0:                                     /* switch 20 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 1;
            campaignWork.cameraMode = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.unk53B4 = 0;
            campaignWork.unk53B5 = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = 0;
            campaignWork.eventPictureY = 0;
            campaignWork.eventPictureState = 1;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 20 */
            if (campaignWork.cinemaState == 2) {
                if (campaignWork.eventPictureState < 3) {
                    campaignWork.eventPictureState = 2;
                    campaignWork.talkSpeaker = 2;
                }
                if (campaignWork.eventPictureState == 3) {
                    campaignWork.cinemaState = 1;
                    campaignWork.cinemaMode = 2;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
            }
            break;
        case 2:                                     /* switch 20 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 20 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 3;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 20 */
            if (campaignWork.cinemaState == 2) {
                (*(s16 *)(ctx + 0xC2)) = 0x2B8B;
                campaignWork.eventStep = 0;
                campaignWork.eventPictureState = 0;
                campaignWork.eventPictureX = 0;
                campaignWork.eventPictureY = 0;
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2B8B:                                    /* switch 1 */
        temp_a0_2 = campaignWork.eventStep;
        switch (temp_a0_2) {                        /* switch 21; irregular */
        case 0:                                     /* switch 21 */
            func_00233F50(3);
            campaignWork.cameraMode = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 1;
            campaignWork.talkPage = 1;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = 0;
            campaignWork.eventPictureY = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 21 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                (*(s16 *)(ctx + 0xC2)) = 0x2B8C;
                campaignWork.eventStep = 0;
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2B8C:                                    /* switch 1 */
        temp_a2_6 = campaignWork.eventStep;
        switch (temp_a2_6) {                        /* switch 22; irregular */
        case 0:                                     /* switch 22 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 2;
            campaignWork.cameraMode = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = 0;
            campaignWork.eventPictureY = 0;
            campaignWork.unk5483 = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 22 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 22 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0xD;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 22 */
            if (campaignWork.talkStep == 0xE) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                (*(s16 *)(ctx + 0xC2)) = (s16) ((*(s16 *)(ctx + 0xC2)) + 1);
                campaignWork.eventStep = 0;
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 22 */
            if (campaignWork.cinemaState == 2) {
                (*(s16 *)(ctx + 0xC2)) = 0x6C;
                campaignWork.eventStep = 0;
                campaignWork.eventPictureState = 0;
                campaignWork.eventPictureX = 0;
                campaignWork.eventPictureY = 0;
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2B8D:                                    /* switch 1 */
        temp_v1_12 = campaignWork.eventStep;
        switch (temp_v1_12) {                       /* switch 23; irregular */
        case 0:                                     /* switch 23 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 2;
            campaignWork.cameraMode = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 1;
            campaignWork.talkPage = 1;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = 0;
            campaignWork.eventPictureY = 0;
            campaignWork.unk5483 = 1;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 23 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.unk5483 = 0;
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                func_00217980(4, 0);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 23 */
            if (campaignWork.cinemaState == 2) {
                (*(s16 *)(ctx + 0xC2)) = 0x6C;
                campaignWork.eventStep = 0;
                campaignWork.eventPictureState = 0;
                campaignWork.eventPictureX = 0;
                campaignWork.eventPictureY = 0;
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2B98:                                    /* switch 1 */
        temp_v1_13 = campaignWork.eventStep;
        switch (temp_v1_13) {                       /* switch 24 */
        case 0:                                     /* switch 24 */
            func_00217980(0x1F, 0);
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 3;
            campaignWork.cameraMode = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = 0;
            campaignWork.eventPictureY = 0;
            campaignWork.unk546C = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 24 */
            if (campaignWork.cinemaState == 2) {
                select_campaign_field(0);
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 24 */
            if (func_001FF300() == 0) {
                campaignWork.cameraMode = 3;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 2;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 24 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 24 */
            if (campaignWork.talkPage == 3) {
                if (campaignWork.unk546C == 0) {
                    func_00217980(0x1F, 1);
                    campaignWork.unk546C = 1;
                }
            }
            if (campaignWork.talkPage == 0xD) {
                if (campaignWork.unk546C < 2) {
                    func_00217980(0x20, 1);
                    campaignWork.unk546C = 2;
                    campaignWork.unk547F = 1;
                    campaignWork.unk5480 = 0;
                }
            }
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0xD;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 5:                                     /* switch 24 */
            if (campaignWork.talkStep == 0xE) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 3;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 6:                                     /* switch 24 */
            if (campaignWork.cinemaState == 2) {
                (*(s16 *)(ctx + 0xC2)) = 0x2B9A;
                campaignWork.eventStep = 0;
                campaignWork.eventPictureState = 0;
                campaignWork.eventPictureX = 0;
                campaignWork.eventPictureY = 0;
                goto end_0021E330;
            }
            break;
        default:                                    /* switch 24 */
            goto dflt_3;
        }
        break;
    case 0x2B9A:                                    /* switch 1 */
        temp_v1_14 = campaignWork.eventStep;
        switch (temp_v1_14) {                       /* switch 25 */
        case 0:                                     /* switch 25 */
            func_001F48F0(0, 0x191, 0, 0, 0);
            campaignWork.cameraTarget[0] = 0;
            campaignWork.cameraTarget[2] = 0;
            *(s32 *)&campaignWork.cameraTarget[3] = 0;
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 2;
            campaignWork.cameraMode = 2;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0x1000;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = 0;
            campaignWork.eventPictureY = 0;
            campaignWork.unk546E = 0;
            campaignWork.unk5470 = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 25 */
            if (campaignWork.cinemaState == 2) {
                func_00217710(0, 0x22);
                func_00217710(0, 0x23);
                campaignWork.zoomMove = 2;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 25 */
            if (campaignWork.zoomMove == 0) {
                campaignWork.cloudState = 0x1E;
                campaignWork.cloudCover = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 25 */
            if (campaignWork.cloudState == 0x1F) {
                campaignWork.cloudState = 0x20;
                campaignWork.cloudCover = 0x1000;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 25 */
            if (campaignWork.cloudState == 0x21) {
                campaignWork.eventPictureZoom = (s8) (campaignWork.eventPictureZoom - 4);
                if (campaignWork.eventPictureZoom < -0x63) {
                    campaignWork.eventPictureZoom = -0x64;
                    campaignWork.unk546E = 1;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
            }
            break;
        case 5:                                     /* switch 25 */
            if ((campaignWork.unk546E == 5) && (campaignWork.unk547F == 4)) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                func_00217980(0x21, 1);
                goto end_0021E330;
            }
            break;
        case 6:                                     /* switch 25 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0xD;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 7:                                     /* switch 25 */
            if (campaignWork.talkStep == 0xE) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 3;
                func_00217980(4, 0);
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 8:                                     /* switch 25 */
            if (campaignWork.cinemaState == 2) {
                select_campaign_field(2);
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 9:                                     /* switch 25 */
            if (func_001FF300() == 0) {
                campaignWork.cameraMode = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                (*(s8 *)(ctx + 0xC9)) = 1;
                campaignWork.cameraTarget[0] = D_00298DDC;
                campaignWork.cameraTarget[2] = D_00298DE4;
                goto end_0021E330;
            }
            break;
        case 10:                                    /* switch 25 */
            if (campaignWork.cinemaState == 2) {
                (*(s8 *)(ctx + 0xC9)) = 1;
                campaignWork.cameraTarget[0] = D_00298DDC;
                campaignWork.cameraTarget[2] = D_00298DE4;
                (*(s16 *)(ctx + 0xC2)) = 0x70;
                campaignWork.eventStep = 0;
                campaignWork.unk5374 = 1;
                campaignWork.unk5375 = 0;
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.moveStep = 0;
                campaignWork.unk5372 = 0;
                campaignWork.leaderShow = 0;
                campaignWork.unk546C = 0;
                goto end_0021E330;
            }
            break;
        default:                                    /* switch 25 */
            goto dflt_3;
        }
        break;
    case 0x2BAC:                                    /* switch 1 */
        temp_v1_15 = campaignWork.eventStep;
        switch (temp_v1_15) {                       /* switch 26 */
        case 0:                                     /* switch 26 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 3;
            campaignWork.cameraMode = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = 0;
            campaignWork.eventPictureY = 0;
            campaignWork.unk546E = 0;
            campaignWork.unk5470 = 0;
            campaignWork.unk547F = 0;
            campaignWork.unk5480 = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 26 */
            if (campaignWork.cinemaState == 2) {
                select_campaign_field(0);
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 26 */
            if (func_001FF300() == 0) {
                campaignWork.cameraMode = 3;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 2;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 26 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 26 */
            if (campaignWork.talkPage == 3) {
                if ((campaignWork.talkStep == 3) && (campaignWork.unk546E == 0) && (campaignWork.eventPictureZoom < -0x63)) {
                    campaignWork.unk546E = 1;
                    campaignWork.unk5470 = 0;
                    campaignWork.unk547F = 1;
                }
            }
            if ((campaignWork.talkStep == 0xC) && (campaignWork.unk546E == 5) && (campaignWork.unk547F == 4)) {
                campaignWork.talkStep = 0xD;
                campaignWork.unk547F = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 5:                                     /* switch 26 */
            if (campaignWork.talkStep == 0xE) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 3;
                campaignWork.unk546E = 0;
                campaignWork.unk5470 = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 6:                                     /* switch 26 */
            if (campaignWork.cinemaState == 2) {
                (*(s16 *)(ctx + 0xC2)) = 0x2BAE;
                campaignWork.eventStep = 0;
                goto end_0021E330;
            }
            break;
        default:                                    /* switch 26 */
            goto dflt_3;
        }
        break;
    case 0x2BAE:                                    /* switch 1 */
        temp_v1_16 = campaignWork.eventStep;
        switch (temp_v1_16) {                       /* switch 27 */
        case 0:                                     /* switch 27 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 1;
            campaignWork.cameraMode = 3;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.unk53B4 = 0;
            campaignWork.unk53B5 = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = 0;
            campaignWork.eventPictureY = -0x180;
            campaignWork.eventPictureState = 1;
            func_00217980(0x22, 1);
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 27 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.eventPictureX = (s16) (campaignWork.eventPictureX - 2);
                if (campaignWork.eventPictureX < -0xC0) {
                    campaignWork.eventPictureX = -0xC0;
                    if (campaignWork.eventPictureState < 3) {
                        campaignWork.eventPictureState = 2;
                        campaignWork.talkSpeaker = 2;
                    }
                }
                temp_a1_2 = campaignWork.eventPictureX;
                campaignWork.eventPictureY = (-temp_a1_2 * 0x180) / 384 - 0x180;
                if (campaignWork.eventPictureState == 3) {
                    campaignWork.cinemaState = 1;
                    campaignWork.cinemaMode = 2;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
            }
            break;
        case 2:                                     /* switch 27 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 27 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 1;
                campaignWork.eventPictureState = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 27 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.eventPictureX = (s16) (campaignWork.eventPictureX - 2);
                if (campaignWork.eventPictureX < -0x180) {
                    campaignWork.eventPictureX = -0x180;
                    if (campaignWork.eventPictureState < 3) {
                        campaignWork.eventPictureState = 2;
                        campaignWork.talkSpeaker = 2;
                    }
                }
                temp_a1_3 = campaignWork.eventPictureX;
                campaignWork.eventPictureY = (-temp_a1_3 * 0x180) / 384 - 0x180;
                if (campaignWork.eventPictureState == 3) {
                    campaignWork.cinemaState = 1;
                    campaignWork.cinemaMode = 3;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
            }
            break;
        case 5:                                     /* switch 27 */
            if (campaignWork.cinemaState == 2) {
                (*(s16 *)(ctx + 0xC2)) = 0x2BB0;
                campaignWork.eventStep = 0;
                goto end_0021E330;
            }
            break;
        default:                                    /* switch 27 */
            goto dflt_3;
        }
        break;
    case 0x2BB0:                                    /* switch 1 */
        temp_v1_17 = campaignWork.eventStep;
        switch (temp_v1_17) {                       /* switch 28; irregular */
        case 0:                                     /* switch 28 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 2;
            campaignWork.cameraMode = 1;
            campaignWork.cameraTarget[0] = 0;
            campaignWork.cameraTarget[2] = 0;
            *(s32 *)&campaignWork.cameraTarget[3] = 0;
            campaignWork.zoomMove = 1;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.unk53B4 = 0;
            campaignWork.unk53B5 = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = 0;
            campaignWork.eventPictureY = 0;
            campaignWork.unk5447 = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto block_534;
        case 1:                                     /* switch 28 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            }
            goto block_534;
        case 2:                                     /* switch 28 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 3;
                (*(s16 *)(ctx + 0x3C)) = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            }
            goto block_534;
        case 3:                                     /* switch 28 */
            if (campaignWork.cinemaState == 2) {
                if (campaignWork.helpOpen == 0) {
                    (*(s8 *)(ctx + 1)) = 1;
                    if ((*(s8 *)(ctx + 1)) != 0) {
                        if ((*(s8 *)(ctx + 2)) != 0) {
                            func_00217230(0, 1);
                        }
                    }
                    func_001AAFA0(2);
                    campaignWork.helpOpen = 1;
                }
                if (0 > func_001AB1D0()) {
                    campaignWork.helpOpen = 0;
                    func_001A8360(2, 1, 0);
                    campaignMoveDone = 1;
                    func_001A8320(0xA, 1);
                    func_001A8920();
                    goto block_534;
                }
            } else {
                goto block_534;
            }
            break;
        default:                                    /* switch 28 */
block_534:
            if (campaignWork.zoom > 0xBB8) {
                campaignWork.cloudState = 4;
            }
            if ((campaignWork.zoom > 0x7D0) && (campaignWork.unk5447 == 0)) {
                func_001F48F0(0, 0x192, 0, 0, 0);
                campaignWork.unk5447 = 1;
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2EE0:                                    /* switch 1 */
        temp_v1_18 = campaignWork.eventStep;
        switch (temp_v1_18) {                       /* switch 29; irregular */
        case 0:                                     /* switch 29 */
            func_00233F50(2);
            campaignWork.cameraMode = 3;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 1;
            campaignWork.talkPage = 1;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.unk546E = 0;
            campaignWork.unk5470 = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 29 */
            if (campaignWork.talkPage == 4) {
                if ((campaignWork.talkStep == 3) && (campaignWork.unk546E == 0)) {
                    campaignWork.unk546E = 1;
                    campaignWork.unk5470 = 0;
                }
            }
            if ((campaignWork.talkStep == 0xC) && (campaignWork.unk546E == 5)) {
                campaignWork.talkStep = 0xD;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 29 */
            if (campaignWork.talkStep == 0xE) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cloudState = 0x16;
                campaignWork.unk546E = 0;
                campaignWork.unk5470 = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 29 */
            if (campaignWork.cloudState == 0x17) {
#if defined(DOTR_DREAMCAST_CAMPAIGN_MAP)
                if(!start_map_departure()) goto end_0021E330;
#elif defined(DOTR_DREAMCAST_CAMPAIGN_STARTER)
                if (dotr_campaign_opening_mode_selected())
                    goto end_0021E330;
#endif
                func_00233F50(3);
                campaignWork.zoomMove = 0;
                campaignWork.zoom = 0;
                campaignWork.cloudState = 0;
                campaignWork.cloudCover = 0;
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.eventWindowState = 0;
                campaignWork.eventWindowOpen = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
#if defined(DOTR_DREAMCAST_CAMPAIGN_MAP)
                load_campaign_map();
#else
                func_001E7F70(3, 2, 0);
#endif
                func_001F93F0(0, 7, 0, NULL);
                func_001F6E80(7, 1.0f);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 29 */
#if defined(DOTR_DREAMCAST_CAMPAIGN_MAP)
            if(!departure_ready()) goto end_0021E330;
#endif
            if (func_001FF300() == 0) {
#if defined(DOTR_DREAMCAST_CAMPAIGN_MAP)
                map_departure=0;
#endif
                campaignWork.cameraMode = 0;
                campaignWork.cameraTarget[0] = D_00298DDC;
                campaignWork.cameraTarget[2] = D_00298DE4;
                campaignWork.eventStep = 0;
                (*(s16 *)(ctx + 0xC2)) = 0x64;
                func_00217980(4, 1);
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2F08:                                    /* switch 1 */
        temp_v1_19 = campaignWork.eventStep;
        switch (temp_v1_19) {                       /* switch 30; irregular */
        case 0:                                     /* switch 30 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 2;
            campaignWork.cameraMode = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            func_00217980(0x23, 1);
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 30 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 30 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.eventStep = 0;
                (*(s16 *)(ctx + 0xC2)) = 0x68;
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2F09:                                    /* switch 1 */
        temp_a1_4 = campaignWork.eventStep;
        switch (temp_a1_4) {                        /* switch 31; irregular */
        case 0:                                     /* switch 31 */
            func_00233F50(2);
            campaignWork.cameraMode = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 1;
            campaignWork.talkPage = 1;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 31 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0xD;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 31 */
            if (campaignWork.talkStep == 0xE) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.placeReached[16] = 2;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 31 */
            if ((campaignWork.placeReached[16] == 0) && (func_0022C3C0(1) != 0)) {
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 31 */
            if (campaignWork.cinemaState == 2) {
                (*(s16 *)(ctx + 0xC2)) = 0;
                campaignWork.eventStep = 0;
                campaignWork.unk5374 = 0;
                campaignWork.unk5375 = 0;
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.moveStep = 0;
                campaignWork.unk5372 = 0;
                campaignWork.leaderShow = 0;
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2F62:                                    /* switch 1 */
        temp_v1_20 = campaignWork.eventStep;
        switch (temp_v1_20) {                       /* switch 32 */
        case 0:                                     /* switch 32 */
            func_00233F50(3);
            campaignWork.cameraMode = 3;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            func_00217980(0x24, 1);
            select_campaign_field(0);
            campaignWork.unk547F = 0;
            campaignWork.unk5480 = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 32 */
            if (func_001FF300() == 0) {
                campaignWork.cameraMode = 3;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 2;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 32 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 32 */
            if (campaignWork.talkPage == 2) {
                if (campaignWork.talkStep == 3) {
                    campaignWork.unk547F = 1;
                }
            }
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0xD;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 32 */
            if (campaignWork.talkStep == 0xE) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 3;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 5:                                     /* switch 32 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.eventStep = 0;
                (*(s16 *)(ctx + 0xC2)) = 0x2F64;
                goto end_0021E330;
            }
            break;
        default:                                    /* switch 32 */
            goto dflt_3;
        }
        break;
    case 0x2F64:                                    /* switch 1 */
        temp_v1_21 = campaignWork.eventStep;
        switch (temp_v1_21) {                       /* switch 33 */
        case 0:                                     /* switch 33 */
            func_001F48F0(0, 0x191, 0, 0, 0);
            campaignWork.cameraTarget[0] = 0;
            campaignWork.cameraTarget[2] = 0;
            *(s32 *)&campaignWork.cameraTarget[3] = 0;
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 2;
            campaignWork.cameraMode = 2;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0x1000;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.unk546E = 0;
            campaignWork.unk5470 = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 33 */
            if (campaignWork.cinemaState == 2) {
                func_00217710(0, 0x22);
                func_00217710(0, 0x23);
                campaignWork.zoomMove = 2;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 33 */
            if (campaignWork.zoomMove == 0) {
                campaignWork.cloudState = 0x1E;
                campaignWork.cloudCover = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 33 */
            if (campaignWork.cloudState == 0x1F) {
                campaignWork.cloudState = 0x20;
                campaignWork.cloudCover = 0x1000;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 33 */
            if (campaignWork.cloudState == 0x21) {
                campaignWork.eventPictureZoom = (s8) (campaignWork.eventPictureZoom - 4);
                if (campaignWork.eventPictureZoom < -0x63) {
                    campaignWork.eventPictureZoom = -0x64;
                    campaignWork.unk546E = 1;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
            }
            break;
        case 5:                                     /* switch 33 */
            if ((campaignWork.unk546E == 5) && (campaignWork.unk547F == 4)) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                func_00217980(0x21, 1);
                goto end_0021E330;
            }
            break;
        case 6:                                     /* switch 33 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0xD;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 7:                                     /* switch 33 */
            if (campaignWork.talkStep == 0xE) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 3;
                func_00217980(4, 0);
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 8:                                     /* switch 33 */
            if (campaignWork.cinemaState == 2) {
                select_campaign_field(2);
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 9:                                     /* switch 33 */
            if (func_001FF300() == 0) {
                campaignWork.cameraMode = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 0;
                campaignWork.cameraTarget[0] = D_00298DDC;
                campaignWork.cameraTarget[2] = D_00298DE4;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 10:                                    /* switch 33 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.eventStep = 0;
                (*(s16 *)(ctx + 0xC2)) = 0;
                campaignWork.unk5374 = 0;
                campaignWork.unk5375 = 0;
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.moveStep = 0;
                campaignWork.unk5372 = 0;
                campaignWork.leaderShow = 0;
                campaignWork.unk546C = 0;
                goto end_0021E330;
            }
            break;
        default:                                    /* switch 33 */
            goto dflt_3;
        }
        break;
    case 0x2F76:                                    /* switch 1 */
        temp_a2_7 = campaignWork.eventStep;
        switch (temp_a2_7) {                        /* switch 34; irregular */
        case 0:                                     /* switch 34 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 3;
            campaignWork.cameraMode = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.unk546E = 0;
            campaignWork.unk5470 = 0;
            campaignWork.unk547F = 0;
            campaignWork.unk5480 = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 34 */
            if (campaignWork.cinemaState == 2) {
                select_campaign_field(0);
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 34 */
            if (func_001FF300() == 0) {
                campaignWork.cameraMode = 3;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 2;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 34 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 34 */
            if (campaignWork.talkPage == 2) {
                if ((campaignWork.unk546E == 0) && (campaignWork.eventPictureZoom < -0x63)) {
                    campaignWork.unk546E = 1;
                    campaignWork.unk5470 = 0;
                    campaignWork.unk547F = 1;
                }
            }
            if ((campaignWork.talkStep == 0xC) && (campaignWork.unk546E == 5) && (campaignWork.unk547F == 4)) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.eventStep = 0;
                (*(s16 *)(ctx + 0xC2)) = 0x2F78;
                campaignWork.unk546E = 0;
                campaignWork.unk5470 = 0;
                campaignWork.unk547F = 0;
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2F78:                                    /* switch 1 */
        temp_a2_8 = campaignWork.eventStep;
        switch (temp_a2_8) {                        /* switch 35; irregular */
        case 0:                                     /* switch 35 */
            func_00233F50(2);
            campaignWork.cameraMode = 3;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 1;
            campaignWork.talkPage = 1;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            func_00217980(0x25, 1);
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 35 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0xD;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 2:                                     /* switch 35 */
            if (campaignWork.talkStep == 0xE) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 3;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 35 */
            if (campaignWork.cinemaState == 2) {
                (*(s16 *)(ctx + 0xC2)) = 0x2F7A;
                campaignWork.eventStep = 0;
                goto end_0021E330;
            }
            break;
        }
        break;
    case 0x2F7A:                                    /* switch 1 */
        temp_v1_22 = campaignWork.eventStep;
        switch (temp_v1_22) {                       /* switch 36 */
        case 0:                                     /* switch 36 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 1;
            campaignWork.cameraMode = 1;
            campaignWork.cameraTarget[0] = 0;
            campaignWork.cameraTarget[2] = 0;
            *(s32 *)&campaignWork.cameraTarget[3] = 0;
            campaignWork.zoomMove = 0;
            campaignWork.zoom = 0;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.eventPictureState = 0;
            campaignWork.eventPictureX = -0x180;
            campaignWork.eventPictureY = 0;
            campaignWork.eventPictureState = 1;
            campaignWork.eventPictureFade = 0;
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto end_0021E330;
        case 1:                                     /* switch 36 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.eventPictureX = (s16) (campaignWork.eventPictureX + 2);
                if (0 < campaignWork.eventPictureX) {
                    campaignWork.eventPictureX = 0;
                    if (campaignWork.eventPictureState < 3) {
                        campaignWork.eventPictureState = 2;
                        campaignWork.talkSpeaker = 2;
                    }
                }
                temp_a2_9 = campaignWork.eventPictureX;
                campaignWork.eventPictureY = (-temp_a2_9 * 0x19C) / 384 - 0x19C;
                if (campaignWork.eventPictureState == 3) {
                    campaignWork.cinemaState = 1;
                    campaignWork.cinemaMode = 2;
                    campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                    goto end_0021E330;
                }
            }
            break;
        case 2:                                     /* switch 36 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 3:                                     /* switch 36 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0xD;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 4:                                     /* switch 36 */
            if (campaignWork.talkStep == 0xE) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.eventPictureFade = 1;
                campaignWork.eventPictureAlpha = 0x80;
                campaignWork.zoomMove = 1;
                campaignWork.zoom = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
                goto end_0021E330;
            }
            break;
        case 5:                                     /* switch 36 */
            if (campaignWork.eventPictureFade == 0xA) {
                (*(s16 *)(ctx + 0xC2)) = 0x2F7C;
                campaignWork.eventStep = 0;
                goto end_0021E330;
            }
            break;
        default:                                    /* switch 36 */
            goto dflt_3;
        }
        break;
    case 0x2F7C:                                    /* switch 1 */
        temp_v1_23 = campaignWork.eventStep;
        switch (temp_v1_23) {                       /* switch 37; irregular */
        case 0:                                     /* switch 37 */
            campaignWork.cinemaState = 1;
            campaignWork.cinemaMode = 2;
            campaignWork.cameraMode = 1;
            campaignWork.cameraTarget[0] = 0;
            campaignWork.cameraTarget[2] = 0;
            *(s32 *)&campaignWork.cameraTarget[3] = 0;
            campaignWork.zoomMove = 1;
            campaignWork.cloudState = 0;
            campaignWork.cloudCover = 0;
            campaignWork.talkStep = 0;
            campaignWork.talkPage = 0;
            campaignWork.unk53B4 = 0;
            campaignWork.unk53B5 = 0;
            campaignWork.eventWindowState = 0;
            campaignWork.eventWindowOpen = 0;
            campaignWork.unk5447 = 0;
            func_00217980(0x26, 1);
            campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            goto block_727;
        case 1:                                     /* switch 37 */
            if (campaignWork.cinemaState == 2) {
                campaignWork.talkStep = 1;
                campaignWork.talkPage = 1;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            }
            goto block_727;
        case 2:                                     /* switch 37 */
            if (campaignWork.talkStep == 0xC) {
                campaignWork.talkStep = 0;
                campaignWork.talkPage = 0;
                campaignWork.cinemaState = 1;
                campaignWork.cinemaMode = 3;
                (*(s16 *)(ctx + 0x3C)) = 0;
                campaignWork.eventStep = (s16) (campaignWork.eventStep + 1);
            }
            goto block_727;
        case 3:                                     /* switch 37 */
            if (campaignWork.cinemaState == 2) {
                if (campaignWork.helpOpen == 0) {
                    (*(s8 *)(ctx + 2)) = 1;
                    if ((*(s8 *)(ctx + 1)) != 0) {
                        if ((*(s8 *)(ctx + 2)) != 0) {
                            func_00217230(0, 1);
                        }
                    }
                    func_001AAFA0(2);
                    campaignWork.helpOpen = 1;
                }
                if (0 > func_001AB1D0()) {
                    campaignWork.helpOpen = 0;
                    func_001A8360(3, 1, 0);
                    campaignMoveDone = 1;
                    func_001A8320(0xA, 1);
                    func_001A8920();
                    (*(s16 *)(ctx + 0xC2)) = 0;
                    goto block_727;
                }
            } else {
                goto block_727;
            }
            break;
        default:                                    /* switch 37 */
block_727:
            if (campaignWork.zoom > 0xBB8) {
                campaignWork.cloudState = 4;
            }
            if ((campaignWork.zoom > 0x7D0) && (campaignWork.unk5447 == 0)) {
                func_001F48F0(0, 0x192, 0, 0, 0);
                campaignWork.unk5447 = 1;
                goto end_0021E330;
            }
            break;
        }
        break;
    default:
        campaignWork.cameraMode = 0;
        break;
    }
end_0021E330:;
}

typedef struct {
    dotr_quadword value;
} Scale_002232F0;

extern Scale_002232F0 D_0029A7D0;

typedef struct {
    s32 x, y, w, h;
} Rect_002232F0;

typedef struct {
    s32 pad;
    Rect_002232F0 rect;
} Texture_002232F0;

typedef struct {
    u8 r, g, b, a;
} Color_002232F0;

typedef struct {
    s16 x, y;
    u8 pad04[12];
    u8 r, g, b, a;
    u8 pad14[3], alpha1;
    u8 pad18[3], alpha2;
    u8 pad1C[3], alpha3;
    u8 pad20[6];
} Sprite_00223600;
typedef struct { s32 value[4]; } UV_00223600;
typedef struct { s16 rgb[10][3]; } Palette_00223600;
typedef struct { Sprite_00223600 item[6]; } SixSprites_00223600;
typedef struct { Sprite_00223600 item[3]; } ThreeSprites_00223600;
typedef struct { s16 u, v, w, h, page; } Image_00223600;
typedef struct { s32 x, y, w, h; } Rect_00223600;
typedef struct { s32 flags; Rect_00223600 rect; } Texture_00223600;

extern UV_00223600 D_0029A7E0;
extern Palette_00223600 D_0029A7F0;
extern Image_00223600 D_0029A830;
extern SixSprites_00223600 D_0029A840;
extern Sprite_00223600 D_0029A930;
extern ThreeSprites_00223600 D_0029A960;
extern Sprite_00223600 D_0029A9E0;
extern s16 Name_Screen_data[][3];
extern s8 D_0030F0B0[];
#pragma conditional_move off
#pragma opt_dead_assignments off

static void campaign_simple_window_tick(CampaignWork *state) {
    if (state->eventWindowState == 1) {
        state->eventWindowOpen += 6 * dotr_campaign_visual_ticks;
        if (state->eventWindowOpen >= 100) {
            state->eventWindowOpen = 100;
            state->eventWindowState = 2;
        }
    }
    if (state->eventWindowState == 3) {
        state->eventWindowOpen -= 6 * dotr_campaign_visual_ticks;
        if (state->eventWindowOpen < 0) {
            state->eventWindowOpen = 0;
            state->eventWindowState = 4;
        }
    }
}

static u8 campaign_name_blink_tick(CampaignWork *state) {
    const int blink = state->nameBlink;
    const unsigned next = (u8)(blink + 16);
    state->nameBlink = next < 128 ? (int)next : (int)next - 256;
    return blink < 0 ? -blink : blink;
}

static bool campaign_name_letter_valid(dotr_name_letter_t letter) {
    return letter.table < DOTR_NAME_TABLES && letter.column < DOTR_NAME_COLUMNS &&
           letter.row < DOTR_NAME_ROWS;
}

int dotr_campaign_name_capture(dotr_campaign_name_frame_t *out) {
    extern s16 CutSceneNumber;
    if (!out)
        return -EINVAL;
    CampaignWork *state = &campaignWork;
    if (CutSceneNumber != 0x2738 || state->eventWindowState == 0) {
        *out = (dotr_campaign_name_frame_t){0};
        return 0;
    }

    dotr_campaign_name_frame_t frame = {
        .flying = {state->nameTable, state->namePickedColumn, state->namePickedRow},
        .length = state->nameLength, .flight = state->nameTypingT,
        .column = state->nameColumn, .row = state->nameRow, .table = state->nameTable,
        .background_open = state->eventWindowOpen,
        .table_slide = state->nameTableSlide, .visible = true,
        .turning = state->nameTableTurn != 0, .typing = state->nameTyping == 1,
    };
    if (state->eventWindowState < 0 || state->eventWindowState > 4 ||
        frame.length > DOTR_NAME_LIMIT || frame.background_open > 100 ||
        !campaign_name_letter_valid((dotr_name_letter_t){frame.table, frame.column, frame.row}) ||
        (frame.turning && (frame.table_slide < -100 || frame.table_slide > 100)) ||
        (frame.typing && (!campaign_name_letter_valid(frame.flying) ||
                          frame.flight > 100 || frame.length == DOTR_NAME_LIMIT)))
        return -EBADMSG;

    /* The source draws all twelve slots, including the authored blanks. */
    for (unsigned i = 0; i < DOTR_NAME_LIMIT; ++i) {
        const dotr_name_letter_t letter = {
            state->nameLetterTable[i], state->nameLetterColumn[i], state->nameLetterRow[i],
        };
        if (!campaign_name_letter_valid(letter))
            return -EBADMSG;
        frame.letters[i] = letter;
    }
    campaign_simple_window_tick(state);
    frame.content_open = state->eventWindowOpen;
    frame.blink_alpha = campaign_name_blink_tick(state);
    *out = frame;
    return 0;
}

typedef struct {
    uint8_t window_slot, pad;
    uint16_t u0, v0, u1, v1;
} name_title_glyph_t;

typedef struct {
    int16_t uv[8];
    uint16_t texture, pad;
} name_atlas_quad_t;

static int emit_name_box(const dotr_campaign_ui_sink_t *sink, unsigned kind, int x, int y,
                         int width, int height, unsigned style, unsigned alpha) {
    const dotr_campaign_window_rect_t rect = {0, 0, width, height, kind};
    return dotr_campaign_window_emit(sink, &rect, style, x, y, alpha);
}

static int emit_name_title(const dotr_campaign_ui_sink_t *sink, int x) {
    extern name_title_glyph_t windowFontGlyphs[];
    extern u8 windowFontSizes[];
    for (unsigned i = 0; i < 10; ++i) {
        const unsigned c = (u8)D_0030F0B0[i];
        if (c == ' ') {
            x += windowFontSizes[4] / 2;
            continue;
        }
        if (c < 'A' || c > 'Z')
            return -EBADMSG;
        const name_title_glyph_t *glyph = &windowFontGlyphs[74 + c - 'A'];
        if (glyph->window_slot != 6 && glyph->window_slot != 7)
            return -EBADMSG;
        const int width = glyph->u1 - glyph->u0, height = glyph->v1 - glyph->v0;
        dotr_campaign_ui_quad_t quad = {.depth = 0xfffff8, .texture = 7 - glyph->window_slot};
        for (unsigned j = 0; j < 4; ++j) {
            quad.corners[j] = (dotr_campaign_ui_corner_t){
                .x = x + (j & 1 ? width : 0), .y = 35 + (j & 2 ? height : 0),
                .u = (j & 1 ? glyph->u1 : glyph->u0) * 16 + 8,
                .v = (j & 2 ? glyph->v1 : glyph->v0) * 16 + 8,
                .r = 128, .g = 128, .b = 128, .a = 128,
            };
        }
        const int result = sink->emit(sink->user, &quad);
        if (result < 0)
            return result;
        x += width;
    }
    return 0;
}

static int emit_name_art(const dotr_campaign_ui_sink_t *sink, const Sprite_00223600 *sprite,
                         int x, int y, bool sprite_rect, int alpha) {
    extern name_atlas_quad_t name_atlas[] CAMP_DATA(campaignSprites);
    int16_t xy[8];
    uint8_t colors[16];
    uint16_t key;
    __builtin_memcpy(xy, sprite, sizeof(xy));
    __builtin_memcpy(colors, &sprite->r, sizeof(colors));
    __builtin_memcpy(&key, sprite->pad20 + 4, sizeof(key));
    dotr_campaign_ui_quad_t quad = {.depth = 0xfffff8, .texture = DOTR_CAMPAIGN_UI_SOLID};
    if (alpha < 0) {
        if (key >= 256 || name_atlas[key].texture > 1)
            return -EBADMSG;
        quad.texture = name_atlas[key].texture;
    }
    const name_atlas_quad_t *atlas = alpha < 0 ? &name_atlas[key] : NULL;
    for (unsigned i = 0; i < 4; ++i) {
        const unsigned ix = 2 * (i & 1), iy = i & 2;
        dotr_campaign_ui_corner_t c = {
            .x = x + xy[sprite_rect ? ix : i * 2],
            .y = y + xy[(sprite_rect ? iy : i * 2) + 1],
            .r = colors[0], .g = colors[1], .b = colors[2], .a = colors[3],
        };
        if (alpha >= 0) {
            c.r = colors[4 * i];
            c.g = colors[4 * i + 1];
            c.b = colors[4 * i + 2];
            c.a = alpha;
        } else {
            c.u = (sprite_rect ? atlas->uv[0] + (i & 1 ? atlas->uv[2] : 0) : atlas->uv[i * 2]) * 16 + 8;
            c.v = (sprite_rect ? atlas->uv[1] + (i & 2 ? atlas->uv[3] : 0) : atlas->uv[i * 2 + 1]) * 16 + 8;
        }
        quad.corners[i] = c;
    }
    return sink->emit(sink->user, &quad);
}

int dotr_campaign_name_emit_chrome(const dotr_campaign_ui_sink_t *sink,
                                   const dotr_campaign_name_frame_t *frame,
                                   dotr_name_chrome_t phase) {
    if (!sink || !sink->emit || !frame || frame->content_open > 100 || frame->background_open > 100)
        return -EINVAL;
    if (!frame->visible)
        return 0;
    const int left = 640 - frame->content_open * 640 / 100;
    int status;
    switch (phase) {
    case DOTR_NAME_CHROME_TITLE:
        status = emit_name_box(sink, 2, -64, 16, 768, frame->background_open * 404 / 100 + 16, 2, 64);
        if (status < 0)
            return status;
        status = emit_name_box(sink, 2, left + 28, 28, 236, 32, 5, 128);
        return status < 0 ? status : emit_name_title(sink, left + 71);
    case DOTR_NAME_CHROME_ENTRY: {
        const int x = 176 - left;
        status = emit_name_box(sink, 0, x, 88, 288, 40, 2, 64);
        if (status < 0)
            return status;
        const int xs[] = {x + 96, x - 12, x + 288};
        for (unsigned i = 0; i < 3; ++i) {
            status = emit_name_art(sink, &D_0029A960.item[i], xs[i], i ? 92 : 74, false, -1);
            if (status < 0)
                return status;
        }
        if (frame->length < DOTR_NAME_LIMIT)
            return emit_name_art(sink, &D_0029A9E0, 185 - left + frame->length * 22,
                                 94, false, frame->blink_alpha);
        return 0;
    }
    case DOTR_NAME_CHROME_LEGEND:
        return emit_name_box(sink, 9, left + 48, 383, 540, 34, 3, 64);
    case DOTR_NAME_CHROME_SELECTION:
        return emit_name_box(sink, 10, left + 76 + frame->column * 32,
                             144 + frame->row * 36, 36, 36, 3, 0);
    }
    return -EINVAL;
}

typedef struct Tables_00224A40 {
    s32 pad[8];
    s32 normal[3];
    s32 type0[3];
    s32 type1[3];
} Tables_00224A40;
#pragma opt_dead_assignments reset
#pragma conditional_move reset

/* Picks the texts of the campaign event window for the current place and opponent. (original: Taku_Camp_Ivent_Name_Set) */
void Taku_Camp_Event_Name_Set(void) {
    extern u16 campaignDeckChoiceSets[];

    extern Tables_00224A40 D_002D19D0;
    extern s32 playerNameOffset;
    extern u16 StringBlob[];
    CampaignWork *state;
    s16 i;
    s16 group;
    s16 slot;
    u16 *dest;
    s32 offset;
    u8 *out;
    u8 *sum_ptr;
    s32 sum;
    s16 sum_index;
    u16 code_index;
    s32 shift;
    u8 *code_ptr;

    state = &campaignWork;
    sum_ptr = (u8 *)&campaignState;
    i = 0;
    offset = 0;
    out = sum_ptr;
    while (i < 12) {
        group = state->nameLetterColumn[i] / 5;
        slot = (s16)(state->nameLetterColumn[i] % 5) + state->nameLetterRow[i] * 6;
        if (i == 0) {
            dest = (u16 *)((u8 *)&StringBlob[playerNameOffset] + offset);
            switch (state->nameLetterTable[i]) {
            case 0:
                *dest = *(u16 *)((u8 *)StringBlob + D_002D19D0.type0[group] * 2 + slot * 2) & 0x1FFF;
                break;
            case 1:
                *dest = *(u16 *)((u8 *)StringBlob + D_002D19D0.type1[group] * 2 + slot * 2) & 0x1FFF;
                break;
            default:
                *dest = *(u16 *)((u8 *)StringBlob + D_002D19D0.normal[group] * 2 + slot * 2) & 0x3FFF;
                break;
            }
        }
        dest = (u16 *)((u8 *)&StringBlob[playerNameOffset] + offset + 4);
        switch (state->nameLetterTable[i]) {
        case 0:
            *dest = *(u16 *)((u8 *)StringBlob + D_002D19D0.type0[group] * 2 + slot * 2) & 0x1FFF;
            break;
        case 1:
            *dest = *(u16 *)((u8 *)StringBlob + D_002D19D0.type1[group] * 2 + slot * 2) & 0x1FFF;
            break;
        default:
            *dest = *(u16 *)((u8 *)StringBlob + D_002D19D0.normal[group] * 2 + slot * 2) & 0x3FFF;
            break;
        }
        if (i == 12 || i == state->nameCursor) {
            *dest |= 0x8000;
        }
        i++;
        offset += 2;
        *(s16 *)(out + 0x24) = *(s16 *)dest;
        out += 2;
    }
    sum_index = 0;
    sum = 0;
    while (sum_index < 12) {
        sum += (s32)*(u16 *)(sum_ptr + 0x24) % 16;
        sum_index++;
        sum_ptr += 2;
    }
    state->startingDeckSet = sum & 0xF;
    code_index = 0;
    shift = 0;
    code_ptr = (u8 *)state;
    while (code_index < 3) {
        *(u16 *)(code_ptr + 0x53F8) = ((s32)campaignDeckChoiceSets[state->startingDeckSet] >> shift) & 0x1F;
        shift += 5;
        *(u16 *)(code_ptr + 0x53FE) = campaignDeckChoices[*(u16 *)(code_ptr + 0x53F8)].value & 0x3FF;
        code_index++;
        code_ptr += 2;
    }
}

typedef struct {
    s16 x0, y0, x1, y1;
    s16 kind;
} Frame_00224E40;

typedef struct {
    s16 x0, y0, x1, y1, x2, y2, x3, y3;
    u8 data[0x14];
    u16 index;
} Sprite_00224E40;

typedef struct {
    Sprite_00224E40 s[2];
} Pair_00224E40;

typedef struct {
    u8 r, g, b, a;
} Color_00224E40;

typedef struct {
    s16 u, v, width, height;
    u8 pad08[8];
    u16 texture;
    u8 pad12[2];
} Tex_00224E40;

typedef struct {
    u16 value;
    u16 number;
    u16 digits;
    u16 pad06;
    u32 types;
} Code_00224E40;
extern Frame_00224E40 D_0029AA08;
extern Sprite_00224E40 D_0029AA20;
extern Pair_00224E40 D_0029AA50;
extern Sprite_00224E40 D_0029AAA0;
extern Pair_00224E40 D_0029AAD0;
extern Sprite_00224E40 D_0029AB20;
extern Sprite_00224E40 D_0029AB50;
extern Sprite_00224E40 roseSprites[]; /* original: tex_bara_data */
extern Tex_00224E40 campaignSprites[]; /* original: tex_uv_data */
extern Code_00224E40 campaignDeckChoices_2[] CAMP_DATA(campaignDeckChoices); /* original: DeckDat */
extern char D_0030F0BB[];
extern char D_0030F0C7[];
extern char D_0030F0D4[];
extern char D_0030F0E8[];
#pragma opt_dead_assignments off

static void campaign_starter_window_tick(CampaignWork *state) {
    if (state->eventWindowState != 3 || state->deckShowPhase >= 3)
        campaign_simple_window_tick(state);
}

int dotr_campaign_starter_stats_capture(dotr_campaign_starter_stats_t *out) {
    if (!out)
        return -EINVAL;
    if (*(u16 *)((u8 *)&campaignState + 0xc2) != 0x2756 || CutSceneNumber == 0x2738)
        return -ENOTSUP;
    CampaignWork *state = &campaignWork;
    if (state->eventWindowState == 0) {
        *out = (dotr_campaign_starter_stats_t){0};
        return 0;
    }

    const unsigned slot = state->deckShowPhase == 0
        ? (state->deckShowDone == 0 ? 2 : state->deckShowDone)
        : state->eventWindowChoice;
    if (slot >= 3 || (unsigned)state->eventWindowOpen > 100 ||
        (unsigned)state->eventWindowState > 4 || (unsigned)state->deckChoiceTurn > 2)
        return -EBADMSG;

    const unsigned deck = state->deckChoices[slot];
    const unsigned row = state->deckChoiceCards[slot];
    if (deck >= DOTR_STARTER_DECKS || row >= 871)
        return -EBADMSG;
    const Code_00224E40 *code = &campaignDeckChoices_2[deck];
    if ((code->value & 0x3ff) != row)
        return -EBADMSG;

    dotr_campaign_starter_stats_t next = {
        .row = row, .score = code->number, .slot = slot, .deck = deck,
        .progress = state->eventWindowOpen, .turn = state->deckChoiceTurn,
        .visible = true,
    };
    for (unsigned i = 0; i < DOTR_STARTER_STAT_ICONS; ++i) {
        next.attributes[i] = (code->digits >> (3 * i)) & 7u;
        next.types[i] = (code->types >> (5 * i)) & 31u;
    }
    campaign_starter_window_tick(state);
    *out = next;
    return 0;
}

static bool campaign_is_choice(unsigned event) {
    return event == 0x2742 || event == 0x276a;
}

int dotr_campaign_choice_label_ids(unsigned event, uint16_t ids[DOTR_CHOICE_LABELS]) {
    if (!ids || !campaign_is_choice(event))
        return -EINVAL;
    ids[DOTR_CHOICE_CONFIRM] = 0xa7;
    ids[DOTR_CHOICE_TOP] = event == 0x2742 ? 0xfd : 0x100;
    ids[DOTR_CHOICE_BOTTOM] = ids[DOTR_CHOICE_TOP] + 1;
    return 0;
}

int dotr_campaign_choice_capture(dotr_campaign_choice_frame_t *frame) {
    extern s16 CutSceneNumber;
    if (!frame)
        return -EINVAL;
    const unsigned event = *(u16 *)((u8 *)&campaignState + 0xc2);
    if (!campaign_is_choice(event) || CutSceneNumber == 0x2738)
        return -ENOTSUP;
    CampaignWork *state = &campaignWork;
    const dotr_campaign_choice_frame_t next = {
        .event = event, .progress = state->eventWindowOpen, .selected = state->eventWindowChoice,
        .visible = state->eventWindowState != 0, .ready = state->eventWindowState == 2,
    };
    if (state->eventWindowState < 0 || state->eventWindowState > 4 ||
        next.progress > 100 || (next.ready && next.selected > 1))
        return -EBADMSG;
    if (next.visible)
        campaign_simple_window_tick(state);
    *frame = next;
    return 0;
}

static int emit_choice_art(const dotr_campaign_ui_sink_t *sink, const Sprite_00224E40 *object,
                           int x, int y) {
    Sprite_00223600 sprite;
    _Static_assert(sizeof(sprite) == sizeof(*object), "campaign UI object layout");
    __builtin_memcpy(&sprite, object, sizeof(sprite));
    return emit_name_art(sink, &sprite, x, y, true, -1);
}

int dotr_campaign_choice_emit(const dotr_campaign_choice_sink_t *sink,
                              const dotr_campaign_choice_frame_t *frame) {
    if (!sink || !sink->ui.emit || !sink->start || !sink->label || !frame ||
        !campaign_is_choice(frame->event) || frame->progress > 100 ||
        (frame->ready && frame->selected > 1))
        return -EINVAL;
    if (!frame->visible)
        return 0;
    const int opened = frame->progress, right = 640 - opened * 640 / 100;
    int status = emit_name_box(&sink->ui, 2, 91, 147, 16 + 442 * opened / 100,
                               16 + 138 * opened / 100, 2, 64);
    if (status < 0)
        return status;
    status = emit_name_box(&sink->ui, 9, 410 + right, 259, 130, 34, 3, 64);
    if (status < 0)
        return status;
    status = sink->start(sink->ui.user, 437 + right, 268);
    if (status < 0)
        return status;
    status = sink->label(sink->ui.user, DOTR_CHOICE_CONFIRM, 470 + right, 265, 128);
    if (status < 0 || !frame->ready)
        return status;

    const bool side = frame->event == 0x276a;
    if (side) {
        for (unsigned i = 0; i < 2; ++i) {
            Sprite_00224E40 rose = roseSprites[i];
            rose.x0 = 144; rose.x1 = 176;
            rose.y0 = i == 0 ? 224 : 176;
            rose.y1 = rose.y0 + 32;
            status = emit_choice_art(&sink->ui, &rose, 0, 0);
            if (status < 0)
                return status;
        }
    }

    const int x = side ? 176 : 151;
    status = emit_name_box(&sink->ui, 8, x - right, frame->selected ? 224 : 176,
                           side ? 320 : 328, 33, 3, 64);
    if (status < 0)
        return status;
    status = sink->label(sink->ui.user, DOTR_CHOICE_TOP, x + 8 - right, 180,
                         frame->selected == 0 ? 128 : 64);
    if (status < 0)
        return status;
    return sink->label(sink->ui.user, DOTR_CHOICE_BOTTOM, x + 8 + right, 228,
                       frame->selected == 1 ? 128 : 64);
}
static int emit_starter_art(const dotr_campaign_ui_sink_t *sink,
                            const Sprite_00224E40 *sprite, int x, int y,
                            unsigned width, bool mirror) {
    extern name_atlas_quad_t name_atlas[] CAMP_DATA(campaignSprites);
    const name_atlas_quad_t *atlas = &name_atlas[sprite->index];
    if (atlas->texture > 1)
        return -EBADMSG;
    const bool arrow = sprite == &D_0029AB50;
    const int16_t pos_x[4] = {sprite->x0, sprite->x1, sprite->x2, sprite->x3};
    const int16_t pos_y[4] = {sprite->y0, sprite->y1, sprite->y2, sprite->y3};
    dotr_campaign_ui_quad_t quad = {.depth = 0xfffff8, .texture = atlas->texture};
    for (unsigned i = 0; i < 4; ++i) {
        const unsigned corner = mirror ? i ^ 1u : i;
        const bool right = i & 1, bottom = i & 2;
        quad.corners[i] = (dotr_campaign_ui_corner_t){
            .x = x + (arrow ? pos_x[i] : sprite->x0 + (right ? width : 0)),
            .y = y + (arrow ? pos_y[i] : bottom ? sprite->y1 : sprite->y0),
            .u = (arrow ? atlas->uv[2 * corner] - mirror
                        : atlas->uv[0] + (right ? width : 0)) * 16 + 8,
            .v = (arrow ? atlas->uv[2 * corner + 1]
                        : atlas->uv[1] + (bottom ? atlas->uv[3] : 0)) * 16 + 8,
            .r = sprite->data[0], .g = sprite->data[1],
            .b = sprite->data[2], .a = sprite->data[3],
        };
    }
    return sink->emit(sink->user, &quad);
}

int dotr_campaign_starter_stats_emit(const dotr_campaign_starter_stats_sink_t *sink,
                                    const dotr_campaign_starter_stats_t *frame) {
    static const uint8_t attributes[6] = {0x8a, 0x8f, 0x8c, 0x8d, 0x8b, 0x8e};
    static const uint8_t types[21] = {
        0x4e, 0x58, 0x5d, 0x4f, 0x53, 0x55, 0x56, 0x57, 0x51, 0x52, 0x59,
        0x54, 0x5a, 0x5b, 0x5c, 0x50, 0x5e, 0x5f, 0x60, 0x61, 0x65,
    };
    if (!sink || !sink->ui.emit || !sink->start || !sink->text || !sink->digit || !frame ||
        frame->progress > 100 || frame->turn > 2 || frame->row >= 871 || frame->score > 999)
        return -EINVAL;
    if (!frame->visible)
        return 0;

    const int progress = frame->progress, right = 640 - progress * 640 / 100;
    const int left = -right;
    void *user = sink->ui.user;
    int status = emit_name_box(&sink->ui, 2, 27, 171, 16 + 570 * progress / 100,
                               16 + 122 * progress / 100, 2, 64);
    if (status < 0)
        return status;
    status = emit_name_box(&sink->ui, 9, 474 + right, 267, 130, 34, 3, 64);
    if (status < 0)
        return status;
    status = sink->start(user, 501 + right, 276);
    if (status < 0)
        return status;
    status = sink->text(user, DOTR_STARTER_CONFIRM, 0, 534 + right, 273);
    if (status < 0)
        return status;
    status = emit_name_box(&sink->ui, 1, left + 10, 139, 240, 32, 2, 64);
    if (status < 0)
        return status;

    const int label_x[] = {left + 16, left + 46, left + 82, right + 418, right + 418};
    const int label_y[] = {145, 230, 245, 181, 221};
    for (unsigned i = 0; i < sizeof(label_x) / sizeof(label_x[0]); ++i) {
        status = sink->text(user, DOTR_STARTER_GUIDANCE + i, 0, label_x[i], label_y[i]);
        if (status < 0)
            return status;
    }

    const unsigned whole = frame->score / 100, remainder = frame->score % 100;
    for (unsigned i = 0; i < whole; ++i) {
        status = emit_choice_art(&sink->ui, &D_0029AA50.s[0], left + 16 * i, 0);
        if (status < 0)
            return status;
    }
    const unsigned fraction = remainder * 16 / 100;
    if (fraction) {
        status = emit_starter_art(&sink->ui, &D_0029AA50.s[1], left + 16 * whole, 0,
                                  fraction, false);
        if (status < 0)
            return status;
    }

    const unsigned digits[4] = {whole, 10, remainder / 10, remainder % 10};
    for (unsigned i = 0; i < 4; ++i) {
        const unsigned d = digits[i];
        const unsigned column = d == 0 ? 4 : d < 6 ? d - 1 : d < 10 ? d - 6 : 2;
        const unsigned row = d > 0 && d < 6 ? 0 : d < 10 ? 1 : 4;
        status = sink->digit(user, column, row, left + 160 + 16 * i, 272);
        if (status < 0)
            return status;
    }

    Sprite_00224E40 icon = D_0029AAA0;
    for (unsigned i = 0; i < DOTR_STARTER_STAT_ICONS; ++i) {
        const unsigned attribute = frame->attributes[i];
        if (attribute == 0 || attribute > sizeof(attributes))
            continue;
        icon.index = attributes[attribute - 1];
        status = emit_choice_art(&sink->ui, &icon, right + 520 - 32 * i, 196);
        if (status < 0)
            return status;
    }
    for (unsigned i = 0; i < DOTR_STARTER_STAT_ICONS; ++i) {
        const unsigned type = frame->types[i];
        if (type == 0 || type > sizeof(types))
            continue;
        icon.index = types[type - 1];
        status = emit_choice_art(&sink->ui, &icon, right + 520 - 32 * i, 235);
        if (status < 0)
            return status;
    }
    if (frame->turn != 2) {
        status = emit_starter_art(&sink->ui, &D_0029AB50, 224 + (frame->turn ? 0 : left),
                                  241, 0, false);
        if (status < 0)
            return status;
    }
    if (frame->turn != 1) {
        status = emit_starter_art(&sink->ui, &D_0029AB50, 372 + (frame->turn ? 0 : right),
                                  241, 0, true);
        if (status < 0)
            return status;
    }
    status = emit_name_box(&sink->ui, 9, left + 34, 178, 213, 34, 1, 64);
    if (status < 0)
        return status;
    Sprite_00224E40 leader = D_0029AB20;
    leader.index = icon.index;
    status = emit_choice_art(&sink->ui, &leader, left + 39, 183);
    if (status < 0)
        return status;
    return sink->text(user, DOTR_STARTER_LEADER, frame->row, left + 69, 183);
}

typedef struct Packet_00226120 {
    s16 x0, y0, x1, y1, x2, y2, x3, y3;
    u8 r0, g0, b0, a0;
    u8 r1, g1, b1, a1;
    u8 r2, g2, b2, a2;
    u8 r3, g3, b3, a3;
    s16 field20;
    s16 depth;
    s16 field24;
} Packet_00226120;
extern Packet_00226120 D_0029AB80;
#pragma opt_dead_assignments reset

/* Draws the clouds drifting over the campaign map. (original: Taku_Camp_Kumo) */
static bool campaign_cloud_quad(Packet_00226120 *out) {

    s8 *context = &campaignState;

    Packet_00226120 packet = D_0029AB80;
    s16 state;

    if (CutSceneNumber == 0x2724 && campaignWork.eventStep < 6) {
        packet.depth = -10;
    } else if (*(s16 *)(context + 0xC2) == 0x2BB0) {
        packet.depth = -10;
    } else if (*(s16 *)(context + 0xC2) == 0x2F7C) {
        packet.depth = -10;
    }

    state = campaignWork.cloudState;
    if (state != 0) {
        for(int left = dotr_campaign_visual_ticks; left && state == campaignWork.cloudState; --left)
        switch ((s16)state) {
        case 2:
            break;
        case 3:
            if (0 <= campaignWork.cloudCover) {
                campaignWork.cloudCover -= 0x10;
                if (campaignWork.cloudCover <= 0) {
                    campaignWork.cloudCover = 0;
                    campaignWork.cloudState = 0;
                }
            }
            break;
        case 4:
            if (campaignWork.cloudCover <= 0x1000) {
                campaignWork.cloudCover += 0x20;
                if (campaignWork.cloudCover >= 0x1000) {
                    campaignWork.cloudCover = 0x1000;
                    campaignWork.cloudState = 4;
                }
            }
            break;
        case 10:
            campaignWork.cloudCover += 0x400;
            if (campaignWork.cloudCover >= 0x1000) {
                campaignWork.cloudCover = 0x1000;
                campaignWork.cloudState = 11;
            }
            break;
        case 20:
            campaignWork.cloudCover -= 0x100;
            if (campaignWork.cloudCover <= 0) {
                campaignWork.cloudCover = 0;
                campaignWork.cloudState = 21;
            }
            break;
        case 22:
            campaignWork.cloudCover += 0x100;
            if (campaignWork.cloudCover >= 0x1000) {
                campaignWork.cloudCover = 0x1000;
                campaignWork.cloudState = 23;
            }
            break;
        case 30:
            campaignWork.cloudCover += 0x400;
            if (campaignWork.cloudCover >= 0x1000) {
                campaignWork.cloudCover = 0x1000;
                campaignWork.cloudState = 31;
            }
            break;
        case 32:
            campaignWork.cloudCover -= 0x20;
            if (campaignWork.cloudCover <= 0) {
                campaignWork.cloudCover = 0;
                campaignWork.cloudState = 33;
            }
            break;
        }

        state = campaignWork.cloudState;
        if (state >= 30) {
            packet.r0 = packet.r1 = packet.r2 = packet.r3 = 255;
            packet.g0 = packet.g1 = packet.g2 = packet.g3 = 255;
            packet.b0 = packet.b1 = packet.b2 = packet.b3 = 255;
        } else if (state >= 20) {
            packet.r0 = packet.r1 = packet.r2 = packet.r3 = 0;
            packet.g0 = packet.g1 = packet.g2 = packet.g3 = 0;
            packet.b0 = packet.b1 = packet.b2 = packet.b3 = 0;
        } else if (state >= 10) {
            packet.r0 = packet.r1 = packet.r2 = packet.r3 = 0;
            packet.g0 = packet.g1 = packet.g2 = packet.g3 = 0;
            packet.b0 = packet.b1 = packet.b2 = packet.b3 = 32;
        }

        packet.x0 = packet.x2 = 0;
        packet.x1 = packet.x3 = 640;
        packet.y0 = packet.y1 = 0;
        packet.y2 = packet.y3 = 448;

        if (*(s16 *)(context + 0xC2) == 0x2738 && campaignWork.eventStep > 1) {
            packet.a0 = packet.a1 = packet.a2 = packet.a3 = 0;
        } else if (*(s16 *)(context + 0xC2) == 0x2B9A ||
                   *(s16 *)(context + 0xC2) == 0x2F64) {
            packet.a0 = packet.a1 = packet.a2 = packet.a3 = 0;
        } else {
            packet.a0 = packet.a1 = packet.a2 = packet.a3 =
                (campaignWork.cloudCover << 7) >> 12;
            *out = packet;
            return true;
        }
    }

    return false;
}

bool dotr_campaign_map_cloud(dotr_campaign_cloud_t *cloud) {
    if(campaignMoveDone || D_00299E10_b.ticks < 0x2710) return false;
    Packet_00226120 packet;
    bool draw = campaign_cloud_quad(&packet);
    if(draw) {
        __builtin_memcpy(cloud->rgba, &packet.r0, sizeof(cloud->rgba));
        cloud->depth = 0xFFFFF8 + packet.depth;
    }
    Taku_Coord_Set(&campaignCoord);
    return draw;
}

bool dotr_campaign_opening_cloud_holds(void) {
    /* These two cloud states keep full opacity when sampled by
     * campaign_cloud_quad. The reveal state begins fading on its first draw. */
    return !campaignMoveDone && CutSceneNumber == 0x2724 && D_00299E10_b.ticks == 0x2724 &&
           campaignWork.eventStep > 0 && campaignWork.eventStep < 6 &&
           campaignWork.cloudCover == 0x1000 &&
           (campaignWork.cloudState == 1 || campaignWork.cloudState == 2);
}

bool dotr_campaign_stone_revealing(void) {
    return !campaignMoveDone && CutSceneNumber == 0x2724 && D_00299E10_b.ticks == 0x2724 &&
           campaignWork.eventStep == 5 && campaignWork.cameraMode == 1 &&
           campaignWork.zoomMove == 2;
}

int dotr_campaign_capture_opening(dotr_campaign_stone_draw_t draw, void *context,
                                 dotr_campaign_cloud_t *cloud) {
    if (!draw || !cloud)
        return -EINVAL;
    if (campaignMoveDone != 0) {
        *cloud = (dotr_campaign_cloud_t){0};
        return 0;
    }
    const s16 event = D_00299E10_b.ticks;
    if (!campaign_opening_event(event) || !campaign_uses_stone(CutSceneNumber, event, campaignWork.eventStep))
        return -ENOTSUP;
    const int status = dotr_campaign_capture_stone(draw, context);
    if (status < 0)
        return status;
    *cloud = (dotr_campaign_cloud_t){0};
    Packet_00226120 packet;
    if (campaign_cloud_quad(&packet)) {
        __builtin_memcpy(cloud->rgba, &packet.r0, sizeof(cloud->rgba));
        cloud->depth = 0xFFFFF8 + packet.depth;
    }
    Taku_Coord_Set(&campaignCoord);
    return 0;
}
