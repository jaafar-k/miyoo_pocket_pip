#include "vkb.h"
#include "ui.h"

static const char *ROWS[] = {
    "1234567890",
    "qwertyuiop",
    "asdfghjkl",
    "zxcvbnm._-",
    " "
};
static const int ROW_LEN[] = { 10, 10, 9, 10, 1 };
static const int NROWS = 5;

void vkb_open(Vkb *v, const char *title, char *target, size_t capacity) {
    memset(v, 0, sizeof(*v));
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

static void insert_char(Vkb *v, char ch) {
    size_t len = strlen(v->target);
    if (len + 1 >= v->capacity) return;
    memmove(v->target + v->cursor + 1, v->target + v->cursor, len - v->cursor + 1);
    v->target[v->cursor++] = ch;
}

static void backspace(Vkb *v) {
    if (v->cursor == 0) return;
    size_t len = strlen(v->target);
    memmove(v->target + v->cursor - 1, v->target + v->cursor, len - v->cursor + 1);
    v->cursor--;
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
    if (input_repeat(in, PP_KEY_UP)) v->row = (v->row + NROWS - 1) % NROWS;
    if (input_repeat(in, PP_KEY_DOWN)) v->row = (v->row + 1) % NROWS;
    if (input_repeat(in, PP_KEY_LEFT)) v->col = (v->col + ROW_LEN[v->row] - 1) % ROW_LEN[v->row];
    if (input_repeat(in, PP_KEY_RIGHT)) v->col = (v->col + 1) % ROW_LEN[v->row];
    if (v->col >= ROW_LEN[v->row]) v->col = ROW_LEN[v->row] - 1;

    if (input_pressed(in, PP_KEY_Y)) v->shift = !v->shift;
    if (input_pressed(in, PP_KEY_X) || input_pressed(in, PP_KEY_L2)) backspace(v);
    if (input_pressed(in, PP_KEY_A)) {
        char ch = ROWS[v->row][v->col];
        if (ch == ' ') insert_char(v, ' ');
        else {
            if (v->shift && ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
            insert_char(v, ch);
        }
    }
    if (input_pressed(in, PP_KEY_R2)) insert_char(v, '\n');
    return false;
}

void vkb_draw(Gfx *g, const Vkb *v) {
    if (!v->active) return;
    int box_h = 210;
    int y0 = PP_H - box_h - UI_FOOTER_H;
    gfx_fill(g, 0, y0, PP_W, box_h, g->colors.panel);
    gfx_rect(g, 0, y0, PP_W, box_h, g->colors.border);
    gfx_text(g, 12, y0 + 8, v->title, g->colors.accent, 1);

    char preview[96];
    size_t len = strlen(v->target);
    size_t start = len > 60 ? len - 60 : 0;
    snprintf(preview, sizeof(preview), "%s", v->target + start);
    gfx_fill(g, 10, y0 + 24, PP_W - 20, 20, g->colors.bg);
    gfx_rect(g, 10, y0 + 24, PP_W - 20, 20, g->colors.dim);
    gfx_text(g, 14, y0 + 30, preview, g->colors.text, 1);

    int ky = y0 + 54;
    for (int r = 0; r < NROWS; r++) {
        int lenr = ROW_LEN[r];
        int key_w = (r == 4) ? 160 : 28;
        int total = lenr * (key_w + 4);
        int kx = (PP_W - total) / 2;
        for (int c = 0; c < lenr; c++) {
            bool sel = (r == v->row && c == v->col);
            char label[8];
            char ch = ROWS[r][c];
            if (ch == ' ') snprintf(label, sizeof(label), "SPACE");
            else {
                if (v->shift && ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
                label[0] = ch; label[1] = 0;
            }
            int w = (r == 4) ? key_w : key_w;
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
    gfx_text(g, 12, y0 + box_h - 18, "A:TYPE X:BKSP Y:SHIFT START:OK B:CANCEL", g->colors.dim, 1);
}
