#ifndef DOTR_BGM_H
#define DOTR_BGM_H
/* Opt-in game-thread pump. The application owns global audio initialization.
 * Stop joins the producer before closing the archive. A played slot is not
 * reclaimable simply because the software stop succeeded. */
void dotr_bgm_watch(int *work);
int dotr_bgm_has_cue(int id);
int dotr_bgm_stop(void);
void dotr_bgm_fade(int step, int up);
void dotr_bgm_source_level(int target, int slew);
void dotr_bgm_suspend(int suspend);
void dotr_bgm_vblank(int *work);
struct dotr_bgm_status {
    int error, track, ready, playing, stopped;
    int raw_gain, source_gain, output_volume;
    unsigned rate, channels;
    unsigned long long copied, callbacks, shortages;
};
void dotr_bgm_status(struct dotr_bgm_status *out);
#endif
