/* One native SFD, one audio clock. SzGame parks game disc and sound service
 * for the entire call. The renderer owns every PVR operation and ticket. */
#include <kos.h>
#include <dc/pvr_image.h>
#include "dreamcast/scanout.h"
#include <arch/stack.h>
#include <kos/mm.h>
#include <kosdec/adx_auto.h>
#include <kosdec/sfd_queue.h>
#include <kosdec/sfd_disc_file.h>
#include <errno.h>
#include <malloc.h>
#include "dreamcast/movie.h"
#include "dreamcast/pad.h"
#include "dreamcast/sound_transition.h"

extern int dotr_display_movie_open(unsigned, unsigned, bool);
extern int dotr_display_movie_finish(void);

enum { WIDTH = DOTR_GAME_WIDTH, HEIGHT = DOTR_GAME_HEIGHT, WAIT_MS = 5000, RATE = 32000,
       BLOCKS = WIDTH * HEIGHT / 256 };

struct movie {
    struct kosdec_sfd_system system;
    struct kosdec_sfd_playback_parts parts;
    struct kosdec_sfd_title_storage area;
    struct kosdec_sfd_queue *queue;
    struct kosdec_adx_auto service;
    struct kosdec_sfd_display_gate gate;
    void *memory, *source, *staging;
    pvr_txr_surface_t texture;
    _Alignas(32) pvr_image_packet_t quad;
    pvr_render_ticket_t pending;
    bool clock, allocated, running, paced, short_hold;
    unsigned displayed, previous_field;
};

/* VBlank and the SDK's 2 ms timer service the decoder independently of
 * presentation. The game ADX producer is retired before this worker starts. */
static int visit(void *context, bool field) {
    struct movie *m = context;
    if(kosdec_sfd_queue_visit(m->queue, field) < 0)
        return -1;
    int error = kosdec_sfd_system_service_audio(&m->system, m->parts.playback);
    if(error) {
        errno = error;
        return -1;
    }
    return 0;
}

static int failure(void) {
    return errno ? errno : EIO;
}

