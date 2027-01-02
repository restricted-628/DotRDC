/* File reads from the disc (SzFile_* and RhFile_*, one original file). */

#include "common.h"

#include "dreamcast/file_disc.h"
#ifdef DOTR_DATA_AFS
#include "dreamcast/data_afs.h"
#endif
/* Use newlib error constants without importing its conflicting __errno ABI. */
#define __errno dotr_newlib_errno_declaration
#include <errno.h>
#undef __errno
#define DOTR_FILE_EXACT_NAME (-1)
#define FILE_ENV(key) dotr_disc_env((const char *)(key))
static int file_initialized, dotr_file_servicing, movie_owns_disc;
#if defined(DOTR_SECTL_AFS) || defined(DOTR_DATA_AFS)
#define DOTR_CHECKED_NAME
static u32 checked_name_size[256]; /* same physical index as the legacy queue */
#endif
int dotr_file_can_wait(void) { return file_initialized && !dotr_file_servicing; }
int dotr_file_can_block(void) { return dotr_file_can_wait() && !movie_owns_disc; }
static _Alignas(32) u8 file_state[0x66a0];
#define FILE_VIEW(type, name, offset) static type *const view_##name = (type *)(file_state + (offset))
#define FILE_ARRAY(type, name, offset) FILE_VIEW(type, name, offset)
#define FILE_AT(name) (*view_##name)
#define FILE_BASE(name) (view_##name)

typedef struct Flags_001FEB80 {
    s8 bit0 : 1;
    s8 bit1 : 1;
    s8 bits2_7 : 6;
} Flags_001FEB80;

typedef struct State_001FEB80 {
    u8 pad[0x6688];
    s32 field_6688;
    s16 field_668C;
    s16 field_668E;
    Flags_001FEB80 field_6690;
} State_001FEB80;

typedef struct Entry36_001FEB80 {
    s32 field0;
    u8 pad[0x20];
} Entry36_001FEB80;

typedef struct Entry8_001FEB80 {
    s32 field0;
    s32 field4;
} Entry8_001FEB80;

FILE_VIEW(State_001FEB80, fileQueue, 0x0); /* original: gSzFile_fl */
FILE_ARRAY(Entry36_001FEB80, ReadRequestQueueArray, 0x4080);
FILE_ARRAY(Entry8_001FEB80, FileGroupEntryArray, 0x6480);

/* Clears the file read queue. */
void SzFile_Init(void) {
    State_001FEB80 *state;
    Entry8_001FEB80 *small;
    Entry36_001FEB80 *large;
    s32 count;

    if (file_initialized && (dotr_file_servicing || SzFile_InqRequest(-1))) return;
    file_initialized = 1;
#ifdef DOTR_CHECKED_NAME
    __builtin_memset(checked_name_size, 0, sizeof(checked_name_size));
#endif
    state = &FILE_AT(fileQueue);
    large = FILE_BASE(ReadRequestQueueArray);
    small = FILE_BASE(FileGroupEntryArray);
    count = 0x100;
    RhMem_FillMemory((s8 *)&FILE_AT(fileQueue), 0, 0x66A0);
    while (count--) {
        large->field0 = -1;
        large++;
    }
    count = 0x40;
    while (count--) {
        small->field0 = -1;
        small++;
    }
    state->field_668C = 0;
    state->field_668E = 0;
    state->field_6688 = -1;
    state->field_6690.bit1 = 0;
}

/* Queues a read of file `path` to `address` (`size` bytes or -1 for all), calling `callback(request, ok)` with
   `callbackArg` when done. */
s32 SzFile_ReadRequest(s32 owner, s32 path, s32 address, s32 size, s32 callback, s64 callbackArg) {
    return SzFile_ReadRequestParam(owner, 0, path, address, size, 0, -1, callback, callbackArg);
}

typedef struct Request_001FECB0 {
    u8 data[0x24];
} Request_001FECB0;

typedef struct Queue_001FECB0 {
    u8 pad0[0x4080];
    Request_001FECB0 requests[0x100];
    u8 pad1[0x20C];
    u16 head;
    u16 count;
} Queue_001FECB0;

/* Queues a read of `length` bytes from `offset` of file `path` (a name or a disc file number | 0x80000000) to
   `address`. Returns the request, or 0. */
