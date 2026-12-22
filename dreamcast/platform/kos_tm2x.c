/* TM2X/DK4 owns one complete movie, including its AICA and PVR tickets.
 * SzGame holds the game file and sound barriers around this call. */
#include <kos.h>
#include <kosdec/tm2x_player.h>
#ifdef DOTR_DC_TM2X_NATIVE
#include <kosdec/tm2x_stride.h>
#endif
#include <kosdec/tm2x_disc.h>
#include <kosdec/duck.h>
#include <malloc.h>
#include <errno.h>
#include "dreamcast/movie.h"
#include "dreamcast/pad.h"
#include "dreamcast/sound_transition.h"

extern int dotr_display_movie_open(unsigned,unsigned,bool);
extern int dotr_display_movie_finish(void);

enum { CACHE_BYTES = 384 * 1024, RETIRE_MS = 5000 };
#ifdef DOTR_DC_TM2X_NATIVE
enum { MOVIE_W = 640, MOVIE_H = 448 };
#else
enum { MOVIE_W = 512, MOVIE_H = 352 };
#endif

int dotr_movie_play_id(enum dotr_movie_id id, int audio, int allow_skip, bool transition) {
    const char *path = dotr_movie_path(id);
    const kosdec_tm2x_view_t view = {0, 16, 640, 448, 64 * 1024};
    kosdec_tm2x_disc_t disc = {0};
    kosdec_tm2x_avi_t avi;
    kosdec_tm2x_player_t *player = NULL;
    struct dotr_pad_sample pad;
    unsigned last = 0, skip = 0;
    uint64_t next_pad = 0, deadline;
    int error = 0;
    bool reader = false;
    file_t fd = FILEHND_INVALID;
    void *cache = NULL;
    if(!path) {
        errno = EINVAL;
        return -1;
    }
    if(dotr_display_movie_open(MOVIE_W, MOVIE_H, transition) < 0)
        return -1;
    fd = fs_open(path, O_RDONLY);
    if(fd == FILEHND_INVALID)
        goto failed;
    cache = memalign(32, CACHE_BYTES);
    if(!cache || kosdec_tm2x_disc_init(&disc, fd, cache, CACHE_BYTES) < 0)
        goto failed;
    reader = true;
    if(kosdec_tm2x_open_disc_async(&avi, &disc, 0, disc.bytes, 4000) < 0)
        goto failed;
    if(avi.width != MOVIE_W || avi.height != MOVIE_H || !avi.scale ||
       (uint64_t)avi.scale * 30 != avi.rate || !avi.audio ||
       avi.audio_tag != KOSDEC_DUCK_DK4 || avi.channels != 2 ||
       avi.sample_rate != 48000 || avi.block_bytes != 1607) {
        errno = ENOTSUP;
        goto failed;
    }
    if(!audio)
        avi.audio = 0;
    else if(dotr_sound_stream_init() < 0)
        goto failed;
#ifdef DOTR_DC_TM2X_NATIVE
    /* Same global stride as game scanout and feedback. Movie owns the PVR
     * from display open through the last render ticket and player close. */
    pvr_txr_set_stride(MOVIE_W);
    player = kosdec_tm2x_create_strided(&avi, &view);
#else
    player = kosdec_tm2x_create(&avi, &view);
#endif
    if(!player)
        goto failed;
    if(allow_skip && dotr_pad_sample(0, &pad))
        last = pad.buttons;
    for(;;) {
        int result = kosdec_tm2x_poll(player);
        if(result < 0)
            goto failed;
        if(result > 0)
            break;
        if(allow_skip && timer_ms_gettime64() >= next_pad) {
            next_pad = timer_ms_gettime64() + 8;
            if(dotr_pad_sample(0, &pad)) {
                skip = pad.buttons & ~last & 0x8e0;
                if(skip)
                    break;
                last = pad.buttons;
            }
        }
        thd_pass();
    }
    goto retire;

failed:
    error = errno ? errno : EIO;
retire:
    /* Never return to game file/audio service with an outstanding loan. */
    deadline = timer_ms_gettime64() + RETIRE_MS;
    while(player && kosdec_tm2x_close(&player) != 0) {
        if(timer_ms_gettime64() >= deadline)
            arch_panic("DotR: TM2X playback did not retire");
        thd_pass();
    }
    deadline = timer_ms_gettime64() + RETIRE_MS;
    while(reader && kosdec_tm2x_disc_close(&disc) != 0) {
        if(timer_ms_gettime64() >= deadline)
            arch_panic("DotR: TM2X disc DMA did not retire");
        thd_pass();
    }
    if(fd != FILEHND_INVALID && fs_close(fd) < 0 && !error)
        error = errno ? errno : EIO;
    free(cache);
    if(dotr_display_movie_finish() < 0 && !error)
        error = errno ? errno : EIO;
    if(error) {
        errno = error;
        return -1;
    }
    return (int)skip;
}
