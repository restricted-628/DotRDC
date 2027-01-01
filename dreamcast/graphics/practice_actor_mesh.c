#include "practice_actor_mesh.h"
#include "actor_geometry.h"
#include "board_lod.h"
#include "retained_skin.h"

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

typedef struct {
    dotr_practice_model_draw_t draw;
    dotr_field_mixed_t offsets;
} actor_phase_t;

struct dotr_practice_actor_mesh {
    pvr_chunk_cache_draw_t geometry;
    void *geometry_storage;
    dotr_actor_geometry_t *board_lod;
    actor_alternate_t *alternate;
    actor_phase_t *phases;
    const pvr_poly_hdr_t **combinations;
    unsigned phase_count;
    const pvr_poly_hdr_t **strip_headers;
    dotr_practice_model_asset_t asset;
    dotr_practice_actor_binding_t packed;
    retained_skin_run_t *skin_runs, *board_runs;
    dotr_practice_actor_binding_t board_binding;
    dotr_practice_model_draw_t draw;
    dotr_model_material_t materials[10];
    float pivot[3];
    _Alignas(32) pvr_poly_hdr_t headers[ACTOR_HEADERS];
};

static int prepare_actor_geometry(dotr_practice_actor_mesh_t *mesh,
                                  const dotr_practice_actor_view_t *view,
                                  const pvr_poly_cxt_t *base, dotr_board_source_t *board) {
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
    dotr_practice_span_t polygon = spans[DOTR_ACTOR_POLYGON];
    if(!polygon.data || !(polygon.bytes = dotr_board_polygon_bytes(polygon.data, polygon.bytes)))
        return -EBADMSG;
    const dotr_practice_span_t vertex = spans[DOTR_ACTOR_VERTEX];
    int result = -ENOTSUP;
    if(view->resident && vertex.data && !(vertex.bytes & 3) && !(polygon.bytes & 1)) {
        const pvr_chunk_model_t raw = {
            .vertex_words = vertex.data, .vertex_word_count = vertex.bytes / 4,
            .polygon_words = polygon.data, .polygon_word_count = polygon.bytes / 2,
            .center = {root->center[0], root->center[1], root->center[2]}, .radius = root->radius,
        };
        result = dotr_board_geometry(board, &raw);
    }
    size_t samples = 0, strips;
    if(!result) {
        mesh->geometry_storage = board->geometry;
        samples = board->samples;
        strips = board->geometry->strip_count;
    } else {
        if(result != -ENOTSUP) return result;
        board = NULL;
        result = dotr_practice_build_geometry(&mesh->geometry, &mesh->geometry_storage,
            vertex, polygon, root);
        if(result < 0) return result;
        const pvr_chunk_model_cache_t *cache = &mesh->geometry.cache;
        strips = cache->strip_count;
        for(size_t i = 0; i < cache->vertex_count; ++i) {
            const size_t index = cache->source_indices[i];
            if(index >= samples) samples = index + 1;
        }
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
        .geometry = board ? NULL : &mesh->geometry, .resident = view->resident,
        .skin = spans[DOTR_ACTOR_SKIN], .materials = spans[DOTR_ACTOR_MATERIAL],
        .skeleton = skeleton, .root = mesh->packed.spheres, .slot = view->slot, .node_count = nodes,
        .translation_factor = factor, .textures = view->textures,
    };
    memcpy(mesh->asset.motion, view->motion, sizeof(mesh->asset.motion));
    if(strips > SIZE_MAX / sizeof(*mesh->strip_headers))
        return -EOVERFLOW;
    mesh->strip_headers = malloc(strips * sizeof(*mesh->strip_headers));
    if(!mesh->strip_headers)
        return -ENOMEM;
    result = dotr_practice_packed_opaque_bind(&mesh->draw, &mesh->asset, &mesh->packed, mesh->pivot,
        base, mesh->headers, mesh->strip_headers, strips, ACTOR_HEADERS - (view->plan->physical_id == 679), board);
    if(result < 0)
        return result;
    /* Both halves of a whole-image pair have immutable material bindings.
     * Sheet views still need per-strip UV selection. */
    mesh->draw.fixed_actor_textures = !view->plan->secondary && !view->plan->tertiary &&
        (!view->plan->animation || view->plan->animation->cycle ||
         (!view->plan->animation->atlas && view->animated_textures.table.binding_count));
    if(!view->animated_textures.table.binding_count)
        return 0;

    actor_alternate_t *alternate = aligned_alloc(_Alignof(actor_alternate_t), sizeof(*alternate));
    if(!alternate)
        return -ENOMEM;
    mesh->alternate = alternate;
    alternate->strip_headers = malloc(strips * sizeof(*mesh->strip_headers));
    if(!alternate->strip_headers)
        return -ENOMEM;
    alternate->asset = mesh->asset;
    alternate->asset.textures = view->animated_textures;
    result = dotr_practice_packed_opaque_bind(&alternate->draw, &alternate->asset, &mesh->packed, mesh->pivot,
        base, alternate->headers, alternate->strip_headers, strips, ACTOR_HEADERS, board);
    if(!result)
        alternate->draw.fixed_actor_textures = mesh->draw.fixed_actor_textures;
    return result;
}

