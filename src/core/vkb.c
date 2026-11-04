#include "vkb.h"
#include "ui.h"
#include "utf8.h"

/* English rows */
static const char *EN_ROWS[] = {
    "1234567890",
    "qwertyuiop",
    "asdfghjkl",
    "zxcvbnm._-",
    " "
};
static const int EN_LEN[] = { 10, 10, 9, 10, 1 };

/* Arabic rows as Unicode codepoints (standard-ish Arabic PC layout) */
static const unsigned AR_R0[] = {
    0x0661,0x0662,0x0663,0x0664,0x0665,0x0666,0x0667,0x0668,0x0669,0x0660
}; /* ١..٩ ٠ */
static const unsigned AR_R1[] = {
    0x0636,0x0635,0x062B,0x0642,0x0641,0x063A,0x0639,0x0647,0x062E,0x062D
}; /* ضصثقفغعهخح */
static const unsigned AR_R2[] = {
    0x0634,0x0633,0x064A,0x0628,0x0644,0x0627,0x062A,0x0646,0x0645,0x0643
}; /* شسيبلاتنمك */
static const unsigned AR_R3[] = {
    0x0626,0x0621,0x0624,0x0631,0x0649,0x0629,0x0648,0x0632,0x0638,0x0637
}; /* ئءؤرىةوزظط */
static const unsigned AR_R4[] = { 0x0020 };

/* Shift Arabic: hamza variants + punctuation */
static const unsigned AR_S0[] = {
    '!', '@', '#', '$', '%', '^', '&', '*', ')', '('
};
static const unsigned AR_S1[] = {
    0x062C,0x062D,0x062E,0x062F,0x0630,0x0625,0x0623,0x0622,0x0629,0x0649
}; /* جحخدذ إ أ آ ة ى */
static const unsigned AR_S2[] = {
    0x060C,0x061B,0x061F,0x0640,0x0644,0x0627,0x062A,0x0646,0x0645,0x0643
}; /* ، ؛ ؟ ـ لاتنمك */
static const unsigned AR_S3[] = {
    0x0626,0x0621,0x0624,0x0631,0x064A,0x0629,0x0648,0x0632,0x002E,0x002D
};

static const unsigned *AR_ROWS[] = { AR_R0, AR_R1, AR_R2, AR_R3, AR_R4 };
static const unsigned *AR_SHIFT[] = { AR_S0, AR_S1, AR_S2, AR_S3, AR_R4 };
static const int AR_LEN[] = { 10, 10, 10, 10, 1 };
static const int NROWS = 5;

void vkb_open(Vkb *v, const char *title, char *target, size_t capacity) {
    VkbLang keep = v->lang;
    memset(v, 0, sizeof(*v));
    v->lang = keep;
    v->active = true;
    v->target = target;
    v->capacity = capacity;
    v->cursor = strlen(target);
    v->row = 1;
    v->col = 0;
    if (title) snprintf(v->title, sizeof(v->title), "%s", title);
}

void vkb_close(Vkb *v) {
    v->active = false;
}

static int row_len(const Vkb *v, int row) {
    return v->lang == VKB_LANG_AR ? AR_LEN[row] : EN_LEN[row];
}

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

static void insert_utf8(Vkb *v, unsigned cp) {
    char tmp[8];
    int n = utf8_put(tmp, sizeof(tmp), cp);
    if (n <= 0) return;
    size_t len = strlen(v->target);
    if (len + (size_t)n >= v->capacity) return;
    memmove(v->target + v->cursor + (size_t)n, v->target + v->cursor, len - v->cursor + 1);
    memcpy(v->target + v->cursor, tmp, (size_t)n);
    v->cursor += (size_t)n;
}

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

