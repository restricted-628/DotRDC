/* Sound driver: shared KOS stream initialization. */

#include "common.h"

#include <stddef.h>
#include "dreamcast/sound_transition.h"

int dotr_sound_stream_init(void) {
    extern int snd_stream_init_ex(int channels, size_t buffer_size);
#ifdef DOTR_DC_WIDE_SOUND_STREAM
    /* Allow the movie ring (20,480 PCM16 frames per channel) from first init. */
    return snd_stream_init_ex(2, 40960);
#else
    return snd_stream_init_ex(2, 16384);
#endif
}

s32 dotr_sound_device_init(void) {
    /* Acquire the KOS sound runtime, shared with the music stream. Do not
     * reset an already initialized ARM program. */
    return dotr_sound_stream_init()==0;
}
