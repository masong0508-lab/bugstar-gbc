#ifndef SYSMENU_H
#define SYSMENU_H
#include <gb/gb.h>
/* Grouped pause overlay; the existing entry order/button mappings are retained. */
#define SM_COUNT 10
#define SM_W   16
#define SM_H   17
#define SM_ROW(i)  (3 + (i) + ((i) >= 4) + ((i) >= 9))
#define SM_WX  (167 - SM_W * 8)            /* window X register value when fully in */
#define SM_WY  (144 - SM_H * 8)
extern UINT8 sys_gfx_lost;               /* 1 while redraw() must also reload the scene's tiles (after MIRROR) */
extern UINT8 sys_space;                  /* 1 while the caller is flying in space: EXTRAS may then switch the view or start the Arena */
enum { SYS_RESUME, SYS_TITLE, SYS_FLIP, SYS_ARENA, SYS_HELL, SYS_MOON, SYS_KART };   /* FLIP: the 2D / 3D view was switched; ARENA: start the Arena (only asked for when sys_space) */
int sysmenu_run(void (*redraw)(void));     /* returns SYS_RESUME or SYS_TITLE; redraw may be 0 */
extern const UINT8 sm_order[SM_COUNT];
void sm_slide(UINT8 from, UINT8 to) BANKED;
void sm_draw(UINT8 sel) BANKED;
void sm_select(UINT8 previous, UINT8 sel) BANKED;
void sm_frame(void) BANKED;  /* fixed overlay chrome, drawn in bank 2 */
void sm_hint(UINT8 sel) BANKED;   /* (bank of guide.c) the one-line help under the system menu */
#endif