s32 SzFile_ReadRequestParam(s32 owner, s32 type, s32 path, s32 address, s32 size, s32 offset, s32 length, s32 callback, s64 callbackArg) {
    Queue_001FECB0 *queue = (Queue_001FECB0 *)&FILE_AT(fileQueue);
    Request_001FECB0 *request;

    if (path == 0) {
        return 0;
    }
    if (queue->count >= 0x100) {
        return 0;
    }
    request = &queue->requests[(queue->head + queue->count) % 0x100];
    if (lSzFile_SetReadRequestParam(request, owner, type, (void *)path, address, size, offset, length, callback, callbackArg) == 0) {
        return 0;
    }
#ifdef DOTR_CHECKED_NAME
    checked_name_size[request - queue->requests] = 0;
#endif
    queue->count++;
    return (s32)request;
}

static Request_001FECB0 *queue_named_read(const char *path, int owner, int priority,
    s32 destination, unsigned offset, unsigned bytes,
    dotr_file_owned_complete_t complete, int argument);

#ifdef DOTR_CHECKED_NAME
static void *queue_checked_range(const char *path, unsigned file_bytes,
                                 unsigned offset, unsigned bytes, int owner, int priority,
                                 dotr_file_owned_complete_t complete, int argument) {
    /* Queuing is nonblocking and may occur from a preceding read callback. */
    if (!file_initialized || !path || !*path || !complete || !bytes ||
        ((file_bytes | offset | bytes) & 2047u) || file_bytes > 0x3ffffff0u ||
        offset >= file_bytes || bytes > file_bytes - offset)
        return NULL;
    Queue_001FECB0 *queue = (void *)file_state;
    Request_001FECB0 *request = queue_named_read(path, owner, priority, 0, offset, bytes,
                                                complete, argument);
    if (request)
        checked_name_size[request - queue->requests] = file_bytes;
    return request;
}
#ifdef DOTR_SECTL_AFS
void *dotr_file_queue_named_range(const char *path, unsigned file_bytes,
                                 unsigned offset, unsigned bytes, int owner,
                                 dotr_file_owned_complete_t complete, int argument) {
    return queue_checked_range(path, file_bytes, offset, bytes, owner, 0, complete, argument);
}
#endif
#endif


typedef struct Record_001FEDA0 {
    s32 id;
    s16 type;
    s16 count;
    u32 size : 31;
    s32 sizeFlag : 1;
    u32 offset : 31;
    s32 offsetFlag : 1;
    u32 limit : 31;
    s32 discFlag : 1;
    s32 mode;
    s32 arg8;
    s32 arg9;
    char *file;
} Record_001FEDA0;

#ifndef DOTR_NATIVE_PATHS
/* A retail sector selector sets bit 31. The SH-4 cached and uncached
 * main-RAM aliases also set that bit: a filename there is still a pointer. */
static inline int is_sector_001FEDA0(const void *p) {
    u32 a=(u32)p, bank=a & 0xfe000000u;
    return (a & 0x80000000u) && bank!=0x8c000000u && bank!=0xac000000u;
}
#endif

/* Fills a read request record. */
static inline void initialize_001FEDA0(Record_001FEDA0 *record,
                                      s32 type, s32 count, s32 mode,
                                      s32 size, s32 offset, s32 limit,
                                      s32 arg8, s32 arg9) {
    record->type = type;
    record->count = count > 0 ? count : 0;
    record->size = size;
    record->offset = offset;
    record->limit = limit;
    record->sizeFlag = 0;
    record->offsetFlag = 0;
    record->mode = mode;
    record->arg8 = arg8;
    record->arg9 = arg9;
}

/* Native callers have a filename, never a tagged retail sector number.
 * Keep the ordinary queue slot, priority, completion, and cancellation. */
