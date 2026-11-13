/*
 * screen_util.c — Utilities hub (Prayers, Hadiths, Calc, Morse).
 *
 * Same menu pattern as PLAY; games stay on the PLAY tab.
 */
#include "../core/app.h"
#include "../core/ui.h"
#include "../core/hadith_quotes.h"
#include "../core/pray_times.h"
#include "../core/date_hijri.h"
#include "../core/utf8.h"

/* Which "child page" is visible. Menu entries map to these via menu_build(). */
enum {
    UTIL_MENU = 0,
    UTIL_PRAYERS,
    UTIL_HADITHS,
    UTIL_CALC,
    UTIL_MORSE
};

enum {
    MENU_MAX = 4,        /* Prayers+Hadiths when Hijri on, plus Calc+Morse */
    PRAY_WEEK_N = 7      /* anchor day + next 6 */
};

typedef struct {
    const char *label;
    int mode; /* UTIL_* child (not UTIL_MENU) */
} UtilMenuEntry;

static const char *MORSE_AZ[26] = {
    ".-", "-...", "-.-.", "-..", ".", "..-.", "--.", "....", "..", ".---",
    "-.-", ".-..", "--", "-.", "---", ".--.", "--.-", ".-.", "...", "-",
    "..-", "...-", ".--", "-..-", "-.--", "--.."
};
static const char *MORSE_09[10] = {
    "-----", ".----", "..---", "...--", "....-",
    ".....", "-....", "--...", "---..", "----."
};

/* UTIL menu + child tool state (one mode live at a time). */
static struct {
    int mode;       /* UTIL_* which child screen is showing */
    int menu_sel;   /* highlighted row on the menu (0..menu_n-1) */
    int menu_n;     /* live entry count from menu_build() */
    UtilMenuEntry menu[MENU_MAX];

    /* --- Morse --- */
    bool morse_enc;     /* true: Latin→Morse; false: Morse→Latin */
    char morse_in[128]; /* what the user typed (via VKB) */
    char morse_out[512];/* conversion result shown on screen */
    bool morse_edit;    /* true while waiting for VKB to finish */

    /* --- Prayer week browser (Hijri-only) --- */
    DateYMD pr_anchor;  /* first day of the visible week (anchor + next 6) */
    int pr_scroll;      /* day-row offset when the week taller than the panel */
    int pr_scroll_max;  /* last frame's max scroll (for clamping input) */
    bool pr_jump;       /* Jump To date modal */
    int pr_jump_field;  /* 0=y 1=m 2=d */
    int pr_jy, pr_jm, pr_jd;

    /* --- Hadith browser --- */
    int hq_filter; /* 0 = ALL speakers; 1..N = hadith_speaker_at(filter-1) */
    int hq_idx;    /* which hadith inside the *filtered* list (not global id) */
    int hq_scroll; /* line offset when the quote body is taller than the panel */
} S;

/* Rebuild UTIL menu; Prayers + Hadiths only when Hijri features are enabled. */
static int menu_build(const App *app) {
    int n = 0;
    if (app && app->settings.hijri_enabled) {
        S.menu[n++] = (UtilMenuEntry){ "PRAYERS", UTIL_PRAYERS };
        S.menu[n++] = (UtilMenuEntry){ "HADITHS", UTIL_HADITHS };
    }
    S.menu[n++] = (UtilMenuEntry){ "CALCULATOR", UTIL_CALC };
    S.menu[n++] = (UtilMenuEntry){ "MORSE", UTIL_MORSE };
    S.menu_n = n;
    if (S.menu_sel >= S.menu_n) S.menu_sel = S.menu_n > 0 ? S.menu_n - 1 : 0;
    if (S.menu_sel < 0) S.menu_sel = 0;
    return S.menu_n;
}

/* Latin char → Morse string (e.g. 'A' → ".-"). Space becomes "/" (word gap). */
static const char *morse_for_ch(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c >= 'A' && c <= 'Z') return MORSE_AZ[c - 'A'];
    if (c >= '0' && c <= '9') return MORSE_09[c - '0'];
    if (c == ' ') return "/";
    return NULL;
}

/* Morse token → Latin char. Unknown codes become '?'. */
static char ch_for_morse(const char *code) {
    for (int i = 0; i < 26; i++)
        if (strcmp(MORSE_AZ[i], code) == 0) return (char)('A' + i);
    for (int i = 0; i < 10; i++)
        if (strcmp(MORSE_09[i], code) == 0) return (char)('0' + i);
    if (strcmp(code, "/") == 0) return ' ';
    return '?';
}