/* Freeze all legal views at admission. No per-frame allocation or writes to
 * a borrowed strip cache. Only the mixed blink masks need extra pointers. */
static int prepare_phases(dotr_practice_actor_mesh_t *mesh, const dotr_practice_actor_view_t *view,
                          const dotr_actor_group_t *groups) {
    const dotr_practice_actor_plan_t *plan = view->plan;
    const dotr_actor_cycle_t *cycle = plan->animation ? plan->animation->cycle : NULL;
    if(plan->program && plan->program->tracks_count) {
        if(!view->sheet || view->sheet->program != plan->program || cycle)
            return -EBADMSG;
        size_t last = 0;
        for(size_t j=0; j<plan->program->span_count; ++j) {
            const dotr_actor_uv_span_t *s = plan->program->spans+j;
            if(s->first < last || s->first >= s->end || s->end > dotr_mesh_strips(&mesh->draw.mesh) ||
               s->group >= plan->program->group_count)
                return -EBADMSG;
            last = s->end;
        }
        mesh->phases = calloc(1,sizeof(*mesh->phases));
        if(!mesh->phases) return -ENOMEM;
        mesh->phases->offsets.program = view->sheet;
        if(plan->physical_id == 679) {
            if(dotr_mesh_strips(&mesh->draw.mesh) != 344 || mesh->draw.has_cutout ||
               mesh->draw.opaque_packets || mesh->draw.blend_packets > UINT16_MAX-10)
                return -EBADMSG;
            for(unsigned i=0; i<128; ++i)
                if(mesh->strip_headers[i]->m2.blend_dst != PVR_BLEND_ONE)
                    return -EBADMSG;
            pvr_poly_cxt_t c;
            pvr_poly_cxt_col(&c, PVR_LIST_TR_POLY);
            c.gen.culling = PVR_CULLING_NONE;
            c.gen.fog_type = PVR_FOG_DISABLE;
            c.depth.comparison = PVR_DEPTHCMP_ALWAYS;
            c.depth.write = PVR_DEPTHWRITE_DISABLE;
            c.blend.src = PVR_BLEND_INVDESTCOLOR;
            c.blend.dst = PVR_BLEND_ZERO;
            pvr_poly_compile(&mesh->headers[ACTOR_HEADERS-1], &c);
            mesh->phases->offsets.invert = &mesh->headers[ACTOR_HEADERS-1];
            mesh->phases->offsets.subtract_end = 128;
            mesh->draw.blend_packets += 10;
        }
        mesh->draw.sheet_phase = &mesh->phases->offsets;
        return 0;
    }
    if(!cycle) return 0;
    const pvr_chunk_model_cache_t *cache = mesh->draw.mesh.cache;
    const size_t count = dotr_mesh_strips(&mesh->draw.mesh);
    mesh->phase_count = cycle->phases;
    mesh->phases = calloc(cycle->phases-1, sizeof(*mesh->phases));
    if(!mesh->phases) return -ENOMEM;
    if(cycle->second) {
        if(!mesh->alternate || cycle->phases != 4 || count > SIZE_MAX / (2*sizeof(*mesh->combinations)))
            return -EBADMSG;
        mesh->combinations = malloc(2*count*sizeof(*mesh->combinations));
        if(!mesh->combinations) return -ENOMEM;
        const pvr_chunk_texture_binding_t *bindings = view->textures.table.bindings;
        unsigned first_id = bindings[plan->animation->surface].identifier;
        unsigned second_id = bindings[cycle->second].identifier;
        for(unsigned i = 0; i < 2; ++i) {
            const pvr_poly_hdr_t **p = mesh->combinations+i*count;
            const dotr_actor_group_t *group = groups;
            for(size_t j = 0; j < count; ++j) {
                if(group && j == group->end) ++group;
                unsigned id = group ? group->state.texture.identifier : cache->strips[j].state.texture.identifier;
                p[j] = id == (i ? second_id : first_id) ? mesh->alternate->strip_headers[j] : mesh->strip_headers[j];
            }
            mesh->phases[i].draw = mesh->draw;
            mesh->phases[i].draw.materials = p;
        }
        mesh->phases[2].draw = mesh->alternate->draw;
        return 0;
    }
    for(unsigned n = 1; n < cycle->phases; ++n) {
        actor_phase_t *phase = mesh->phases+n-1;
        phase->draw = mesh->draw;
        phase->draw.sheet_phase = &phase->offsets;
        for(unsigned i = 0; i < cycle->count; ++i) {
            unsigned surface = cycle->spans[i].surface, cols = cycle->spans[i].columns;
            if(surface >= plan->surface_count || !cols || cycle->spans[i].end > count)
                return -EBADMSG;
            phase->offsets.sheets[i] = (dotr_field_uv_range_t){
                cycle->spans[i].first, cycle->spans[i].end,
                (float)(n % cols) / cols,
                (float)((n / cols) % 3 * cycle->spans[i].pitch) / plan->surface[surface].height, 1.0f
            };
        }
    }
    return 0;
}

