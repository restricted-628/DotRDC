/* Native NTSC-U movie handoff. Prepared SFDs, not renamed PSS payloads. */
#include <kos.h>
#include <arch/mmu.h>
#include <dc/cache.h>
#include <dc/memory.h>
#include <dc/sound/stream.h>
#include <kosdec/sfd_playback.h>
#include <kosdec/sfd_system.h>
#if __has_include(<kosdec/dotr_opening.h>)
#include <kosdec/dotr_opening.h>
#endif
#include <malloc.h>
#include <errno.h>
#include <string.h>
#include "dreamcast/pad.h"
#include "dreamcast/sound_transition.h"
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
#include "dreamcast/movie_workers.h"
#endif

extern int dotr_display_movie(const uint8_t *,const uint8_t *,const uint8_t *,unsigned,unsigned);
extern int dotr_display_movie_ready(void);
extern int dotr_display_movie_finish(void);

enum {
    movie_ram_base = 0x8c000000,
    movie_stock_ram_bytes = 16 * 1024 * 1024,
    movie_cache_line_bytes = 32,
    movie_cache_color = 1u << 25,
    movie_decoder_va = 0x0e000000,
    movie_page_bytes = 64 * 1024,
    movie_max_pages = 61, /* Reserve KOS's two SQ entries and a replacement entry. */
    opening_spool_bytes = 1024 * 1024
};

struct movie_decoder_storage {
    void *backing;
    void *view;
    size_t bytes;
    bool owns_lock;
    bool restore_oix;
    bool translated;
    bool mmu_owned;
};

static bool movie_cache_owned;

static void movie_decoder_close(struct movie_decoder_storage *storage) {
    if(!storage->owns_lock)
        return;

    /* All decoder and presentation users must already have retired. */
    if(storage->view)
        dcache_purge_range((uintptr_t)storage->view, storage->bytes);
    if(storage->restore_oix)
        cache_write_ccr(CCR_OIX, 0);
    if(storage->mmu_owned)
        mmu_shutdown_basic();
    free(storage->backing);
    *storage=(struct movie_decoder_storage){0};
    int irq = irq_disable();
    movie_cache_owned = false;
    irq_restore(irq);
}

static int movie_cache_begin(struct movie_decoder_storage *storage) {
    int irq = irq_disable();
    bool already_owned = movie_cache_owned;
    movie_cache_owned = true;
    irq_restore(irq);
    if(already_owned)
        return EBUSY;
    storage->owns_lock = true;

    volatile const uint32_t *ccr = (volatile const uint32_t *)0xff00001c;
    uint32_t saved_ccr = *ccr;
    if(mmu_enabled() || (saved_ccr & CCR_ORA) || !(saved_ccr & CCR_OCE))
        return ENOTSUP;

    if(!(saved_ccr & CCR_OIX)) {
        cache_write_ccr(CCR_OIX, CCR_OIX);
        storage->restore_oix = true;
    }

    uint32_t mcr = *(volatile const uint32_t *)0xff800014;
    uint32_t bcr1 = *(volatile const uint32_t *)0xff800000;
    unsigned amx = (mcr >> 3) & 7u;
    unsigned dram = (bcr1 >> 2) & 7u;
    if(!(*ccr & CCR_OIX) || ((mcr >> 7) & 3u) || (dram != 2 && dram != 3))
        return ENOTSUP;
    if((amx == 2 || amx == 4) && HW_MEMSIZE == movie_stock_ram_bytes)
        return 0;
    if(amx != 3 || HW_MEMSIZE != 2 * movie_stock_ram_bytes || mmu_cxt_current ||
       (*(volatile const uint32_t *)0xff000000 & 255u))
        return ENOTSUP;

    storage->translated = true;
    return 0;
}