/* Recompute morse_out from morse_in using the current enc/dec direction. */
static void morse_refresh(void) {
    S.morse_out[0] = 0;
    if (S.morse_enc) {
        size_t o = 0;
        for (const char *p = S.morse_in; *p && o + 8 < sizeof(S.morse_out); p++) {
            const char *m = morse_for_ch(*p);
            if (!m) continue;
            size_t n = strlen(m);
            if (o) S.morse_out[o++] = ' ';
            memcpy(S.morse_out + o, m, n);
            o += n;
            S.morse_out[o] = 0;
        }
    } else {
        /* tokens: space-separated Morse; / = word space already a token */
        char buf[128];
        snprintf(buf, sizeof(buf), "%s", S.morse_in);
        size_t o = 0;
        char *tok = strtok(buf, " \t");
        while (tok && o + 2 < sizeof(S.morse_out)) {
            char c = ch_for_morse(tok);
            S.morse_out[o++] = c;
            S.morse_out[o] = 0;
            tok = strtok(NULL, " \t");
        }
    }
}

static void morse_start(void) {
    S.morse_enc = true;
    S.morse_in[0] = 0;
    S.morse_out[0] = 0;
    S.morse_edit = false;
}

/* How many hadiths match the current speaker filter (0 = all). */
static int hq_filtered_count(void) {
    int total = hadith_count();
    if (S.hq_filter <= 0) return total;
    int want = S.hq_filter - 1;
    int n = 0;
    for (int i = 0; i < total; i++) {
        const char *sp = NULL;
        hadith_get(i, &sp, NULL);
        if (hadith_speaker_match(want, sp)) n++;
    }
    return n;
}

/*
 * fi = index into the *filtered* list (0..count-1), not the global quote id.
 * Walks the full catalog and skips non-matching speakers until fi hits.
 */
static void hq_get_filtered(int fi, const char **speaker, const char **text) {
    int total = hadith_count();
    if (S.hq_filter <= 0) {
        hadith_get(fi, speaker, text);
        return;
    }
    int want = S.hq_filter - 1;
    int n = 0;
    for (int i = 0; i < total; i++) {
        const char *sp = NULL, *tx = NULL;
        hadith_get(i, &sp, &tx);
        if (!hadith_speaker_match(want, sp)) continue;
        if (n == fi) {
            if (speaker) *speaker = sp;
            if (text) *text = tx;
            return;
        }
        n++;
    }
    if (speaker) *speaker = "";
    if (text) *text = "";
}

static void hadiths_start(void) {
    S.hq_filter = 0;
    S.hq_idx = 0;
    S.hq_scroll = 0;
}

static void pr_shift_days(int delta) {
    long j = date_to_jdn(S.pr_anchor.y, S.pr_anchor.m, S.pr_anchor.d) + delta;
    date_from_jdn(j, &S.pr_anchor.y, &S.pr_anchor.m, &S.pr_anchor.d);
    S.pr_scroll = 0;
}

static void pr_shift_months(int delta) {
    int y = S.pr_anchor.y;
    int m = S.pr_anchor.m + delta;
    int d = S.pr_anchor.d;
    while (m < 1) { m += 12; y--; }
    while (m > 12) { m -= 12; y++; }
    if (y < 1) y = 1;
    if (y > 9999) y = 9999;
    int dim = date_days_in_month(y, m);
    if (d > dim) d = dim;
    S.pr_anchor.y = y;
    S.pr_anchor.m = m;
    S.pr_anchor.d = d;
    S.pr_scroll = 0;
}

/* ISO-8601 week (Mon–Sun): week year, 1-based week, and weeks in that year (52/53). */
static void pr_iso_week(int y, int m, int d, int *week, int *wyear, int *total) {
    int wd = date_weekday(y, m, d); /* 0=Sun .. 6=Sat */
    int iso_dow = (wd == 0) ? 7 : wd; /* Mon=1 .. Sun=7 */
    long thu = date_to_jdn(y, m, d) + (4 - iso_dow);
    int ty, tm, td;
    date_from_jdn(thu, &ty, &tm, &td);

    long jan4 = date_to_jdn(ty, 1, 4);
    int j4wd = date_weekday(ty, 1, 4);
    int j4iso = (j4wd == 0) ? 7 : j4wd;
    long week1_thu = jan4 + (4 - j4iso);
    int w = (int)((thu - week1_thu) / 7) + 1;

    /* Dec 28 is always in the last ISO week of its year. */
    long dec28 = date_to_jdn(ty, 12, 28);
    int dwd = date_weekday(ty, 12, 28);
    int diso = (dwd == 0) ? 7 : dwd;
    long last_thu = dec28 + (4 - diso);
    int tot = (int)((last_thu - week1_thu) / 7) + 1;

    if (week) *week = w;
    if (wyear) *wyear = ty;
    if (total) *total = tot;
}

