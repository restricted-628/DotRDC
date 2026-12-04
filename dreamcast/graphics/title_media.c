#include "title_media.h"
#include "title_rose_ranges.generated.h"
#include <dc/sq.h>
#include <errno.h>

enum { CLOSED, TILES, BACKDROP, TEXTURE, GEOMETRY, READY };

static int write_tile(void *owner,uint64_t generation,uint32_t medium,unsigned member,
                      size_t offset,const void *data,size_t bytes) {
    return dotr_title_assets_write(owner,generation,medium,member,offset,data,bytes);
}

static int upload_texture(pvr_txr_surface_t *texture,const void *data,size_t bytes) {
    if (pvr_txr_surface_alloc(texture,128,64,PVR_TXR_SURFACE_ARGB1555,
                              PVR_TXR_SURFACE_TWIDDLED,false)<0)
        return errno ? -errno : -ENOMEM;
    if (!sq_lock(texture->vram)) return errno ? -errno : -EIO;
    int status=pvr_txr_surface_upload_part(texture,0,data,bytes,PVR_TXR_TRANSFER_SQ);
    if (status<0) status=errno ? -errno : -EIO;
    sq_wait();
    sq_unlock();
    return status;
}

static int read_member(dotr_title_media_t *o,dotr_model_verify_t verify) {
    /* Storage verified both source textures byte-identical. Read one copy and
     * the checked geometry extent, then release each CPU lease after its use. */
    dotr_model_reader_t *reader=&o->io.reader;
    bool geometry=o->phase==GEOMETRY;
    if (!reader->destination) {
        const dotr_model_extent_t *extent=&model_members[geometry?2:0].extent;
        int status=dotr_model_begin(reader,"MODEL/TROSES.BIN",model_package_bytes,extent,
                                    o->staging,sizeof(o->staging),verify,&o->read_generation);
        if (status<0) return status;
    }
    int status=dotr_model_poll(reader,o->read_generation);
    if (status<0) return status;
    const void *data;
    size_t bytes;
    status=dotr_model_acquire(reader,o->read_generation,&data,&bytes);
    if (status<0) return status;
    status=geometry ? dotr_rose_pair_open(&o->pair,data,bytes) : upload_texture(&o->texture,data,bytes);
    int released=dotr_model_release(reader,o->read_generation);
    if (status<0) return status==-EAGAIN ? -EBUSY : status;
    if (released<0) return released;
    if (!geometry) {
        o->phase=GEOMETRY;
        return -EAGAIN;
    }
    status=dotr_rose_layers_open(&o->roses,&o->texture);
    if (!status) o->phase=READY;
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
        status=dotr_title_io_begin(&o->io,&o->assets,o->generation,medium,o->staging,
                                   sizeof(o->staging),verify,write_tile);
    }
    if (medium!=o->medium) status=-ESTALE;
    if (bank!=o->assets.first_bank) status=-EBUSY;
    if (!status && o->phase==TILES) {
        status=dotr_title_io_poll(&o->io,medium);
        if (!status) {
            status=dotr_title_assets_commit(&o->assets,o->generation,medium);
            if (status==-EAGAIN) status=-EBUSY;
        }
        if (!status) o->phase=BACKDROP;
    }
    if (!status && o->phase==BACKDROP && need_roses) o->phase=TEXTURE;
    if (!status && (o->phase==TEXTURE || o->phase==GEOMETRY))
        status=read_member(o,verify);
    if (status<0 && status!=-EAGAIN) o->failure=status;
    return status;
}

int dotr_title_media_close(dotr_title_media_t *o) {
    if (!o) return -EINVAL;
    if (o->phase==CLOSED) return 0;
    o->closing=true;
    int status;
    if (o->io.write) {
        status=dotr_title_io_cancel(&o->io);
        if (status<0) return status;
    } else if (o->io.reader.destination) {
        status=dotr_model_cancel(&o->io.reader,o->read_generation);
        if (status<0 && status!=-EALREADY) return status;
        status=dotr_model_discard(&o->io.reader,o->read_generation);
        if (status<0) return status==-EBUSY ? -EAGAIN : status;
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
