#include "title_media.h"
#include "title_rose_ranges.generated.h"
#include "title_chunks.h"
#include "ready_texture_read.h"
#include <errno.h>

enum { CLOSED, TILES, BACKDROP, TEXTURE, GEOMETRY, READY };

static int cpu_extent(dotr_title_media_t *o,const char *path,size_t file_bytes,
                      const dotr_model_extent_t *extent,dotr_model_verify_t verify,
                      void *target,size_t capacity,const void **data,size_t *bytes) {
    if(!o->reader.destination) {
        const int status=dotr_model_begin(&o->reader,path,file_bytes,extent,
            target,capacity,verify,&o->read_generation);
        if(status<0) return status;
    }
    const int status=dotr_model_poll(&o->reader,o->read_generation);
    return status<0 ? status : dotr_model_acquire(&o->reader,o->read_generation,data,bytes);
}

static int release_cpu(dotr_title_media_t *o,int status) {
    const int retired=dotr_model_release(&o->reader,o->read_generation);
    if(status==-EAGAIN || retired==-EAGAIN) return -EBUSY;
    return status<0 ? status : retired;
}

static int poll_tiles(dotr_title_media_t *o,dotr_model_verify_t verify) {
#ifdef DOTR_SCENE_BANKS
    (void)verify;
    int status = dotr_scene_bank_step(&o->writer, &dotr_bank_title, o->assets.surfaces,
        DOTR_TITLE_SURFACES, o->assets.palette, sizeof(o->assets.palette));
    if(status) return status;
    /* Keep the title generation and slice checks, but only publish once
       every surface and both palette banks have been authenticated. */
    for(; o->next_chunk < sizeof(title_chunks)/sizeof(*title_chunks); ++o->next_chunk) {
        const dotr_title_chunk_t *part = &title_chunks[o->next_chunk];
        status = dotr_title_assets_received(&o->assets, o->generation, o->medium,
            part->member, part->destination_offset, part->extent.logical_bytes);
        if(status) return status;
    }
    return 0;
#else
    const dotr_title_chunk_t *chunk=&title_chunks[o->next_chunk];
    const size_t bytes=chunk->extent.logical_bytes;
    int status;
    if(o->direct.request) {
        status=dotr_ready_texture_poll(&o->direct,&chunk->extent);
    } else {
        void *target;
        size_t capacity;
        status=dotr_title_assets_target(&o->assets,o->generation,o->medium,chunk->member,
            chunk->destination_offset,bytes,&target,&capacity);
        if(status<0) return status;
        if(chunk->member) {
            status=dotr_ready_texture_begin(&o->direct,"/cd/UI/TITLE.PVR",title_package_bytes,
                                             &chunk->extent,target,capacity);
            return !status || status==-EBUSY ? -EAGAIN : status;
        }
        const void *data;
        size_t length;
        status=cpu_extent(o,title_package_path,title_package_bytes,&chunk->extent,verify,
                          target,capacity,&data,&length);
        if(status<0) return status;
        status=release_cpu(o,data==target && length==bytes ? 0 : -EIO);
    }
    if(!status)
        status=dotr_title_assets_received(&o->assets,o->generation,o->medium,chunk->member,
                                           chunk->destination_offset,bytes);
    if(status<0) return status;
    return ++o->next_chunk < sizeof(title_chunks)/sizeof(*title_chunks) ? -EAGAIN : 0;
#endif
}

static int poll_rose_texture(dotr_title_media_t *o) {
    /* Storage verified the two rose surface extents are byte-identical. */
    const dotr_model_extent_t *extent=&model_members[0].extent;
    if(!o->direct.request) {
        if(!o->texture.vram && pvr_txr_surface_alloc(&o->texture,128,64,PVR_TXR_SURFACE_ARGB1555,
                                                    PVR_TXR_SURFACE_TWIDDLED,false)<0)
            return errno ? -errno : -ENOMEM;
        const int status=dotr_ready_texture_begin(&o->direct,"/cd/MODEL/TROSES.BIN",model_package_bytes,
                                                  extent,o->texture.vram,o->texture.capacity);
        return !status || status==-EBUSY ? -EAGAIN : status;
    }
    return dotr_ready_texture_poll(&o->direct,extent);
}

