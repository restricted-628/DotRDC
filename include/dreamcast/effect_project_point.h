#ifndef DOTR_EFFECT_PROJECT_POINT_H
#define DOTR_EFFECT_PROJECT_POINT_H

#ifdef DOTR_BATTLE_NATIVE_SCENE
#include "dreamcast/c_mesh.h"
#define dotr_effect_project_point dotr_b_mesh_point
#else
#define dotr_effect_project_point func_00205440
#endif

#endif