static void prayers_start(void) {
    S.pr_anchor = date_today(); /* today + next 6 days */
    S.pr_scroll = 0;
    S.pr_scroll_max = 0;
    S.pr_jump = false;
    S.pr_jump_field = 0;
    S.pr_jy = S.pr_anchor.y;
    S.pr_jm = S.pr_anchor.m;
    S.pr_jd = S.pr_anchor.d;
}

/* Tab focused: seed RNG once per process, always land on the menu. */
static void enter(App *app) {
    static bool seeded;
    if (!seeded) { srand((unsigned)time(NULL)); seeded = true; }
    memset(&S, 0, sizeof(S));
    S.mode = UTIL_MENU;
    S.menu_sel = 0;
    menu_build(app);
}

/* Tab left: persist calc if open; abort Morse VKB so it doesn't stay modal. */
static void leave(App *app) {
    if (S.mode == UTIL_CALC) calc_leave(app);
    if (app->vkb.active) vkb_close(&app->vkb);
}

/* Enter a child tool. `mode` is a UTIL_* value (not a menu index). */
static void start_mode(App *app, int mode) {
    if (S.mode == UTIL_CALC) calc_leave(app); /* leaving calc mid-session → save history */
    /* Hijri-gated modes: bounce to menu if setting flipped off while elsewhere. */
    if ((mode == UTIL_PRAYERS || mode == UTIL_HADITHS) && !app->settings.hijri_enabled) {
        S.mode = UTIL_MENU;
        menu_build(app);
        return;
    }
    S.mode = mode;
    if (mode == UTIL_PRAYERS) prayers_start();
    else if (mode == UTIL_HADITHS) hadiths_start();
    else if (mode == UTIL_CALC) calc_enter(app);
    else if (mode == UTIL_MORSE) morse_start();
}

static void update_menu(App *app) {
    menu_build(app);
    int n = S.menu_n;
    if (n <= 0) return;
    if (input_repeat(&app->input, PP_KEY_UP))
        S.menu_sel = (S.menu_sel + n - 1) % n;
    if (input_repeat(&app->input, PP_KEY_DOWN))
        S.menu_sel = (S.menu_sel + 1) % n;
    if (input_pressed(&app->input, PP_KEY_A) || input_pressed(&app->input, PP_KEY_START))
        start_mode(app, S.menu[S.menu_sel].mode);
}

static void update_prayers_jump(App *app) {
    int *slot = S.pr_jump_field == 0 ? &S.pr_jy
              : (S.pr_jump_field == 1 ? &S.pr_jm : &S.pr_jd);
    int maxv = S.pr_jump_field == 0 ? 9999 : (S.pr_jump_field == 1 ? 12 : 31);
    int minv = S.pr_jump_field == 0 ? 1 : 1;
    if (input_repeat(&app->input, PP_KEY_LEFT))
        S.pr_jump_field = (S.pr_jump_field + 2) % 3;
    if (input_repeat(&app->input, PP_KEY_RIGHT))
        S.pr_jump_field = (S.pr_jump_field + 1) % 3;
    if (S.pr_jump_field == 2)
        maxv = date_days_in_month(S.pr_jy, S.pr_jm);
    if (input_repeat(&app->input, PP_KEY_UP)) {
        (*slot)++;
        if (*slot > maxv) *slot = minv;
    }
    if (input_repeat(&app->input, PP_KEY_DOWN)) {
        (*slot)--;
        if (*slot < minv) *slot = maxv;
    }
    if (S.pr_jd > date_days_in_month(S.pr_jy, S.pr_jm))
        S.pr_jd = date_days_in_month(S.pr_jy, S.pr_jm);
    if (input_pressed(&app->input, PP_KEY_A)) {
        if (date_valid_gregorian(S.pr_jy, S.pr_jm, S.pr_jd)) {
            S.pr_anchor.y = S.pr_jy;
            S.pr_anchor.m = S.pr_jm;
            S.pr_anchor.d = S.pr_jd;
            S.pr_scroll = 0;
        }
        S.pr_jump = false;
    }
    if (input_pressed(&app->input, PP_KEY_B) || input_pressed(&app->input, PP_KEY_X))
        S.pr_jump = false;
}

