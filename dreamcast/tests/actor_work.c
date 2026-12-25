/* Exercise the actual packed draw on private, admitted MONSTER rows.
 * Use controlled view-space poses; animation and target timing are separate. */
#include "practice_actor_binding.h"
#include "actor_geometry.h"
#include "board_lod.h"
#include "actor_motion_pack.h"
#include "model_motion_tracks.h"
#include "dreamcast/model_material.h"
#include "dreamcast/matrix_math.h"
#include "model_palette.h"
#include "retained_skin.h"
#include "practice_actor_plan.inc"
#ifdef DOTR_FIELD_LZ4
#include "actor_block.h"
#endif

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef DOTR_TEST_IDLE_BOUNDS
int dotr_model_pose_build(dotr_model_pose_t *p, const dotr_model_pose_node_t *n,
                          size_t count, const float m[16], const dotr_model_pose_motion_t *motion,
                          float t[3]) { abort(); }
int dotr_model_pose_build_fast(dotr_model_pose_t *p, const dotr_model_pose_node_t *n,
                               size_t count, const float m[16], const float v[16]) { abort(); }
void dotr_model_pose_position(const dotr_model_pose_t *p, float *position) {
    memcpy(position, p->position_basis, sizeof(p->position_basis));
}
#endif

#ifdef DOTR_FIELD_ACTOR_PAGES
/* Mount the generated member numbering against the real host archive. */
struct kosdec_afs_range { uint32_t offset, bytes; };
struct data_archive {
    const char *name;
    unsigned bytes, members, keep;
    uint8_t sha[32];
    const uint16_t *ids;
    struct kosdec_afs_range *rows;
};
#include "data_afs.generated.h"
static const struct data_archive *archive;
#endif
static const dotr_model_extent_t *ranges = dotr_actor_extents;
static size_t range_count = sizeof(dotr_actor_extents)/sizeof(*dotr_actor_extents);

static void *member(FILE *file, unsigned id, size_t *bytes) {
    assert(id < range_count);
    const dotr_model_extent_t *e = &ranges[id];
    size_t offset = e->offset;
#ifdef DOTR_FIELD_ACTOR_PAGES
    unsigned index = (offset >> 16) & 0x7fff;
    assert((offset >> 31) && archive && index < archive->keep);
    uint32_t record[2];
    assert(!fseek(file, 8 + 8*archive->ids[index], SEEK_SET));
    assert(fread(record, sizeof(record), 1, file) == 1);
    offset = (offset & 65535) * 2048u;
#ifdef DOTR_FIELD_LZ4
    if(e->stored_bytes & DOTR_ACTOR_LZ4_TAG) {
        dotr_model_extent_t wire;
        size_t skip, allocated;
        assert(!offset && !dotr_actor_block_layout(e, &wire, &skip, &allocated));
        assert(wire.logical_bytes == record[1]);
        const size_t capacity = dotr_model_input_capacity(&wire, 1);
        assert(skip + capacity >= allocated);
        uint8_t *buf = aligned_alloc(32,skip + capacity);
        assert(buf && !fseek(file, record[0], SEEK_SET));
        const size_t transfer = capacity >= wire.stored_bytes ? wire.stored_bytes : record[1];
        assert(transfer == wire.stored_bytes || transfer < DOTR_MODEL_SECTOR_BYTES);
        assert(fread(buf+skip,1,transfer,file)==transfer);
        for(size_t i=record[1]; i<transfer; ++i) assert(!buf[skip+i]);
        *bytes = e->logical_bytes;
        if(e->stored_bytes & DOTR_ACTOR_LANES_TAG) {
            uint32_t scratch[DOTR_ACTOR_SCRATCH_WORDS];
            assert(!dotr_actor_motion_expand(buf,*bytes,buf+skip,record[1],scratch));
        } else {
            assert(!dotr_actor_block_expand(buf,*bytes,buf+skip,record[1]));
        }
        return buf;
    }
#endif
    assert(offset + e->logical_bytes <= record[1]);
    offset += record[0];
#endif
    *bytes = e->logical_bytes;
    void *data = malloc(*bytes);
    assert(data && fseek(file, offset, SEEK_SET) == 0);
    assert(fread(data, 1, *bytes, file) == *bytes);
    return data;
}

#ifdef DOTR_TEST_IDLE_BOUNDS
#include "board_bounds_test.h"
#endif

static size_t accepted, rejected, scheduled, plan_bytes, loads[2], hits[2];