static int movie_decoder_allocate(struct movie_decoder_storage *storage,
                                  size_t bytes, size_t alignment) {
    const size_t granularity = storage->translated ? movie_page_bytes : movie_cache_line_bytes;
    if(!bytes || bytes > (storage->translated ? movie_max_pages * movie_page_bytes :
                                              movie_stock_ram_bytes))
        return EINVAL;
    if(alignment < granularity)
        alignment = granularity;
    storage->bytes = (bytes + granularity - 1) & ~(granularity - 1);
    storage->backing = memalign(alignment, storage->bytes);
    if(!storage->backing)
        return ENOMEM;

    uintptr_t backing = (uintptr_t)storage->backing;
    uintptr_t end = (uintptr_t)movie_ram_base + HW_MEMSIZE;
    if(backing < movie_ram_base || backing >= end ||
       storage->bytes > end - backing)
        return EFAULT;

    /* Transfer exclusive CPU use from the heap view to the A25 view. */
    volatile uint32_t *probe = storage->backing;
    probe[0] = 0x731ae902u;
    probe[1] = 0x5ce843bdu;
    dcache_purge_range(backing, storage->bytes);
    if(storage->translated) {
        const uintptr_t physical = backing & MEM_AREA_CACHE_MASK;
        mmu_init_basic();
        storage->mmu_owned = true;
        for(size_t offset = 0; offset < storage->bytes; offset += movie_page_bytes) {
            if(mmu_page_map_static(movie_decoder_va + offset, physical + offset,
                                   PAGE_SIZE_64K, MMU_KERNEL_RDWR, true))
                return errno ? errno : EIO;
        }
        storage->view = (void *)movie_decoder_va;
    } else {
        storage->view = (void *)(backing | movie_cache_color);
    }
    probe = storage->view;
    if(probe[0] != 0x731ae902u || probe[1] != 0x5ce843bdu)
        return EIO;
    return 0;
}

#ifdef KOSDEC_DOTR_OPENING
static uint64_t movie_clock_us(void) {
    uint32_t seconds, micros;
    timer_us_gettime(&seconds,&micros);
    return ((uint64_t)seconds * 1000000u) + micros;
}
#endif

static const char *movie_path(const char *name) {
    if(!name) return NULL;
    const char *leaf=strrchr(name,'/');
    leaf=leaf ? leaf+1 : name;
    if(!strcmp(leaf,"OPMV_US.PSS")) return "/cd/MOVIE/OPMV_US.SFD";
    if(!strcmp(leaf,"EDMV_A5.PSS")) return "/cd/MOVIE/EDMV_A5.SFD";
    if(!strcmp(leaf,"EDMV_C5.PSS")) return "/cd/MOVIE/EDMV_C5.SFD";
    return NULL;
}

