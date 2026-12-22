/* Execute DotRDC's actual sound and movie wrappers on SH-4. Controlled
 * boundary services observe ownership and arguments without device I/O. */
#include "common.h"
#include <stdbool.h>
#include "dreamcast/bgm.h"
#include "dreamcast/movie.h"
#include "dreamcast/sfx_device.h"

#include "dreamcast/sound_work.h"
enum { CONTROL_BYTES = DOTR_SD_CONTROL_BYTES, AREA_BYTES = DOTR_SD_WORK_BYTES };
s32 *g_SDValue, g_SDBuffer;
u8 soundState[12], D_002D0930[] = "SDDIR", D_002B9090[] = "env%05d.env";
char s_szReadPCMListAtFirst[] = "PCM.LST";
char *seGroupFileNames[] = {"system/system0.grp", "card/card00.grp"};

static volatile unsigned checks, failures, changed_tail, high_water, movie_overlap[3];
static int bank, loading, lent, bgm, suspended, hold_bgm, queued_io;
static unsigned movie_calls, stop_calls, device_clears, cue_calls;

static void check(int condition) {
    ++checks;
    failures += !condition;
}

unsigned char *dotr_disc_env(const char *key) {
    return !__builtin_strcmp(key, "SDDIR") ? (u8 *)"SOUND" : NULL;
}

s32 SDFS_ReadToEEBlock(s32 file, s32 dst, s32 offset, s32 bytes) {
    check(file == (s32)s_szReadPCMListAtFirst && offset == 0 &&
          dst == (s32)(dotr_sd_work + 0x210) && bytes == 4096);
    __builtin_memset((void *)dst, 0, bytes);
    ((s32 *)dst)[1] = 7;
    return 1;
}

s32 SDFS_ReadToEE(s32 file, s32 dst, s32 off, s32 bytes) {
    (void)file;
    (void)dst;
    (void)off;
    (void)bytes;
    check(0);
    return -1;
}

s32 SDFS_IsUsingNow(void) { return 0; }
int snd_stream_init_ex(int channels, size_t bytes) { check(channels==2 && bytes==16384); return 0; }
void dotr_bgm_source_level(int a, int b) { (void)a; (void)b; }
void dotr_bgm_fade(int step, int up) { (void)step; (void)up; }
void dotr_bgm_suspend(int pause) { suspended = pause; }
void dotr_bgm_vblank(int *work) { check(work == g_SDValue); }

int dotr_bgm_has_cue(int id) { return id == 7; }
void dotr_bgm_watch(int *work) {
    dotr_sound_state_t *state=dotr_sound_state(work);
    if (state->action == 3 && state->phase == 100 && state->next == 7) {
        bgm = 1;
        state->flags |= 0x100;
        state->action = 0;
    }
}

int dotr_bgm_stop(void) {
    ++stop_calls;
    if (hold_bgm && bgm)
        return -1;
    bgm = 0;
    return 0;
}

int dotr_sfx_device_begin(unsigned slot, int group, unsigned member) {
    check(slot == 0 && group == 0 && member == 0 && !loading);
    loading = 1;
    return 1;
}

int dotr_sfx_device_poll(void) {
    check(loading);
    bank = 1;
    loading = 0;
    return 1;
}

int dotr_sfx_device_ready(unsigned slot, int group) {
    return slot == 0 && group == 0 && bank && !loading;
}

int dotr_sfx_device_clear(void) {
    ++device_clears;
    if (lent || loading)
        return 0;
    bank = 0;
    return 1;
}

int dotr_sfx_device_busy(void) { return loading; }
int dotr_sfx_device_reselect(unsigned slot,int group,unsigned member) {
    return !member && dotr_sfx_device_ready(slot,group);
}
int dotr_sfx_quiesce(void) { lent=0; return 0; }
int dotr_file_movie_enter(void) { queued_io=0; return 0; }
void dotr_file_movie_leave(void) {}
int dotr_sfx_watch(void) { return 1; }

int dotr_sfx_play(unsigned bank_id, unsigned cue, unsigned second, unsigned volume,
                  unsigned pan, unsigned send, int once, int mono) {
    check(bgm && bank && bank_id == 0 && cue == 4 && second == 4 &&
          !volume && !pan && !send && !once && !mono);
    ++cue_calls;
    lent = 1;
    return 1;
}

int dotr_sfx_stop(int bank_id, int cue) {
    check((bank_id == 0 || bank_id == -1) && cue == -1);
    return 1; /* Logical STOP does not clear the application's bank loan. */
}

