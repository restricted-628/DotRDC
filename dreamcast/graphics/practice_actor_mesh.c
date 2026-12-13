#include "practice_actor_mesh.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* The admitted board meshes use a small set of repeated opaque state
 * records. Keep the header pool bounded at admission and index per strip. */
enum { ACTOR_HEADERS = 32 };

typedef struct {
    dotr_practice_model_asset_t asset;
    dotr_practice_model_draw_t draw;
    const pvr_poly_hdr_t **strip_headers;
    _Alignas(32) pvr_poly_hdr_t headers[ACTOR_HEADERS];
} actor_alternate_t;

struct dotr_practice_actor_mesh {
    pvr_chunk_cache_draw_t geometry;
    void *geometry_storage;
    actor_alternate_t *alternate;
    const pvr_poly_hdr_t **strip_headers;
    dotr_practice_model_asset_t asset;
    dotr_practice_actor_binding_t packed;
    retained_skin_run_t *skin_runs;
    dotr_practice_model_draw_t draw;
    dotr_model_material_t materials[7];
    float pivot[3];
    _Alignas(32) pvr_poly_hdr_t headers[ACTOR_HEADERS];
};

static int prepare_actor_geometry(dotr_practice_actor_mesh_t *mesh,
                                  const dotr_practice_actor_view_t *view,
                                  const pvr_poly_cxt_t *base) {
    const dotr_practice_span_t *spans = view->body;
    const dotr_practice_span_t bounds = spans[DOTR_ACTOR_BOUNDS];
    const size_t nodes = view->plan->node_count;
    const size_t material_bytes = spans[DOTR_ACTOR_MATERIAL].bytes;
    const size_t materials = material_bytes / sizeof(dotr_model_material_record_t);
    if(nodes < 2 || !bounds.data || bounds.bytes != sizeof(float) + nodes * sizeof(dotr_model_node_sphere_t)
       || !materials || materials > sizeof(mesh->materials)/sizeof(*mesh->materials)
       || material_bytes % sizeof(dotr_model_material_record_t)
       || !spans[DOTR_ACTOR_MATERIAL].data)
        return -EBADMSG;

    const dotr_model_node_sphere_t *root = (const void *)((const uint8_t *)bounds.data + sizeof(float));
    int result = dotr_practice_build_geometry(&mesh->geometry, &mesh->geometry_storage,
        spans[DOTR_ACTOR_VERTEX], spans[DOTR_ACTOR_POLYGON], root);
    if(result < 0)
        return result;

    const pvr_chunk_model_cache_t *cache = &mesh->geometry.cache;
    size_t samples = 0;
    for(size_t i = 0; i < cache->vertex_count; ++i) {
        const size_t index = cache->source_indices[i];
        if(index >= samples)
            samples = index + 1;
    }
    const dotr_practice_actor_source_t source = {
        .skeleton = spans[DOTR_ACTOR_SKELETON].data, .skeleton_bytes = spans[DOTR_ACTOR_SKELETON].bytes,
        .skin = spans[DOTR_ACTOR_SKIN].data, .skin_bytes = spans[DOTR_ACTOR_SKIN].bytes,
        .bounds = bounds.data, .bounds_bytes = bounds.bytes, .node_count = nodes, .sample_count = samples,
    };
    result = dotr_practice_actor_bind(&mesh->packed, &source, mesh->materials, materials);
    if(result < 0)
        return result;
    result = dotr_practice_actor_compact_joints(&mesh->packed.topology,
                                                (void *)source.skeleton, (void *)source.skin);
    if(result < 0)
        return result;

    const dotr_model_pose_node_t *skeleton = mesh->packed.topology.model.nodes;
    const float factor = mesh->packed.translation_factor;
    for(unsigned i = 0; i < 3; ++i)
        mesh->pivot[i] = skeleton[1].translation[i] / factor;

    mesh->asset = (dotr_practice_model_asset_t){
        .geometry = &mesh->geometry, .skin = spans[DOTR_ACTOR_SKIN], .materials = spans[DOTR_ACTOR_MATERIAL],
        .skeleton = skeleton, .root = mesh->packed.spheres, .slot = view->slot, .node_count = nodes,
        .translation_factor = factor, .textures = view->textures,
    };
    memcpy(mesh->asset.motion, view->motion, sizeof(mesh->asset.motion));
    if(cache->strip_count > SIZE_MAX / sizeof(*mesh->strip_headers))
        return -EOVERFLOW;
    mesh->strip_headers = malloc(cache->strip_count * sizeof(*mesh->strip_headers));
    if(!mesh->strip_headers)
        return -ENOMEM;
    result = dotr_practice_packed_opaque_bind(&mesh->draw, &mesh->asset, &mesh->packed, mesh->pivot,
        base, mesh->headers, mesh->strip_headers, cache->strip_count, ACTOR_HEADERS);
    if(result < 0 || !view->animated_textures.table.binding_count)
        return result;

    actor_alternate_t *alternate = aligned_alloc(_Alignof(actor_alternate_t), sizeof(*alternate));
    if(!alternate)
        return -ENOMEM;
    mesh->alternate = alternate;
    alternate->strip_headers = malloc(cache->strip_count * sizeof(*mesh->strip_headers));
    if(!alternate->strip_headers)
        return -ENOMEM;
    alternate->asset = mesh->asset;
    alternate->asset.textures = view->animated_textures;
    return dotr_practice_packed_opaque_bind(&alternate->draw, &alternate->asset, &mesh->packed, mesh->pivot,
        base, alternate->headers, alternate->strip_headers, cache->strip_count, ACTOR_HEADERS);
}

int dotr_practice_actor_mesh_open(dotr_practice_actor_mesh_t **out,
                                  const dotr_practice_actor_view_t *view,
                                  const pvr_poly_cxt_t *base) {
    if(!out || !view || !view->plan || !base)
        return -EINVAL;

    dotr_practice_actor_mesh_t *mesh = aligned_alloc(_Alignof(dotr_practice_actor_mesh_t), sizeof(*mesh));
    if(!mesh)
        return -ENOMEM;
    memset(mesh, 0, sizeof(*mesh));
    const int result = prepare_actor_geometry(mesh, view, base);
    if(result < 0) {
        dotr_practice_actor_mesh_close(mesh);
        return result;
    }
    mesh->skin_runs = dotr_practice_actor_schedule(&mesh->packed.topology);
    *out = mesh;
    return 0;
}

const dotr_practice_model_draw_t *dotr_practice_actor_mesh_draw(const dotr_practice_actor_mesh_t *mesh) {
    return mesh ? &mesh->draw : NULL;
}

const dotr_practice_model_draw_t *dotr_practice_actor_mesh_animated_draw(const dotr_practice_actor_mesh_t *mesh) {
    return mesh && mesh->alternate ? &mesh->alternate->draw : NULL;
}

void dotr_practice_actor_mesh_close(dotr_practice_actor_mesh_t *mesh) {
    if(mesh) {
        if(mesh->alternate) {
            free(mesh->alternate->strip_headers);
            free(mesh->alternate);
        }
        free(mesh->strip_headers);
        free(mesh->skin_runs);
        free(mesh->geometry_storage);
        free(mesh);
    }
}