static Request_001FECB0 *queue_named_read(const char *path, int owner, int priority,
    s32 destination, unsigned offset, unsigned bytes,
    dotr_file_owned_complete_t complete, int argument) {
    Queue_001FECB0 *queue = (void *)file_state;
    if (queue->count >= 256) return NULL;
    char *name = SzMem_StrDup((char *)path);
    if (!name) return NULL;
    lSzFile_StrNormalize((s8 *)name);
    unsigned index = (queue->head + queue->count) % 256;
    Request_001FECB0 *request = &queue->requests[index];
    Record_001FEDA0 *record = (void *)request;
    _Static_assert(sizeof(*record) == sizeof(*request), "file queue slot");
    record->file = name;
    record->discFlag = 0;
    record->id = 0;
    initialize_001FEDA0(record, owner, priority, destination, bytes, offset, bytes,
                        (s32)complete, argument);
#ifdef DOTR_CHECKED_NAME
    checked_name_size[index] = 0;
#endif
    queue->count++;
    return request;
}

enum { EXACT_DATA_BYTES = 256, DMA_ALIGNED_READ = 512 };
enum name_lookup { EXACT_NAME, ARCHIVE_ALIAS, FULL_MAP_PATH };
#ifndef DOTR_NATIVE_PATHS
/* A named queue record uses zero for an owned loose path, or 1..97 for
 * the immutable map row. Neither value is a physical or original LBA. */
enum { NAMED_ROW_MASK = 255, SOUND_GROUP_STRIDE = 0x80800 };
_Static_assert(sizeof(dotr_disc_files)/sizeof(dotr_disc_files[0]) <= NAMED_ROW_MASK,
               "mapped filename index must fit the queue handle");