static size_t motion_keys, compact_keys, clip_count, other_nodes;
static void check_motion(FILE *file, const dotr_practice_actor_plan_t *p) {
    for(unsigned j=0; j<DOTR_ACTOR_MOTIONS; ++j) {
        const dotr_actor_motion_extent_t *clip = p->motion + j;
        if(clip->extent == DOTR_ACTOR_NO_EXTENT) continue;
        size_t bytes, used;
        uint8_t *raw = member(file, clip->extent, &bytes);
        uint8_t *packed = malloc(bytes);
        assert(packed);
        memcpy(packed, raw, bytes);
        assert(!dotr_pack_actor_motion(packed, bytes, clip->channels, &used) && used <= bytes);
        const uint8_t *read = raw, *at = packed;
        unsigned tracks = 0;
        while(read < raw + bytes) {
            uint32_t count, tag;
            memcpy(&count,read,4);
            memcpy(&tag,at,4);
            read += 4;
            at += 4;
            if(tag & DOTR_ROTATION_PACKED) {
                assert(tracks % clip->channels == 1 && count == (uint16_t)tag);
                for(unsigned k=0; k<count; ++k) {
                    int xyz[3];
                    uint32_t tick = dotr_rotation_key(at,tag,k,xyz);
                    assert(tick == dotr_rotation_tick(at,tag,k));
                    assert(!memcmp(&tick,read+k*16,4) && !memcmp(xyz,read+k*16+4,12));
                }
                compact_keys += count;
                at += dotr_rotation_bytes(tag);
            } else {
                assert(tag == count && !memcmp(at,read,count*16u));
                at += count*16u;
            }
            read += count*16u;
            motion_keys += count;
            ++tracks;
        }
        assert(at == packed+used && read == raw+bytes);
        const size_t groups = tracks / clip->channels;
        const size_t expected = groups < p->node_count ? groups : p->node_count;
        dotr_model_motion_tracks_t *bound = malloc(p->node_count * sizeof(*bound));
        assert(bound && expected && !(tracks % clip->channels));
        assert(dotr_bind_motion_tracks(raw, bytes, clip->channels, false, p->node_count, bound) == expected);
        assert(dotr_bind_motion_tracks(packed, used, clip->channels, true, p->node_count, bound) == expected);
        assert(!dotr_bind_motion_tracks(packed, used-1, clip->channels, true, p->node_count, bound));
        free(bound);
        if(tracks != p->node_count * clip->channels) ++other_nodes;
        if(getenv("DOTR_ACTOR_RAM"))
            printf("motion %u %u %zu %zu\n",p->physical_id,j,bytes,used);
        ++clip_count;
        free(packed);
        free(raw);
    }
}

