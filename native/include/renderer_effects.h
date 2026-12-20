#ifndef DOTRDC_RENDERER_EFFECTS_H
#define DOTRDC_RENDERER_EFFECTS_H
/* DotRDC Renderer effects. CPU-owned model-indexed data; no PVR ownership.
 * Vertex shading preserves authored alpha and every corner's material color. */
#include "practice_motion.h"
#include <sh4dow_dc.h>
#include <sh4der/sh4der_blade.h>
typedef struct {
    uint16_t *vertices, *group_offsets;
    uint8_t *shade;
    unsigned count, groups, generation;
    float facing;
} dotrdc_model_effects_t;
bool dotrdc_model_effects_open(dotrdc_model_effects_t *,const practice_motion_t *);
void dotrdc_model_effects_close(dotrdc_model_effects_t *);
void dotrdc_model_effects_prepare(dotrdc_model_effects_t *,const practice_motion_t *,float facing);
#include "renderer_color.h"
/* Caller supplies simulation ticks, never rendered-frame count. */
void dotrdc_energy_prepare(sh4der_blade_frame_t *,unsigned tick);
uint32_t dotrdc_energy_color(const sh4der_blade_frame_t *,float along,uint32_t color);
#endif