static const char *asset_leaf(const char *p) {
    const char *leaf=p;
    for (; *p; ++p) if (*p=='/' || *p=='\\') leaf=p+1;
    return leaf;
}
static unsigned iso_name_length(const char *s) {
    unsigned n=__builtin_strlen(s);
    return n>=2 && s[n-2]==';' && s[n-1]=='1' ? n-2 : n;
}
/* Compare the complete relative name against the canonical ISO map path. */
static int matches_disc_path(const char *path,const char *relative) {
    if (path[0]=='.' && (path[1]=='/' || path[1]=='\\')) path+=2;
    unsigned n=iso_name_length(path);
    if (n!=__builtin_strlen(relative)) return 0;
    for (unsigned i=0;i<n;++i) {
        unsigned a=(unsigned char)path[i], b=(unsigned char)relative[i];
        if (a=='\\') a='/';
        if (a>='a' && a<='z') a-='a'-'A';
        if (b>='a' && b<='z') b-='a'-'A';
        if (a!=b) return 0;
    }
    return 1;
}
#endif
static int init_named_asset(Record_001FEDA0 *r, const char *path, int owner,
    int priority, int dst, int size, int offset, int length, int cb, int arg,
    int flags, enum name_lookup lookup) {
    if (!path || !*path || offset<0 || size < -1 || length < -1) return 0;
    unsigned row=0;
#ifdef DOTR_NATIVE_PATHS
    (void)lookup;
#else
    const char *leaf=asset_leaf(path);
    unsigned n=iso_name_length(leaf);
    if (!n) return 0;
    if (lookup!=EXACT_NAME && leaf!=path) {
        int member = owner==0x1400 && n==8 && (leaf[0]=='M' || leaf[0]=='m') &&
                     leaf[1]>='0' && leaf[1]<='9' && leaf[2]>='0' && leaf[2]<='9' &&
                     leaf[3]>='0' && leaf[3]<='9' && !strncasecmp(leaf+4,".GRP",4);
        const char *match = member ? "SEGRP.MRG" : leaf;
        if (member) n=sizeof("SEGRP.MRG")-1;
        for (unsigned i=0;i<sizeof(dotr_disc_files)/sizeof(dotr_disc_files[0]);++i) {
            const struct dotr_disc_file *f=&dotr_disc_files[i];
            if (!f->path || !f->sectors) continue;
            const char *entry=asset_leaf(f->path);
            if (iso_name_length(entry)!=n || strncasecmp(entry,match,n)) continue;
            if (lookup==FULL_MAP_PATH && !matches_disc_path(path,f->path)) continue;
            if (f->sectors>0x3fffffffu/2048) return 0;
            unsigned span=f->sectors*2048u;
            if (member) {
                int id=SzDuel_Xax2New((leaf[1]-'0')*100+(leaf[2]-'0')*10+leaf[3]-'0');
                if (size<0) size=SOUND_GROUP_STRIDE;
                if (length<0) {
                    if (offset>size) return 0;
                    length=size-offset;
                }
                if (id<0 || (unsigned)id>=span/SOUND_GROUP_STRIDE ||
                    (unsigned)offset>SOUND_GROUP_STRIDE ||
                    (unsigned)length>SOUND_GROUP_STRIDE-(unsigned)offset) return 0;
                offset+=(unsigned)id*SOUND_GROUP_STRIDE;
            }
            if (!(flags&EXACT_DATA_BYTES) && ((offset&2047) || (size>0 && (size&2047)) ||
                                 (length>0 && (length&2047)))) return 0;
            if (size<0 && !(flags&EXACT_DATA_BYTES)) size=span;
            row=i+1;
            break;
        }
    }
#endif
    char *name=NULL;
    if (!row) {
        name=SzMem_StrDup((char *)path);
        if (!name) return 0;
        lSzFile_StrNormalize((s8 *)name);
    }
    r->file=name; r->discFlag=0; r->id=(int)row | flags;
    initialize_001FEDA0(r,owner,priority,dst,size,offset,length,cb,arg);
    return 1;
}
static void *queue_asset(const char *path,int owner,int priority,void *dst,int size,
                        int offset,int length,dotr_file_owned_complete_t cb,int arg,int flags,
                        enum name_lookup lookup) {
    Queue_001FECB0 *q=(void *)file_state;
    if (!file_initialized || q->count>=256) return NULL;
    unsigned slot=(q->head+q->count)%256;
    Record_001FEDA0 *r=(void *)&q->requests[slot];
    if (!init_named_asset(r,path,owner,priority,(int)dst,size,offset,length,(int)cb,arg,flags,lookup))
        return NULL;
#ifdef DOTR_CHECKED_NAME
    checked_name_size[slot]=0;
#endif
    ++q->count;
    return r;
}
void *dotr_file_queue_model(const char *path,int owner,void *dst,int size,int offset,
                            int length,dotr_file_owned_complete_t cb,int arg) {
    if (!path) return NULL;
#ifndef DOTR_NATIVE_PATHS
    const char *leaf=asset_leaf(path);
    unsigned n=iso_name_length(leaf);
    /* Only merged archives use sector padding and the short archive names.
     * Two model folders can legitimately use the same texture filename. */
    if (n>=4 && !strncasecmp(leaf+n-4,".MRG",4))
        return queue_asset(path,owner,0,dst,size,offset,length,cb,arg,0,ARCHIVE_ALIAS);
#endif
    return queue_asset(path,owner,0,dst,size,offset,length,cb,arg,
                       EXACT_DATA_BYTES|DMA_ALIGNED_READ,FULL_MAP_PATH);
}
void *dotr_file_queue_texture(const char *path,int category,void *dst,int size,
                              int offset,int length,dotr_file_owned_complete_t cb,void *item) {
    if ((unsigned)category>=10 || !cb || !item || (dst && size<0) ||
        size>0x3ffffff0 || (unsigned)offset>0x3ffffff0 ||
        length>0x3ffffff0-offset || (size>=0 && length>size)) return NULL;
    return queue_asset(path,0x1000|category,0,dst,size,offset,length,cb,(int)item,
                       EXACT_DATA_BYTES|DMA_ALIGNED_READ,FULL_MAP_PATH);
}
#ifdef DOTR_DATA_AFS
void *dotr_file_queue_actor_camera(unsigned physical, dotr_file_owned_complete_t cb, int arg) {
    static const char path[] = "DATA/STAGECAM.AFS";
    unsigned file_bytes, offset, bytes;
    if (physical >= 683 ||
        dotr_data_afs_member(path, 10 + physical, &file_bytes, &offset, &bytes) < 0)
        return NULL;
    return queue_checked_range(path, file_bytes, offset, bytes, 0x400, 1, cb, arg);
}

