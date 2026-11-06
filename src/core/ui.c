/*
 * UI chrome + reusable list/field/text-body drawing.
 * Screens typically: ui_draw_chrome(...) then paint into UI_CONTENT_Y.
 */
#include "ui.h"
#include "arabic.h"
#include "utf8.h"

static const char *TAB_NAMES[TAB_COUNT] = {
    "TODAY", "CAL", "JRNL", "NOTE", "QUEST", "PLAY", "SYS"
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

/* title may be "TAB//subtitle" — text after "//" is drawn dim next to POCKETPIP. */
void ui_draw_chrome(Gfx *g, const char *title, int tab, const char *clock_str, const char *hints) {
    /* Chrome stays Normal so Large/custom body text does not blow out header/footer. */
    int saved_scale = g->font_scale, saved_en = g->en_px, saved_ar = g->ar_px;
    gfx_set_fonts(g, 2, 12, 30);

    int lh = gfx_line_h(g);
    /* Match UI_HEADER_H — no extra empty band under the tab row. */
    int header_h = UI_HEADER_H;

    gfx_clear(g, g->colors.bg);
    gfx_fill(g, 0, 0, PP_W, header_h, g->colors.panel);
    gfx_hline(g, 0, header_h - 1, PP_W, g->colors.border);
    gfx_text(g, 8, 6, "POCKETPIP", g->colors.accent, 1);
    int clock_w = clock_str ? gfx_text_w(g, clock_str, 1) : 0;
    if (title && title[0]) {
        const char *sub = strstr(title, "//");
        if (sub) {
            sub += 2;
            while (*sub == ' ') sub++;
            int sx = 8 + gfx_text_w(g, "POCKETPIP ", 1);
            int sw = PP_W - sx - clock_w - 16;
            if (sw > 0) gfx_text_clipped(g, sx, 6, sw, sub, g->colors.dim, 1);
        }
    }
    if (clock_str) {
        gfx_text(g, PP_W - clock_w - 8, 6, clock_str, g->colors.text, 1);
    }
    ui_draw_tabs(g, tab);
    gfx_fill(g, 0, PP_H - UI_FOOTER_H, PP_W, UI_FOOTER_H, g->colors.panel);
    gfx_hline(g, 0, PP_H - UI_FOOTER_H, PP_W, g->colors.border);
    if (hints) {
        int fy = PP_H - UI_FOOTER_H + (UI_FOOTER_H - lh) / 2;
        if (fy < PP_H - UI_FOOTER_H + 4) fy = PP_H - UI_FOOTER_H + 4;
        gfx_text_clipped(g, 8, fy, PP_W - 16, hints, g->colors.dim, 1);
    }
    gfx_rect(g, 0, 0, PP_W, PP_H, g->colors.border);

    gfx_set_fonts(g, saved_scale, saved_en, saved_ar);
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

/*
 * Multiline UTF-8 body (journal / notes).
 * caret_off = byte index into `text` (−1 = no caret). We wrap on word boundaries
 * (glyph columns via utf8_copy_line), then scroll so the caret stays visible.
 */
void ui_draw_text_body(Gfx *g, int x, int y, int w, int h, const char *text,
                       int caret_off, int *scroll) {
    /* Journal/note body: nudge CRT Latin up one step toward Adir, extra leading. */
    int saved_bump = g->latin_bump;
    g->latin_bump = 1;
    int cw = 8, ch = 8, ar_h = 16;
    gfx_glyph_px(g, 1, &cw, &ch);
    gfx_adir_cell_px(g, NULL, &ar_h);
    int lh = ch + 6; /* Latin cell + slight extra gap between lines */
    if (lh < ar_h + 4) lh = ar_h + 4; /* clear Adir descenders */
    int cols = gfx_text_cols(g, w - 8, 1);
    if (cols < 8) cols = 8;
    int vis = h / lh;
    if (vis < 1) vis = 1;

    /* Line index containing caret (byte offset); -1 = no caret. */
    int caret_line = -1;
    int nlines = 0;
    if (text && text[0]) {
        const char *p = text;
        char line[256];
        while (*p) {
            const char *start = p;
            p = utf8_copy_line(p, line, sizeof(line), cols);
            int ended_nl = (p > text && p[-1] == '\n');
            if (caret_off >= 0 && caret_line < 0) {
                size_t a = (size_t)(start - text);
                size_t b = (size_t)(p - text);
                if ((size_t)caret_off >= a && (size_t)caret_off < b)
                    caret_line = nlines;
                else if ((size_t)caret_off == b && !ended_nl)
                    caret_line = nlines; /* EOF on this line */
            }
            nlines++;
        }
        if (caret_off >= 0 && caret_line < 0)
            caret_line = nlines; /* after final newline → empty next line */
        if (caret_line >= nlines) nlines = caret_line + 1;
    } else if (caret_off >= 0) {
        caret_line = 0;
        nlines = 1;
    }

    int max_scroll = nlines > vis ? nlines - vis : 0;
    int sc = scroll ? *scroll : 0;
    if (caret_line >= 0) {
        if (caret_line < sc) sc = caret_line;
        if (caret_line >= sc + vis) sc = caret_line - vis + 1;
    }
    sc = ui_clamp(sc, 0, max_scroll);
    if (scroll) *scroll = sc;

    gfx_clip_set(g, x, y, w, h);
    if (!text || !text[0]) {
        if (caret_off >= 0)
            gfx_text(g, x, y, "|", g->colors.accent, 1);
        gfx_clip_clear(g);
        g->latin_bump = saved_bump;
        return;
    }

    int dy = y - sc * lh;
    const char *p = text;
    int line_i = 0;
    char line[256];
    while (line_i < nlines) {
        size_t a = 0;
        line[0] = 0;
        if (*p) {
            const char *start = p;
            p = utf8_copy_line(p, line, sizeof(line), cols);
            a = (size_t)(start - text);
        }
        if (dy + lh > y && dy < y + h) {
            int on_caret = (caret_off >= 0 && line_i == caret_line);
            if (on_caret) {
                char left[256], shown[260];
                size_t rel = 0;
                if ((size_t)caret_off >= a && (size_t)caret_off <= a + strlen(line))
                    rel = (size_t)caret_off - a;
                else
                    rel = strlen(line);
                if (rel >= sizeof(left)) rel = sizeof(left) - 1;
                memcpy(left, line, rel);
                left[rel] = 0;
                snprintf(shown, sizeof(shown), "%s|%s", left, line + rel);
                gfx_text_line(g, x, dy, w - 4, shown, g->colors.text, 1);
            } else {
                gfx_text_line(g, x, dy, w - 4, line, g->colors.text, 1);
            }
        }
        dy += lh;
        line_i++;
    }
    gfx_clip_clear(g);
    g->latin_bump = saved_bump;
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