static int start(struct movie *m, const char *path, bool audio) {
    vid_mode_t mode;
    if(vid_get_mode(&mode) || (audio && dotr_sound_stream_init() < 0))
        return failure();
    int rc = kosdec_sfd_system_init(&m->system);
    if(rc)
        return rc;
    m->clock = true;
    struct kosdec_sfd_playback_config config = {
        .title = {.video_coded_bytes = 98304, .expose_audio = true, .profile = KOSDEC_SFD_PICTURE_640X448,
                  .input_queue_bytes = 65536},
        .audio_coded_bytes = 65536, .pcm_frames = 65536, .ring_frames = 20480,
        .cadence = mode.cable_type == CT_VGA ? KOSDEC_SFD_VSYNC_VGA :
                   (mode.flags & VID_PAL) ? KOSDEC_SFD_VSYNC_PAL : KOSDEC_SFD_VSYNC_NTSC
    };
    size_t size = kosdec_sfd_disc_file_workspace_size();
    size_t bytes = kosdec_sfd_queue_bytes(KOSDEC_SFD_PICTURE_640X448);
    m->memory = memalign(32, bytes);
    m->source = malloc(size);
    m->staging = memalign(32, 32768);
    if(!m->memory || !m->source || !m->staging)
        return ENOMEM;
    /* Use available scene RAM for lookahead. Leave room for the file,
     * service thread and DMA requests even after a fragmented scene. */
    const uintptr_t limit = _arch_mem_top - THD_KERNEL_STACK_SIZE;
    const uintptr_t brk = (uintptr_t)mm_sbrk(0);
    const size_t unused = brk < limit ? limit - brk : 0;
    const struct mallinfo heap = mallinfo();
    const size_t available = unused + heap.fordblks;
    const size_t reserve = 192 * 1024;
    struct kosdec_sfd_workspace_requirements work;
    for(unsigned slots = 20; slots >= 4; --slots) {
        config.title.picture_slots = slots;
        if(!kosdec_sfd_playback_measure(&config, &work))
            return EINVAL;
        /* Free blocks can be fragmented. Reject impossible sizes before
         * asking malloc to grow the heap. Retry only for contiguity. */
        if(work.bytes + reserve > available)
            continue;
        m->area.memory = memalign(work.alignment, work.bytes);
        if(m->area.memory)
            break;
    }
    if(!m->area.memory)
        return ENOMEM;
    m->area.bytes = work.bytes;
    if(!kosdec_sfd_playback_workspace_init(&m->area, &config, NULL, &m->parts))
        return EINVAL;
    m->queue = kosdec_sfd_queue_init(m->memory, bytes, KOSDEC_SFD_PICTURE_640X448, &m->system, &m->parts);
    if(!m->queue || kosdec_sfd_queue_pack_yuv420(m->queue))
        return EINVAL;
    m->paced = audio && config.cadence != KOSDEC_SFD_VSYNC_PAL;
    rc = m->paced ? kosdec_sfd_queue_prerender(m->queue, 3, 4800)
                  : kosdec_sfd_queue_configure(m->queue, 3, 0);
    if(rc)
        return rc;
    if(!audio && !kosdec_sfd_playback_set_audio_enabled(m->parts.playback, false))
        return EINVAL;
    struct kosdec_sfd_disc_file *file =
        kosdec_sfd_disc_file_init(m->source, size, m->staging, 32768, WAIT_MS);
    if(!file || kosdec_sfd_player_start_disc_file(m->parts.title.player, file, path)
                != KOSDEC_SFD_PLAYER_OK)
        return failure();
    if(audio && !kosdec_sfd_playback_set_adaptive_sync(m->parts.playback, true, 4500))
        return EINVAL;
    pvr_txr_set_stride(WIDTH);
    if(pvr_txr_surface_alloc(&m->texture, WIDTH, HEIGHT, PVR_TXR_SURFACE_YUV422,
                             PVR_TXR_SURFACE_STRIDE, false) < 0)
        return failure();
    m->allocated = true;
    /* The same strided surface is reused for every picture. Build its
     * opaque, point-sampled strip once, preserving the original material. */
    const unsigned w = pvr_image_extent(m->texture.width);
    const unsigned h = pvr_image_extent(m->texture.height);
    const uint32_t format = pvr_txr_surface_pvr_format(&m->texture);
    if(format == UINT32_MAX)
        return failure();
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c, PVR_LIST_OP_POLY, format, w, h, m->texture.vram, PVR_FILTER_NONE);
    c.gen.culling = PVR_CULLING_NONE;
    pvr_poly_compile(&m->quad.header, &c);
    pvr_image_point_t corners[4];
    pvr_image_rect(corners, 0, (480 - HEIGHT) / 2, WIDTH, HEIGHT, 1,
                   0, 0, WIDTH, HEIGHT, 0xffffffff, 0);
    pvr_image_vertices(m->quad.vertices, corners, 1.0f / w, 1.0f / h, 0);
    printf("DotR SFD %s slots=%u PCM=%d work=%u queue=%u\n", path,
           (unsigned)config.title.picture_slots, audio, (unsigned)work.bytes, (unsigned)bytes);
    if(kosdec_adx_auto_start(&m->service, visit, m, 2) < 0)
        return failure();
    m->running = true;
    return 0;
}

static int displayed(struct movie *m) {
    if(!m->pending.id)
        return 0;
    if(pvr_render_ticket_wait(&m->pending, PVR_RENDER_STAGE_DISPLAYED, WAIT_MS) < 0)
        return failure();
    unsigned field = pvr_get_vbl_count();
    m->short_hold = m->displayed && field - m->previous_field == 1;
    m->previous_field = field;
    ++m->displayed;
    if(m->displayed == 1 || !(m->displayed & 1023u))
        printf("DotR SFD on screen=%u audio position=%lu field=%u\n",
               m->displayed, (unsigned long)kosdec_sfd_queue_audio_position(m->queue), field);
    m->pending = (pvr_render_ticket_t){0};
    return 0;
}