void *dotr_file_queue_stage_camera(unsigned stage, dotr_file_owned_complete_t cb, int arg) {
    static const char path[] = "DATA/STAGECAM.AFS";
    unsigned file_bytes, offset, bytes;
    if (stage >= 10 ||
        dotr_data_afs_member(path, stage, &file_bytes, &offset, &bytes) < 0 ||
        (bytes != 2048 && bytes != 4096)) return NULL;
    return queue_checked_range(path, file_bytes, offset, bytes, 0x400, 1, cb, arg);
}
#else
void *dotr_file_queue_camera(const char *path,int offset,int bytes,
                             dotr_file_owned_complete_t cb,int arg) {
    return queue_asset(path,0x400,1,NULL,bytes,offset,bytes,cb,arg,0,ARCHIVE_ALIAS);
}
#endif
void *dotr_file_queue_camera_number(unsigned number,dotr_file_owned_complete_t cb,int arg) {
    if (number>9999 || !cb) return NULL;
    char path[]="cam0000/cam0000.cam";
    for (int i=6;i>=3;--i,number/=10) path[i]=path[i+8]='0'+number%10;
    return queue_asset(path,0x400,1,NULL,-1,0,-1,cb,arg,
                       EXACT_DATA_BYTES|DMA_ALIGNED_READ,FULL_MAP_PATH);
}
void *dotr_file_queue_sound(const char *path,void *dst,int offset,int bytes,
                            dotr_file_owned_complete_t cb) {
    if (!dst || !cb || bytes<=0 || (unsigned)bytes>0x3ffff000u ||
        (unsigned)offset>0x3ffff000u-(unsigned)bytes ||
        (uintptr_t)dst>UINTPTR_MAX-(unsigned)bytes) return NULL;
    return queue_asset(path,0x1400,2,dst,bytes,offset,bytes,cb,0,EXACT_DATA_BYTES,ARCHIVE_ALIAS);
}

/* Fills a read request: finds the file (a card picture by number, a disc file, or a name), checks the sector
   alignment. */
s32 lSzFile_SetReadRequestParam(void *request, s32 owner, s32 type, void *fileName,
                 s32 address, s32 size, s32 offset, s32 readLength,
                 s32 callback, s32 callbackArg) {
    if (!request || !fileName) return 0;
    Record_001FEDA0 *record = request;
#ifdef DOTR_NATIVE_PATHS
    return init_named_asset(record,fileName,owner,type,address,size,offset,
                            readLength,callback,callbackArg,EXACT_DATA_BYTES,EXACT_NAME);
#else
    if (!is_sector_001FEDA0(fileName))
        return init_named_asset(record, fileName, owner, type, address, size,
                                offset, readLength, callback, callbackArg, 0,
                                type == DOTR_FILE_EXACT_NAME ? EXACT_NAME : ARCHIVE_ALIAS);
    if (size < 0 || ((size | offset) & 2047) || (readLength > 0 && readLength % 2048))
        return 0;
    record->file = NULL;
    record->discFlag = 1;
    record->id = (u32)fileName & 0x7fffffffu;
    initialize_001FEDA0(record, owner, type, address, size, offset, readLength, callback, callbackArg);
    return 1;
#endif
}

static s32 lSzFile_NextRequest(void);

/* Turns a path into the disc's form: upper case, back slashes, ";1" at the end. */
void lSzFile_StrNormalize(s8 *p) {
    s32 network;
    s32 first;
    s32 c;

    first = p[0];
    network = 0;
    if ((first == '/' && p[1] == '/') ||
        (first == '\\' && p[1] == '\\')) {
        network = 1;
    }
    lRhFile_StrUpper(p);
    while ((c = *p) != 0) {
        if (network != 0) {
            if (c == '/') {
                *p = '\\';
            }
        } else if (c == '\\') {
            *p = '/';
        }
        p++;
    }
}

typedef struct Record_001FF360 {
    s32 status;
    s16 id;
    u8 padding[0x1E];
} Record_001FF360;

FILE_ARRAY(Record_001FF360, D_00320370_2, 0x4080);

/* Whether any file read is still queued or running. */
s32 SzFile_InqRequestEx(void) {
    /* All admissions append to this ring. Priority completion can leave
     * holes, but no live request outside it. Don't walk 9 KiB of idle
     * slots on every loading poll. Groups above four don't hold ModeAct. */
    const Queue_001FECB0 *queue = (const void *)file_state;
    const Record_001FF360 *record = FILE_BASE(D_00320370_2);
    for (unsigned n = 0; n < queue->count; ++n) {
        unsigned i = (queue->head + n) & 255u;
        if (record[i].status >= 0 && (u16)record[i].id < (5u << 10))
            return 1;
    }
    return 0;
}

