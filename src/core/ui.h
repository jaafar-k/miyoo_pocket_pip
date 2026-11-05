#ifndef POCKETPIP_UI_H
#define POCKETPIP_UI_H

/*
 * Shared chrome + list widgets used by every screen.
 *
 * Layout (fixed):
 *   [ header: POCKETPIP + optional subtitle + clock ]
 *   [ tab strip ]
 *   [ content — screens draw into UI_CONTENT_Y .. ]
 *   [ footer: control hints ]
 */

#include "gfx.h"
#include "input.h"

/* Chrome uses Normal font: title row + tab row + slim pad under tabs. */
#define UI_HEADER_H 52
#define UI_FOOTER_H 40
#define UI_CONTENT_Y (UI_HEADER_H + 2)
#define UI_CONTENT_H (PP_H - UI_HEADER_H - UI_FOOTER_H - 6)

void ui_draw_chrome(Gfx *g, const char *title, int tab, const char *clock_str, const char *hints);
void ui_draw_tabs(Gfx *g, int tab);
int ui_clamp(int v, int lo, int hi);
void ui_draw_list_item(Gfx *g, int x, int y, int w, const char *label, bool selected);
void ui_draw_field(Gfx *g, int x, int y, int w, const char *label, const char *value, bool selected);
/* Wrapped body with optional caret; clamps *scroll so the caret stays in view. */
void ui_draw_text_body(Gfx *g, int x, int y, int w, int h, const char *text,
                       int caret_off, int *scroll);

#endif
