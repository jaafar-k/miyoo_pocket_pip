/*
 * screen_calc.c — 5×4 keypad calculator + history (opened from PLAY, not a tab).
 *
 * Mental model of a pocket calculator:
 *   display  — what you see / are typing ("12.5")
 *   acc      — left-hand operand remembered after you press + − * /
 *   op       — that pending operator (0 means "none yet")
 *   fresh    — after an operator (or =), the next digit *replaces* display
 *              instead of appending (so 12 + 3 doesn't become 123)
 *
 * pad_r/pad_c — D-pad cursor on the on-screen key grid PAD[][].
 * Public API for PLAY: calc_enter / calc_update / calc_leave / calc_hints / calc_draw.
 */
#include "../core/app.h"
#include "../core/ui.h"

static struct {
    char display[64];
    double acc;
    char op; /* '\0', '+', '-', '*', '/' */
    bool fresh;
    bool show_history;
    char history[PP_MAX_HISTORY][64];
    int hist_count;
    int hist_sel;
    int pad_r, pad_c;
} S;

static const char *PAD[5][4] = {
    { "C",  "+-", "%",  "/" },
    { "7",  "8",  "9",  "*" },
    { "4",  "5",  "6",  "-" },
    { "1",  "2",  "3",  "+" },
    { "0",  ".",  "=",  "BK" }
};

/* Ring-buffer append (drop oldest when full). */
static void push_history(const char *line) {
    if (S.hist_count < PP_MAX_HISTORY) {
        snprintf(S.history[S.hist_count++], 64, "%s", line);
    } else {
        memmove(S.history[0], S.history[1], (PP_MAX_HISTORY - 1) * 64);
        snprintf(S.history[PP_MAX_HISTORY - 1], 64, "%s", line);
    }
}

static void load_history(App *app) {
    char buf[PP_MAX_TEXT];
    S.hist_count = 0;
    if (!storage_read_file(app->storage.calc_path, buf, sizeof(buf))) return;
    char *p = buf;
    while (*p && S.hist_count < PP_MAX_HISTORY) {
        char *nl = strchr(p, '\n');
        if (nl) *nl = 0;
        if (*p) snprintf(S.history[S.hist_count++], 64, "%s", p);
        if (!nl) break;
        p = nl + 1;
    }
}

static void save_history(App *app) {
    FILE *f = fopen(app->storage.calc_path, "w");
    if (!f) return;
    for (int i = 0; i < S.hist_count; i++) fprintf(f, "%s\n", S.history[i]);
    fclose(f);
}

static void set_display_num(double v) {
    if (fabs(v - (long)v) < 1e-9) snprintf(S.display, sizeof(S.display), "%ld", (long)v);
    else snprintf(S.display, sizeof(S.display), "%.8g", v);
}

static double current_value(void) {
    return atof(S.display);
}

/* Evaluate pending op: acc <op> display → display; clears op. */
static void apply_op(void) {
    double cur = current_value();
    double res = cur;
    if (S.op == '+') res = S.acc + cur;
    else if (S.op == '-') res = S.acc - cur;
    else if (S.op == '*') res = S.acc * cur;
    else if (S.op == '/') res = (cur == 0) ? 0 : S.acc / cur;
    else res = cur;
    char line[64];
    snprintf(line, sizeof(line), "%.8g %c %.8g = %.8g", S.acc, S.op ? S.op : ' ', cur, res);
    if (S.op) push_history(line);
    set_display_num(res);
    S.acc = res;
    S.op = 0;
    S.fresh = true;
}

/* Map one pad label onto calculator state (digits append unless `fresh`). */
static void press_key(const char *k) {
    if (strcmp(k, "C") == 0) {
        S.display[0] = '0'; S.display[1] = 0;
        S.acc = 0; S.op = 0; S.fresh = true;
        return;
    }
    if (strcmp(k, "BK") == 0) {
        size_t n = strlen(S.display);
        if (n > 1) S.display[n - 1] = 0;
        else { S.display[0] = '0'; S.display[1] = 0; }
        return;
    }
    if (strcmp(k, "+-") == 0) {
        if (S.display[0] == '-') memmove(S.display, S.display + 1, strlen(S.display));
        else if (strlen(S.display) + 1 < sizeof(S.display)) {
            memmove(S.display + 1, S.display, strlen(S.display) + 1);
            S.display[0] = '-';
        }
        return;
    }
    if (strcmp(k, "%") == 0) {
        set_display_num(current_value() / 100.0);
        S.fresh = true;
        return;
    }
    if (strcmp(k, "=") == 0) { apply_op(); return; }
    if (strcmp(k, "+") == 0 || strcmp(k, "-") == 0 || strcmp(k, "*") == 0 || strcmp(k, "/") == 0) {
        if (S.op) apply_op();
        else S.acc = current_value();
        S.op = k[0];
        S.fresh = true;
        return;
    }
    /* digit or dot */
    if (S.fresh) {
        snprintf(S.display, sizeof(S.display), "%s", (strcmp(k, ".") == 0) ? "0." : k);
        S.fresh = false;
        return;
    }
    if (strcmp(k, ".") == 0 && strchr(S.display, '.')) return;
    if (strlen(S.display) >= 15) return;
    if (strcmp(S.display, "0") == 0 && strcmp(k, ".") != 0) snprintf(S.display, sizeof(S.display), "%s", k);
    else strncat(S.display, k, sizeof(S.display) - strlen(S.display) - 1);
}