/* The first queued read of owner `owner` (-1 for any), or 0. */
s32 SzFile_InqRequest(s32 owner) {
    return SzFile_InqRequestX(owner, 0);
}

/* The first queued read of owner `owner` (-1 for any; `byGroup` compares owner >> 10), or 0. */
s32 SzFile_InqRequestX(s32 owner, s32 byGroup) {
    /* Unlike the boolean barrier, this exposes the first physical slot.
     * Search the wrapped low portion before the high portion. */
    const Queue_001FECB0 *queue = (const void *)file_state;
    const Record_001FF360 *records = FILE_BASE(D_00320370_2);
    const unsigned end = queue->head + queue->count;
    const unsigned shift = byGroup ? 10 : 0;
    unsigned first = end > 256 ? 0 : queue->head;
    unsigned limit = end > 256 ? end - 256 : end;
    for (;;) {
        for (unsigned i = first; i < limit; ++i) {
            if (records[i].status >= 0 &&
                (owner < 0 || owner == (records[i].id >> shift)))
                return (s32)&records[i];
        }
        if (first == queue->head)
            return 0;
        first = queue->head;
        limit = 256;
    }
}

/* Runs the file read queue for this frame. */
void SzFile_DoRequest(void) {
    s32 start;

    u32 begin = dotr_disc_time_us();
    do {
        if (!SzFile_DoRequestS()) break;
    } while ((u32)(dotr_disc_time_us() - begin) <= 4068u);
}

typedef struct State_001FF420 {
    u8 pad[0x6688];
    s32 current;
} State_001FF420;

typedef struct Flags_001FF420 {
    s8 reserved : 1;
    s8 active : 1;
    s8 remaining : 6;
} Flags_001FF420;

/* Runs the file read queue until it is empty. */
s32 SzFile_DoRequestS(void) {
    FILE_VIEW(State_001FF420, fileQueue_2, 0x0);
    FILE_VIEW(Flags_001FF420, D_00322980, 0x6690);
    State_001FF420 *state = &FILE_AT(fileQueue_2);
    s32 nextRequest;

    if (movie_owns_disc) return 0;
    if (FILE_AT(D_00322980).active == 0) {
        nextRequest = lSzFile_NextRequest();
        state->current = nextRequest;
        if (nextRequest < 0) {
            return 0;
        }
    }
    return lSzFile_DoRequestMain(state->current);
}

typedef struct Word_001FF480 {
    s32 value : 31;
    s32 flag : 1;
} Word_001FF480;

typedef struct Flags_001FF480 {
    s8 bit0 : 1;
    s8 busy : 1;
    s8 rest : 6;
} Flags_001FF480;

typedef struct Entry_001FF480 {
    s32 handle;
    s32 unknown04;
    Word_001FF480 size;
    Word_001FF480 offset;
    Word_001FF480 length;
    s32 buffer;
    s32 unknown18;
    s32 unknown1C;
    s32 name;
} Entry_001FF480;

typedef struct State_001FF480 {
    u8 unknown0000[0x4080];
    Entry_001FF480 entries[256];
    u8 unknown6480[0x210];
    Flags_001FF480 flags;
} State_001FF480;

typedef struct Progress_001FF480 {
    f32 value;
} Progress_001FF480;

extern Progress_001FF480 D_00293CB0;
extern char D_002D0648[];
extern char D_002D064D[];

/* Runs read request `index`: opens the file (by name, or by disc sector), allocates its buffer, reads it; 1 when
   it finished. */
#include "szfile_read_dc.inc"

typedef struct {
    s32 state;
    s16 unknown;
    s16 priority;
    u8 padding[0x1C];
} Entry_001FF9C0;

typedef struct {
    u8 padding[0x4080];
    Entry_001FF9C0 entries[256];
    u8 padding2[0x20C];
    u16 head;
    u16 count;
} Queue_001FF9C0;