/* Compare against the selected SDK, not a second parser of strip commands. */
static size_t corners, strips, varying;
static size_t tiers, tier_corners, tier_full;
static void check_geometry(FILE *file, const dotr_practice_actor_plan_t *p) {
    size_t vb, pb;
    void *v = member(file, p->body[DOTR_ACTOR_VERTEX], &vb);
    void *poly = member(file, p->body[DOTR_ACTOR_POLYGON], &pb);
    size_t payload = pb;
    pb = dotr_board_polygon_bytes(poly,pb);
    pvr_chunk_model_t model = {.vertex_words=v, .vertex_word_count=vb/4,
        .polygon_words=poly, .polygon_word_count=pb/2, .radius=1000000};
    pvr_chunk_model_view_t view;
    pvr_chunk_model_plan_requirements_t req;
    pvr_chunk_model_plan_t plan;
    pvr_chunk_cache_requirements_t need;
    pvr_chunk_model_cache_t cache;
    assert(!pvr_chunk_model_open(&model,&view) && !pvr_chunk_model_plan_query(&view,&req));
    void *index = malloc(req.vertex_index_bytes);
    assert(index && !pvr_chunk_model_plan_build(&view,index,req.vertex_index_entries,&plan));
    assert(!pvr_chunk_model_cache_query(&plan,&need));
    void *storage = aligned_alloc(need.alignment, need.bytes);
    assert(storage && !pvr_chunk_model_cache_build(&plan,storage,need.bytes,NULL,NULL,&cache));
    dotr_actor_geometry_t *g = NULL;
    assert(!dotr_field_pack_actor(&g,&cache));
    assert(g->strip_count==cache.strip_count && g->vertex_count==cache.vertex_count);
    if(pb < payload || p->inline_lod.words) {
        dotr_actor_geometry_t *lod = NULL;
        const uint16_t *words = pb < payload ? (const void *)((uint8_t *)poly+pb) : p->inline_lod.words;
        size_t bytes = pb < payload ? payload-pb-8 : p->inline_lod.bytes;
        assert(pb && !dotr_board_unpack_lod(&lod,g,words,bytes));
        assert(lod->strip_count==g->strip_count && lod->vertex_count<g->vertex_count);
        ++tiers;
        tier_full += g->vertex_count;
        tier_corners += lod->vertex_count;
        if(getenv("DOTR_ACTOR_RAM"))
            printf("tier %u %zu %zu %d\n",p->physical_id,lod->strip_count,lod->vertex_count,!!lod->offsets);
        free(lod);
    }
    assert(!memcmp(g->indices,cache.source_indices,cache.vertex_count*sizeof(uint16_t)));
    for(size_t i=0; i<cache.strip_count; ++i) {
        const pvr_chunk_cached_strip_t *s = cache.strips+i;
        const dotr_actor_strip_t *r = g->strips+i;
        assert(r->first==s->first_vertex && r->count==s->vertex_count);
        assert(!((r->alpha_rgb ^ s->state.diffuse_argb) & 0xff000000u));
        for(size_t j=r->first; j<r->first+r->count; ++j) {
            const pvr_vertex_t *base = cache.vertices+j;
            uint32_t rgb = g->offsets ? g->offsets[j] : r->alpha_rgb;
            assert(!((base->oargb ^ rgb) & 0xffffffu));
            assert(!memcmp(&base->u,&g->uv[j].u,4) && !memcmp(&base->v,&g->uv[j].v,4));
        }
    }
    if(getenv("DOTR_ACTOR_RAM"))
        printf("geometry %u %zu %zu %d\n",p->physical_id,g->strip_count,g->vertex_count,!!g->offsets);
    strips += g->strip_count;
    corners += g->vertex_count;
    varying += !!g->offsets;
    free(g);
    free(storage);
    free(index);
    free(poly);
    free(v);
}

static void check_order(const retained_packed_model_t *p, const size_t *offsets, int arm) {
    size_t n = p->model.sample_count, seen_count = 0;
    bool *seen = calloc(n, sizeof(*seen));
    size_t active = SIZE_MAX, previous = SIZE_MAX;
    unsigned last_key = 0;
    for(size_t r = 0; r < (p->run_count ? p->run_count : 1); ++r) {
        size_t first = p->run_count ? p->runs[r].first : 0;
        size_t count = p->run_count ? p->runs[r].count : n;
        size_t offset = p->run_count ? p->runs[r].byte_offset : 0;
        unsigned run_key = 0;
        for(size_t i = first; i < first + count; ++i) {
            assert(i < n && !seen[i] && offsets[i] == offset);
            seen[i] = true;
            ++seen_count;
            const dotr_packed_skin_row_t *row = (const void *)((const char *)p->skin + offset);
            unsigned key = dotr_packed_skin_uses_weights(row) ? UINT16_MAX + 1u : row->influences[0].joint;
            if(p->run_count) {
                if(i == first) run_key = key;
                assert(key == run_key);
                assert(key >= last_key);
            }
            last_key = key;
            if(key > UINT16_MAX)
                previous = SIZE_MAX;
            else {
                if(active != key && previous == key) {
                    active = key;
                    ++loads[arm];
                }
                hits[arm] += active == key;
                previous = key;
            }
            offset += dotr_packed_skin_row_bytes(row);
        }
    }
    assert(seen_count == n);
    free(seen);
}

