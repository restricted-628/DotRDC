#ifndef DOTR_CAMPAIGN_SCENE_H
#define DOTR_CAMPAIGN_SCENE_H
#include "resident.h"
typedef struct { int scene, step, zoom, cloud, camera_mode; unsigned spin, frame; bool reached_next; } campaign_scene_t;
typedef struct { float x[4],y[4],u[4],v[4]; unsigned color; } c400_quad_t;
typedef struct {float x[4],y[4],z[4],u[4],v[4];uint32_t color[4];} c401_quad_t;
void c401_init(unsigned seed);
void c401_prepare(void);
void c401_reset(void);
void c401_tick(void);
bool c401_active(void);
bool c401_quad(unsigned index,c401_quad_t *out);
unsigned c401_flash_alpha(void);
float c401_light_intensity(void);
void campaign_scene_init(void);
void campaign_scene_shutdown(void);
void campaign_scene_tick(bool narration_done);
void campaign_scene_elapsed(unsigned microseconds);
void campaign_scene_dialogue(unsigned id);
void campaign_scene_resume_allegiance(void);
void campaign_scene_map_entry(void);
const campaign_scene_t *campaign_scene(void);
void c400_init(unsigned seed);
void c400_reset(void);
bool c400_active(void);
void c400_tick(bool descending);
bool c400_quad(unsigned index,c400_quad_t *out);
int campaign_selftest(void);
#endif
