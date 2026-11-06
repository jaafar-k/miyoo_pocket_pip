/*
 * On-screen keyboard — D-pad moves the highlight; A inserts; B backspaces;
 * Select toggles EN↔AR; Start confirms; L2 = shift layer.
 * Cursor math uses utf8_* so Arabic multi-byte chars delete cleanly.
 */
#include "vkb.h"
#include "utf8.h"

/* Special bottom-row actions stored as control codepoints. */
#define VKB_NL  '\n'

/* English — phone-style QWERTY; shorter rows use half-key offsets. */
static const char *EN_ROWS[] = {
    "1234567890",
    "qwertyuiop",
    "asdfghjkl",
    "zxcvbnm.,",
    "\n " /* NL, SPACE — widths handled in draw */
};
static const int EN_LEN[] = { 10, 10, 9, 9, 2 };
/* Half-key indent within the 75% frame (smartphone stagger). */
static const int EN_OFF_HALF[] = { 0, 0, 1, 1, 0 };

/* Arabic — Arabic 101 letter order. All 28 letters + ءئؤةى on the main
 * layer; أ إ آ and punctuation on Shift (L2). Row lengths match 101. */
static const unsigned AR_R0[] = {
    0x0661,0x0662,0x0663,0x0664,0x0665,0x0666,0x0667,0x0668,0x0669,0x0660
}; /* ١..٩ ٠ */
static const unsigned AR_R1[] = {
    0x0636,0x0635,0x062B,0x0642,0x0641,0x063A,0x0639,0x0647,0x062E,0x062D,
    0x062C,0x062F
}; /* ضصثقفغعهخحجد */
static const unsigned AR_R2[] = {
    0x0634,0x0633,0x064A,0x0628,0x0644,0x0627,0x062A,0x0646,0x0645,0x0643,
    0x0637
}; /* شسيبلاتنمكط */
static const unsigned AR_R3[] = {
    0x0626,0x0621,0x0624,0x0631,0x0630,0x0649,0x0629,0x0648,0x0632,0x0638
}; /* ئءؤرذىةوزظ */
static const unsigned AR_R4[] = { VKB_NL, 0x0020 };

/* Shift: alef hamza/madda + Arabic punctuation (same lengths as main). */
static const unsigned AR_S0[] = {
    '!', '@', '#', '$', '%', '^', '&', '*', ')', '('
};
static const unsigned AR_S1[] = {
    0x0623,0x0625,0x0622,0x060C,0x061B,0x061F,0x0640,0xFF08,0xFF09,0x002E,
    0x002D,0x002F
}; /* أ إ آ ، ؛ ؟ ـ ( ) . - / */
static const unsigned AR_S2[] = {
    0x0623,0x0625,0x0622,0x060C,0x061B,0x061F,0x0640,0x002B,0x003D,0x005F,
    0x0027
}; /* أ إ آ ، ؛ ؟ ـ + = _ ' */
static const unsigned AR_S3[] = {
    0x0626,0x0621,0x0624,0x0631,0x0630,0x0649,0x0629,0x0648,0x0632,0x0638
}; /* same bottom letters when shifted */
static const unsigned AR_S4[] = { VKB_NL, 0x0020 };

static const unsigned *AR_ROWS[] = { AR_R0, AR_R1, AR_R2, AR_R3, AR_R4 };
static const unsigned *AR_SHIFT[] = { AR_S0, AR_S1, AR_S2, AR_S3, AR_S4 };
static const int AR_LEN[] = { 10, 12, 11, 10, 2 };
static const int AR_OFF_HALF[] = { 0, 0, 1, 1, 0 }; /* phone-style stagger */
static const int NROWS = 5;

/* Open modal keyboard editing `target` (must stay alive while active). Keeps lang. */
void vkb_open(Vkb *v, const char *title, char *target, size_t capacity) {
    VkbLang keep = v->lang;
    memset(v, 0, sizeof(*v));
    v->lang = keep;
    v->active = true;
    v->preview = true;
    v->target = target;
    v->capacity = capacity;
    v->cursor = strlen(target); /* start at end of existing text */
    v->row = 1;
    v->col = 0;
    if (title) snprintf(v->title, sizeof(v->title), "%s", title);
}

