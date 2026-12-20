#ifndef DOTR_AUDIO_H
#define DOTR_AUDIO_H
#include <stdbool.h>
void audio_init(void);
bool audio_music_busy(void);
void audio_music(int id,int play);
void audio_effect(int bank,int id);
void audio_frame(void);
#endif