/* The next read request to run, or -1. */
static s32 lSzFile_NextRequest(void) {
    FILE_VIEW(Queue_001FF9C0, fileQueue_2, 0x0);
    Queue_001FF9C0 *queue = &FILE_AT(fileQueue_2);
    s32 bestIndex = -1;
    s32 bestPriority = -1;
    s32 i;
    s32 index;
    s32 count;

    while (queue->count != 0) {
        if (queue->entries[queue->head].state >= 0) {
            break;
        }
        if (--queue->count > 0) {
            queue->head = (queue->head + 1) % 256;
        }
    }

    count = queue->count & 0xFFFF;
    i = 0;
    goto check;
loop:
    {
        Entry_001FF9C0 *entry;

        index = (queue->head + i) % 256;
        entry = &queue->entries[index];
        if (entry->state >= 0) {
            if (bestPriority < entry->priority) {
                bestPriority = entry->priority;
                bestIndex = index;
            }
        }
        i++;
    }
check:
    if (i < count) {
        goto loop;
    }
    return bestIndex;
}

typedef struct Flags_001FFAC0 {
    s8 unused : 7;
    s8 set : 1;
} Flags_001FFAC0;

typedef struct Entry_001FFAC0 {
    s32 handle;
    s16 id;
    u8 pad06[9];
    Flags_001FFAC0 flags0F;
    u8 pad10[3];
    Flags_001FFAC0 flags13;
    void *allocation;
    void (*callback)(void *, s32);
    s32 unused1C;
    void *extra;
} Entry_001FFAC0;

typedef struct Callback_001FFAC0 {
    s32 handle;
    void (*callback)(s32);
} Callback_001FFAC0;

typedef struct StateFlags_001FFAC0 {
    s8 unused0 : 1;
    s8 active : 1;
    s8 unused2 : 6;
} StateFlags_001FFAC0;

typedef struct State_001FFAC0 {
    u8 pad0000[0x4080];
    Entry_001FFAC0 entries[256];
    u8 pad6480[0x20C];
    u16 index;
    u16 count;
    StateFlags_001FFAC0 flags;
} State_001FFAC0;

/* Ends read request `index` (`ok` if it worked): calls its callback, closes the file, frees what it took, and its
   group's callback when the group is done. */
void lSzFile_TermRequest(s32 index, s32 ok) {
    FILE_VIEW(State_001FFAC0, fileQueue_2, 0x0);
    extern void SzMem_Free();
    State_001FFAC0 *state;
    Entry_001FFAC0 *entry;
    Callback_001FFAC0 *callback;

    state = &FILE_AT(fileQueue_2);
    entry = &FILE_AT(fileQueue_2).entries[index];
#ifdef DOTR_CHECKED_NAME
    checked_name_size[index] = 0;
#endif
    if (entry->callback != NULL) {
        entry->callback(entry, ok);
    }
    if (entry->handle >= 0) {
        entry->handle = -1;
    }
    if (entry->extra != NULL) {
        SzMem_Free((s32)entry->extra);
        entry->extra = NULL;
    }
    if (ok == 0 && entry->flags0F.set != 0 && entry->allocation != NULL) {
        SzMem_Free((s32)entry->allocation);
    }
    if (SzFile_InqRequestX(entry->id, 0) == 0) {
        if ((callback = SzFile_InqGroup(entry->id)) != NULL) {
            if (callback->callback != NULL) {
                callback->callback(entry->id);
            }
            callback->handle = -1;
        }
    }
    if (state->index == index && state->count != 0) {
        if (--state->count > 0) {
            state->index = (state->index + 1) % 256;
        }
    }
    state->flags.active = 0;
}

typedef struct Entry_001FFC50 {
    s32 key;
    s32 value;
} Entry_001FFC50;

FILE_ARRAY(Entry_001FFC50, D_00322770_2, 0x6480);

/* Registers read group `group` with callback `callback` (called when all its reads are done). Returns 0 if the
   table is full. */
s32 SzFile_EntryGroup(s32 group, s32 callback) {
    Entry_001FFC50 *entry;
    s32 remaining;

    entry = FILE_BASE(D_00322770_2);
    remaining = 0x40;
    while (remaining--) {
        if (entry->key < 0) {
            entry->key = group;
            entry->value = callback;
            return 1;
        }
        entry++;
    }
    return 0;
}

/* The record of read group `groupId`, or NULL (SzFile_InqGroupX's result is left in v0: declared void for the
   match). */
void *SzFile_InqGroup(s32 groupId) {
    return SzFile_InqGroupX((void *)groupId, 0);
}

