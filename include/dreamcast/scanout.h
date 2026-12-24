#ifndef DOTR_DREAMCAST_SCANOUT_H
#define DOTR_DREAMCAST_SCANOUT_H

/* Renderer boundary. The buffer base and format identify a game surface,
 * not a PVR address or a KOS pixel-format enum. The renderer must resolve
 * that surface and apply the requested display-circuit blend (not a brightness scale). */
void dotr_set_scanout(int width, int height, int buffer_base, int format, int blend);

/* Consumes the bounded game packet synchronously; no pointer into the caller's
 * stack may survive return. Real render submission is a separate provider. */
void dotr_submit_clear_packet(const void *packet, unsigned bytes);
#ifdef DOTR_TEST_BOOT_REFERENCE
int dotr_hsync_count(void);
void dotr_hsync_reset(int crt_mode);
#endif
void dotr_wait_vblank(void);

/* The packet-driven open is for the legacy screen fixture. The game
 * uses dotr_native_display_open and shares the checked close path. */
int dotr_display_open(const void *packet, unsigned bytes);
int dotr_display_close(void);
/* Game-thread close: 1 released, 0 awaiting retirement, negative fatal. */
int dotr_display_close_status(void);
int dotr_display_flip(const void *db,int frame,int focus,const void *list,unsigned bytes);
__attribute__((noreturn)) void dotr_frame_rejected(int frame,const void *list,unsigned bytes);
int dotr_display_get_depth(unsigned *z);
int dotr_display_clear(const void *packet, unsigned bytes);
int dotr_display_present(int width, int height, int base, int psm, int blend);
int dotr_display_read_page(unsigned page,unsigned x,unsigned y,unsigned *pixel);

int dotr_card_service_ready(void);
int dotr_stop_screen(void);

#ifdef DOTR_TEST_BOOT_REFERENCE
int dotr_start_screen(int mode,int color,int depth,int size,int flags);
/* Initialize the logical screen record only, without starting a device. */
int dotr_init_screen_layout(int mode, int color_format, int depth_format);
#endif
#endif