static void compare(const retained_packed_model_t *a, const retained_packed_model_t *b,
                    uint16_t rigid_joint) {
    const size_t n = a->model.sample_count;
    const float light[3][3] = {{90, 4, 10}, {5, 76, 20}, {25, 10, 50}};
    dotr_model_view_t view = {
        .view_to_screen = {{320}, {0, 320}, {320, 240, 0, 1}, {0, 0, 1, 0}},
        .screen_to_world_y = {0, 0.003f, 0, -0.75f},
        .width = 640, .height = 448, .focal_distance = 320, .near_depth = 1, .far_depth = 100,
        .base_fog = {{1, 100}, {-50, 50}},
    };
    const dotr_model_point_light_t point = {{1, 3, 15}, {50, 70, 90}, 1, -0.01f, 100};
    retained_model_work_t w = {
        .pose_capacity = a->model.node_count,
        .pose = calloc(a->model.node_count, sizeof(*w.pose)),
        .joint_bytes = a->model.joint_count * sizeof(dotr_model_point_joint_t),
        .vertex_capacity = n,
    };
    const size_t sizes[2] = {w.joint_bytes, DOTR_ACTOR_MAX_JOINTS * sizeof(dotr_model_point_joint_t)};
    void *buffers[2] = {malloc(sizes[0]), malloc(sizes[1])};
    assert(buffers[0] && buffers[1]);
    dotr_model_vertex_t *v = calloc(2*n, sizeof(*v));
    bool *ok = calloc(2*n, sizeof(*ok));
    for(unsigned m = 0; m < 6; ++m) {
        for(size_t j = 0; j < w.pose_capacity; ++j) {
            dotr_model_pose_t *p = &w.pose[j];
            for(int c = 0; c < 3; ++c) {
                p->position_basis[5*c] = 0.001f;
                p->normal_basis[c][c] = 1.0f/32760;
            }
            p->position_basis[12] = j * 0.01f;
            p->position_basis[14] = (m & 1) ? 2 : 50;
            p->position_basis[15] = 1;
        }
        /* Check alpha projection independently of the grouped draw, using
         * the original full matrix product on the same live joint IDs. */
        if(m == 0) {
            const retained_model_t *model = &b->model;
            float (*alpha)[16] = buffers[1];
            float projection[16];
            memcpy(projection, view.view_to_screen, sizeof(projection));
            assert(dotr_model_prepare_alpha_palette(alpha, model->joint_count, w.pose,
                                                     model->nodes, model->node_count, projection));
            for(size_t j=0; j<model->node_count; ++j) {
                const unsigned id = model->nodes[j].joint;
                if(!id) continue;
                float expected[16];
                dotr_multiply(expected, projection, w.pose[j].position_basis);
                assert(!memcmp(alpha[id], expected, sizeof(expected)));
            }
        }
        retained_instance_t instance = {
            .view = &view, .reuse_view_pose = true, .light_rgb = light,
            .point_in_range = m >= 4 ? &point : NULL, .route = DOTR_MODEL_NORMAL,
            .volume_flags = DOTR_MODEL_VOLUME_VISIBLE | ((m & 1) ? DOTR_MODEL_VOLUME_GUARD : 0),
            .use_depth_fog = true, .use_height_fog = (m / 2) == 1,
        };
        dotr_model_draw_plan_t plan[2];
        for(unsigned k = 0; k < 2; ++k) {
            instance.homogeneous = rigid_joint != 0;
            instance.rigid_joint = k ? rigid_joint : 0;
            w.joint_storage = buffers[k];
            w.joint_bytes = sizes[k];
            w.vertices = v + k*n;
            w.accepted = ok + k*n;
            if(k && m >= 4 && a->model.joint_count > DOTR_ACTOR_MAX_JOINTS)
                assert(retained_model_project_packed(a, &instance, &w, &plan[k]) == -ENOSPC);
            assert(retained_model_project_packed(k ? b : a, &instance, &w, &plan[k]) == 0);
        }
        assert(plan[0].method == plan[1].method && plan[0].projection == plan[1].projection);
        for(size_t i = 0; i < n; ++i) {
            assert(ok[i] == ok[i+n]);
            assert(!memcmp(v+i, v+i+n, offsetof(dotr_model_vertex_t, fog) + sizeof(v->fog)));
            if(ok[i]) ++accepted;
            else ++rejected;
        }
        if(rigid_joint && (m & 1)) {
            /* Same geometry through the Stonehenge route. Outcodes replace
             * acceptance bytes, so do not read the latter as bools. */
            instance.stone_surface = true;
            dotr_model_draw_plan_t selected;
            assert(!retained_model_project_packed(b, &instance, &w, &selected));
            if(instance.point_in_range) {
                assert(selected.method == DOTR_MODEL_POINT_CLIPPED);
                assert(selected.projection == DOTR_MODEL_VIEW_SPACE);
            } else {
                assert(selected.projection == DOTR_MODEL_PROJECT_JOINTS && w.surface.ready);
                const dotr_surface_planes_t planes = {640,448,1.01f,99.99f};
                for(size_t i=0; i<n; ++i) {
                    for(size_t d=0; d<3; ++d) {
                        float delta = v[i].screen[d] - v[i+n].screen[d];
                        assert(delta >= -0.01f && delta <= 0.01f);
                    }
                    assert(((unsigned char *)w.accepted)[i] == dotr_surface_code(v[i].screen,&planes,true));
                    assert(!memcmp(v[i].rgba, v[i+n].rgba, 4));
                    assert(abs((int)v[i].fog - v[i+n].fog) <= 1);
                }
            }
        }
    }
    free(v);
    free(ok);
    free(w.pose);
    free(buffers[0]);
    free(buffers[1]);
}