static void update_prayers(App *app) {
    if (!app->settings.hijri_enabled) {
        S.mode = UTIL_MENU;
        menu_build(app);
        return;
    }
    if (S.pr_jump) { update_prayers_jump(app); return; }
    if (input_pressed(&app->input, PP_KEY_B)) { S.mode = UTIL_MENU; return; }
    /* Left/Right = ±1 week; L2/R2 = ±1 month; Up/Down scroll overflow rows. */
    if (input_repeat(&app->input, PP_KEY_LEFT)) pr_shift_days(-PRAY_WEEK_N);
    if (input_repeat(&app->input, PP_KEY_RIGHT)) pr_shift_days(PRAY_WEEK_N);
    if (input_repeat(&app->input, PP_KEY_L2)) pr_shift_months(-1);
    if (input_repeat(&app->input, PP_KEY_R2)) pr_shift_months(1);
    if (input_repeat(&app->input, PP_KEY_UP))
        S.pr_scroll = ui_clamp(S.pr_scroll - 1, 0, S.pr_scroll_max);
    if (input_repeat(&app->input, PP_KEY_DOWN))
        S.pr_scroll = ui_clamp(S.pr_scroll + 1, 0, S.pr_scroll_max);
    if (input_pressed(&app->input, PP_KEY_X)) {
        S.pr_jump = true;
        S.pr_jump_field = 0;
        S.pr_jy = S.pr_anchor.y;
        S.pr_jm = S.pr_anchor.m;
        S.pr_jd = S.pr_anchor.d;
    }
    if (input_pressed(&app->input, PP_KEY_Y)) {
        S.pr_anchor = date_today();
        S.pr_scroll = 0;
        app_flash_status(app, "TODAY");
    }
}

/* calc_update returns true when the user pressed B to leave the calculator. */
static void update_calc(App *app, Uint32 dt) {
    if (calc_update(app, dt)) {
        calc_leave(app);
        S.mode = UTIL_MENU;
    }
}

static void update_hadiths(App *app) {
    if (!app->settings.hijri_enabled) {
        S.mode = UTIL_MENU;
        menu_build(app);
        return;
    }
    if (input_pressed(&app->input, PP_KEY_B)) { S.mode = UTIL_MENU; return; }

    int sp_n = hadith_speaker_count();
    int filter_n = sp_n + 1; /* ALL + speakers */
    if (input_pressed(&app->input, PP_KEY_LEFT) || input_pressed(&app->input, PP_KEY_L2)) {
        S.hq_filter = (S.hq_filter + filter_n - 1) % filter_n;
        S.hq_idx = 0;
        S.hq_scroll = 0;
    }
    if (input_pressed(&app->input, PP_KEY_RIGHT) || input_pressed(&app->input, PP_KEY_R2)) {
        S.hq_filter = (S.hq_filter + 1) % filter_n;
        S.hq_idx = 0;
        S.hq_scroll = 0;
    }

    int n = hq_filtered_count();
    if (n <= 0) return;
    if (S.hq_idx >= n) S.hq_idx = n - 1;
    if (input_pressed(&app->input, PP_KEY_A) || input_pressed(&app->input, PP_KEY_START)) {
        /* Random within the current imam filter (avoid re-picking the same when n>1). */
        int r = rand() % n;
        if (n > 1 && r == S.hq_idx) r = (r + 1 + rand() % (n - 1)) % n;
        S.hq_idx = r;
        S.hq_scroll = 0;
        app_flash_status(app, "RANDOM");
    }
    if (input_repeat(&app->input, PP_KEY_UP)) {
        S.hq_idx = (S.hq_idx + n - 1) % n;
        S.hq_scroll = 0;
    }
    if (input_repeat(&app->input, PP_KEY_DOWN)) {
        S.hq_idx = (S.hq_idx + 1) % n;
        S.hq_scroll = 0;
    }
    if (input_repeat(&app->input, PP_KEY_Y)) S.hq_scroll = (S.hq_scroll > 0) ? S.hq_scroll - 1 : 0;
    if (input_repeat(&app->input, PP_KEY_X)) S.hq_scroll++;
}

/* Encode/decode helper; A opens VKB into morse_in, then morse_refresh(). */
static void update_morse(App *app) {
    if (S.morse_edit) {
        if (!app->vkb.active) {
            S.morse_edit = false;
            if (!app->vkb.cancelled) morse_refresh();
        }
        return;
    }
    if (input_pressed(&app->input, PP_KEY_B)) { S.mode = UTIL_MENU; return; }
    if (input_pressed(&app->input, PP_KEY_Y)) {
        S.morse_enc = !S.morse_enc;
        S.morse_in[0] = 0;
        S.morse_out[0] = 0;
        return;
    }
    if (input_pressed(&app->input, PP_KEY_A) || input_pressed(&app->input, PP_KEY_START)) {
        const char *title = S.morse_enc ? "MORSE ENC" : "MORSE DEC (. - /)";
        vkb_open(&app->vkb, title, S.morse_in, sizeof(S.morse_in));
        S.morse_edit = true;
    }
}

