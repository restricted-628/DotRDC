#ifndef DOTR_TITLE_AUDIO_H
#define DOTR_TITLE_AUDIO_H

#include <stdbool.h>

bool title_audio_start(const char *path);
void title_audio_poll(void);
void title_audio_stop(void);

#endif