static int poll_rose_geometry(dotr_title_media_t *o,dotr_model_verify_t verify) {
    const void *data;
    size_t bytes;
    /* The pair copies the mesh and releases its loan before the first RTT
     * resolve can use the aligned sample buffer. */
    int status=cpu_extent(o,"MODEL/TROSES.BIN",model_package_bytes,&model_members[2].extent,
                          verify,o->roses.samples,sizeof(o->roses.samples),&data,&bytes);
    if(status<0) return status;
    status=release_cpu(o,dotr_rose_pair_open(&o->pair,data,bytes));
    if(status<0) return status;
    status=dotr_rose_layers_open(&o->roses,&o->texture);
    return status==-EAGAIN ? -EBUSY : status;
}


int dotr_title_media_poll(dotr_title_media_t *o,uint32_t medium,unsigned bank,
                          bool need_roses,dotr_model_verify_t verify) {
    if (!o || !verify || bank>2) return -EINVAL;
    if (o->closing) return -EBUSY;
    if (o->failure) return o->failure;
    int status=0;
    if (o->phase==CLOSED) {
        status=dotr_title_assets_begin(&o->assets,medium,bank,&o->generation);
        if (status<0) return status;
        o->medium=medium;
        o->phase=TILES;
        o->next_chunk=0;
    }
    if (medium!=o->medium) status=-ESTALE;
    if (bank!=o->assets.first_bank) status=-EBUSY;
    if (!status && o->phase==TILES) {
        status=poll_tiles(o,verify);
        if (!status) {
            status=dotr_title_assets_commit(&o->assets,o->generation,medium);
            if (status==-EAGAIN) status=-EBUSY;
        }
        if (!status) o->phase=BACKDROP;
    }
    if (!status && o->phase==BACKDROP && need_roses) o->phase=TEXTURE;
    if(!status && o->phase==TEXTURE) {
        status=poll_rose_texture(o);
        if(!status) o->phase=GEOMETRY;
    }
    if(!status && o->phase==GEOMETRY) {
        status=poll_rose_geometry(o,verify);
        if(!status) o->phase=READY;
    }
    if (status<0 && status!=-EAGAIN) o->failure=status;
    return status;
}

int dotr_title_media_close(dotr_title_media_t *o) {
    if (!o) return -EINVAL;
    if (o->phase==CLOSED) return 0;
    o->closing=true;
    int status;
#ifdef DOTR_SCENE_BANKS
    status = dotr_scene_bank_drain(&o->writer);
    if(status) return status;
#endif
    if(o->direct.request) {
        dotr_vram_read_cancel(&o->direct);
        if(dotr_vram_read_poll(&o->direct,NULL)==-EAGAIN) return -EAGAIN;
    }
    if(o->reader.destination) {
        if(o->reader.leased) {
            status=dotr_model_release(&o->reader,o->read_generation);
        } else {
            status=dotr_model_cancel(&o->reader,o->read_generation);
            if(status<0 && status!=-EALREADY) return status;
            status=dotr_model_discard(&o->reader,o->read_generation);
        }
        if(status<0) return status==-EBUSY ? -EAGAIN : status;
    }
    status=dotr_rose_layers_close(&o->roses);
    if (status<0) return status;
    status=dotr_title_assets_close(&o->assets,o->generation);
    if (status<0) return status;
    if (o->texture.vram) pvr_txr_surface_release(&o->texture);
    o->pair.ready=false;
    o->failure=0;
    o->closing=false;
    o->phase=CLOSED;
    return 0;
}
