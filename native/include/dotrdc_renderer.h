#ifndef DOTRDC_RENDERER_H
#define DOTRDC_RENDERER_H
#include "resident.h"
bool dotrdc_renderer_cache_check(void);
bool dotrdc_renderer_init(void);
void dotrdc_renderer_prepare(dotr_status_t status);
uint64_t dotrdc_renderer_take_loading_us(void);
void dotrdc_renderer_loading(unsigned counter,unsigned alpha,unsigned text_alpha);
void dotrdc_renderer_begin(dotr_status_t status, bool title_seen);
void dotrdc_renderer_fade(const u8 color[4]);
void dotrdc_renderer_finish(void);
#endif
