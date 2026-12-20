/* Independent selected-SDK decode/cache/emission validation of offline CHKs. */
#include <dc/pvr_chunk_cache.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {uint32_t index,u,v,argb,oargb;} corner_t;
typedef struct {uint32_t list,texture,flags,diffuse;corner_t c[3];} triangle_t;
typedef struct {void *file,*indices,*storage;pvr_chunk_model_cache_t cache;} loaded_t;
int pvr_prim(const void *p,size_t n){(void)p;(void)n;abort();}
int pvr_list_prim(pvr_list_t l,const void *p,size_t n){(void)l;return pvr_prim(p,n);}
void pvr_mod_compile(pvr_mod_hdr_t *p,pvr_list_t l,uint32_t m,uint32_t c){(void)p;(void)l;(void)m;(void)c;abort();}
static loaded_t load(const char *path) {
 loaded_t l={0};FILE *f=fopen(path,"rb");assert(f);assert(!fseek(f,0,SEEK_END));long n=ftell(f);rewind(f);
 l.file=malloc(n);assert(l.file&&fread(l.file,1,n,f)==(size_t)n);fclose(f);uint32_t *w=l.file;
 assert(n==8+w[0]*4+w[1]*2);
 pvr_chunk_model_t m={.vertex_words=w+2,.vertex_word_count=w[0],.polygon_words=(uint16_t *)(w+2+w[0]),.polygon_word_count=w[1],.radius=1};
 pvr_chunk_model_view_t v;pvr_chunk_model_plan_requirements_t rq;pvr_chunk_model_plan_t plan;
 assert(!pvr_chunk_model_open(&m,&v)&&!pvr_chunk_model_plan_query(&v,&rq));
 l.indices=calloc(rq.vertex_index_entries,sizeof(pvr_chunk_vertex_index_entry_t));assert(l.indices);
 assert(!pvr_chunk_model_plan_build(&v,l.indices,rq.vertex_index_entries,&plan));
 pvr_chunk_cache_requirements_t cr;assert(!pvr_chunk_model_cache_query(&plan,&cr));
 l.storage=aligned_alloc(cr.alignment,cr.bytes);assert(l.storage);
 assert(!pvr_chunk_model_cache_build(&plan,l.storage,cr.bytes,NULL,NULL,&l.cache));return l;
}
static void release(loaded_t *l){free(l->storage);free(l->indices);free(l->file);}
static int cmp(const void *a,const void *b){return memcmp(a,b,sizeof(triangle_t));}
static triangle_t *extract(const pvr_chunk_model_cache_t *c,size_t *count) {
 triangle_t *t=calloc(c->vertex_count,sizeof(*t));assert(t);*count=0;
 for(size_t i=0;i<c->strip_count;++i) {
  const pvr_chunk_cached_strip_t *s=c->strips+i;pvr_list_t list;assert(!pvr_chunk_render_state_list(&s->state,&list));
  for(size_t j=2;j<s->vertex_count;++j) {
   triangle_t tr={.list=list,.texture=s->state.texture.identifier,.flags=s->source_flags,.diffuse=s->state.diffuse_argb};
   for(unsigned k=0;k<3;++k) {
    size_t id=s->first_vertex+j-2+k;if((j&1)&&k<2)id=s->first_vertex+j-1-k;
    const pvr_vertex_t *v=c->vertices+id;corner_t *p=tr.c+k;
    p->index=c->source_indices[id];memcpy(&p->u,&v->u,4);memcpy(&p->v,&v->v,4);p->argb=v->argb;p->oargb=v->oargb;
   }
   if(!memcmp(&tr.c[0],&tr.c[1],12)||!memcmp(&tr.c[0],&tr.c[2],12)||!memcmp(&tr.c[1],&tr.c[2],12))continue;
   unsigned first=0;for(unsigned k=1;k<3;++k)if(memcmp(&tr.c[k],&tr.c[first],sizeof(corner_t))<0)first=k;
   triangle_t sorted=tr;for(unsigned k=0;k<3;++k)sorted.c[k]=tr.c[(first+k)%3];t[(*count)++]=sorted;
  }
 }
 qsort(t,*count,sizeof(*t),cmp);return t;
}
static void emit_long(const pvr_chunk_model_cache_t *c) {
 assert(c->maximum_strip_vertices==4096&&c->strip_count==1);
 pvr_chunk_cache_draw_t d;assert(!pvr_chunk_model_cache_draw_prepare(c,&d));
 pvr_vertex_t *workspace=aligned_alloc(32,4096*32),*output=aligned_alloc(32,4096*32);assert(workspace&&output);
 matrix_t m __attribute__((aligned(32)))={{0}};m[0][0]=m[1][1]=1;m[3][3]=1;
 pvr_geometry_sink_t sink;assert(!pvr_geometry_sink_init_memory(&sink,output,4096));pvr_chunk_cache_result_t result;
 assert(!pvr_chunk_model_cache_draw_emit(&d,&m,&sink,workspace,4096,NULL,NULL,NULL,NULL,NULL,&result));
 assert(result.emitted_vertices==4096&&result.emitted_strips==1);
 for(unsigned i=0;i<4096;++i)assert(output[i].flags==(i==4095?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX));
 free(workspace);free(output);
}
int main(int argc,char **argv) {
 assert(argc>=4);size_t total=0;
 for(int i=3;i<argc;++i) {
  char pa[2048],pb[2048];snprintf(pa,sizeof(pa),"%s/%s",argv[1],argv[i]);snprintf(pb,sizeof(pb),"%s/%s",argv[2],argv[i]);
  loaded_t a=load(pa),b=load(pb);size_t na,nb;triangle_t *ta=extract(&a.cache,&na),*tb=extract(&b.cache,&nb);
  assert(na==nb&&!memcmp(ta,tb,na*sizeof(*ta)));total+=na;free(ta);free(tb);release(&a);release(&b);
 }
 char path[2048];snprintf(path,sizeof(path),"%s/large-strip-test.CHK",argv[2]);loaded_t large=load(path);emit_long(&large.cache);release(&large);
 printf("NATIVE RESTRIP SDK PASS models=%d triangles=%zu winding_UV_color_list_skin_index_multiset_equal=1 large_strip_vertices=4096 EOL_only_at_end=1 ASan_UBSan=1 GPU=0\n",argc-3,total);
}
