/* Convert native Compact streams to the selected KOS SDK's ordinary CACH
   cache section. All pointers and temporary plan storage stay on the PC. */
#include <dc/pvr_chunk_cache_asset.h>
#include <errno.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static void *read_stream(const char *path, size_t word, size_t *count) {
    FILE *f = fopen(path, "rb");
    void *buf = NULL;
    long n;
    if(!f) return NULL;
    if(fseek(f, 0, SEEK_END) || (n = ftell(f)) <= 0 || (size_t)n % word ||
       fseek(f, 0, SEEK_SET)) goto done;
    buf = malloc((size_t)n);
    if(buf && fread(buf, 1, (size_t)n, f) != (size_t)n) {
        free(buf);
        buf = NULL;
    }
    if(buf) *count = (size_t)n / word;
done:
    fclose(f);
    return buf;
}

/* The game supplies a live posed bound for moving models. Keep a conservative
   origin-centered reference bound in the serialized cache as well. */
static int reference_radius(pvr_chunk_model_t *model) {
    pvr_chunk_iterator_t it;
    pvr_chunk_record_t record;
    double max_squared = 0.0;
    int rc;
    if(pvr_chunk_vertex_iterator_init(&it, model->vertex_words, model->vertex_word_count))
        return -1;
    while((rc = pvr_chunk_iterator_next(&it, &record)) > 0) {
        if(record.record_class != PVR_CHUNK_RECORD_VERTEX) continue;
        pvr_chunk_vertex_batch_t batch;
        if(pvr_chunk_vertex_batch_decode(&record, &batch)) return -1;
        for(size_t i=0; i<batch.entry_count; ++i) {
            pvr_chunk_vertex_view_t v;
            if(pvr_chunk_vertex_batch_get(&batch, i, &v)) return -1;
            double x=v.position[0], y=v.position[1], z=v.position[2];
            max_squared = fmax(max_squared, x*x + y*y + z*z);
        }
    }
    if(rc < 0) return -1;
    model->radius = nextafterf((float)sqrt(max_squared), INFINITY);
    return isfinite(model->radius) ? 0 : -1;
}

static int write_section(const char *path, const void *data, size_t bytes) {
    FILE *f = fopen(path, "wbx");
    if(!f) return -1;
    size_t written = fwrite(data, 1, bytes, f);
    if(fclose(f) || written != bytes) {
        remove(path);
        return -1;
    }
    return 0;
}

int main(int argc, char **argv) {
    if(argc != 4) {
        fprintf(stderr, "usage: %s vertex-stream polygon-stream new-cache\n", argv[0]);
        return 2;
    }
    int rc = 1;
    pvr_chunk_model_t model = {0};
    void *vertices = read_stream(argv[1], sizeof(uint32_t), &model.vertex_word_count);
    void *polygons = read_stream(argv[2], sizeof(uint16_t), &model.polygon_word_count);
    model.vertex_words = vertices;
    model.polygon_words = polygons;
    pvr_chunk_model_view_t view;
    pvr_chunk_model_plan_requirements_t req;
    pvr_chunk_model_plan_t plan;
    pvr_chunk_cache_requirements_t need;
    pvr_chunk_model_cache_t cache;
    pvr_chunk_vertex_index_entry_t *index = NULL;
    void *storage = NULL, *wire = NULL;
    size_t length = 0;
    if(!vertices || !polygons || reference_radius(&model) || pvr_chunk_model_open(&model, &view) ||
       pvr_chunk_model_plan_query(&view, &req)) goto done;
    index = calloc(req.vertex_index_entries, sizeof(*index));
    if(!index || pvr_chunk_model_plan_build(&view, index, req.vertex_index_entries, &plan) ||
       pvr_chunk_model_cache_query(&plan, &need)) goto done;
    storage = aligned_alloc(PVR_CHUNK_CACHE_ALIGNMENT, need.bytes);
    if(!storage || pvr_chunk_model_cache_build(&plan, storage, need.bytes, NULL, NULL, &cache) ||
       pvr_chunk_model_cache_section_query(&cache, &length)) goto done;
    /* Exercise the same decoder used by the game, with host asset checks
       enabled, before the cache becomes a trusted disc member. */
    pvr_chunk_cache_section_requirements_t work;
    pvr_chunk_cache_draw_t draw;
    wire = aligned_alloc(PVR_CHUNK_CACHE_ALIGNMENT, length);
    if(!wire || pvr_chunk_model_cache_section_serialize(&cache, wire, length) ||
       pvr_chunk_cache_section_ordinary_query(wire, length, &work)) goto done;
    free(storage);
    storage = aligned_alloc(work.alignment, work.bytes);
    if(!storage || pvr_chunk_cache_section_load_ordinary(wire, length, storage, work.bytes, &draw) ||
       write_section(argv[3], wire, length)) goto done;
    rc = 0;
done:
    if(rc) perror("Compact cache conversion");
    free(wire);
    free(storage);
    free(index);
    free(polygons);
    free(vertices);
    return rc;
}