int main(int argc, char **argv) {
    assert(argc == 2 || argc == 3);
    FILE *file = fopen(argv[1], "rb");
    assert(file);
    const size_t base = sizeof(dotr_actor_plans) / sizeof(*dotr_actor_plans);
    size_t plans = base;
#ifdef DOTR_FIELD_ACTOR_PAGES
    assert(argc == 3);
    FILE *pages = fopen(argv[2], "rb");
    assert(pages);
    for(size_t i=0; i<sizeof(archives)/sizeof(*archives); ++i)
        if(!strcmp(archives[i].name, "DATA/MONSTER.AFS")) archive = &archives[i];
    plans += sizeof(field_pages)/sizeof(*field_pages);
#endif
    size_t max_before = 0, max_after = 0;
    for(size_t i = 0; i < plans; ++i) {
        const dotr_practice_actor_plan_t *p = NULL;
#ifdef DOTR_FIELD_ACTOR_PAGES
        dotr_practice_actor_plan_t active;
        _Alignas(32) unsigned char memory[6144];
        if(i >= base) {
            const dotr_actor_page_ref_t *ref = &field_pages[i-base];
            size_t n = ref->range.logical_bytes;
            assert(n <= sizeof(memory) && !fseek(pages, ref->range.offset, SEEK_SET));
            assert(fread(memory, 1, n, pages) == n);
            const dotr_actor_page_t *page = (const void *)memory;
            assert(!dotr_actor_page_open(&active,ref,page,n));
            assert(dotr_actor_page_open(&active,ref,page,n-1) == -EBADMSG);
            ranges = page->extent;
            range_count = DOTR_PAGE_IMAGES + page->count;
            p = &active;
        } else
#endif
            p = &dotr_actor_plans[i];
#ifdef DOTR_TEST_IDLE_BOUNDS
        check_idle(file, p);
        if(i+1 == plans) return idle_result(plans);
        continue;
#endif
        if(getenv("DOTR_ACTOR_RAM")) {
            size_t body = 0;
#ifdef DOTR_FIELD_ACTOR_PAGES
            if(i >= base) body = field_pages[i-base].range.stored_bytes;
#endif
            /* The mesh owner drops source vertices and polygons after bind. */
            for(unsigned q=DOTR_ACTOR_SKELETON; q<DOTR_ACTOR_BODY_MEMBERS; ++q) {
                if(p->body[q]==DOTR_ACTOR_NO_EXTENT) continue;
                const dotr_model_extent_t *e = ranges + p->body[q];
                size_t bytes = e->logical_bytes;
#ifdef DOTR_FIELD_LZ4
                if(e->stored_bytes & DOTR_ACTOR_LZ4_TAG) {
                    dotr_model_extent_t wire;
                    size_t offset;
                    assert(!dotr_actor_block_layout(e,&wire,&offset,&bytes));
                    bytes = offset + dotr_model_input_capacity(&wire, 1);
                }
#endif
                body += (bytes+31u)&~(size_t)31;
            }
            printf("body %u %zu\n",p->physical_id,body);
        }
        check_geometry(file,p);
        check_motion(file,p);
        dotr_practice_actor_source_t src = {.node_count = p->node_count};
        src.skeleton = member(file, p->body[DOTR_ACTOR_SKELETON], &src.skeleton_bytes);
        src.skin = member(file, p->body[DOTR_ACTOR_SKIN], &src.skin_bytes);
        src.bounds_bytes = 4 + p->node_count * sizeof(dotr_model_node_sphere_t);
        src.bounds = p->inline_bounds ? p->inline_bounds :
                     member(file, p->body[DOTR_ACTOR_BOUNDS], &src.bounds_bytes);
        size_t *offsets = calloc(src.skin_bytes / sizeof(dotr_packed_skin_row_t), sizeof(*offsets));
        for(size_t off = 0; off < src.skin_bytes;) {
            assert(src.skin_bytes - off >= sizeof(dotr_packed_skin_row_t));
            const dotr_packed_skin_row_t *row = (const void *)((const char *)src.skin + off);
            offsets[src.sample_count++] = off;
            off += dotr_packed_skin_row_bytes(row);
        }
        dotr_practice_actor_binding_t binding;
        const dotr_model_material_t mat[10] = {
            {{15, 12, 8}, {1, 1, 1}, {255, 255, 255}, 255},
            {{32, 16, 4}, {2, 1, 1}, {200, 200, 200}, 170},
        };
        size_t bytes = ranges[p->body[DOTR_ACTOR_MATERIAL]].logical_bytes;
        size_t materials = bytes / sizeof(dotr_model_material_record_t);
        assert(bytes == materials * sizeof(dotr_model_material_record_t) && materials <= 10);
        assert(!dotr_practice_actor_bind(&binding, &src, mat, materials));
        dotr_practice_actor_source_t copy = src;
        copy.skeleton = memcpy(malloc(src.skeleton_bytes), src.skeleton, src.skeleton_bytes);
        copy.skin = memcpy(malloc(src.skin_bytes), src.skin, src.skin_bytes);
        dotr_practice_actor_binding_t dense;
        assert(!dotr_practice_actor_bind(&dense, &copy, mat, materials));
        retained_packed_model_t sorted = dense.topology;
        assert(dotr_practice_actor_compact_joints(&sorted, (void *)src.skeleton, (void *)copy.skin) < 0);
        assert(!dotr_practice_actor_compact_joints(&sorted, (void *)copy.skeleton, (void *)copy.skin));
        assert(!dotr_practice_actor_bind(&dense, &copy, mat, materials));
        assert(dense.topology.model.joint_count == sorted.model.joint_count);
        assert(sorted.model.joint_count <= DOTR_ACTOR_MAX_JOINTS &&
               sorted.model.node_count <= DOTR_ACTOR_MAX_NODES && src.sample_count <= 7040);
        if(binding.topology.model.joint_count > max_before) max_before = binding.topology.model.joint_count;
        if(sorted.model.joint_count > max_after) max_after = sorted.model.joint_count;
        retained_skin_run_t *runs = dotr_practice_actor_schedule(&sorted);
        scheduled += runs != NULL;
        plan_bytes += sorted.run_count * sizeof(*runs);
        check_order(&binding.topology, offsets, 0);
        check_order(&sorted, offsets, 1);
        compare(&binding.topology, &sorted, 0);
        if(i == 1 || i+1 == plans)
            printf("%zu plans: %zu grouped, %zu run bytes; %zu accepted %zu rejected; modeled loads %zu -> %zu, hits %zu -> %zu\n",
                   i+1, scheduled, plan_bytes, accepted, rejected, loads[0], loads[1], hits[0], hits[1]);
        free(runs);
        free((void *)copy.skin);
        free((void *)copy.skeleton);
        free(offsets);
        free((void *)src.skeleton);
        free((void *)src.skin);
        if(!p->inline_bounds) free((void *)src.bounds);
    }
    printf("actor cache: %zu strips, %zu corners, %zu varying offset tables\n",strips,corners,varying);
    if(tiers)
        printf("board LOD: %zu plans, %zu -> %zu corners\n",tiers,tier_full,tier_corners);
    printf("motion: %zu clips, %zu keys, %zu packed, %zu with other node counts\n",
           clip_count,motion_keys,compact_keys,other_nodes);
    fclose(file);
#ifdef DOTR_FIELD_ACTOR_PAGES
    fclose(pages);
#endif
    printf("largest joint table %zu -> %zu (game capacity %u)\n", max_before, max_after, DOTR_ACTOR_MAX_JOINTS);
    assert(accepted && rejected);
    assert(scheduled && loads[1] < loads[0] && hits[1] > hits[0]);
    /* Surface projection must preserve X/Y/W even behind the near plane.
     * Exercise changing materials, height fog and point fallback. */
    const dotr_model_pose_node_t root = {.joint=1};
    const dotr_model_rigid_row_t rows[] = {
        {0,1,{1,4096,{32760,0,0},{10,-200,500}}},
        {1,1,{1,4096,{0,-32760,0},{-50,90,-4000}}},
        {0,1,{1,4096,{12,43,655},{10,200,30000}}},
    };
    const dotr_model_material_t colors[] = {
        {{17,9,2},{1,2,3},{255,255,255},128},
        {{3,25,33},{2,1,1},{90,99,127},255},
    };
    retained_packed_model_t surface = {
        .model={.nodes=&root,.node_count=1,.joint_count=2,.sample_count=3},
        .skin=rows,.materials=colors,
    };
    compare(&surface, &surface, 1);
    surface.model.sample_count=1;
    compare(&surface, &surface, 1);
}
