#ifndef DOTR_RESIDENT_H
#define DOTR_RESIDENT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef int8_t s8;
typedef uint8_t u8;
typedef int16_t s16;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t s32;
typedef int64_t s64;
typedef uintptr_t DotrMovieAddress;
#include "recovered_types.h"

extern struct DotrMovieOperationsStatePrefix_1ac700 D_00317250_1ac700;
#define gameState D_00317250_1ac700
#define D_003173B0 (gameState.field_160)
#define setModeIndex (*(Block_001AC560 *)((u8 *)&gameState + 0x1f9))
#define D_00317254 (*(s32 *)((u8 *)&gameState + 4))
#define FrameSpeed (((u8 *)&gameState)[0x22a])
#define modeIndex (gameState.field_222)
#define CurrentInputMenu (*(Tail_001A87C0 *)((u8 *)&gameState + 0x21f))
#define displayControlFlags (*(Flags_001A86D0 *)((u8 *)&gameState + 0x22e))
#define DotrMovieOperationsStatePrefix DotrMovieOperationsStatePrefix_1ac700
#define D_00317250_b gameState
extern Entry_0031C050 fadeSlots[2];
extern const char D_002BE80F_b[];

enum { DOTR_DUEL = 1, DOTR_CUSTOM = 9, DOTR_MEMCHECK = 36, DOTR_TITLE = 10, DOTR_CAMPAIGN = 11 };
enum { DOTR_START = 0x800, DOTR_UP = 0x1000, DOTR_DOWN = 0x4000,
       DOTR_CONFIRM = 0x40, DOTR_CANCEL = 0x20, DOTR_LEFT = 0x8000, DOTR_RIGHT = 0x2000,
       DOTR_PAGE_PREV = 0x4, DOTR_PAGE_NEXT = 0x8, DOTR_INSPECT = 0x10,
       DOTR_SUMMON = 0x80, DOTR_SURRENDER = 0x100, DOTR_GRAVE = 0x10000, DOTR_OPTIONS = 0x20000,
       DOTR_FACE_DOWN = 1, DOTR_FACE_UP = 2, DOTR_ATTACK = 4, DOTR_DEFENSE = 8 };
typedef struct dotr_status {
    int mode, memory_job, requested_mode, fade_remaining;
    unsigned frames, selected, prompt_alpha, menu_alpha;
    bool prompt, unavailable;
} dotr_status_t;

void dotr_boot(void);
void dotr_frame(unsigned buttons);
void dotr_set_provider_busy(bool file_requests, bool bgm);
dotr_status_t dotr_status(void);
int dotr_selftest(void);
void platform_sound(int bank,int id);
void platform_music(int id,int play);
bool platform_music_busy(void);
void sound_begin(void);
void sound_end(bool commit);
void platform_title(void);
void platform_poll_audio(void);
void platform_draw(void);
void platform_flip(void);
void platform_event(const char *event, int value);
void platform_fade(const u8 color[4]);
void platform_loading(unsigned counter,unsigned alpha,unsigned text_alpha);
bool dotr_loading_active(void);
void dotr_loading_draw(void);
void dotr_loading_pump(void);
void RhMem_FillMemory(void *dest, int value, size_t count);

void Main_LoopProc(void);
void Main_Draw(void);
s32 Main_VSync(void);
void SzPad_Status(void);
void SzPad_Act(void);
s32 SzPad_Check(s32 pad, s32 mode, s32 mask);
void SzSound_VSync(void);
void SzSound_PlaySE(s32 bank, s32 id);
s32 SzSound_IsStandby(void);
s32 SzSound_IsPlaySE(void);
void SzSound_SetOutput(s32 output);
void SzFile_DoRequest(void);
void SzView_DoRequest(s32 a, s32 b);
void SzDuel_DoUnitRequest(void);
void SzGame_ModeAct(void);
void SzGame_Init(void);
s32 SzGame_GetMenuNum(s32 item);
s32 SzGame_SetMenuNum(s32 item,s32 value);
void SzGame_SetMode(int mode, int depth_change);
s64 SzGame_GetMode(s32 which);
void SzGame_Goto(s32 mode, s32 param);
void SzGame_Push(s32 mode, s32 param);
void SzGame_Pop(void);
void SzGame_ModeInit(int mode);
void SzGame_ModeTerm(s32 mode);
void SzGame_ComInit(void);
void SzGame_SetFrameSpeed(s32 speed);
u8 SzGame_GetFrameSpeed(void);
s32 SzGame_GetFrameCount(void);
s32 SzGame_AddFrameCount(void);
s32 SzGame_GetStabilizer(void);
void SzGame_SetStabilizer(s64 enabled);
s32 RhBase_FlipBuffer(void);
void SzModel_SetDrawFlag(s32 index, s32 on);
void SzGame_InitMemCardProc(s32 job);
s32 SzGame_ActMemCardProc(void);
void SzGame_ReqBGM(s32 mode, s32 param);
s32 SzFade_Entry(s32 a, s32 b, u8 c, u8 d, u8 length, void *color);
void SzFade_Init(void);
s32 SzFade_Destroy(s32 fade);
void SzFade_DispAll(void);
s32 SzFade_Disp(s32 fade);
void SzFade_Draw(s32 alpha, uintptr_t color, s32 z);
s32 SzFade_SetKillFlag(s32 fade);
s32 SzFade_SetPauseFlag(s32 fade, s64 on);
s32 SzFade_GetRestCount(s32 fade);
s32 SzFade_IsDoing(s32 remaining_only);
void func_001FCC70_b(int a, int b, int c, int d, int length, int color);
void func_001AAAF0_1ac700(int mode, int param);
char *func_00197548_b(const char *label);
s32 SzData_GetOption(s32 player, s32 option);
s32 SzData_SetOption(s32 player, s32 option, s32 value);
void lSzGame_InitMemCheck(void);
void lSzGame_ActMemCheck(void);
void lSzGame_TermMemCheck(void);
void lSzGame_InitTitle(s32 param);
void lSzGame_ActTitle(void);
void lSzGame_TermTitle(void);
#endif
