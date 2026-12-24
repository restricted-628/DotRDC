/* Exercise the production queue with controlled path storage for the SH-4
 * simulator, which does not map the Dreamcast P1/P2 memory windows. */
#include "system/szfile.c"
static unsigned failures, cases, copied;
static int refuse_alloc;
static char duplicate[64];
static void *want;
#ifndef DOTR_NATIVE_PATHS
const struct dotr_disc_file dotr_disc_files[97]={{"DATA/CMODULE.MRG",12345,7}};
#endif
/* This fixture links no environment provider: routing must be self-contained. */
static const char *path_for(const void *p) {
    if(p!=want) ++failures;
    return "/Merge/CModule.Mrg";
}
char *SzMem_StrDup(char *p){++copied; return refuse_alloc?NULL:__builtin_strcpy(duplicate,path_for(p));}

s32 func_0019BEF0(const char *p){return __builtin_strlen(p);}
char *func_0019C478(const char *p,s32 ch){return __builtin_strrchr(p==want?path_for(p):p,ch);}
s32 SzDuel_Xax2New(s32 n){++failures; return -1;}
static void test(u32 id,int map,int size,int offset,int good,int sector) {
    Record_001FEDA0 r={0}; unsigned old=copied;
    want=(void *)id;
    int raw=id==0x80003039u;
#ifdef DOTR_NATIVE_PATHS
    raw=sector=0;
#else
    failures+=!!is_sector_001FEDA0(want)!=raw;
#endif
    /* The simulator cannot dereference P1/P2; use the same named path
     * after testing the ABI discriminator on the real alias value. */
    if (id && !raw) want=(void *)"/Merge/CModule.Mrg";
    int kind=map ? 0 : DOTR_FILE_EXACT_NAME;
    int ok=lSzFile_SetReadRequestParam(&r,0x800,kind,want,0x4400,size,offset,0x800,0x5500,23);
    ++cases;
    failures+=ok!=good;
    if(!ok || !good) return;
    failures+=(r.discFlag!=0)!=raw || r.type!=0x800 || r.mode!=0x4400 ||
              r.arg8!=0x5500 || r.arg9!=23 || r.offset!=(unsigned)offset;
#ifdef DOTR_NATIVE_PATHS
    failures+=r.id!=EXACT_DATA_BYTES;
#endif
    if(sector) failures+=r.file!=NULL || r.id!=(raw ? 12345 : 1);
    else failures+=r.file!=duplicate || __builtin_strcmp(duplicate,"/MERGE/CMODULE.MRG")!=0;
    failures+=copied!=old+(!sector);
}
static void never_complete(void *r,int ok){(void)r;(void)ok;++failures;}
#define FILE_CHECK(x) do { ++cases; failures+=!(x); } while(0)
static void sector_done(void *ctx,uint32_t ticket,int status){ (void)ctx;(void)ticket;(void)status;++failures; }
static void named(void) {
    Queue_001FECB0 *q=(void *)file_state;
    const char *path="/Merge/CModule.Mrg"; /* Deliberately collides with a legacy member. */
    want=(void *)path; file_initialized=1;
    unsigned old_copies=copied;
    q->head=255; q->count=1;
    Record_001FEDA0 *r=dotr_file_queue_named_range(path,8192,2048,4096,0x800,never_complete,23);
    FILE_CHECK(r==(void *)&q->requests[0] && q->count==2);
    FILE_CHECK(r && r->file==duplicate && !__builtin_strcmp(r->file,"/MERGE/CMODULE.MRG") && !r->discFlag);
    FILE_CHECK(r && !r->id && r->type==0x800 && !r->mode && !r->count &&
               r->arg8==(s32)never_complete && r->arg9==23);
    FILE_CHECK(r && r->size==4096 && r->offset==2048 && r->limit==4096 &&
               checked_name_size[0]==8192 && copied==old_copies+1);
    refuse_alloc=1;
    FILE_CHECK(!dotr_file_queue_named_range(path,8192,0,2048,1,never_complete,0) && q->count==2);
    refuse_alloc=0; old_copies=copied;
    FILE_CHECK(!dotr_file_queue_named_range(path,8192,6144,4096,1,never_complete,0));
    q->count=256;
    FILE_CHECK(!dotr_file_queue_named_range(path,8192,0,2048,1,never_complete,0));
    FILE_CHECK(copied==old_copies && q->count==256);
    q->count=0;
    uint32_t ticket=0;
    FILE_CHECK(!dotr_file_read_exact_sectors(path,8192,4096,(void *)0x4400,2048,sector_done,q,&ticket) && ticket);
    r=(void *)&q->requests[255];
    FILE_CHECK(r->file==duplicate && !r->discFlag && r->mode==0x4400 && !r->arg8);
    FILE_CHECK(exact_read.slot==255 && exact_read.file_bytes==8192 && exact_read.bytes==2048 &&
               exact_read.context==q && !checked_name_size[255] && q->count==1);
    FILE_CHECK(dotr_file_read_exact_owned(path,8192,0x800,never_complete,17)==-EBUSY && q->count==1);
}
/* Reference the original physical scan independently of the live ring. */
static void compare_queries(void) {
    Queue_001FECB0 *q=(void *)file_state;
    Record_001FF360 *rows=FILE_BASE(D_00320370_2);
    const unsigned counts[]={0,1,2,5,31,128,255,256};
    const s16 ids[]={-1,0x1400,0x401,0x1000,0x401,0x400,0x13ff};
    for(unsigned head=0;head<256;head+=17) {
        q->head=head;
        for(unsigned c=0;c<sizeof(counts)/sizeof(*counts);++c) {
            q->count=counts[c];
            for(unsigned n=0;n<256;++n) {
                Record_001FF360 *r=&rows[(head+n)&255];
                r->status=n<q->count && n%5!=1 ? (s32)(n&1) : -1;
                r->id=ids[(head+n)%7];
            }
            int busy=0, any=0, exact=0, group=0;
            for(unsigned i=0;i<256;++i) {
                if(rows[i].status<0) continue;
                if(!any) any=(s32)&rows[i];
                if(rows[i].id>=0 && rows[i].id<5120) busy=1;
                if(!exact && rows[i].id==0x401) exact=(s32)&rows[i];
                if(!group && (rows[i].id>>10)==1) group=(s32)&rows[i];
            }
            FILE_CHECK(SzFile_InqRequestEx()==busy);
            FILE_CHECK(SzFile_InqRequest(-1)==any);
            FILE_CHECK(SzFile_InqRequest(0x401)==exact);
            FILE_CHECK(SzFile_InqRequestX(1,1)==group);
        }
    }
}
__attribute__((noinline)) int dotr_file_kind_result(void){return failures!=0;}
int main(void){
    test(0x8c123400,0,2048,0,1,0); test(0xac123400,0,2048,0,1,0);
    test(0x8c123400,1,2048,0,1,1); test(0xac123400,1,2048,0,1,1);
    test(0x8d010000,0,2048,0,1,0); test(0xad010000,1,2048,0,1,1);
#ifdef DOTR_NATIVE_PATHS
    test(1,0,2049,1,1,0); test(1,1,2049,1,1,0);
    test(1,0,2049,-1,0,0); test(1,1,-2,0,0,0);
#else
    test(0x80003039,0,2048,0,1,1); test(0x80003039,1,2048,0,1,1);
    test(0x80003039,0,2049,0,0,1); test(0x80003039,1,2048,1,0,1);
#endif
    test(0,0,2048,0,0,0);
    named();
    Record_001FF360 *rows=FILE_BASE(D_00320370_2);
    for(unsigned i=0;i<256;++i) rows[i].status=-1;
    const s16 ids[]={-32768,-1,0,1023,1024,2048,3072,4096,5119,5120,32767};
    for(unsigned i=0;i<sizeof(ids)/sizeof(*ids);++i) {
        rows[255].id=ids[i];
        rows[255].status=0;
        int expected=0;
        for(int group=0;group<5;++group) expected |= !!SzFile_InqRequestX(group,1);
        FILE_CHECK(SzFile_InqRequestEx()==expected);
    }
    ((Queue_001FECB0 *)(void *)file_state)->count=2;
    rows[0].id=0; rows[0].status=1;
    FILE_CHECK(SzFile_InqRequestEx());
    compare_queries();
    return dotr_file_kind_result();
}
