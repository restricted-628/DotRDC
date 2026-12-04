#ifndef DOTR_PRACTICE_LIGHT_STATE_H
#define DOTR_PRACTICE_LIGHT_STATE_H

typedef struct {
    int requested_set, directional_set, point_set, depth_set, height_set, color_set;
    int directional_active, point_candidate, depth_fog, height_fog;
    /* One RGB triplet and one world XYZ direction per directional source. */
    float directional_rgb[3][3];
    float directional_world[3][3];
    float point_rgb[3], point_world[4], point_range[3];
    float depth_range[2], height_range[2];
    unsigned char fog_rgba[4];
} dotr_practice_light_state_t;

/* Capture model light and fog after applying game view 0. Model inputs are
 * SzModel_GetModelType(slot), SzModel_GetIntensityOnly(slot), and the
 * model's authored fog flag (+0x20c bit 7). */
int dotr_szview_capture_practice_light(dotr_practice_light_state_t *out, int set,
                                       float fog_gain, int model_fog);

#endif