/* All material headers and per-phase choices have been frozen. Publish the
 * same reduced topology to every draw variant before retiring the SDK cache. */
static int pack_board(dotr_practice_actor_mesh_t *mesh, const dotr_practice_actor_view_t *view) {
    const bool direct = mesh->draw.mesh.actor != NULL;
    dotr_actor_geometry_t *geometry = mesh->geometry_storage;
    int rc;
    if(!direct) {
        rc = dotr_field_pack_actor(&geometry, &mesh->geometry.cache);
        if(rc) return rc;
    }
    const dotr_practice_span_t poly = view->body[DOTR_ACTOR_POLYGON];
    const uint16_t *words = view->plan->inline_lod.words;
    size_t bytes = view->plan->inline_lod.bytes;
    size_t prefix = dotr_board_polygon_bytes(poly.data, poly.bytes);
    if(prefix < poly.bytes) {
        words = (const void *)((const uint8_t *)poly.data + prefix);
        bytes = poly.bytes - prefix - 8;
    }
    if(words) {
        rc = dotr_board_unpack_lod(&mesh->board_lod, geometry, words, bytes);
        if(rc) {
            if(!direct) free(geometry);
            return rc;
        }
        mesh->draw.board_lod = mesh->board_lod;
    }
    mesh->draw.mesh.cache = NULL;
    mesh->draw.mesh.actor = geometry;
    mesh->asset.geometry = NULL;
    if(mesh->alternate) {
        mesh->alternate->draw.mesh = mesh->draw.mesh;
        mesh->alternate->asset.geometry = NULL;
    }
    for(unsigned i = 1; i < mesh->phase_count; ++i)
        mesh->phases[i-1].draw.mesh = mesh->draw.mesh;
    if(!direct) free(mesh->geometry_storage);
    mesh->geometry_storage = geometry;
    mesh->geometry = (pvr_chunk_cache_draw_t){0};
    return 0;
}

/* Reduced strips still use the original projected vertex indices. Build
 * a sparse list once, so distant draws only skin referenced rows. Keep
 * weighted rows intact and never merge different rigid joints or gaps. */