void calc_enter(App *app) {
    memset(&S, 0, sizeof(S));
    snprintf(S.display, sizeof(S.display), "0");
    S.fresh = true;
    load_history(app);
}

void calc_leave(App *app) {
    save_history(app); /* persist expression log on exit */
}

/* Returns true when B should pop back to the PLAY menu. */
bool calc_update(App *app, Uint32 dt) {
    (void)dt;
    /* History overlay is a modal sub-mode — early return until dismissed. */
    if (S.show_history) {
        if (input_pressed(&app->input, PP_KEY_B) || input_pressed(&app->input, PP_KEY_X))
            S.show_history = false;
        if (S.hist_count > 0) {
            if (input_repeat(&app->input, PP_KEY_UP))
                S.hist_sel = ui_clamp(S.hist_sel - 1, 0, S.hist_count - 1);
            if (input_repeat(&app->input, PP_KEY_DOWN))
                S.hist_sel = ui_clamp(S.hist_sel + 1, 0, S.hist_count - 1);
            if (input_pressed(&app->input, PP_KEY_A)) {
                /* reuse result after '=' if present */
                const char *eq = strrchr(S.history[S.hist_sel], '=');
                if (eq) {
                    snprintf(S.display, sizeof(S.display), "%s", eq + 2);
                    S.fresh = true;
                }
                S.show_history = false;
            }
        }
        return false;
    }
    if (input_pressed(&app->input, PP_KEY_B)) return true;
    if (input_pressed(&app->input, PP_KEY_X)) {
        S.show_history = true;
        S.hist_sel = S.hist_count > 0 ? S.hist_count - 1 : 0;
        return false;
    }
    /* D-pad moves pad cursor; A presses the highlighted key (Y = Clear). */
    if (input_pressed(&app->input, PP_KEY_Y)) press_key("C");
    if (input_repeat(&app->input, PP_KEY_UP)) S.pad_r = (S.pad_r + 4) % 5;
    if (input_repeat(&app->input, PP_KEY_DOWN)) S.pad_r = (S.pad_r + 1) % 5;
    if (input_repeat(&app->input, PP_KEY_LEFT)) S.pad_c = (S.pad_c + 3) % 4;
    if (input_repeat(&app->input, PP_KEY_RIGHT)) S.pad_c = (S.pad_c + 1) % 4;
    if (input_pressed(&app->input, PP_KEY_A)) press_key(PAD[S.pad_r][S.pad_c]);
    return false;
}

const char *calc_hints(void) {
    if (S.show_history) return "UP/DN:ITEM  A:USE  B/X:CLOSE";
    return "D-PAD:MOVE  A:KEY  Y:CLEAR  X:HISTORY  B:BACK";
}

void calc_draw(Gfx *g, int py) {
    gfx_panel(g, 80, py, PP_W - 160, UI_CONTENT_H);

    if (S.show_history) {
        gfx_text(g, 100, py + 16, "HISTORY", g->colors.accent, 1);
        if (S.hist_count == 0) gfx_text(g, 100, py + 56, "No history yet.", g->colors.dim, 1);
        for (int i = 0; i < S.hist_count && i < 20; i++) {
            ui_draw_list_item(g, 100, py + 46 + i * 14, PP_W - 220, S.history[i], i == S.hist_sel);
        }
        return;
    }

    gfx_fill(g, 100, py + 20, PP_W - 200, 40, g->colors.bg);
    gfx_rect(g, 100, py + 20, PP_W - 200, 40, g->colors.border);
    int dw = gfx_text_w(g, S.display, 2);
    gfx_text(g, 100 + (PP_W - 200) - dw - 12, py + 33, S.display, g->colors.accent, 2);
    if (S.op) {
        char ops[4] = { S.op, 0 };
        gfx_text(g, 110, py + 33, ops, g->colors.dim, 2);
    }

    int ox = 140, oy = py + 85, bw = 80, bh = 40;
    for (int r = 0; r < 5; r++) {
        for (int c = 0; c < 4; c++) {
            int x = ox + c * (bw + 12);
            int y = oy + r * (bh + 10);
            bool sel = (r == S.pad_r && c == S.pad_c);
            if (sel) {
                gfx_fill(g, x, y, bw, bh, g->colors.bg);
                gfx_rect(g, x, y, bw, bh, g->colors.accent);
                gfx_text_centered(g, x + bw / 2, y + 14, PAD[r][c], g->colors.accent, 1);
            } else {
                gfx_rect(g, x, y, bw, bh, g->colors.dim);
                gfx_text_centered(g, x + bw / 2, y + 14, PAD[r][c], g->colors.text, 1);
            }
        }
    }
}
