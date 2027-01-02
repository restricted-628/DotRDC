#ifndef DOTR_FILE_DISC_H
#define DOTR_FILE_DISC_H

#include <stdint.h>
/* The stable sector namespace is the original file map, never the FAD on
 * a newly authored CD. Paths are /cd-relative, with '/' separators and no
 * ISO version suffix. Generated from the owner's executable at build time. */
struct dotr_disc_file { const char *path; unsigned first, sectors; };
extern const struct dotr_disc_file dotr_disc_files[97];
int dotr_game_start_environment(void);
int dotr_file_can_wait(void);
int dotr_file_can_block(void);
int dotr_file_exact_idle(void);
/* Retire the admitted game read and park queued requests during FMV. */
int dotr_file_movie_enter(void);
void dotr_file_movie_leave(void);
int dotr_disc_mounted(void);
unsigned char *dotr_disc_env(const char *key);
int dotr_disc_open(const char *name);
int dotr_sound_file_exists(const char *name);
int dotr_disc_size(int fd);
/* Blocking cold metadata. Aligned whole sectors use strict GD DMA; other
 * byte ranges use VFS reads. No fallback after a direct-read error. */
int dotr_disc_read_prefix(const char *name, unsigned file_bytes, void *dst, unsigned bytes);
void dotr_disc_close(int fd);
/* Game-thread asset reads only. An exclusive descriptor is positioned by
 * the caller on every submission, including reads at offset zero. */
int dotr_asset_open(const char *relative);
void dotr_asset_release(int fd, int success);
void dotr_asset_shutdown(void);
/* Cold startup only, no other sound/G2 or latency-sensitive service.
 * Direct whole-sector wave allocation. Only exact success transfers ownership. */
int dotr_disc_load_wave(int fd,unsigned file_bytes,unsigned offset,unsigned bytes,unsigned *sound_offset);
void *dotr_disc_submit(int fd, unsigned offset, void *dst, unsigned bytes);
/* 0: still owned by driver; 1: retired with the full range; -1: retired error. */
int dotr_disc_retire(void *request, unsigned expected);
int dotr_disc_cancel(void *request);

/* One exact named-sector request in the ordinary game file queue. Offset,
 * length and the exact expected file size are file-relative, not LBAs.
 * Caller owns the aligned destination through the completion callback.
 * Completion runs after request destruction, fd release and queue retirement.
 * Its result is exact bytes on success or a negative errno. */
typedef void (*dotr_file_exact_complete_t)(void *context, uint32_t ticket, int result);
int dotr_file_read_exact_sectors(const char *path, unsigned file_bytes,
                                  unsigned offset, void *destination, unsigned bytes,
                                  dotr_file_exact_complete_t complete, void *context,
                                  uint32_t *ticket);
/* Request discard. An active transfer is asked to cancel; the completion
 * callback still owns final notification and the destination cannot be reused
 * until it runs. The request is scoped to its ticket, never a queue-slot pointer. */
int dotr_file_cancel_exact(uint32_t ticket);

/* A whole-file exact-name read with a queue-allocated, 32-byte-aligned
 * destination. A successful callback inherits that allocation through the
 * retired legacy record. Failure carries no transferable allocation. */
typedef void (*dotr_file_owned_complete_t)(void *request, int ok);
/* Merged model archives retain sector padding. Loose models and sidecars
 * use the full relative path and report logical bytes, not DMA padding. */
void *dotr_file_queue_model(const char *path,int owner,void *dst,int size,int offset,
                            int length,dotr_file_owned_complete_t cb,int arg);
/* Disc-relative RH2 bytes for the registry; never resolve a basename alias.
 * A NULL destination requests a DMA-aligned CPU backing, not a VRAM texture. */
void *dotr_file_queue_texture(const char *path,int category,void *dst,int size,
                              int offset,int length,dotr_file_owned_complete_t cb,void *item);
#ifdef DOTR_DATA_AFS
void *dotr_file_queue_actor_camera(unsigned physical, dotr_file_owned_complete_t cb, int arg);
void *dotr_file_queue_stage_camera(unsigned stage, dotr_file_owned_complete_t cb, int arg);
#else
void *dotr_file_queue_camera(const char *path,int offset,int bytes,
                             dotr_file_owned_complete_t cb,int arg);
#endif
/* Loose camera files share the game queue and the same four-digit name.
 * Completion transfers only a successful allocation, never the queue slot. */
void *dotr_file_queue_camera_number(unsigned number,dotr_file_owned_complete_t cb,int arg);
void *dotr_file_take_camera(void *request,int ok,unsigned *bytes);
void *dotr_file_queue_sound(const char *path,void *dst,int offset,int bytes,
                            dotr_file_owned_complete_t cb);
int dotr_file_read_exact_owned(const char *path, unsigned bytes, int owner,
                               dotr_file_owned_complete_t complete, int argument);
#ifdef DOTR_SECTL_AFS
/* Queue a checked named-sector range without occupying the singleton
 * exact-reader ticket. The ordinary queue owns a 32-byte aligned allocation
 * until successful completion transfers it to the legacy callback. On
 * failure the callback must not free that allocation. The returned request
 * remains the callback identity up to its ordinary retirement. */
void *dotr_file_queue_named_range(const char *path, unsigned file_bytes,
                                 unsigned offset, unsigned bytes, int owner,
                                 dotr_file_owned_complete_t complete, int argument);
#endif
unsigned dotr_disc_time_us(void);
#endif