/* Dispatch by mode — nested routes under the UTIL tab. */
static void update(App *app, Uint32 dt) {
    switch (S.mode) {
    case UTIL_MENU:    update_menu(app); break;
    case UTIL_PRAYERS: update_prayers(app); break;
    case UTIL_HADITHS: update_hadiths(app); break;
    case UTIL_CALC:    update_calc(app, dt); break;
    case UTIL_MORSE:   update_morse(app); break;
    }
}

static const char *hints_for_mode(void) {
    switch (S.mode) {
    case UTIL_PRAYERS:
        return S.pr_jump
            ? "L/R:FIELD  UP/DN:ADJUST  A:GO  B:CANCEL"
            : "L/R:WEEK  L2/R2:MONTH  UP/DN:SCROLL  X:JUMP  Y:TODAY  B:BACK";
    case UTIL_HADITHS: return "A:RANDOM  L/R:FILTER  UP/DN:HADITH  X/Y:SCROLL  B:BACK";
    case UTIL_CALC:    return calc_hints();
    case UTIL_MORSE:   return "A:EDIT  Y:ENC/DEC  B:BACK";
    default: return "UP/DN:ITEM  A:OPEN  MENU:QUIT";
    }
}

static void draw_menu(Gfx *g, App *app, int py) {
    menu_build(app);
    gfx_panel(g, 80, py, PP_W - 160, UI_CONTENT_H);
    gfx_text(g, 100, py + 16, "SELECT PROGRAM", g->colors.accent, 1);
    int row_h = (S.menu_n > 6) ? 22 : 24;
    for (int i = 0; i < S.menu_n; i++) {
        char line[40];
        snprintf(line, sizeof(line), "%d. %s", i + 1, S.menu[i].label);
        ui_draw_list_item(g, 100, py + 48 + i * row_h, PP_W - 220, line, i == S.menu_sel);
    }
}

/* Adir-safe ＜name＞ so L/R cycling reads as a filter chip (RTL mirrors brackets). */
static size_t hq_put_cp(char *buf, size_t n, size_t pos, unsigned cp) {
    if (pos + 1 >= n) return pos;
    int w = utf8_put(buf + pos, n - pos, cp);
    return (w > 0) ? pos + (size_t)w : pos;
}

static void hq_filter_chip(char *out, size_t n, const char *name) {
    size_t p = 0;
    out[0] = 0;
    p = hq_put_cp(out, n, p, 0xFF1C); /* fullwidth < — Adir, mirrors in RTL */
    p = hq_put_cp(out, n, p, ' ');
    if (name && name[0]) {
        size_t len = strlen(name);
        if (p + len + 8 < n) {
            memcpy(out + p, name, len);
            p += len;
            out[p] = 0;
        }
    }
    p = hq_put_cp(out, n, p, ' ');
    hq_put_cp(out, n, p, 0xFF1E); /* fullwidth > */
}

/* Soft-wrap by measured Adir/CRT pixel width (not Latin column count). */
static const char *hq_copy_line_px(Gfx *g, const char *s, char *out, size_t out_cap, int max_w) {
    if (!s || !out || out_cap == 0) return s;
    size_t o = 0;
    /* Soft break: out length to keep + input resume pointer (space excluded, Arabic ، kept). */
    size_t brk_o = (size_t)-1;
    const char *brk_s = NULL;
    out[0] = 0;

    while (*s) {
        if (*s == '\n') { s++; break; }
        if (*s == '\r') { s++; continue; }

        const char *before = s;
        unsigned cp = utf8_next(&s);
        size_t n = (size_t)(s - before);
        if (o + n >= out_cap) { s = before; break; }

        char trial[512];
        if (o + n + 1 > sizeof(trial)) { s = before; break; }
        memcpy(trial, out, o);
        memcpy(trial + o, before, n);
        trial[o + n] = 0;
        if (gfx_text_w(g, trial, 1) > max_w) {
            s = before;
            if (cp == ' ' || cp == '\t') {
                while (*s == ' ' || *s == '\t') s++;
                break;
            }
            if (brk_s) {
                out[brk_o] = 0;
                s = brk_s;
                while (*s == ' ' || *s == '\t') s++;
            }
            break;
        }

        memcpy(out + o, before, n);
        o += n;
        out[o] = 0;
        if (cp == ' ' || cp == '\t') {
            brk_o = o - n; /* drop the space */
            brk_s = s;
        } else if (cp == 0x060C) { /* Arabic comma — keep on this line */
            brk_o = o;
            brk_s = s;
        }
    }
    return s;
}

