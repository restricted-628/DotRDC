#ifndef DOTR_B023_MATERIAL_H
#define DOTR_B023_MATERIAL_H
#include "battle_gust.h"
#include <dc/pvr.h>

/* Borrow the verified model-102/slot-0 surface. The caller must reserve
 * and activate this palette and retain both through the matching render. */
typedef struct { pvr_sprite_hdr_t cell[8]; uint32_t palette[256]; } dotr_b023_material_t;
typedef struct { pvr_sprite_hdr_t header; pvr_sprite_txr_t sprite; } dotr_b023_packet_t;

int dotr_b023_bind(dotr_b023_material_t *,const pvr_txr_surface_t *,unsigned bank,
                   const uint32_t palette[256]);
/* A complete 96-byte ordered run. Enqueue at quad->order, not per cell. */
int dotr_b023_packet(const dotr_b023_material_t *,const dotr_battle_gust_quad_t *,
                     float origin_x,float origin_y,dotr_b023_packet_t *);
#endif