static int present(struct movie *m, struct kosdec_sfd_picture *pic) {
    struct kosdec_sfd_display_gate next = {0};
    const void *pixels;
    size_t bytes;
    int error = kosdec_sfd_picture_yuv420_view(pic, &pixels, &bytes);
    if(!error && bytes != BLOCKS * 384)
        error = EINVAL;
    if(!error && m->paced)
        error = kosdec_sfd_picture_gate(pic, 0, &next);
    if(!error && m->pending.id &&
       pvr_render_ticket_wait(&m->pending, PVR_RENDER_STAGE_COMPLETE, WAIT_MS) < 0)
        error = failure();
    pvr_txr_request_t *request = NULL;
    if(!error && pvr_txr_surface_yuv_upload_async(&m->texture, PVR_TXR_YUV420,
                                                  pixels, bytes, &request) < 0)
        error = failure();
    if(!error) {
        /* The preceding scene no longer samples this surface. Overlap its
         * display wait with the upload, retaining the RAM loan through DMA. */
        error = displayed(m);
        pvr_txr_request_status_t done;
        if(pvr_txr_request_wait(request, WAIT_MS, &done) < 0 || done.completed_macroblocks != BLOCKS)
            error = EIO;
        if(pvr_txr_request_destroy(request) < 0)
            arch_panic("DotR: SFD DMA still owns picture");
    }
    if(kosdec_sfd_queue_release(pic))
        arch_panic("DotR: SFD loan did not retire");
    if(error)
        return error;
    if(pvr_wait_ready() < 0)
        return failure();
    pvr_scene_begin();
    if(m->paced) {
        m->gate = next;
        m->gate.catch_up_frames = m->short_hold ? (RATE+29)/30 : (RATE+59)/60;
        if(pvr_scene_set_present_gate(kosdec_sfd_display_ready, &m->gate) < 0)
            error = failure();
    }
    if(pvr_list_begin(PVR_LIST_OP_POLY) < 0)
        error = failure();
    else {
        if(pvr_prim(&m->quad, sizeof(m->quad)) < 0)
            error = failure();
        if(pvr_list_finish() < 0)
            error = failure();
    }
    if(pvr_scene_finish_tracked(&m->pending) < 0)
        arch_panic("DotR: untracked SFD render");
    return error;
}

static int close_movie(struct movie *m, bool interrupted) {
    if(interrupted && m->paced && m->pending.id)
        pvr_scene_set_present_gate(NULL, NULL);
    int error = displayed(m);
    if(error) {
        pvr_scene_set_present_gate(NULL, NULL);
        if(displayed(m))
            arch_panic("DotR: SFD display did not retire");
    }
    if(m->running) {
        struct kosdec_adx_auto_status status;
        if(kosdec_adx_auto_stop(&m->service, &status))
            arch_panic("DotR: SFD service did not retire");
        if(!error && status.failures)
            error = status.first_error ? status.first_error : EIO;
        struct kosdec_sfd_audio_stream_status a = {0};
        kosdec_sfd_audio_stream_get_status(m->parts.stream, &a);
        printf("DotR SFD displayed=%u skipped=%lu frames=%lu starved=%lu interrupted=%d\n",
               m->displayed, (unsigned long)kosdec_sfd_player_skipped_pictures(m->parts.title.player),
               (unsigned long)a.source_frames, (unsigned long)a.starved_frames, interrupted);
    }
    if(m->parts.playback && kosdec_sfd_playback_destroy(&m->parts, WAIT_MS))
        arch_panic("DotR: SFD file or audio still active");
    if(m->clock && kosdec_sfd_system_finish(&m->system))
        arch_panic("DotR: SFD field hook still active");
    if(m->allocated)
        pvr_txr_surface_release(&m->texture);
    free(m->area.memory);
    free(m->memory);
    free(m->staging);
    free(m->source);
    return error;
}

int dotr_movie_play_id(enum dotr_movie_id id, int audio, int allow_skip, bool transition) {
    const char *path = dotr_movie_path(id);
    if(!path) {
        errno = EINVAL;
        return -1;
    }
    if(dotr_display_movie_open(WIDTH, HEIGHT, transition) < 0)
        return -1;
    struct movie m = {0};
    struct dotr_pad_sample pad;
    unsigned skip = 0, last = 0;
    int error = start(&m, path, audio != 0);
    if(!error && allow_skip && dotr_pad_sample(0, &pad))
        last = pad.buttons;
    while(!error) {
        if(allow_skip && dotr_pad_sample(0, &pad)) {
            skip = pad.buttons & ~last & 0x8e0;
            last = pad.buttons;
            if(skip)
                break;
        }
        struct kosdec_sfd_queue_status state;
        error = kosdec_sfd_queue_status(m.queue, &state);
        if(error || (error = state.error) || (state.finished && !state.ready))
            break;
        struct kosdec_sfd_picture pic;
        error = kosdec_sfd_queue_acquire(m.queue, &pic);
        if(error == EAGAIN)
            error = kosdec_sfd_queue_wait(m.queue, WAIT_MS);
        else if(!error)
            error = present(&m, &pic);
    }
    int retired = close_movie(&m, error || skip);
    if(!error)
        error = retired;
    if(dotr_display_movie_finish() < 0 && !error)
        error = failure();
    if(error) {
        printf("DotR SFD failed errno=%d\n", error);
        errno = error;
        return -1;
    }
    return (int)skip;
}
