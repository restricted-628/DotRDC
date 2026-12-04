#include "practice_stage_walls.h"
#include "field_stage_models.h"

#include <errno.h>
#include <string.h>

int dotr_practice_stage_walls_bind(dotr_practice_wall_binding_t *out,
                                   const dotr_practice_assets_t *assets, uint32_t lease,
                                   const pvr_poly_cxt_t *base) {
    if(!out || !base)
        return -EINVAL;
    out->bound = false;
    for(unsigned i = 0; i < DOTR_PRACTICE_WALL_MODELS; ++i) {
        const dotr_practice_model_asset_t *asset = dotr_practice_assets_model(assets, lease, i + 3);
        if(!asset)
            return -ENODATA;
        int status = dotr_practice_alpha_bind(&out->model[i], asset, base, out->headers[i],
                                              out->materials[i], DOTR_PRACTICE_WALL_STRIPS);
        if(status < 0)
            return status;
    }
    out->bound = true;
    return 0;
}

int dotr_practice_capture_stage_walls(const dotr_practice_wall_binding_t *walls,
                                      const dotr_practice_draw_view_t *view,
                                      dotr_practice_model_work_t *work,
                                      void *packets, size_t capacity, size_t *written,
                                      uint8_t fog_rgba[4]) {
    if(!walls || !walls->bound || !view || !work || !packets || !written || !fog_rgba)
        return -EINVAL;
    dotr_stage_model_placement_t draws[DOTR_STAGE_WALL_CAPACITY];
    const int count = dotr_duel_capture_stage_walls(draws, DOTR_STAGE_WALL_CAPACITY);
    if(count < 0)
        return -ENOTSUP;

    bool has_fog = false;
    uint8_t color[4];
    size_t used = *written;
    for(int i = 0; i < count;) {
        const unsigned slot = draws[i].slot;
        if(slot < 3 || slot >= 3 + DOTR_PRACTICE_WALL_MODELS)
            return -ENOTSUP;
        dotr_practice_model_state_t state;
        int status = dotr_practice_model_capture(&state, &walls->model[slot - 3], view, work);
        if(status < 0)
            return status;
        do {
            const size_t before = used;
            status = dotr_practice_alpha_append(&state, view, draws[i].position, work,
                                                16.0f, packets, capacity, &used);
            if(status < 0)
                return status;
            if(used != before) {
                const uint8_t *fog = state.lighting.light.fog_rgba;
                if(has_fog && memcmp(color, fog, sizeof(color)))
                    return -ENOTSUP;
                memcpy(color, fog, sizeof(color));
                has_fog = true;
            }
            ++i;
        } while(i < count && draws[i].slot == slot);
    }
    *written = used;
    if(has_fog)
        memcpy(fog_rgba, color, sizeof(color));
    return 0;
}
