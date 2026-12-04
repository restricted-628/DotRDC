#include "title_io.h"
#include "title_chunks.h"
#include "dreamcast/title_state.h"
#include "sha256.h"

#include <errno.h>
#include <string.h>

int dotr_title_state_matches(const void *data, size_t bytes) {
    static const uint8_t expected[32] = {
        0x4d, 0xc0, 0xc0, 0xbf, 0xbc, 0x76, 0xc5, 0x02,
        0x16, 0x15, 0x00, 0xd4, 0xf7, 0x5a, 0x6f, 0x38,
        0x17, 0x2e, 0x9d, 0x7d, 0x17, 0x6e, 0x5b, 0x79,
        0x6b, 0x46, 0x60, 0xa2, 0xfa, 0x8f, 0x86, 0xa3,
    };
    if(!data || bytes != DOTR_TITLE_STATE_BYTES)
        return 0;
    ovl_sha256_t hash;
    uint8_t actual[32];
    ovl_sha256_init(&hash);
    ovl_sha256_update(&hash, data, bytes);
    ovl_sha256_final(&hash, actual);
    return memcmp(actual, expected, sizeof(actual)) == 0;
}

int dotr_title_io_begin(dotr_title_io_t *io, void *owner, uint64_t generation,
    uint32_t medium, void *scratch, size_t capacity, dotr_model_verify_t verify,
    dotr_title_write_t write) {
    if(!io || !owner || !generation || !scratch || ((uintptr_t)scratch & 31u) ||
       capacity < title_scratch_bytes || !verify || !write)
        return -EINVAL;
    if(io->write || io->reader.destination)
        return -EBUSY;
    io->write = write;
    io->verify = verify;
    io->owner = owner;
    io->scratch = scratch;
    io->generation = generation;
    io->medium = medium;
    io->next = 0;
    return 0;
}

int dotr_title_io_cancel(dotr_title_io_t *io) {
    if(!io)
        return -EINVAL;
    if(io->reader.destination) {
        int status = dotr_model_cancel(&io->reader, io->read_generation);
        if(status < 0 && status != -EALREADY)
            return status;
        status = dotr_model_discard(&io->reader, io->read_generation);
        if(status < 0)
            return status == -EBUSY ? -EAGAIN : status;
    }
    io->write = NULL;
    return 0;
}

static int accept_chunk(dotr_title_io_t *io, const dotr_title_chunk_t *chunk, uint32_t medium) {
    const void *data;
    size_t bytes;
    int status = dotr_model_acquire(&io->reader, io->read_generation, &data, &bytes);
    if(status < 0)
        return status;
    status = io->write(io->owner, io->generation, medium, chunk->member,
                       chunk->destination_offset, data, bytes);
    int released = dotr_model_release(&io->reader, io->read_generation);
    if(status == -EAGAIN)
        return -EBUSY; /* Only the file reader can keep a chunk pending. */
    return status < 0 ? status : released;
}

int dotr_title_io_poll(dotr_title_io_t *io, uint32_t current_medium) {
    if(!io || !io->write)
        return -EINVAL;
    if(io->medium != current_medium) {
        int status = dotr_title_io_cancel(io);
        return status < 0 ? status : -ESTALE;
    }

    const dotr_title_chunk_t *chunk = &title_chunks[io->next];
    int status = 0;
    if(!io->reader.destination)
        status = dotr_model_begin(&io->reader, title_package_path, title_package_bytes,
            &chunk->extent, io->scratch, title_scratch_bytes, io->verify, &io->read_generation);
    if(!status)
        status = dotr_model_poll(&io->reader, io->read_generation);
    if(status == -EAGAIN)
        return status;
    if(!status)
        status = accept_chunk(io, chunk, current_medium);

    if(status < 0) {
        int cancelled = dotr_title_io_cancel(io);
        return cancelled < 0 ? cancelled : status;
    }
    if(++io->next < sizeof(title_chunks) / sizeof(*title_chunks))
        return -EAGAIN;
    io->write = NULL;
    return 0;
}
