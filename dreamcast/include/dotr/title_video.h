#ifndef DOTR_TITLE_VIDEO_H
#define DOTR_TITLE_VIDEO_H

#include <stdbool.h>
#include <stdint.h>

#include "dotr/app_state.h"

bool title_video_init(
    const char *background_path,
    const char *menu_rgb_path,
    const char *menu_alpha_path
);
void title_video_render(const dotr_app_t *app, uint64_t now_ms);
void title_video_shutdown(void);

#endif
