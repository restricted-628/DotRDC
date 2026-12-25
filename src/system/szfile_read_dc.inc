/* One active read, selected by the game's 256-entry priority queue. No
 * application callback is run in the GD worker or an interrupt. */
static struct {
    void *request;
    int fd, slot;
    unsigned bytes, padding;
} disc_op = { .fd = -1, .slot = -1 };

#ifdef DOTR_DC_PVR_TRACE
extern void dotr_trace_file_submit(unsigned bytes);
extern void dotr_trace_file_retire(int result);
#endif

/* One exact named read can be queued beside ordinary reads. Keep its
 * generation separate from the reusable 36-byte legacy slot. */
static struct {
    dotr_file_exact_complete_t complete;
    dotr_file_owned_complete_t owned_complete;
    void *context;
    uint32_t ticket, issued;
    unsigned slot, file_bytes, bytes;
    int cancelled;
} exact_read;

int dotr_file_exact_idle(void) {
    const Queue_001FECB0 *queue = (const void *)file_state;
    return dotr_file_can_block() && !exact_read.ticket && !disc_op.request && !queue->count;
}

static int queue_exact(const char *path, unsigned file_bytes, unsigned offset,
                       void *destination, unsigned bytes, int owner, int argument) {
    if(!path || !*path || ((uintptr_t)destination & 31u) ||
       !bytes || ((file_bytes | offset | bytes) & 2047u) ||
       file_bytes > 0x3ffffff0u || offset > file_bytes || bytes > file_bytes - offset)
        return -EINVAL;
    if(!dotr_file_can_wait() || exact_read.ticket)
        return -EBUSY;
    if(exact_read.issued == UINT32_MAX)
        return -EOVERFLOW;

    Request_001FECB0 *request = queue_named_read(path, owner, 0, (s32)destination,
                                                offset, bytes, NULL, argument);
    if(!request)
        return -EAGAIN;
    Queue_001FECB0 *queue = (void *)file_state;
    exact_read.slot = request - queue->requests;
    exact_read.file_bytes = file_bytes;
    exact_read.bytes = bytes;
    exact_read.cancelled = 0;
    exact_read.ticket = ++exact_read.issued;
    return 0;
}

int dotr_file_read_exact_sectors(const char *path, unsigned file_bytes,
                                  unsigned offset, void *destination, unsigned bytes,
                                  dotr_file_exact_complete_t complete, void *context,
                                  uint32_t *ticket) {
    if(!destination || !complete || !ticket)
        return -EINVAL;
    int status = queue_exact(path, file_bytes, offset, destination, bytes, 0x1000, 0);
    if(status < 0)
        return status;
    exact_read.complete = complete;
    exact_read.context = context;
    *ticket = exact_read.ticket;
    return 0;
}

int dotr_file_read_exact_owned(const char *path, unsigned bytes, int owner,
                               dotr_file_owned_complete_t complete, int argument) {
    if(!complete)
        return -EINVAL;
    int status = queue_exact(path, bytes, 0, NULL, bytes, owner, argument);
    if(!status)
        exact_read.owned_complete = complete;
    return status;
}

int dotr_file_cancel_exact(uint32_t ticket) {
    if(!ticket || exact_read.ticket != ticket || !exact_read.complete)
        return -EINVAL;
    if(!dotr_file_can_wait())
        return -EBUSY;
    if(!exact_read.cancelled) {
        exact_read.cancelled = 1;
        /* Even if the transport cannot accept cancellation, discard after
         * the existing owner observes retirement. */
        if(disc_op.request && (unsigned)disc_op.slot == exact_read.slot)
            (void)dotr_disc_cancel(disc_op.request);
    }
    return 0;
}

_Static_assert(sizeof(Entry_001FF480) == 36, "request stride");
_Static_assert(__builtin_offsetof(State_001FF480, flags) == 0x6690, "queue flags");
_Static_assert(__builtin_offsetof(Queue_001FECB0, head) == 0x668c, "queue head");

