/* Sound driver: calls to the IOP (SDRPC_*). */

#include "common.h"

#ifdef DOTR_DREAMCAST
#include <stddef.h>
#include "dreamcast/sound_transition.h"

int dotr_sound_stream_init(void) {
    extern int snd_stream_init_ex(int channels, size_t buffer_size);
#ifdef DOTR_DC_WIDE_SOUND_STREAM
    return snd_stream_init_ex(2, 32768);
#else
    return snd_stream_init_ex(2, 16384);
#endif
}
#endif

/* Match the queue consumer: the native ADX/banked-voice profile has no
 * SIF channel, even in an object built without section collection. */
#if !defined(DOTR_DREAMCAST) || !defined(DOTR_DC_ADX_BGM) || !defined(DOTR_DC_SFX_BANKS) || !defined(DOTR_DC_SFX_VOICES)
/* Starts a DMA of `size` bytes from `src` to IOP address `dst`. */
s32 SDRPC_StartTransferToIop(s32 src, s32 dst, s32 size) {
#ifdef DOTR_DREAMCAST
    extern void arch_dcache_wback_all_indexed(void);
    arch_dcache_wback_all_indexed();
#else
    FlushCache(0);
#endif
    g_SDValue[0x11] = src;
    g_SDValue[0x12] = dst;
    g_SDValue[0x13] = size;
    g_SDValue[0x14] = 0;
    g_SDValue[0x19] = sceSifSetDma(&g_SDValue[0x11], 1);
    return g_SDValue[0x19];
}

/* Whether the last DMA to the IOP is still running. */
s32 SDRPC_TranserToIopStatus(void) {
    return sceSifDmaStat(g_SDValue[0x64 / sizeof(s32)]);
}
#endif

/* Binds the IOP sound driver's remote call server. */
s32 SDRPC_Init(void) {
#ifdef DOTR_DREAMCAST
    /* Acquire the KOS sound runtime, shared with the music stream. Do not
     * bind an IOP service or reset an already initialized ARM program. */
#if defined(DOTR_DC_ADX_BGM) || defined(DOTR_DC_WIDE_SOUND_STREAM)
    return dotr_sound_stream_init()==0;
#else
    extern int snd_init(void);
    return snd_init()==0;
#endif
#else
    s32 count;

    do {
        if (sceSifBindRpc((u8 *)g_SDValue + 0x1C, 0x05730601, 0) < 0) {
            for (;;) {
            }
        }
        count = 1000000;
        while (count-- != 0) {
        }
    } while (g_SDValue[0x10] == 0);
    FlushCache(0);
    return 1;
#endif
}
