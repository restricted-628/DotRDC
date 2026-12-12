/* The game still builds VIF/GIF scene descriptions. They are input data for
 * the native renderer, never instructions for a Dreamcast DMA channel. */
#ifdef DOTR_DREAMCAST
#include "common.h"
#include "../vif_packet_builder.inc"
#include "../../render/rhzsort.inc"

#ifdef DOTR_DC_LEGACY_SCREEN_TEST
/* Renderer-owned logical tag (16 bytes) and adjacent builder descriptor;
 * unlike the PS2 BSS addresses, these are native relocatable objects. */
_Alignas(16) Q128_0020F290 D_00325EF0;
_Alignas(16) u8 D_00325F00[0x20];
#else
/* Model-shot packet callbacks still need this data constructor. The screen
 * test links libdev separately; never bring its device code into the game. */
#include "../clear_packet.inc"
#endif
#endif