typedef struct Entry_001FFCC0 {
    s32 value;
    s32 unknown;
} Entry_001FFCC0;

/* The record of read group `group` (-1 for any; `byGroup` compares >> 10), or NULL. */
void *SzFile_InqGroupX(void *group, s32 byGroup) {
    FILE_ARRAY(struct Entry_001FFC50, D_00322770_2, 0x6480);
    s32 shift;
    s32 count;
    Entry_001FFCC0 *entry;

    shift = byGroup ? 10 : 0;
    count = 64;
    entry = (Entry_001FFCC0 *)FILE_BASE(D_00322770_2);
    while (count--) {
        if (entry->value >= 0) {
            if ((s32)group < 0 || (s32)group == (entry->value >> shift)) {
                return entry;
            }
        }
        entry++;
    }
    return NULL;
}

/* Blocking game callers share the scheduler with nonblocking reads. Join
 * only the admitted request, not the last completion in the global queue. */
static void complete_wait(void *request, s32 ok) {
    Record_001FEDA0 *r = request;
    int *status = (int *)r->arg9;
    r->arg8 = r->arg9 = 0;
    *status = ok ? 1 : -1;
}

void *dotr_file_take_camera(void *request,int ok,unsigned *bytes) {
    Record_001FEDA0 *r=request;
    r->arg8=r->arg9=0;
    *bytes=ok ? r->limit : 0;
    return ok ? (void *)r->mode : NULL;
}

void *SzFile_ReadParam(s32 type, s32 path, s32 dst, s32 size, s32 offset, s32 length) {
    extern void thd_pass(void);
    if (!dotr_file_can_block()) return NULL;
    int status = 0;
    s32 request = SzFile_ReadRequestParam(0x1400, type, path, dst, size, offset,
                                         length, (s32)complete_wait, (s32)&status);
    if (!request) return NULL;
    while (!status) {
        SzFile_DoRequestS();
        if (!status) thd_pass();
    }
    return status > 0 ? (void *)request : NULL;
}

s32 SzFile_Read(s32 path, s32 address, s32 size) {
    return (s32)SzFile_ReadParam(0, path, address, size, 0, -1);
}

/* The value of setting `name` from the environment (the folder files are read from), or the default folder. */
u8 *SzFile_GetEnv(s32 name) {
    u8 *ret;

    ret = FILE_ENV(name);
    if (ret == NULL) {
        ret = D_002D0655;
    }
    return ret;
}

typedef struct Module_001FFFC0 {
    s32 name;
    s32 arg;
} Module_001FFFC0;

typedef struct File_001FFFC0 {
    s32 name;
    s32 unk4;
    s32 sector;
    s32 unkC[3];
    s32 size;
    s32 unk1C;
} File_001FFFC0;

typedef struct Stat_001FFFC0 {
    s32 sector;
    u32 size;
    s32 unk8[10];
} Stat_001FFFC0;

extern char D_002D0657[];
extern Module_001FFFC0 iopModuleList[]; /* original: gSzFile_aIopList */
extern File_001FFFC0 discFileMap_2[]; /* original: mapFile */
extern char D_002D066F[];

/* Start the read queue after KOS mounts the ISO filesystem. */
s32 RhFile_Init(void) { return dotr_disc_mounted(); }

/* Ends the file system. */
s32 RhFile_Term(void) {
    return !dotr_file_servicing && !SzFile_InqRequest(-1);
}


/* Turns a string into upper case. */
void lRhFile_StrUpper(s8 *str) {
    s8 *var_a0;
    s32 temp_a1;

    var_a0 = str;
    while ((temp_a1 = *var_a0) != 0) {
        if ((temp_a1 >= 0x61) && (temp_a1 < 0x7B)) {
            *var_a0 = temp_a1 - 0x20;
        }
        var_a0 += 1;
    }
}

/* The file system's per-frame work (nothing to do). */
void RhFile_VSyncProcess(void) {

}

/* The original singleton sound fd and callback table are only used by the
 * Sony SDFS. The native sound reader owns its own request and destination. */

/* Whether file `name` exists in the configured sound directory. */
s32 RhFile_ExistFile(s32 name) {
    return !movie_owns_disc && dotr_sound_file_exists((const char *)name);
}