static size_t board_spans(const retained_packed_model_t *source, const uint8_t *used,
                          retained_skin_run_t *runs) {
    const uint8_t *base = source->skin, *cursor = base;
    size_t count = 0, previous = SIZE_MAX;
    for(size_t i = 0; i < source->model.sample_count; ++i) {
        const dotr_packed_skin_row_t *row = (const void *)cursor;
        if(used[i]) {
            const size_t key = dotr_packed_skin_uses_weights(row) ?
                source->model.joint_count : row->influences[0].joint;
            if(key != previous) {
                const size_t offset = (size_t)(cursor - base) / sizeof(uint32_t);
                if(offset > UINT16_MAX)
                    return 0; /* Retain the full schedule for a larger stream. */
                if(runs) runs[count] = (retained_skin_run_t){(uint16_t)offset, (uint16_t)i, 1};
                ++count;
            } else if(runs) {
                ++runs[count - 1].count;
            }
            previous = key;
        } else {
            previous = SIZE_MAX;
        }
        cursor += dotr_packed_skin_row_bytes(row);
    }
    return count;
}

static void prepare_board_skin(dotr_practice_actor_mesh_t *mesh) {
    const dotr_actor_geometry_t *lod = mesh->board_lod;
    if(!lod) return;
    mesh->board_binding = mesh->packed;
    retained_packed_model_t *board = &mesh->board_binding.topology;
    const size_t n = board->model.sample_count;
    if(!n || n > UINT16_MAX) return;
    uint8_t *used = calloc(n, 1);
    if(!used) return;
    for(size_t i = 0; i < lod->vertex_count; ++i)
        used[lod->indices[i]] = 1; /* admitted indices from the full mesh */
    const size_t count = board_spans(board, used, NULL);
    /* At most 8 KiB per resident actor. Allocation pressure simply
     * leaves the full schedule paired with the same reduced geometry. */
    if(count && count <= 8192 / sizeof(*mesh->board_runs)) {
        mesh->board_runs = malloc(count * sizeof(*mesh->board_runs));
        if(mesh->board_runs) {
            board->run_count = board_spans(board, used, mesh->board_runs);
            board->runs = mesh->board_runs;
        }
    }
    free(used);
}

const dotr_practice_actor_binding_t *dotr_practice_actor_board_skin(const dotr_practice_actor_mesh_t *mesh) {
    return &mesh->board_binding;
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
    dotr_board_source_t board = {0};
    int result = prepare_actor_geometry(mesh, view, base, &board);
    if(!result)
        result = prepare_phases(mesh, view, board.groups);
    free(board.groups);
    if(!result && view->resident)
        result = pack_board(mesh, view);
    if(result < 0) {
        dotr_practice_actor_mesh_close(mesh);
        return result;
    }
    mesh->skin_runs = dotr_practice_actor_schedule(&mesh->packed.topology);
    prepare_board_skin(mesh);
    *out = mesh;
    return 0;
}

const dotr_practice_model_draw_t *dotr_practice_actor_mesh_draw(const dotr_practice_actor_mesh_t *mesh) {
    return mesh ? &mesh->draw : NULL;
}

const dotr_practice_model_draw_t *dotr_practice_actor_mesh_animated_draw(const dotr_practice_actor_mesh_t *mesh) {
    return mesh && mesh->alternate ? &mesh->alternate->draw : NULL;
}

const dotr_practice_model_draw_t *dotr_practice_actor_mesh_phase(const dotr_practice_actor_mesh_t *mesh,
                                                               unsigned phase) {
    if(!mesh || !phase) return dotr_practice_actor_mesh_draw(mesh);
    return phase < mesh->phase_count ? &mesh->phases[phase-1].draw : NULL;
}

void dotr_practice_actor_mesh_close(dotr_practice_actor_mesh_t *mesh) {
    if(mesh) {
        free(mesh->combinations);
        free(mesh->phases);
        if(mesh->alternate) {
            free(mesh->alternate->strip_headers);
            free(mesh->alternate);
        }
        free(mesh->strip_headers);
        free(mesh->board_runs);
        free(mesh->skin_runs);
        free(mesh->board_lod);
        free(mesh->geometry_storage);
        free(mesh);
    }
}