static unsigned key_cp(const Vkb *v) {
    int r = v->row, c = v->col;
    if (v->lang == VKB_LANG_AR) {
        const unsigned *row = v->shift ? AR_SHIFT[r] : AR_ROWS[r];
        if (c < 0 || c >= AR_LEN[r]) return 0;
        return row[c];
    }
    char ch = EN_ROWS[r][c];
    if (ch == ' ') return ' ';
    if (v->shift && ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    return (unsigned char)ch;
}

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

    /* Y: delete (backspace), X: space, A: type key, R2: newline */
    if (input_pressed(in, PP_KEY_Y)) backspace(v);
    if (input_pressed(in, PP_KEY_X)) insert_utf8(v, ' ');
    if (input_pressed(in, PP_KEY_A)) {
        unsigned cp = key_cp(v);
        if (cp && cp != ' ') insert_utf8(v, cp);
        else if (cp == ' ') insert_utf8(v, ' ');
    }
    if (input_pressed(in, PP_KEY_R2)) insert_utf8(v, '\n');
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
        memcpy(dst + off, a, len);
        off += len;
    }
    if (cursor_i >= end && cursor_i == n && off + 1 < dst_n)
        dst[off++] = '|';
    dst[off] = 0;
}

void vkb_draw(Gfx *g, const Vkb *v) {
    if (!v->active) return;
    int box_h = 220;
    int y0 = PP_H - box_h - UI_FOOTER_H;
    gfx_fill(g, 0, y0, PP_W, box_h, g->colors.panel);
    gfx_rect(g, 0, y0, PP_W, box_h, g->colors.border);

    /* Draw EN title and AR tag separately so mixed bidi can't scramble UI. */
    int hx = 12;
    hx += gfx_text(g, hx, y0 + 8, v->title, g->colors.accent, 1);
    hx += gfx_text(g, hx, y0 + 8, "  [", g->colors.accent, 1);
    if (v->lang == VKB_LANG_AR)
        hx += gfx_text(g, hx, y0 + 8, "عربي", g->colors.accent, 1);
    else
        hx += gfx_text(g, hx, y0 + 8, "EN", g->colors.accent, 1);
    hx += gfx_text(g, hx, y0 + 8, "]", g->colors.accent, 1);
    if (v->shift) gfx_text(g, hx, y0 + 8, "  SHIFT", g->colors.accent, 1);

    char preview[128];
    preview_around_cursor(v, preview, sizeof(preview), 54);
    gfx_fill(g, 10, y0 + 24, PP_W - 20, 20, g->colors.bg);
    gfx_rect(g, 10, y0 + 24, PP_W - 20, 20, g->colors.dim);
    /* RTL Arabic grows from the right edge of the preview field */
    gfx_text_line(g, 14, y0 + 30, PP_W - 28, preview, g->colors.text, 1);

    int ky = y0 + 54;
    for (int r = 0; r < NROWS; r++) {
        int lenr = row_len(v, r);
        int key_w = (r == 4) ? 160 : 28;
        int total = lenr * (key_w + 4);
        int kx = (PP_W - total) / 2;
        for (int c = 0; c < lenr; c++) {
            bool sel = (r == v->row && c == v->col);
            char label[16];
            Vkb tmp = *v;
            tmp.row = r;
            tmp.col = c;
            unsigned cp = key_cp(&tmp);
            if (cp == ' ') snprintf(label, sizeof(label), "SPACE");
            else {
                int n = utf8_put(label, sizeof(label), cp);
                if (n <= 0) { label[0] = '?'; label[1] = 0; }
                else label[n] = 0;
            }
            int w = key_w;
            if (sel) {
                gfx_fill(g, kx, ky, w, 18, g->colors.bg);
                gfx_rect(g, kx, ky, w, 18, g->colors.accent);
                gfx_text_centered(g, kx + w / 2, ky + 5, label, g->colors.accent, 1);
            } else {
                gfx_rect(g, kx, ky, w, 18, g->colors.dim);
                gfx_text_centered(g, kx + w / 2, ky + 5, label, g->colors.text, 1);
            }
            kx += w + 4;
        }
        ky += 24;
    }
    gfx_text(g, 8, y0 + box_h - 18,
             "A:KEY X:SPACE Y:DEL L2:SHIFT L/R:CURSOR SELECT:EN/AR",
             g->colors.dim, 1);
}
