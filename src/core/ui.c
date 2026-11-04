#include "ui.h"

static const char *TAB_NAMES[TAB_COUNT] = {
    "TIME", "CAL", "JRNL", "NOTE", "CALC", "SYS"
};

void ui_draw_tabs(Gfx *g, int tab) {
    int x = 8;
    int y = 10;
    for (int i = 0; i < TAB_COUNT; i++) {
        Uint32 col = (i == tab) ? g->colors.accent : g->colors.dim;
        if (i == tab) {
            gfx_fill(g, x - 2, y - 2, gfx_text_w(TAB_NAMES[i], 1) + 4, 12, g->colors.panel);
            gfx_rect(g, x - 2, y - 2, gfx_text_w(TAB_NAMES[i], 1) + 4, 12, g->colors.border);
        }
        gfx_text(g, x, y, TAB_NAMES[i], col, 1);
        x += gfx_text_w(TAB_NAMES[i], 1) + 14;
    }
}

void ui_draw_chrome(Gfx *g, const char *title, int tab, const char *clock_str, const char *hints) {
    gfx_clear(g, g->colors.bg);
    gfx_fill(g, 0, 0, PP_W, UI_HEADER_H, g->colors.panel);
    gfx_hline(g, 0, UI_HEADER_H - 1, PP_W, g->colors.border);
    gfx_text(g, 8, 4, title, g->colors.accent, 1);
    ui_draw_tabs(g, tab);
    if (clock_str) {
        int tw = gfx_text_w(clock_str, 1);
        gfx_text(g, PP_W - tw - 8, 4, clock_str, g->colors.text, 1);
    }
    gfx_fill(g, 0, PP_H - UI_FOOTER_H, PP_W, UI_FOOTER_H, g->colors.panel);
    gfx_hline(g, 0, PP_H - UI_FOOTER_H, PP_W, g->colors.border);
    if (hints) gfx_text(g, 8, PP_H - UI_FOOTER_H + 10, hints, g->colors.dim, 1);
    gfx_rect(g, 0, 0, PP_W, PP_H, g->colors.border);
}

int ui_clamp(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

void ui_draw_list_item(Gfx *g, int x, int y, int w, const char *label, bool selected) {
    if (selected) {
        gfx_fill(g, x, y - 2, w, 14, g->colors.panel);
        gfx_rect(g, x, y - 2, w, 14, g->colors.border);
        gfx_text(g, x + 4, y, ">", g->colors.accent, 1);
        gfx_text_clipped(g, x + 16, y, w - 20, label, g->colors.accent, 1);
    } else {
        gfx_text_clipped(g, x + 16, y, w - 20, label, g->colors.text, 1);
    }
}

void ui_draw_field(Gfx *g, int x, int y, int w, const char *label, const char *value, bool selected) {
    Uint32 col = selected ? g->colors.accent : g->colors.text;
    if (selected) gfx_rect(g, x, y - 2, w, 14, g->colors.border);
    gfx_text(g, x + 4, y, label, g->colors.dim, 1);
    int vw = gfx_text_w(value, 1);
    gfx_text(g, x + w - vw - 8, y, value, col, 1);
}
