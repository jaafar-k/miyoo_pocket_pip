#ifndef POCKETPIP_UI_H
#define POCKETPIP_UI_H

#include "gfx.h"
#include "input.h"

#define UI_HEADER_H 36
#define UI_FOOTER_H 28
#define UI_CONTENT_Y (UI_HEADER_H + 4)
#define UI_CONTENT_H (PP_H - UI_HEADER_H - UI_FOOTER_H - 8)

void ui_draw_chrome(Gfx *g, const char *title, int tab, const char *clock_str, const char *hints);
void ui_draw_tabs(Gfx *g, int tab);
int ui_clamp(int v, int lo, int hi);
void ui_draw_list_item(Gfx *g, int x, int y, int w, const char *label, bool selected);
void ui_draw_field(Gfx *g, int x, int y, int w, const char *label, const char *value, bool selected);

#endif