static void draw_hadith_body(Gfx *g, int x, int y, int w, int h, const char *text, int *scroll) {
    int ar_h = 0;
    gfx_adir_cell_px(g, NULL, &ar_h);
    int lh = ar_h + 6;
    int vis = h / lh;
    if (vis < 1) vis = 1;

    int nlines = 0;
    if (text && text[0]) {
        const char *p = text;
        char line[512];
        while (*p) {
            p = hq_copy_line_px(g, p, line, sizeof(line), w);
            nlines++;
        }
    }
    int max_scroll = nlines > vis ? nlines - vis : 0;
    int sc = scroll ? ui_clamp(*scroll, 0, max_scroll) : 0;
    if (scroll) *scroll = sc;

    gfx_clip_set(g, x, y, w, h);
    if (!text || !text[0]) {
        gfx_clip_clear(g);
        return;
    }

    int dy = y - sc * lh;
    const char *p = text;
    for (int i = 0; i < nlines; i++) {
        char line[512];
        p = hq_copy_line_px(g, p, line, sizeof(line), w);
        if (dy + lh > y && dy < y + h)
            gfx_text_line(g, x, dy, w, line, g->colors.accent, 1);
        dy += lh;
    }
    gfx_clip_clear(g);
}

/* Compact prayer schedule: week title + header + 7×(date, times). English values. */
static void draw_prayers(App *app, int py) {
    Gfx *g = &app->gfx;
    const int pad = 10;
    const int panel_x = 16;
    const int panel_w = PP_W - 32;
    gfx_panel(g, panel_x, py, panel_w, UI_CONTENT_H);

    int ar = app->settings.hijri_arabic;
    int saved_scale = g->font_scale, saved_en = g->en_px, saved_ar = g->ar_px;

    int body_en = saved_en > 10 ? saved_en - 2 : saved_en;
    if (body_en < 8) body_en = 8;
    int hdr_en = body_en > 8 ? body_en - 2 : body_en;
    if (hdr_en < 6) hdr_en = 6;
    int hdr_ar = saved_ar > 16 ? saved_ar - 6 : saved_ar;
    if (hdr_ar < 12) hdr_ar = 12;

    const int cols = 5;
    const char *hdrs[5] = {
        pray_label_fajr(ar), pray_label_sunrise(ar), pray_label_dhuhr(ar),
        pray_label_maghrib(ar), pray_label_midnight(ar)
    };
    int table_x = panel_x + pad;
    int table_w = panel_w - pad * 2;
    int col_w = table_w / cols;
    int y = py + 6;

    /* Top-center: ISO week of the anchor day. */
    int week = 1, wyear = S.pr_anchor.y, wtotal = 52;
    pr_iso_week(S.pr_anchor.y, S.pr_anchor.m, S.pr_anchor.d, &week, &wyear, &wtotal);
    char wtitle[40];
    snprintf(wtitle, sizeof(wtitle), "Week %d/%d - %d AD", week, wtotal, wyear);
    gfx_set_fonts(g, 4, body_en, saved_ar);
    int title_lh = gfx_line_h(g);
    gfx_text_centered(g, PP_W / 2, y, wtitle, g->colors.accent, 1);
    y += title_lh + 6;

    gfx_set_fonts(g, 4, hdr_en, hdr_ar);
    int hdr_lh = gfx_line_h(g);
    for (int i = 0; i < cols; i++) {
        int vis = ar ? (cols - 1 - i) : i;
        int cell_x = table_x + vis * col_w;
        int tw = gfx_text_w(g, hdrs[i], 1);
        if (tw <= col_w - 2)
            gfx_text_centered(g, cell_x + col_w / 2, y, hdrs[i], g->colors.dim, 1);
        else
            gfx_text_clipped(g, cell_x + 1, y, col_w - 2, hdrs[i], g->colors.dim, 1);
    }
    y += hdr_lh + 4;
    gfx_hline(g, table_x, y, table_w, g->colors.border);
    y += 4;

    gfx_set_fonts(g, 4, body_en, saved_ar);
    int body_lh = gfx_line_h(g);
    int row_h = body_lh * 2 + 6;
    int list_top = y;
    int list_h = (py + UI_CONTENT_H) - list_top - 6;
    if (list_h < row_h) list_h = row_h;
    int vis_rows = list_h / row_h;
    if (vis_rows < 1) vis_rows = 1;
    S.pr_scroll_max = PRAY_WEEK_N > vis_rows ? PRAY_WEEK_N - vis_rows : 0;
    S.pr_scroll = ui_clamp(S.pr_scroll, 0, S.pr_scroll_max);

    DateYMD today = date_today();
    gfx_clip_set(g, table_x - 2, list_top, table_w + 4, list_h);

    for (int di = 0; di < PRAY_WEEK_N; di++) {
        int row_y = list_top + (di - S.pr_scroll) * row_h;
        if (row_y + row_h <= list_top || row_y >= list_top + list_h) continue;

        long j = date_to_jdn(S.pr_anchor.y, S.pr_anchor.m, S.pr_anchor.d) + di;
        int gy, gm, gd;
        date_from_jdn(j, &gy, &gm, &gd);
        int wd = date_weekday(gy, gm, gd);
        bool is_today = (gy == today.y && gm == today.m && gd == today.d);

        if (is_today) {
            gfx_fill(g, table_x - 2, row_y - 1, table_w + 4, row_h - 1, g->colors.bg);
            gfx_rect(g, table_x - 2, row_y - 1, table_w + 4, row_h - 1, g->colors.border);
        }

        /* Line 1: weekday + Gregorian date (always English). */
        char dline[48];
        snprintf(dline, sizeof(dline), "%s  %s %d, %d",
                 date_weekday_name(wd), date_month_name(gm), gd, gy);
        gfx_text(g, table_x + 2, row_y, dline,
                 is_today ? g->colors.accent : g->colors.text, 1);

        /* Line 2: five prayer times (English digits). */
        PrayTimes pt;
        double tz = pray_effective_tz(&app->settings, gy, gm, gd);
        bool ok = pray_times_compute(&pt, gy, gm, gd,
                                     app->settings.latitude, app->settings.longitude, tz);
        int mins[5] = { 0, 0, 0, 0, 0 };
        if (ok) {
            mins[0] = pt.fajr; mins[1] = pt.sunrise; mins[2] = pt.dhuhr;
            mins[3] = pt.maghrib; mins[4] = pt.midnight;
        }
        int ty = row_y + body_lh + 2;
        for (int i = 0; i < cols; i++) {
            int vis = ar ? (cols - 1 - i) : i;
            int cell_x = table_x + vis * col_w;
            char hm[16];
            if (ok) pray_format_hm(hm, sizeof(hm), mins[i], 0);
            else snprintf(hm, sizeof(hm), "--:--");
            int tw = gfx_text_w(g, hm, 1);
            if (tw <= col_w - 2)
                gfx_text_centered(g, cell_x + col_w / 2, ty, hm, g->colors.text, 1);
            else
                gfx_text_clipped(g, cell_x + 1, ty, col_w - 2, hm, g->colors.text, 1);
        }
    }
    gfx_clip_clear(g);
    gfx_set_fonts(g, saved_scale, saved_en, saved_ar);

    if (S.pr_jump) {
        gfx_fill(g, 120, 160, 400, 120, g->colors.panel);
        gfx_rect(g, 120, 160, 400, 120, g->colors.accent);
        gfx_text_centered(g, PP_W / 2, 175, "JUMP TO DATE", g->colors.accent, 1);
        char yb[16], mb[16], db[16];
        snprintf(yb, sizeof(yb), "%04d", S.pr_jy);
        snprintf(mb, sizeof(mb), "%02d", S.pr_jm);
        snprintf(db, sizeof(db), "%02d", S.pr_jd);
        gfx_text(g, 180, 210, yb, S.pr_jump_field == 0 ? g->colors.accent : g->colors.text, 2);
        gfx_text(g, 280, 210, mb, S.pr_jump_field == 1 ? g->colors.accent : g->colors.text, 2);
        gfx_text(g, 360, 210, db, S.pr_jump_field == 2 ? g->colors.accent : g->colors.text, 2);
        gfx_text_centered(g, PP_W / 2, 250, "A:GO  B:CANCEL", g->colors.dim, 1);
    }
}