s32 SzDuel_Xax2New(s32 n) { return n; }
s32 RhFile_ExistFile(s32 name) { (void)name; return 0; }
void *func_00198948(void *dst, s32 value, u32 size) {
    check(dst == dotr_sd_work && value == 0 && size == CONTROL_BYTES);
    return __builtin_memset(dst, value, size);
}
s32 func_0019B648(char *dst, const char *fmt, ...) {
    unsigned n = __builtin_strlen(fmt);
    __builtin_memcpy(dst, fmt, n + 1);
    return n;
}
int printf(const char *fmt, ...) { (void)fmt; check(0); return 0; }

s32 SzFile_InqRequestEx(void) { return queued_io; }
s32 SzFile_DoRequestS(void) { return --queued_io; }
s16 SzModel_GetModelNo(s32 index) { return index; }
s32 SzModel_Preset(s32 index, s32 kind, s32 number) {
    check(index == number && kind == -1);
    return 0;
}
s32 RhBase_FlipBuffer(void) { return 0; }
s32 sceGsSyncV(s32 mode) { check(mode == 0); return 0; }
s32 sceGsSetDefDrawEnv(void *draw, s16 psm, s16 w, s16 h, s16 ztest, s16 zpsm) {
    check(draw && psm == 10 && w == 0x400 && h == 0x400 && !ztest && !zpsm);
    return 0;
}
s32 sceGsSetDefClear(void *clear, s16 ztest, s16 x, s16 y, s16 w, s16 h,
                    u8 r, u8 g, u8 b, u8 a, u32 z) {
    check(clear && ztest == 2 && !x && !y && w == 0xfff && h == 0xfff &&
          !r && !g && !b && !a && !z);
    return 0;
}
void dotr_submit_clear_packet(const void *packet, unsigned bytes) {
    check(packet != NULL && bytes > 0);
}

int dotr_movie_play_id(enum dotr_movie_id id, int audio, int skip, bool use_indexed_decoder) {
    check(use_indexed_decoder);
    check(id == DOTR_MOVIE_OPENING && audio && skip &&
          !queued_io && suspended);
    if (movie_calls < 3)
        movie_overlap[movie_calls] = (bgm ? 1u : 0u) | (bank ? 2u : 0u) |
                                   (SzSound_IsStandby() ? 4u : 0u);
    ++movie_calls;
    return 0;
}

__attribute__((noinline)) int budget_result(void) { return failures != 0; }

int main(void) {
    __builtin_memset(dotr_sd_work, 0xa5, AREA_BYTES);
    SzSound_Init();
    check(SzSound_IsStandby() && g_SDValue == (s32 *)dotr_sd_work &&
          g_SDBuffer == (s32)(dotr_sd_work + CONTROL_BYTES));

    /* Clean handoff with a loaded but never-lent bank and active BGM. */
    check(SzSound_PlayBGM(7, 1) && SzSound_TransferSEGrp(0, 0, 0));
    SzSound_VSync();
    check(bgm && loading && !bank && !SzSound_PlaySE(0, 4));
    SzSound_VSync();
    check(bgm && bank);
    check(SzGame_PlayMovie((u8 *)"MOVIE/OPMV_US.AVI", 1, 1) == 0);
    check(movie_calls == 1 && movie_overlap[0] == 6 && stop_calls == 1 &&
          !device_clears && SzSound_IsStandby() && !suspended);

    check(SzSound_PlayBGM(7, 1) && SzSound_TransferSEGrp(0, 0, 0));
    SzSound_VSync();
    SzSound_VSync();
    check(bgm && bank && SzSound_PlaySE(0, 4) && lent && cue_calls == 1);

    queued_io = 2;
    hold_bgm = 1;
    check(SzGame_PlayMovie((u8 *)"MOVIE/OPMV_US.AVI", 1, 1) < 0);
    check(movie_calls == 1 && bgm && stop_calls == 2 &&
          !device_clears && SzSound_IsStandby() && !suspended);

    hold_bgm = 0;
    check(SzGame_PlayMovie((u8 *)"MOVIE/OPMV_US.AVI", 1, 1) == 0);
    check(movie_calls == 2 && movie_overlap[1] == 6 && !bgm && !device_clears &&
          SzSound_IsStandby() && !suspended);

    for (unsigned i = 0; i < AREA_BYTES; ++i) {
        if (dotr_sd_work[i] != 0xa5) {
            high_water = i + 1;
            changed_tail += i >= CONTROL_BYTES;
        }
    }
    check(high_water == CONTROL_BYTES && !changed_tail);
    return budget_result();
}