void vkb_open_body(Vkb *v, const char *title, char *target, size_t capacity) {
    vkb_open(v, title, target, capacity);
    v->preview = false; /* screen already draws the text + caret */
}

void vkb_close(Vkb *v) {
    v->active = false;
}

static int row_len(const Vkb *v, int row) {
    return v->lang == VKB_LANG_AR ? AR_LEN[row] : EN_LEN[row];
}

/* Horizontal stagger in half-key units (phone QWERTY indent). */
static int row_off_half(const Vkb *v, int row) {
    return v->lang == VKB_LANG_AR ? AR_OFF_HALF[row] : EN_OFF_HALF[row];
}

/* After changing rows, col may be past the end of a shorter row. */
static void clamp_col(Vkb *v) {
    int rl = row_len(v, v->row);
    if (v->col >= rl) v->col = rl - 1;
    if (v->col < 0) v->col = 0;
}

/* Right past last key → first key of next row (wraps). Left mirrors. */
static void nav_right(Vkb *v) {
    int rl = row_len(v, v->row);
    if (v->col + 1 < rl) {
        v->col++;
    } else {
        v->row = (v->row + 1) % NROWS;
        v->col = 0;
    }
}

static void nav_left(Vkb *v) {
    if (v->col > 0) {
        v->col--;
    } else {
        v->row = (v->row + NROWS - 1) % NROWS;
        v->col = row_len(v, v->row) - 1;
    }
}

static void nav_up(Vkb *v) {
    v->row = (v->row + NROWS - 1) % NROWS;
    clamp_col(v);
}

static void nav_down(Vkb *v) {
    v->row = (v->row + 1) % NROWS;
    clamp_col(v);
}

/* Insert Unicode codepoint at cursor as UTF-8 bytes; advance cursor by byte length. */
static void insert_utf8(Vkb *v, unsigned cp) {
    char tmp[8];
    int n = utf8_put(tmp, sizeof(tmp), cp);
    if (n <= 0) return;
    size_t len = strlen(v->target);
    if (len + (size_t)n >= v->capacity) return;
    /* Make a hole at cursor, copy encoded bytes in, leave the trailing NUL. */
    memmove(v->target + v->cursor + (size_t)n, v->target + v->cursor, len - v->cursor + 1);
    memcpy(v->target + v->cursor, tmp, (size_t)n);
    v->cursor += (size_t)n;
}

/* Delete one codepoint before cursor (may be 1–4 bytes). */
static void backspace(Vkb *v) {
    if (v->cursor == 0) return;
    size_t prev = utf8_prev_off(v->target, v->cursor);
    size_t len = strlen(v->target);
    memmove(v->target + prev, v->target + v->cursor, len - v->cursor + 1);
    v->cursor = prev;
}

static void cursor_left(Vkb *v) {
    v->cursor = utf8_prev_off(v->target, v->cursor);
}

static void cursor_right(Vkb *v) {
    if (!v->target[v->cursor]) return;
    const char *p = v->target + v->cursor;
    utf8_next(&p);
    v->cursor = (size_t)(p - v->target);
}