int dotr_movie_play(const char *name,int audio,int allow_skip,bool use_indexed_decoder) {
    const char *file=movie_path(name);
    if(!file) { errno=EINVAL; return -1; }
    struct movie_decoder_storage decoder={0};
    struct kosdec_sfd_title_storage area={0};
    struct kosdec_sfd_playback_parts parts={0};
    struct kosdec_sfd_system fields={0};
    unsigned last=0,held=0,shown=0;
    int error=0,hook=0,created=0;
    void *video_spool=NULL;
    bool small_opening=false;
    bool frame_posted=false;
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    if(dotr_movie_workers_begin(audio!=0)<0)
        return -1;
#endif
#ifdef KOSDEC_DOTR_OPENING
    small_opening=!strcmp(file,"/cd/MOVIE/OPMV_US.SFD");
#endif

    if(use_indexed_decoder) {
        error=movie_cache_begin(&decoder);
        if(error==ENOTSUP) {
            /* Unrecognized or already-owned cache configurations use canonical storage. */
            movie_decoder_close(&decoder);
            error=0;
        } else if(error) goto end;
    }
    const struct kosdec_sfd_playback_config config={
        .title={.profile=small_opening ? KOSDEC_SFD_PICTURE_320X240 : KOSDEC_SFD_PICTURE_640X480,
                .video_coded_bytes=131072,
                .input_queue_bytes=32768,.picture_slots=4,.expose_audio=true,
                .external_decoder=decoder.owns_lock},
        .audio_coded_bytes=4096,.pcm_frames=small_opening ? 32768 : 12288,.ring_frames=8192,
        .cadence=vid_mode->cable_type==CT_VGA ? KOSDEC_SFD_VSYNC_VGA :
                 vid_mode->flags & VID_PAL ? KOSDEC_SFD_VSYNC_PAL : KOSDEC_SFD_VSYNC_NTSC
    };
    struct kosdec_sfd_workspace_requirements req;
    if(!kosdec_sfd_playback_measure(&config,&req)) {error=EINVAL; goto end;}
    area.memory=memalign(req.alignment,req.bytes);
    area.bytes=req.bytes;
    if(!area.memory) {error=ENOMEM; goto end;}
    if(small_opening && audio && !(video_spool=malloc(opening_spool_bytes))) {
        error=ENOMEM;
        goto end;
    }
    if(decoder.owns_lock) {
        error=movie_decoder_allocate(&decoder,req.decoder_bytes,req.decoder_alignment);
        if(error) goto end;
        area.decoder_memory=decoder.view;
        area.decoder_bytes=decoder.bytes;
    }
    if(!kosdec_sfd_playback_workspace_init(&area,&config,NULL,&parts)) {error=EINVAL; goto end;}
    created=1;
    if(!kosdec_sfd_playback_set_audio_enabled(parts.playback,audio!=0)) {error=EINVAL; goto end;}
    if(audio && dotr_sound_stream_init()<0) {error=errno ? errno : EIO; goto end;}
    if((error=kosdec_sfd_system_init(&fields))) goto end;
    hook=1;
    if(kosdec_sfd_player_start_file(parts.title.player,file)!=KOSDEC_SFD_PLAYER_OK) {
        error=errno ? errno : EIO; goto end;
    }
#ifdef KOSDEC_DOTR_OPENING
    if(small_opening && audio &&
       (!dotr_sfd_opening_bind(parts.playback,movie_clock_us,video_spool,opening_spool_bytes) ||
        !kosdec_sfd_playback_set_adaptive_sync(parts.playback,true,0))) {
        error=EINVAL;
        goto end;
    }
#endif
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    dotr_movie_workers_enable_video(parts.title.player);
#endif
    while(!kosdec_sfd_playback_finished(parts.playback)) {
        if((error=kosdec_sfd_system_service_playback(&fields,parts.playback))) break;
        const int display_ready=dotr_display_movie_ready();
        if(display_ready<0 && errno!=EAGAIN) {
            error=errno ? errno : EIO;
            break;
        }
        if(!display_ready && frame_posted) {
            frame_posted=false;
            ++shown;
        }
        struct dotr_pad_sample pad;
        held=dotr_pad_sample(0,&pad) ? pad.buttons : 0;
        if(allow_skip && shown>10 && (held & ~last & 0x8e0)) break;
        last=held;
        if(display_ready<0) { thd_pass(); continue; }
        struct kosdec_sfd_mpeg_frame frame;
        enum kosdec_sfd_present_result r=kosdec_sfd_present_pull(parts.title.present,&frame);
        if(r==KOSDEC_SFD_PRESENT_FRAME || r==KOSDEC_SFD_PRESENT_UNTIMED) {
            if(frame.profile!=config.title.profile) error=EINVAL;
            else if(dotr_display_movie(frame.y,frame.cb,frame.cr,small_opening ? 320 : 640,
                                       small_opening ? 224 : 448)<0) error=errno ? errno : EIO;
            if(kosdec_sfd_present_release(parts.title.present)!=KOSDEC_SFD_PRESENT_OK) error=EIO;
            if(error) break;
            frame_posted=true;
        } else if(r==KOSDEC_SFD_PRESENT_EMPTY || r==KOSDEC_SFD_PRESENT_NO_CLOCK ||
                  r==KOSDEC_SFD_PRESENT_EARLY) thd_pass();
        else {error=EIO; break;}
    }
end:
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    if(dotr_movie_workers_finish()<0)
        arch_panic("DotR: movie decoder workers did not retire");
#endif
    /* Never return to a caller that can restart sound, or free a workspace,
       while a device or field callback can still refer to it. */
    if(created && kosdec_sfd_playback_destroy(&parts,2000))
        arch_panic("DotR: movie playback owner did not retire");
    if(hook && kosdec_sfd_system_finish(&fields))
        arch_panic("DotR: movie field hook did not retire");
    if(dotr_display_movie_finish()<0 && !error)
        error=errno ? errno : EIO;
    free(video_spool);
    movie_decoder_close(&decoder);
    free(area.memory);
    if(error) { printf("DotR: %s playback error %d\n",file,error); errno=error; return -1; }
    return (int)held;
}
