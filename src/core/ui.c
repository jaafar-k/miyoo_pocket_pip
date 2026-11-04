#include "ui.h"
#include "arabic.h"

static const char *TAB_NAMES[TAB_COUNT] = {
    "TIME", "CAL", "JRNL", "NOTE", "CALC", "SYS"
};

void ui_draw_tabs(Gfx *g, int tab) {
    int x = 8;
    int y = 12 + gfx_line_h(g);
    int lh = gfx_line_h(g);
    for (int i = 0; i < TAB_COUNT; i++) {
        Uint32 col = (i == tab) ? g->colors.accent : g->colors.dim;
        int tw = gfx_text_w(g, TAB_NAMES[i], 1);
        if (i == tab) {
            gfx_fill(g, x - 2, y - 2, tw + 4, lh, g->colors.bg);
            gfx_rect(g, x - 2, y - 2, tw + 4, lh, g->colors.border);
        }
        gfx_text(g, x, y, TAB_NAMES[i], col, 1);
        x += tw + 14;
    }
}

void ui_draw_chrome(Gfx *g, const char *title, int tab, const char *clock_str, const char *hints) {
    /* Chrome stays Small so Large body text does not blow out header/footer. */
    int saved_scale = g->font_scale;
    g->font_scale = 1;

    int header_h = 16 + gfx_line_h(g) * 2;
    if (header_h < UI_HEADER_H) header_h = UI_HEADER_H;

    gfx_clear(g, g->colors.bg);
    gfx_fill(g, 0, 0, PP_W, header_h, g->colors.panel);
    gfx_hline(g, 0, header_h - 1, PP_W, g->colors.border);
    gfx_text(g, 8, 6, "POCKETPIP", g->colors.accent, 1);
    if (title && title[0]) {
        const char *sub = strstr(title, "//");
        if (sub) {
            sub += 2;
            while (*sub == ' ') sub++;
            gfx_text(g, 8 + gfx_text_w(g, "POCKETPIP ", 1), 6, sub, g->colors.dim, 1);
        }
    }
    if (clock_str) {
        int tw = gfx_text_w(g, clock_str, 1);
        gfx_text(g, PP_W - tw - 8, 6, clock_str, g->colors.text, 1);
    }
    ui_draw_tabs(g, tab);
    gfx_fill(g, 0, PP_H - UI_FOOTER_H, PP_W, UI_FOOTER_H, g->colors.panel);
    gfx_hline(g, 0, PP_H - UI_FOOTER_H, PP_W, g->colors.border);
    if (hints)
        gfx_text_clipped(g, 8, PP_H - UI_FOOTER_H + 10, PP_W - 16, hints, g->colors.dim, 1);
    gfx_rect(g, 0, 0, PP_W, PP_H, g->colors.border);

    g->font_scale = saved_scale;
}

int ui_clamp(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

void ui_draw_list_item(Gfx *g, int x, int y, int w, const char *label, bool selected) {
    int lh = gfx_line_h(g);
    if (selected) {
        gfx_fill(g, x, y - 2, w, lh, g->colors.panel);
        gfx_rect(g, x, y - 2, w, lh, g->colors.border);
        gfx_text(g, x + 4, y, ">", g->colors.accent, 1);
        gfx_text_clipped(g, x + 16, y, w - 20, label, g->colors.accent, 1);
    } else {
        gfx_text_clipped(g, x + 16, y, w - 20, label, g->colors.text, 1);
    }
}

void ui_draw_field(Gfx *g, int x, int y, int w, const char *label, const char *value, bool selected) {
    int lh = gfx_line_h(g);
    Uint32 col = selected ? g->colors.accent : g->colors.text;
    if (selected) gfx_rect(g, x, y - 2, w, lh, g->colors.border);
    gfx_text(g, x + 4, y, label, g->colors.dim, 1);
    if (!value || !value[0]) return;
    /* Value box on the right — RTL must right-align inside it (not the full screen). */
    int label_w = gfx_text_w(g, label, 1);
    int avail = w - label_w - 28;
    if (avail < 48) avail = 48;
    int box_x = x + w - 8 - avail;
    if (!arabic_line_needs_rtl(value)) {
        int vw = gfx_text_w(g, value, 1);
        if (vw < avail) {
            box_x = x + w - 8 - vw;
            avail = vw > 0 ? vw : 1;
        }
    }
    gfx_text_line(g, box_x, y, avail, value, col, 1);
}