static void draw_hadiths(Gfx *g, int py) {
    const int pad = 16;
    const int panel_x = 24;
    const int panel_w = PP_W - 48;
    gfx_panel(g, panel_x, py, panel_w, UI_CONTENT_H);

    int n = hq_filtered_count();
    if (n <= 0) {
        gfx_text(g, panel_x + pad, py + 20, "No hadiths.", g->colors.dim, 1);
        return;
    }
    if (S.hq_idx >= n) S.hq_idx = n - 1;

    const char *sp = NULL, *tx = NULL;
    hq_get_filtered(S.hq_idx, &sp, &tx);

    int hy = py + 12;
    /* Left: hadith index. Right: Adir ＜الكل|إمام＞ filter chip. */
    char pos[24];
    snprintf(pos, sizeof(pos), "%d / %d", S.hq_idx + 1, n);
    gfx_text(g, panel_x + pad, hy, pos, g->colors.dim, 1);
    int left_w = gfx_text_w(g, pos, 1) + 12;

    const char *chip_name = (S.hq_filter <= 0) ? "الكل" : hadith_speaker_at(S.hq_filter - 1);
    char chip[320];
    hq_filter_chip(chip, sizeof(chip), chip_name);
    int box_x = panel_x + pad + left_w;
    int box_w = panel_w - pad * 2 - left_w;
    if (box_w < 48) box_w = 48;
    gfx_text_line(g, box_x, hy, box_w, chip, g->colors.accent, 1);

    /* Under الكل, show which imam said this hadith (right-aligned Adir). */
    int ar_h = 0;
    gfx_adir_cell_px(g, NULL, &ar_h);
    int by = hy + ar_h + 8;
    if (S.hq_filter <= 0) {
        gfx_text_line(g, panel_x + pad, by, panel_w - pad * 2,
                      sp && sp[0] ? sp : "", g->colors.accent, 1);
        by += ar_h + 10;
    }

    /* Quote body — full container width; wrap only when Adir pixels overflow. */
    int bh = UI_CONTENT_H - (by - py) - 12;
    if (bh < ar_h + 16) bh = ar_h + 16;
    int bx = panel_x + pad;
    int bw = panel_w - pad * 2;
    gfx_fill(g, bx, by, bw, bh, g->colors.bg);
    gfx_rect(g, bx, by, bw, bh, g->colors.border);
    draw_hadith_body(g, bx + 6, by + 8, bw - 12, bh - 16,
                     tx && tx[0] ? tx : "", &S.hq_scroll);
}

