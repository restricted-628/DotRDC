/* Scoped to the original status, challenge, terrain and help routines.
 * Font measurement is synchronous metadata lookup. No texture upload. */
#include "map_panel.h"
#define Taku_Window_Set(p,r,s,m,x,y,d,u,a) panel_window((MapPanel *)(p),r,s,x,y,d,a)
#define Taku_Obj_Set(p,r,x,y) panel_object((MapPanel *)(p),r,x,y)
#define Taku_FT4_Set(p,r,x,y,f) panel_ft((MapPanel *)(p),r,x,y,f)
#define Taku_G4_Set(p,r,x,y) panel_gradient((MapPanel *)(p),r,x,y,0,0)
#define Taku_G4_Set2(p,r,x,y,w,h) panel_gradient((MapPanel *)(p),r,x,y,w,h)
#define SzDuel_DrawWindow_FontDigit_Pipe(p,x,y,a,f,n,v) panel_text((MapPanel *)(p),DOTR_MAP_DIGITS,x,y,a,f,n,v,NULL,1,1,NULL)
#define SzDuel_DrawWindow_Font_Pipe(p,x,y,a,f,n,t,c) panel_text((MapPanel *)(p),DOTR_MAP_LABEL,x,y,a,f,n,0,t,1,1,c)
#define SzMsg_LoadFont_Pipe(p,i,id,u,v) panel_measure((MapPanel *)(p),id)
#define RhText_SetTextureFlush(p) (p)
#define SzMsg_GetInfo(i) ((void *)&((MapPanel *)cursor)->info)
#define SzMsg_DrawRatioX_Pipe(p,i,x,y,sx,sy,c,f) panel_text((MapPanel *)(p),DOTR_MAP_MESSAGE,x,y,0,0,0,((MapPanel *)(p))->message,NULL,sx,sy,(void *)(c))
#define SzMsg_Free(i) ((void)0)
#define Taku_Text_Set(p,i,m,x,y,u,c) panel_text((MapPanel *)(p),DOTR_MAP_MESSAGE,x,y,0,0,0,m,NULL,1,1,(void *)(c))
