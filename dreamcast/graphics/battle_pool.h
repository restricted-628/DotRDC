#ifndef DOTR_BATTLE_POOL_H
#define DOTR_BATTLE_POOL_H
#include "retained_field.h"
#include "dreamcast/duel_card_draw.h"
int dotr_c_scene_begin(dotr_field_packet_buffer_t *out, float x, float y, unsigned selector,
                       dotr_duel_effect_cards_t *cards);

/* Single battle owner. Service before any authored draw; close only
 * after the arena has drained all retained frames. */
int dotr_battle_pool_service(uint32_t medium, unsigned needed);
int dotr_battle_pool_close(void);
int dotr_battle_pool_begin(dotr_field_packet_buffer_t *out, float x, float y);
int dotr_battle_billboard_begin(dotr_field_packet_buffer_t *out, float x, float y);
int dotr_battle_sway_begin(dotr_field_packet_buffer_t *out, float x, float y);
int dotr_battle_weather_begin(dotr_field_packet_buffer_t *out, float x, float y, unsigned selector);
int dotr_battle_arc_begin(dotr_field_packet_buffer_t *out, float x, float y, unsigned selector);
int dotr_battle_fountain_begin(dotr_field_packet_buffer_t *out, float x, float y, unsigned selector);
int dotr_battle_orbit_begin(dotr_field_packet_buffer_t *out, float x, float y, unsigned selector);
int dotr_battle_burst_begin(dotr_field_packet_buffer_t *out, float x, float y, unsigned selector);
int dotr_battle_jitter_begin(dotr_field_packet_buffer_t *out, float x, float y);
int dotr_battle_emitter_begin(dotr_field_packet_buffer_t *out, float x, float y, unsigned selector);
int dotr_battle_ripple_begin(dotr_field_packet_buffer_t *out, float x, float y);
/* Extract earlier key-zero draws at the synchronous snapshot boundary. */
int dotr_battle_pool_flare_tail(dotr_field_packet_buffer_t *tail);
int dotr_battle_pool_finish(int invocation);
/* Read only immediately after a successful finish. */
bool dotr_battle_pool_has_history(void);
uint32_t dotr_c_scene_history(float rect[4]);
void dotr_battle_particle_record(unsigned texture, unsigned blend, unsigned mode,
    unsigned frame, unsigned rotation, unsigned rgba, unsigned xy, unsigned depth,
    unsigned order, float half);
#endif