static void draw_morse(Gfx *g, int py) {
    gfx_panel(g, 40, py, PP_W - 80, UI_CONTENT_H);
    gfx_text(g, 56, py + 12, S.morse_enc ? "MODE: ENCODE (text → morse)" : "MODE: DECODE (morse → text)",
             g->colors.accent, 1);
    gfx_text(g, 56, py + 40, "INPUT", g->colors.dim, 1);
    gfx_fill(g, 56, py + 58, PP_W - 120, 60, g->colors.bg);
    gfx_rect(g, 56, py + 58, PP_W - 120, 60, g->colors.border);
    gfx_text_clipped(g, 64, py + 70, PP_W - 140,
                     S.morse_in[0] ? S.morse_in : (S.morse_enc ? "(A to type text)" : "(A to type . - /)"),
                     S.morse_in[0] ? g->colors.text : g->colors.dim, 1);

    gfx_text(g, 56, py + 140, "OUTPUT", g->colors.dim, 1);
    gfx_fill(g, 56, py + 158, PP_W - 120, 120, g->colors.bg);
    gfx_rect(g, 56, py + 158, PP_W - 120, 120, g->colors.border);
    if (S.morse_out[0])
        ui_draw_text_body(g, 64, py + 166, PP_W - 140, 100, S.morse_out, -1, NULL);
    else
        gfx_text(g, 64, py + 178, "(empty)", g->colors.dim, 1);
}

static void draw(App *app) {
    Gfx *g = &app->gfx;
    /* If Hijri was turned off while inside a gated child, bounce to menu. */
    if ((S.mode == UTIL_PRAYERS || S.mode == UTIL_HADITHS) && !app->settings.hijri_enabled)
        S.mode = UTIL_MENU;

    const char *sub = "UTIL";
    if (S.mode == UTIL_PRAYERS) sub = "UTIL // PRAYERS";
    else if (S.mode == UTIL_HADITHS) sub = "UTIL // HADITHS";
    else if (S.mode == UTIL_CALC) sub = "UTIL // CALC";
    else if (S.mode == UTIL_MORSE) sub = "UTIL // MORSE";

    char title[48];
    snprintf(title, sizeof(title), "POCKETPIP // %s", sub);
    ui_draw_chrome(g, title, app->tab, app->status_clock, hints_for_mode());

    int py = UI_CONTENT_Y;
    switch (S.mode) {
    case UTIL_MENU:    draw_menu(g, app, py); break;
    case UTIL_PRAYERS: draw_prayers(app, py); break;
    case UTIL_HADITHS: draw_hadiths(g, py); break;
    case UTIL_CALC:    calc_draw(g, py); break;
    case UTIL_MORSE:   draw_morse(g, py); break;
    }
}

void screen_util_register(ScreenFns *s) {
    s->enter = enter;
    s->leave = leave;
    s->update = update;
    s->draw = draw;
} /* ScreenFns vtable */
