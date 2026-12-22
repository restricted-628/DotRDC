#ifndef DOTR_C_SCENE_DRAW_H
#define DOTR_C_SCENE_DRAW_H
void dotr_duel_effect_card_session(void);
void dotr_c_scene_card(const void *source, const void *pose);
void dotr_practice_c610_raster(const void *source, const void *pose, const float *matrix,
                               const void *rows, unsigned alpha, unsigned replace);
void dotr_practice_c602_scatter(const void *source,const void *pose,const float *matrix,
                               const void *grid,const unsigned char *alpha,float half,unsigned replace);
void dotr_practice_c610_frame(const float *matrix, const void *points, unsigned alpha);
#endif