/* Codepoint for the currently highlighted key (respects lang + shift). */
static unsigned key_cp(const Vkb *v) {
    int r = v->row, c = v->col;
    if (v->lang == VKB_LANG_AR) {
        const unsigned *row = v->shift ? AR_SHIFT[r] : AR_ROWS[r];
        if (c < 0 || c >= AR_LEN[r]) return 0;
        return row[c];
    }
    char ch = EN_ROWS[r][c];
    if (ch == VKB_NL) return VKB_NL;
    if (ch == ' ') return ' ';
    if (v->shift && ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    return (unsigned char)ch;
}

/* Returns true if still active after handling this frame's input. */
bool vkb_update(Vkb *v, const InputState *in) {
    if (!v->active) return false;
    if (input_pressed(in, PP_KEY_MENU) || input_pressed(in, PP_KEY_B)) {
        v->cancelled = true;
        v->active = false;
        return true;
    }
    if (input_pressed(in, PP_KEY_START)) {
        v->done = true;
        v->active = false;
        return true;
    }
    /* SELECT toggles EN/AR */
    if (input_pressed(in, PP_KEY_SELECT)) {
        v->lang = (v->lang == VKB_LANG_EN) ? VKB_LANG_AR : VKB_LANG_EN;
        clamp_col(v);
    }

    if (input_repeat(in, PP_KEY_UP)) nav_up(v);
    if (input_repeat(in, PP_KEY_DOWN)) nav_down(v);
    if (input_repeat(in, PP_KEY_LEFT)) nav_left(v);
    if (input_repeat(in, PP_KEY_RIGHT)) nav_right(v);

    /* L1/R1: move text cursor */
    if (input_repeat(in, PP_KEY_L)) cursor_left(v);
    if (input_repeat(in, PP_KEY_R)) cursor_right(v);

    /* L2: Shift */
    if (input_pressed(in, PP_KEY_L2)) v->shift = !v->shift;

    /* Y: delete, X: space, A: type key (incl. NL), R2: newline shortcut */
    if (input_pressed(in, PP_KEY_Y)) backspace(v);
    if (input_pressed(in, PP_KEY_X)) insert_utf8(v, ' ');
    if (input_pressed(in, PP_KEY_A)) {
        unsigned cp = key_cp(v);
        if (cp) insert_utf8(v, cp);
    }
    if (input_pressed(in, PP_KEY_R2)) insert_utf8(v, VKB_NL);
    return false;
}

/* Build preview around cursor with a '|' caret, up to max_glyphs visible. */
static void preview_around_cursor(const Vkb *v, char *dst, size_t dst_n, int max_glyphs) {
    const char *src = v->target;
    const char *marks[512];
    int n = 0;
    const char *p = src;
    int cursor_i = 0;
    while (*p && n < 512) {
        if ((size_t)(p - src) == v->cursor) cursor_i = n;
        marks[n++] = p;
        utf8_next(&p);
    }
    if ((size_t)(p - src) == v->cursor) cursor_i = n;

    /* Window centered near cursor */
    int win = max_glyphs - 1; /* leave room for caret conceptually */
    if (win < 4) win = 4;
    int start = cursor_i - win / 2;
    if (start < 0) start = 0;
    int end = start + win;
    if (end > n) {
        end = n;
        start = end - win;
        if (start < 0) start = 0;
    }

    size_t off = 0;
    for (int i = start; i <= n && off + 5 < dst_n; i++) {
        if (i == cursor_i && off + 1 < dst_n) {
            dst[off++] = '|';
        }
        if (i >= n || i >= end) break;
        const char *a = marks[i];
        const char *b = (i + 1 < n) ? marks[i + 1] : src + strlen(src);
        size_t len = (size_t)(b - a);
        if (off + len >= dst_n) break;
        /* Show newline as a slash so the caret strip stays single-line. */
        if (len == 1 && a[0] == '\n') {
            if (off + 1 >= dst_n) break;
            dst[off++] = '/';
        } else {
            memcpy(dst + off, a, len);
            off += len;
        }
    }
    if (cursor_i >= end && cursor_i == n && off + 1 < dst_n)
        dst[off++] = '|';
    dst[off] = 0;
}

/* Width of one key slot in the bottom action row. */
static int bottom_key_w(int col, int key_w, int gap, int kb_w) {
    /* NL ≈ 2 slots, SPACE fills the rest */
    int nl_w = key_w * 2 + gap;
    if (col == 0) return nl_w;
    return kb_w - nl_w - gap;
}

typedef struct {
    int y0, box_h, header_h, keys_top, key_h, row_step, key_w, kb_w, frame_x, gap;
    int cell_h, ch, prev_h, hint_y;
} VkbGeom;

/* Mid-ground label size so EN/AR keys look similar (between CRT and Adir). */
static int vkb_label_px(const Gfx *g) {
    int en = 8, ar = 23;
    gfx_glyph_px(g, 1, &en, &en);
    gfx_adir_cell_px(g, &ar, &ar);
    int mid = (en + ar) / 2; /* between body English and Arabic */
    if (mid < 10) mid = 10;
    if (mid > 28) mid = 28;
    return mid;
}

/* Arabic key glyphs sit a bit above the mid size (still under full body Adir). */
static int vkb_ar_label_px(const Gfx *g) {
    int mid = vkb_label_px(g);
    int ar = 45;
    gfx_adir_cell_px(g, &ar, &ar);
    int px = mid + (ar - mid) / 3; /* ~1/3 of the way back toward body Arabic */
    if (px > mid + 4) px = mid + 4;
    if (px > 30) px = 30;
    return px;
}

static void vkb_geom(const Gfx *g, const Vkb *v, VkbGeom *o) {
    /* Fixed panel height — same for EN/AR (glyphs shrink to fit, not grow panel). */
    o->gap = 4;
    o->box_h = (PP_H * 45) / 100;
    o->y0 = PP_H - o->box_h;

    int bw = 8, bh = 8;
    gfx_glyph_px(g, 1, &bw, &bh);
    o->ch = bh; /* preview / body Latin line metrics */
    /* Same Normal Latin cell as ui_draw_chrome (preset 2 + optional latin_bump). */
    {
        int hint_en = 12;
        if (g->latin_bump) hint_en = 16;
        o->hint_y = PP_H - hint_en - 8;
    }
    o->prev_h = bh + 8;
    if (o->prev_h < 20) o->prev_h = 20;
    o->header_h = v->preview ? (22 + o->prev_h + 6) : 22;
    o->keys_top = o->y0 + o->header_h;

    int keys_bot = o->hint_y - 2;
    int keys_span = keys_bot - o->keys_top;
    if (keys_span < NROWS * 8) keys_span = NROWS * 8;
    o->row_step = keys_span / NROWS;
    o->key_h = o->row_step - 4;
    if (o->key_h < 4) o->key_h = 4;

    /* Labels prefer mid EN/AR size but never exceed the key face. */
    int label = vkb_label_px(g);
    int ar_label = vkb_ar_label_px(g);
    if (ar_label > label) label = ar_label;
    int max_label = o->key_h - 4;
    if (max_label < 8) max_label = 8;
    if (label > max_label) label = max_label;
    o->cell_h = label;

    int max_keys = 1;
    for (int r = 0; r < NROWS - 1; r++) {
        int n = row_len(v, r);
        if (n > max_keys) max_keys = n;
    }
    int kb_pct = (g->font_scale >= 3) ? 82 : 75;
    o->kb_w = (PP_W * kb_pct) / 100;
    o->key_w = (o->kb_w - (max_keys - 1) * o->gap) / max_keys;
    int min_kw = o->cell_h + 6;
    if (o->key_w < min_kw) {
        o->key_w = min_kw;
        o->kb_w = max_keys * o->key_w + (max_keys - 1) * o->gap;
        if (o->kb_w > PP_W - 16) o->kb_w = PP_W - 16;
        o->key_w = (o->kb_w - (max_keys - 1) * o->gap) / max_keys;
    }
    o->frame_x = (PP_W - o->kb_w) / 2;
}

int vkb_top(const Gfx *g, const Vkb *v) {
    if (!v || !v->active) return PP_H;
    VkbGeom geo;
    vkb_geom(g, v, &geo);
    return geo.y0;
}

void vkb_draw(Gfx *g, const Vkb *v) {
    if (!v->active) return;
    VkbGeom geo;
    vkb_geom(g, v, &geo);

    gfx_fill(g, 0, geo.y0, PP_W, geo.box_h, g->colors.panel);
    gfx_rect(g, 0, geo.y0, PP_W, geo.box_h, g->colors.border);

    /* Draw EN title and AR tag separately so mixed bidi can't scramble UI. */
    int hx = 12;
    hx += gfx_text(g, hx, geo.y0 + 6, v->title, g->colors.accent, 1);
    hx += gfx_text(g, hx, geo.y0 + 6, "  [", g->colors.accent, 1);
    if (v->lang == VKB_LANG_AR)
        hx += gfx_text(g, hx, geo.y0 + 6, "عربي", g->colors.accent, 1);
    else
        hx += gfx_text(g, hx, geo.y0 + 6, "EN", g->colors.accent, 1);
    hx += gfx_text(g, hx, geo.y0 + 6, "]", g->colors.accent, 1);
    if (v->shift) gfx_text(g, hx, geo.y0 + 6, "  SHIFT", g->colors.accent, 1);

    if (v->preview) {
        char preview[128];
        preview_around_cursor(v, preview, sizeof(preview), 54);
        gfx_fill(g, 10, geo.y0 + 22, PP_W - 20, geo.prev_h, g->colors.bg);
        gfx_rect(g, 10, geo.y0 + 22, PP_W - 20, geo.prev_h, g->colors.dim);
        gfx_text_line(g, 14, geo.y0 + 22 + (geo.prev_h - geo.ch) / 2,
                      PP_W - 28, preview, g->colors.text, 1);
    }

    /* Key glyphs use geom cell size so EN/AR stay inside the fixed 45% panel. */
    int saved_fs = g->font_scale, saved_en = g->en_px, saved_ar = g->ar_px;
    int en_label = geo.cell_h;
    int ar_label = geo.cell_h + 2;
    if (ar_label > geo.key_h - 4) ar_label = geo.key_h - 4;
    if (ar_label < en_label) ar_label = en_label;
    gfx_set_fonts(g, 4, en_label, ar_label);

    int ky = geo.keys_top;
    for (int r = 0; r < NROWS; r++) {
        int lenr = row_len(v, r);
        int off = row_off_half(v, r);
        int kx = geo.frame_x + (off * (geo.key_w + geo.gap)) / 2;
        for (int c = 0; c < lenr; c++) {
            bool sel = (r == v->row && c == v->col);
            char label[16];
            Vkb tmp = *v;
            tmp.row = r;
            tmp.col = c;
            unsigned cp = key_cp(&tmp);
            int w = (r == 4) ? bottom_key_w(c, geo.key_w, geo.gap, geo.kb_w) : geo.key_w;
            if (cp == VKB_NL) snprintf(label, sizeof(label), "NL");
            else if (cp == ' ') snprintf(label, sizeof(label), "SPACE");
            else {
                int n = utf8_put(label, sizeof(label), cp);
                if (n <= 0) { label[0] = '?'; label[1] = 0; }
                else label[n] = 0;
            }
            int label_y = ky + (geo.key_h - geo.cell_h) / 2;
            if (label_y < ky + 2) label_y = ky + 2;
            if (sel) {
                gfx_fill(g, kx, ky, w, geo.key_h, g->colors.bg);
                gfx_rect(g, kx, ky, w, geo.key_h, g->colors.accent);
            } else {
                gfx_rect(g, kx, ky, w, geo.key_h, g->colors.dim);
            }
            gfx_clip_set(g, kx + 2, ky + 2, w - 4, geo.key_h - 4);
            gfx_text_centered(g, kx + w / 2, label_y,
                              label, sel ? g->colors.accent : g->colors.text, 1);
            gfx_clip_clear(g);
            kx += w + geo.gap;
        }
        ky += geo.row_step;
    }
    gfx_set_fonts(g, saved_fs, saved_en, saved_ar);

    /* Match ui_draw_chrome footer hint size (Normal), not body/key fonts. */
    gfx_set_fonts(g, 2, 12, 30);
    gfx_text(g, 8, geo.hint_y,
             "A:KEY X:SPACE Y:DEL R2:NL L2:SHIFT L/R:CUR SELECT:EN/AR",
             g->colors.dim, 1);
    gfx_set_fonts(g, saved_fs, saved_en, saved_ar);
}
