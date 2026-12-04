/* Production registry, callback and RH2 relocator; controlled file completion. */
#include "common.h"
#include <stdarg.h>
typedef struct { u32 id, off, desc, count, *offsets; } Member;
typedef struct { u8 *data; u32 length, mode, group, n; Member *member; } Pack;
extern Pack packs[], packs_end[];
static u32 req[9], releases, failures, members, cases, rejected;
static char path[]="T:test"; static void *backing;
static int merge_requests, in_merge;
#define CHECK(x) do { if (!(x)) ++failures; } while (0)
s32 SzFile_ReadRequestParam(s32 owner,s32 type,s32 file,s32 addr,s32 size,s32 offset,
                            s32 length,s32 cb,s64 user) {
    CHECK(type==0 && *(char *)file=='T' && cb==(s32)lSzText_LoadFileCB);
    if (in_merge) {
        CHECK(owner==0x1000 && addr==0 && size==-1 && offset==0 && length==-1);
        CHECK(!__builtin_strcmp((char *)file,"T:/MERGE/PICPACK.mrg"));
        ++merge_requests;
    }
    req[7]=(u32)user; return 1;
}
char *SzMem_StrDup(char *s) { return path; }
void SzMem_Free(s32 p) { if (p==(s32)backing) ++releases; else CHECK(p==(s32)path); }
u8 *SzFile_GetEnv(s32 key) { CHECK(!__builtin_strcmp((char *)key,"HOME")); return (u8 *)"T:"; }
/* Only this filename pattern belongs to the covered merge request. */
s32 func_0019B648(char *s,const char *fmt,...) {
    va_list ap; va_start(ap,fmt);
    char *dir=va_arg(ap,char *), *name=va_arg(ap,char *);
    va_end(ap);
    CHECK(!__builtin_strcmp(fmt,"%s/MERGE/%s.mrg"));
    __builtin_strcpy(s,dir); __builtin_strcat(s,"/MERGE/");
    __builtin_strcat(s,name); __builtin_strcat(s,".mrg"); return __builtin_strlen(s);
}
/* Other selectors use duel state; none is part of the PICPACK request. */
s32 SzModel_Preset(s32 i,s32 k,s32 n) { ++failures; return 0; }
s32 SzDuel_DelUnit(s32 s,s32 u) { ++failures; return 0; }
s32 SzData_GetLeader(s32 p,s32 d) { ++failures; return 0; }
s32 SzData_GetCurrentDeck(s32 s) { ++failures; return 0; }
s32 SzData_ExchSpecial(s32 p,s32 c) { ++failures; return 0; }
s32 SzDuel_InqDeck(s32 p,s32 s) { ++failures; return 0; }
s32 SzData_GetConstDeck(s32 d,s32 s) { ++failures; return 0; }
static void queue(void *data,u32 size,u32 mode,int owned) {
    backing=data; releases=0;
    CHECK(SzText_LoadFileEx(0,mode,path,owned?0:(s32)data,size,0,size));
    req[2]=req[4]=size; req[3]=(u32)owned<<31; req[5]=(u32)data;
}
__attribute__((noinline)) int pack_done(void) { return failures; }
int main(void) {
    SzText_Init();
    /* A malformed second member must not rebase or publish the valid first.
       Also exercise a read shorter than allocation and a descriptor outside its member. */
    Pack *p=packs;
    for (int i=0;i<4;i++) {
        u32 *first=(u32 *)p->data;
        u32 *second=(u32 *)(p->data+p->member[1].off);
        u32 saved=second[4];
        if (i==0) second[4]=second[2];
        if (i==2) for (int j=0;j<1023;j++) CHECK(SzText_AddFile(5,j,0,16));
        if (i==3) CHECK(SzText_LoadFileEx(p->group,p->member[1].id,path,0,64,0,64));
        u32 pending=req[7];
        queue(p->data,p->length,p->mode,1);
        if (i==1) req[4]=32;
        lSzText_LoadFileCB(req,1);
        CHECK(!first[3] && !SzText_GetItem(0,p->mode) && !SzText_GetItem(p->group,p->member[0].id));
        CHECK(releases==1);
        if (i==3) { req[7]=pending; lSzText_LoadFileCB(req,0); }
        SzText_Free(-1,-1); second[4]=saved; ++rejected;
    }
    for (p=packs;p<packs_end;++p) {
        int owned=p!=packs_end-1;
        if (p->mode==1) {
            backing=p->data; releases=0; in_merge=1;
            CHECK(SzText_LoadMerge(1,1)); CHECK(merge_requests==1); in_merge=0;
            req[2]=req[4]=p->length; req[3]=1u<<31; req[5]=(u32)p->data;
        } else queue(p->data,p->length,p->mode,owned);
        lSzText_LoadFileCB(req,1);
        CHECK(SzText_GetReadyItem(0,p->mode)!=NULL);
        for (u32 i=0;i<p->n;i++) {
            Member m=p->member[i]; u32 *h=(u32 *)(p->data+m.off);
            CHECK(h[3]==(u32)h && h[0x58/4]==m.count);
            CHECK(SzText_LoadRequest(p->group,m.id)==(s32)h);
            for (u32 j=0;j<m.count;j++)
                CHECK(h[m.desc/4+12*j+1]==(u32)h+m.offsets[j]);
            ++members;
        }
        CHECK(SzText_Free(0,p->mode)); CHECK(releases==0);
        if (owned) {
            for (u32 i=0;i<p->n;i++) {
                CHECK(SzText_LoadRequest(p->group,p->member[i].id)==(s32)(p->data+p->member[i].off));
                CHECK(SzText_Free(p->group,p->member[i].id));
                CHECK(releases==(i+1==p->n));
            }
        } else for (u32 i=0;i<p->n;i++) CHECK(!SzText_GetItem(p->group,p->member[i].id));
        ++cases;
    }
    return pack_done();
}
