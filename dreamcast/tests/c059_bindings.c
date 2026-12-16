#include "mod/c059.c"
/* Distinct source views share this controller's backing array. Verify
 * their offsets with the target ABI, not host pointer widths. */
#define OFF(type,field) __builtin_offsetof(type,field)
_Static_assert(OFF(Scene_c059_01E00FB0,tex)==0x2608,"base");
_Static_assert(OFF(Scn_c059_01E029A0,tex)==OFF(Scene_c059_01E00FB0,tex[15]),"Scn_c059_01E029A0");
_Static_assert(OFF(Scn_c059_01E02C10,tex)==OFF(Scene_c059_01E00FB0,tex[11]),"Scn_c059_01E02C10");
_Static_assert(OFF(Ctx_c059_01E02DE0,tex)==OFF(Scene_c059_01E00FB0,tex[13]),"Ctx_c059_01E02DE0");
_Static_assert(OFF(Scene_c059_01E02F40,tex)==OFF(Scene_c059_01E00FB0,tex[15]),"Scene_c059_01E02F40");
_Static_assert(OFF(Scene_c059_01E031C0,tex)==OFF(Scene_c059_01E00FB0,tex[15]),"Scene_c059_01E031C0");
_Static_assert(OFF(Scene_c059_01E03610,tex)==OFF(Scene_c059_01E00FB0,tex[15]),"Scene_c059_01E03610");
_Static_assert(OFF(Scene_c059_01E03B00,tex)==OFF(Scene_c059_01E00FB0,tex[8]),"Scene_c059_01E03B00");
_Static_assert(OFF(Scene_c059_01E03D70,tex)==OFF(Scene_c059_01E00FB0,tex[15]),"Scene_c059_01E03D70");
_Static_assert(OFF(Scene_c059_01E040B0,tex)==OFF(Scene_c059_01E00FB0,tex[15]),"Scene_c059_01E040B0");
_Static_assert(OFF(Scene_c059_01E06720,tex)==OFF(Scene_c059_01E00FB0,tex[1]),"Scene_c059_01E06720");