s32 lSzFile_DoRequestMain(s32 index) {
    State_001FF480 *s = (void *)file_state;
    Entry_001FF480 *e;
    const char *name;
    unsigned base = 0, extent = 0, length, capacity, offset, available, bytes;
    int result = -1, size, known_size;
    if ((unsigned)index >= 256 || dotr_file_servicing) return 0;
    e = &s->entries[index];
    if (e->handle < 0) return 0;
    const int exact = exact_read.ticket && exact_read.slot == (unsigned)index;
    if (disc_op.request) {
        if (index != disc_op.slot) return 0;
        result = dotr_disc_retire(disc_op.request, disc_op.bytes);
        if (!result) return 0;
#ifdef DOTR_DC_PVR_TRACE
        dotr_trace_file_retire(result);
#endif
        if (result > 0 && disc_op.padding)
            __builtin_memset((u8 *)e->buffer + disc_op.bytes, 0, disc_op.padding);
        goto finish;
    }
    if (exact && exact_read.cancelled) goto finish;
#ifdef DOTR_NATIVE_PATHS
    name = (const char *)e->name;
#else
    if (e->length.flag) {
        unsigned i, sector = e->handle;
        for (i = 0; i < 97; ++i) {
            const struct dotr_disc_file *f = dotr_disc_files+i;
            if (sector >= f->first && sector-f->first < f->sectors) {
                name = f->path;
                base = (sector-f->first)*2048u;
                extent = f->sectors*2048u;
                break;
            }
        }
        if (i == 97) goto finish;
    } else if ((unsigned)e->handle & NAMED_ROW_MASK) {
        unsigned row=((unsigned)e->handle & NAMED_ROW_MASK)-1;
        if (row>=sizeof(dotr_disc_files)/sizeof(dotr_disc_files[0])) goto finish;
        name=dotr_disc_files[row].path;
        extent=dotr_disc_files[row].sectors*2048u;
    } else {
        name = (const char *)e->name;
    }
#endif
    if (!name) goto finish;
#ifdef DOTR_DATA_AFS
    disc_op.fd = exact ? dotr_asset_open(name) : dotr_disc_open(name);
#else
    disc_op.fd = dotr_disc_open(name);
#endif
    if (disc_op.fd < 0) goto finish;
    size = dotr_disc_size(disc_op.fd);
    if (size < 0 || e->offset.value < 0) goto finish;
    if (exact && (unsigned)size != exact_read.file_bytes) goto finish;
#ifdef DOTR_CHECKED_NAME
    const int checked_name = checked_name_size[index] != 0;
    if (checked_name && (extent || (unsigned)size != checked_name_size[index])) goto finish;
#endif
    if (extent && ((unsigned)size + 2047u)/2048u != extent/2048u) goto finish;
    known_size = e->size.value;
    capacity = known_size < 0 ? (unsigned)size : (unsigned)known_size;
    if (capacity > 0x3ffffff0u) goto finish;
    if (e->length.value < 0 && (unsigned)e->offset.value > capacity) goto finish;
    length = e->length.value < 0 ? capacity-(unsigned)e->offset.value : (unsigned)e->length.value;
    if (length > capacity || length > 0x3ffffff0u) goto finish;
    offset = base+(unsigned)e->offset.value;
    /* Named I/O has a 16-byte staging size; sector I/O includes the last
     * physical sector's padding. Never extend a caller-supplied destination. */
    available = extent ? extent : ((unsigned)size + 15u) & ~15u;
    if (!e->length.flag && (e->handle & EXACT_DATA_BYTES)) available=(unsigned)size;
    if (offset > available || length > available-offset) goto finish;
    if (!e->buffer && capacity) {
        extern void *memalign(unsigned alignment, unsigned bytes);
        unsigned alloc = (capacity + 15u) & ~15u;
        int dma_buffer = exact || (!e->length.flag && (e->handle & DMA_ALIGNED_READ));
#ifdef DOTR_CHECKED_NAME
        dma_buffer |= checked_name;
#endif
        e->buffer = dma_buffer ? (s32)memalign(32, alloc) : SzMem_Alloc(alloc);
        if (!e->buffer) goto finish;
        e->offset.flag = 1;
        if (e->length.value < 0 && !extent && known_size < 0 && !(e->handle & EXACT_DATA_BYTES))
            length = alloc - (unsigned)e->offset.value;
    }
    bytes = offset < (unsigned)size ? (unsigned)size-offset : 0;
    if (bytes > length) bytes = length;
    e->size.value = extent || (e->handle & EXACT_DATA_BYTES) ? capacity : (capacity + 15u) & ~15u;
    e->length.value = length;
    if (!bytes) {
        if (length) __builtin_memset((void *)e->buffer, 0, length);
        result = 1;
        goto finish;
    }
    disc_op.request = dotr_disc_submit(disc_op.fd,offset,(void *)e->buffer,bytes);
    if (!disc_op.request) goto finish;
#ifdef DOTR_DC_PVR_TRACE
    dotr_trace_file_submit(bytes);
#endif
    disc_op.bytes = bytes;
    disc_op.padding = length-bytes;
    disc_op.slot = index;
    e->size.flag = 1;
    s->flags.busy = 1;
    return 0;
finish:
    if (disc_op.fd >= 0) {
#ifdef DOTR_DATA_AFS
        if (exact) dotr_asset_release(disc_op.fd, result > 0 && !exact_read.cancelled);
        else
#endif
            dotr_disc_close(disc_op.fd);
    }
    disc_op.fd = disc_op.slot = -1;
    disc_op.request = NULL;
    dotr_file_servicing = 1;
    if (exact && exact_read.cancelled) result = -ECANCELED;
    /* An owned exact consumer receives the actual result record after the
     * queue retires it. The retired record no longer lends its filename. */
    Entry_001FF480 retired;
    if (exact && exact_read.owned_complete) {
        retired = *e;
        retired.name = 0;
        if (result <= 0) retired.buffer = 0;
    }
    lSzFile_TermRequest(index,result > 0);
    if (exact) {
        dotr_file_exact_complete_t complete = exact_read.complete;
        dotr_file_owned_complete_t owned_complete = exact_read.owned_complete;
        void *context = exact_read.context;
        uint32_t ticket = exact_read.ticket;
        int transferred = result > 0 ? (int)exact_read.bytes :
            result == -ECANCELED ? -ECANCELED : -EIO;
        exact_read.complete = NULL;
        exact_read.owned_complete = NULL;
        exact_read.context = NULL;
        exact_read.ticket = 0;
        if (owned_complete)
            owned_complete(&retired, result > 0);
        else
            complete(context, ticket, transferred);
    }
    dotr_file_servicing = 0;
    return result > 0;
}

int dotr_file_movie_enter(void) {
    extern void thd_pass(void);
    if (movie_owns_disc || dotr_file_servicing)
        return -EBUSY;
    movie_owns_disc = 1;
    const unsigned start = dotr_disc_time_us();
    while (disc_op.request) {
        lSzFile_DoRequestMain(disc_op.slot);
        if (!disc_op.request)
            break;
        if (dotr_disc_time_us() - start >= 2000000u) {
            movie_owns_disc = 0;
            return -ETIMEDOUT;
        }
        thd_pass();
    }
    return 0;
}

void dotr_file_movie_leave(void) {
    movie_owns_disc = 0;
}
