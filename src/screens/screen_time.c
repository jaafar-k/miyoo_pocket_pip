/*
 * screen_time.c — Clock / stopwatch / countdown / alarms tab.
 *
 * Like a React page with sub-routes: enter() resets local UI state,
 * update() handles input per mode, draw() paints chrome + active panel.
 * Heavy timer state lives in app->timekeep (shared across tabs); this
 * file mostly owns mode selection + alarm list cursor.
 */
#include "../core/app.h"
#include "../core/ui.h"
#include "../core/hijri_events.h"
#include "../core/hadith_quotes.h"
#include "../core/pray_times.h"
#include "../core/arabic.h"
#include "../core/utf8.h"

/* Sub-modes — think useState<'clock'|'stopwatch'|...> */
typedef enum { TM_CLOCK = 0, TM_STOPWATCH, TM_COUNTDOWN, TM_ALARM } TimeMode;

/* File-local UI state (not persisted — timers themselves are in Timekeep). */
static struct {
    TimeMode mode;
    int al_sel;   /* selected alarm row */
    int al_edit;  /* 0=hour 1=min */
} S;

static const struct { int h, m, s; const char *label; } CD_PRESETS[] = {
    { 0, 10, 0, "10 MIN" },
    { 0, 30, 0, "30 MIN" },
    { 1,  0, 0, "1 HOUR" },
};
static const int CD_PRESET_COUNT = 3;

/* Persist stopwatch/countdown/alarms to disk (like writing localStorage). */
static void tk_save(App *app) {
    timekeep_save(&app->timekeep, &app->storage);
}

/* Daily wird — index matches date_weekday (0=Sun .. 6=Sat).
 * Arabic-Indic digits + Arabic comma so the whole line draws with Adir. */
static const char *DAY_WIRDS[] = {
    "سورة المُلك ، ١٠٠ يا ذا الجلال والإكرام ، ٤٨٩ يا فتاح",
    "سورة الفتح ، ١٠٠ يا قاضي الحاجات ، ١٤٩ يا لطيف",
    "سورة يس ، ١٠٠ يا أرحم الراحمين ، ٣٠٩ يا قابض",
    "سورة الواقعة ، ١٠٠ يا حي يا قيوم ، ٥٤١ يا متعالي",
    "سورة الرحمن ، ١٠٠ لا إله إلا الله الحق المبين ، ٣٠٨ يا رازق",
    "سورة الجن ، ١٠٠ اللهم صل على محمد وآل محمد ، ٢٥٦ يا نور",
    "سورة السجدة ، ١٠٠ يا رب العالمين ، ١٠٦٠ يا غنيّ",
};

/* Draw Adir line; if wider than box, scroll horizontally (marquee). */
static void draw_wird_line(Gfx *g, App *app, int x, int y, int w, const char *s, Uint32 color) {
    if (!s || w <= 0) return;
    unsigned cps[512];
    int n = arabic_prepare_draw(s, cps, 512);
    if (n <= 0) return;

    int tw = gfx_text_w(g, s, 1);
    int ar_h = 0;
    gfx_adir_cell_px(g, NULL, &ar_h); /* Adir cell — not Latin gfx_line_h */
    gfx_clip_set(g, x, y - 2, w, ar_h + 6);

    int dx;
    if (tw <= w) {
        dx = x + (w - tw) / 2; /* center when it fits */
        for (int i = 0; i < n; i++)
            dx += gfx_codepoint(g, dx, y, cps[i], color, 1);
    } else {
        int gap = w / 3;
        if (gap < 48) gap = 48;
        int cycle = tw + gap;
        int scroll = (int)((app->ticks / 35) % (Uint32)cycle); /* ~28 px/s */
        /* scroll=0: start of Arabic on the right; then text drifts left→right through view */
        dx = x + w - tw + scroll;
        for (int pass = 0; pass < 2; pass++) {
            int px = dx + pass * cycle;
            for (int i = 0; i < n; i++)
                px += gfx_codepoint(g, px, y, cps[i], color, 1);
        }
    }
    gfx_clip_clear(g);
}

/* Advance width for a prepared codepoint run (scale 1; draw off-screen). */
static int cps_width(Gfx *g, const unsigned *cps, int n) {
    int tw = 0;
    for (int i = 0; i < n; i++)
        tw += gfx_codepoint(g, -10000, -10000, cps[i], 0, 1);
    return tw;
}

/* ASCII punct/digits → Unicode forms gfx routes through Adir (same as Hijri UI). */
static unsigned hq_adir_cp(unsigned cp) {
    if (cp >= '0' && cp <= '9') return 0x0660u + (cp - '0');
    switch (cp) {
    case '(': return 0xFF08;
    case ')': return 0xFF09;
    case ':': return 0xFF1A;
    case '+': return 0xFF0B;
    case '-': return 0x2212;
    case '/': return 0xFF0F;
    case '[': return 0xFF3B;
    case ']': return 0xFF3D;
    case '*': return 0xFF0A;
    case '<': return 0xFF1C;
    case '>': return 0xFF1E;
    case '?': return 0x061F;
    case ',': return 0x060C;
    case ';': return 0x061B;
    default:  return cp;
    }
}

static size_t hq_cat_adir(char *buf, size_t n, size_t pos, const char *s) {
    if (!s || pos >= n) return pos;
    while (*s && pos + 1 < n) {
        unsigned cp = utf8_next(&s);
        if (!cp) break;
        if (cp == '.') continue; /* no Adir period bake — omit vs CRT Latin */
        char tmp[8];
        int w = utf8_put(tmp, sizeof(tmp), hq_adir_cp(cp));
        if (w <= 0 || pos + (size_t)w >= n) break;
        memcpy(buf + pos, tmp, (size_t)w);
        pos += (size_t)w;
        buf[pos] = 0;
    }
    return pos;
}

/* Speaker (dim) + quote (accent). 1 row when it fits / marquees; 2 only if wrap needs it. */
static int draw_hadith_quote(Gfx *g, App *app, int x, int y, int w,
                             const char *speaker, const char *text) {
    int ar_h = 0;
    gfx_adir_cell_px(g, NULL, &ar_h);
    int row_h = ar_h + 4;
    if (!speaker || !text || w <= 0) return row_h;

    /* Build Adir-safe UTF-8 (parens/colon/etc.) so CRT Latin never mixes in. */
    char line[768], sp_sep[256];
    size_t lp = 0, sp = 0;
    line[0] = sp_sep[0] = 0;
    lp = hq_cat_adir(line, sizeof(line), lp, speaker);
    lp = hq_cat_adir(line, sizeof(line), lp, " : ");
    lp = hq_cat_adir(line, sizeof(line), lp, text);
    (void)lp;
    sp = hq_cat_adir(sp_sep, sizeof(sp_sep), sp, speaker);
    sp = hq_cat_adir(sp_sep, sizeof(sp_sep), sp, " : ");
    (void)sp;

    unsigned cps[512], sp_cps[256];
    int n = arabic_prepare_draw(line, cps, 512);
    int n_sp = arabic_prepare_draw(sp_sep, sp_cps, 256);
    if (n <= 0) return row_h;
    if (n_sp > n) n_sp = n; /* speaker is the visual right / array tail after RTL reverse */

    int tw = cps_width(g, cps, n);
    Uint32 col_sp = g->colors.dim;
    Uint32 col_tx = g->colors.accent;
    int rows = (tw > w && tw <= w * 2) ? 2 : 1;
    int band_h = row_h * rows;

    gfx_clip_set(g, x, y - 2, w, band_h + 4);

    /* Color: after RTL prepare, speaker+sep sits at the end of cps[]. */
    #define HQ_COL(i) (((i) >= (n - n_sp)) ? col_sp : col_tx)

    if (tw <= w) {
        int dx = x + (w - tw) / 2;
        for (int i = 0; i < n; i++)
            dx += gfx_codepoint(g, dx, y, cps[i], HQ_COL(i), 1);
    } else if (rows == 2) {
        /* Wrap into two rows at a glyph boundary */
        int split = 0, acc = 0;
        while (split < n) {
            int adv = gfx_codepoint(g, -10000, -10000, cps[split], 0, 1);
            if (acc + adv > w && split > 0) break;
            acc += adv;
            split++;
        }
        int w1 = cps_width(g, cps, split);
        int w2 = cps_width(g, cps + split, n - split);
        int dx = x + (w - w1) / 2;
        for (int i = 0; i < split; i++)
            dx += gfx_codepoint(g, dx, y, cps[i], HQ_COL(i), 1);
        dx = x + (w - w2) / 2;
        for (int i = split; i < n; i++)
            dx += gfx_codepoint(g, dx, y + row_h, cps[i], HQ_COL(i), 1);
    } else {
        /* Too wide for 2 static rows — single-line marquee */
        int gap = w / 3;
        if (gap < 48) gap = 48;
        int cycle = tw + gap;
        int scroll = (int)((app->ticks / 35) % (Uint32)cycle);
        int dx0 = x + w - tw + scroll;
        for (int pass = 0; pass < 2; pass++) {
            int px = dx0 + pass * cycle;
            for (int i = 0; i < n; i++)
                px += gfx_codepoint(g, px, y, cps[i], HQ_COL(i), 1);
        }
    }
    #undef HQ_COL
    gfx_clip_clear(g);
    return band_h;
}

static void format_ms(Uint32 ms, char *buf, size_t n) {
    Uint32 total = ms / 10; /* centiseconds */
    Uint32 cs = total % 100;
    total /= 100;
    Uint32 s = total % 60;
    total /= 60;
    Uint32 m = total % 60;
    Uint32 h = total / 60;
    if (h > 0) snprintf(buf, n, "%02u:%02u:%02u.%02u", h, m, s, cs);
    else snprintf(buf, n, "%02u:%02u.%02u", m, s, cs);
}

static void format_alarm_time(int hour, int min, char *buf, size_t n) {
    int h12 = hour % 12;
    if (h12 == 0) h12 = 12;
    snprintf(buf, n, "%02d:%02d %s", h12, min, hour < 12 ? "AM" : "PM");
}

/* Called when user switches TO this tab — reset cursors, keep Timekeep. */
static void enter(App *app) {
    (void)app;
    memset(&S, 0, sizeof(S));
}

/* Leaving the tab — flush any pending timekeep changes. */
static void leave(App *app) {
    tk_save(app);
}

static void update_clock(App *app) { (void)app; } /* clock is read-only display */

static void update_stopwatch(App *app) {
    Timekeep *tk = &app->timekeep;
    if (input_pressed(&app->input, PP_KEY_A)) {
        timekeep_sw_start_stop(tk, app->ticks);
        tk_save(app);
    }
    if (input_pressed(&app->input, PP_KEY_B)) {
        timekeep_sw_reset(tk);
        tk_save(app);
    }
    if (input_pressed(&app->input, PP_KEY_X) && tk->sw_running) {
        timekeep_sw_lap(tk, app->ticks);
        tk_save(app);
    }
}

/* Two phases: idle (edit H:M:S / presets) vs running (pause/reset). */
static void update_countdown(App *app) {
    Timekeep *tk = &app->timekeep;
    if (!tk->cd_running) {
        if (input_pressed(&app->input, PP_KEY_L2)) {
            timekeep_cd_apply_preset(tk, (tk->cd_preset + CD_PRESET_COUNT - 1) % CD_PRESET_COUNT);
            tk_save(app);
        }
        if (input_pressed(&app->input, PP_KEY_R2)) {
            timekeep_cd_apply_preset(tk, (tk->cd_preset + 1) % CD_PRESET_COUNT);
            tk_save(app);
        }
        if (input_repeat(&app->input, PP_KEY_LEFT)) tk->cd_edit = (tk->cd_edit + 2) % 3;
        if (input_repeat(&app->input, PP_KEY_RIGHT)) tk->cd_edit = (tk->cd_edit + 1) % 3;
        int *slot = tk->cd_edit == 0 ? &tk->cd_h : (tk->cd_edit == 1 ? &tk->cd_m : &tk->cd_s);
        int maxv = tk->cd_edit == 0 ? 99 : 59;
        if (input_repeat(&app->input, PP_KEY_UP)) {
            *slot = (*slot + 1) % (maxv + 1);
            timekeep_cd_mark_custom(tk);
            tk_save(app);
        }
        if (input_repeat(&app->input, PP_KEY_DOWN)) {
            *slot = (*slot + maxv) % (maxv + 1);
            timekeep_cd_mark_custom(tk);
            tk_save(app);
        }
        if (input_pressed(&app->input, PP_KEY_A)) {
            timekeep_cd_start(tk, app->ticks);
            tk_save(app);
        }
        if (input_pressed(&app->input, PP_KEY_X)) {
            timekeep_cd_apply_preset(tk, tk->cd_preset < CD_PRESET_COUNT ? tk->cd_preset : 0);
            tk_save(app);
        }
    } else {
        if (input_pressed(&app->input, PP_KEY_A)) {
            timekeep_cd_pause(tk, app->ticks);
            tk_save(app);
        }
        if (input_pressed(&app->input, PP_KEY_B)) {
            timekeep_cd_reset(tk);
            tk_save(app);
        }
    }
}

static void update_alarm(App *app) {
    Timekeep *tk = &app->timekeep;
    if (tk->alarm_count > 0) {
        if (input_repeat(&app->input, PP_KEY_UP))
            S.al_sel = (S.al_sel + tk->alarm_count - 1) % tk->alarm_count;
        if (input_repeat(&app->input, PP_KEY_DOWN))
            S.al_sel = (S.al_sel + 1) % tk->alarm_count;
        if (input_repeat(&app->input, PP_KEY_LEFT)) S.al_edit = 0;
        if (input_repeat(&app->input, PP_KEY_RIGHT)) S.al_edit = 1;
    }

    if (input_pressed(&app->input, PP_KEY_X)) {
        /* Default new alarm: next whole hour */
        time_t t = time(NULL);
        struct tm *tm = localtime(&t);
        int h = tm ? (tm->tm_hour + 1) % 24 : 7;
        int idx = timekeep_alarm_add(tk, h, 0);
        if (idx >= 0) {
            S.al_sel = idx;
            S.al_edit = 0;
            tk_save(app);
        }
    }

    if (tk->alarm_count <= 0) return;
    if (S.al_sel >= tk->alarm_count) S.al_sel = tk->alarm_count - 1;
    TkAlarm *a = &tk->alarms[S.al_sel];

    if (input_repeat(&app->input, PP_KEY_L2) || input_repeat(&app->input, PP_KEY_R2)) {
        int dir = input_repeat(&app->input, PP_KEY_R2) ? 1 : -1;
        if (S.al_edit == 0) a->hour = (a->hour + dir + 24) % 24;
        else a->min = (a->min + dir + 60) % 60;
        a->last_fired_ymd = 0; /* allow re-fire after edit */
        tk_save(app);
    }

    if (input_pressed(&app->input, PP_KEY_A)) {
        timekeep_alarm_toggle(tk, S.al_sel);
        tk_save(app);
    }
    if (input_pressed(&app->input, PP_KEY_SELECT) || input_pressed(&app->input, PP_KEY_B)) {
        timekeep_alarm_delete(tk, S.al_sel);
        if (S.al_sel >= tk->alarm_count && tk->alarm_count > 0)
            S.al_sel = tk->alarm_count - 1;
        tk_save(app);
    }
}

/* Frame tick: Y cycles sub-mode, then dispatch like a switch on route. */
static void update(App *app, Uint32 dt) {
    (void)dt;
    if (input_pressed(&app->input, PP_KEY_Y)) {
        S.mode = (TimeMode)((S.mode + 1) % 4);
    }
    if (S.mode == TM_CLOCK) update_clock(app);
    else if (S.mode == TM_STOPWATCH) update_stopwatch(app);
    else if (S.mode == TM_COUNTDOWN) update_countdown(app);
    else update_alarm(app);
}

static void draw_clock(App *app) {
    Gfx *g = &app->gfx;
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    char big[32], gline[64], hline[128];
    date_format_time12(tm->tm_hour, tm->tm_min, tm->tm_sec, big, sizeof(big));
    DateYMD d = { tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday };
    int wd = date_weekday(d.y, d.m, d.d);
    snprintf(gline, sizeof(gline), "%s  %s %02d %04d",
             date_weekday_name(wd), date_month_name(d.m), d.d, d.y);

    int nev = 0;
    const HijriEvent *evs[4];
    int ar = app->settings.hijri_arabic;
    int hy = 0, hm = 0, hd = 0;
    hline[0] = 0;
    if (app->settings.hijri_enabled) {
        settings_gregorian_to_hijri(&app->settings, d.y, d.m, d.d, &hy, &hm, &hd);
        char hdate[96];
        date_format_hijri(hdate, sizeof(hdate), hy, hm, hd, ar); /* no offset tag */
        if (ar)
            snprintf(hline, sizeof(hline), "%s %s", date_weekday_name_lang(wd, 1), hdate);
        else
            snprintf(hline, sizeof(hline), "%s", hdate);
        nev = hijri_events_for_day(hm, hd, evs, 4);
    }

    int panel_y = UI_CONTENT_Y + 12;
    /* Snap to baked Adir cell below body size (1:1, no stretch). */
    int ar_sm = gfx_adir_px_below(g->ar_px);
    int wird_off = hline[0] ? 138 : 112;
    int panel_h = wird_off + ar_sm + 10; /* box ends a few px under wird */
    gfx_panel(g, 40, panel_y, PP_W - 80, panel_h);
    // gfx_text_centered(g, PP_W / 2, panel_y + 24, "ROBCO TIMEKEEPING", g->colors.dim, 1);
    gfx_text_centered(g, PP_W / 2, panel_y + 24, big, g->colors.accent, 3);
    gfx_text_centered(g, PP_W / 2, panel_y + 84, gline, g->colors.text, 1);
    if (hline[0]) gfx_text_centered(g, PP_W / 2, panel_y + 106, hline, g->colors.text, 1);

    /* Weekday wird inside the box, just under Hijri (or Gregorian) */
    if (wd >= 0 && wd < 7) {
        int saved = g->font_scale, sen = g->en_px, sar = g->ar_px;
        gfx_set_fonts(g, 4, sen, ar_sm);
        draw_wird_line(g, app, 52, panel_y + wird_off, PP_W - 104, DAY_WIRDS[wd], g->colors.accent);
        gfx_set_fonts(g, saved, sen, sar);
    }

    int y = panel_y + panel_h + 12;
    /* Daily hadith below the clock box (Hijri mode only, any language). */
    if (app->settings.hijri_enabled) {
        const char *spk = NULL, *qtx = NULL;
        hadith_quote_for_day(d.y, d.m, d.d, &spk, &qtx);
        int saved = g->font_scale, sen = g->en_px, sar = g->ar_px;
        gfx_set_fonts(g, 4, sen, ar_sm);
        int qh = draw_hadith_quote(g, app, 48, y, PP_W - 96, spk, qtx);
        gfx_set_fonts(g, saved, sen, sar);
        y += qh + 10;
    }
    /* Prayer times below the quote (or clock box) */
    PrayTimes pt;
    double tz = pray_tz_offset_hours(d.y, d.m, d.d);
    if (pray_times_compute(&pt, d.y, d.m, d.d,
                           app->settings.latitude, app->settings.longitude, tz)) {
        int ph = pray_draw_block(g, 48, y, PP_W - 96, &pt, ar);
        y += ph + 22;
    }

    if (nev > 0) {
        int lh = gfx_line_h(g);
        for (int i = 0; i < nev && i < 3; i++) {
            char eline[160];
            hijri_format_event_line(eline, sizeof(eline), evs[i], ar);
            gfx_text_centered(g, PP_W / 2, y + i * (lh + 2), eline, g->colors.accent, 1);
        }
    } else if (app->settings.hijri_enabled) {
        gfx_text_centered(g, PP_W / 2, y, hijri_events_none_label(ar), g->colors.dim, 1);
    }
}

static void draw_stopwatch(App *app) {
    Gfx *g = &app->gfx;
    Timekeep *tk = &app->timekeep;
    char buf[32];
    format_ms(timekeep_sw_ms(tk, app->ticks), buf, sizeof(buf));
    int panel_y = UI_CONTENT_Y + 20;
    gfx_panel(g, 40, panel_y, PP_W - 80, 320);
    gfx_text_centered(g, PP_W / 2, panel_y + 20, "STOPWATCH", g->colors.dim, 1);
    gfx_text_centered(g, PP_W / 2, panel_y + 60, buf, g->colors.accent, 3);
    gfx_text_centered(g, PP_W / 2, panel_y + 110,
                      tk->sw_running ? "[ RUNNING ]" : "[ STOPPED ]", g->colors.text, 1);
    int y = panel_y + 140;
    for (int i = 0; i < tk->lap_count && i < 10; i++) {
        char line[48];
        char tbuf[24];
        format_ms(tk->laps[tk->lap_count - 1 - i], tbuf, sizeof(tbuf));
        snprintf(line, sizeof(line), "LAP %02d  %s", tk->lap_count - i, tbuf);
        gfx_text(g, 80, y, line, g->colors.text, 1);
        y += 14;
    }
    gfx_text_centered(g, PP_W / 2, panel_y + 290,
                      "RUNS ON ANY TAB  A:START/STOP  X:LAP  B:RESET", g->colors.dim, 1);
}

static void draw_countdown(App *app) {
    Gfx *g = &app->gfx;
    Timekeep *tk = &app->timekeep;
    int panel_y = UI_CONTENT_Y + 20;
    gfx_panel(g, 40, panel_y, PP_W - 80, 300);
    gfx_text_centered(g, PP_W / 2, panel_y + 20, "COUNTDOWN", g->colors.dim, 1);
    if (!tk->cd_running && tk->alert != TK_ALERT_COUNTDOWN) {
        char h[8], m[8], s[8];
        snprintf(h, sizeof(h), "%02d", tk->cd_h);
        snprintf(m, sizeof(m), "%02d", tk->cd_m);
        snprintf(s, sizeof(s), "%02d", tk->cd_s);
        int cx = PP_W / 2;
        const char *segs[5] = { h, ":", m, ":", s };
        Uint32 cols[5] = {
            tk->cd_edit == 0 ? g->colors.accent : g->colors.text,
            g->colors.dim,
            tk->cd_edit == 1 ? g->colors.accent : g->colors.text,
            g->colors.dim,
            tk->cd_edit == 2 ? g->colors.accent : g->colors.text
        };
        int tw = 0, ww[5];
        for (int i = 0; i < 5; i++) {
            ww[i] = gfx_text_w(g, segs[i], 3);
            tw += ww[i];
        }
        int x = cx - tw / 2;
        for (int i = 0; i < 5; i++) {
            gfx_text(g, x, panel_y + 70, segs[i], cols[i], 3);
            x += ww[i];
        }

        int px = 80;
        int chip_y = panel_y + 140;
        for (int i = 0; i < CD_PRESET_COUNT; i++) {
            bool on = (tk->cd_preset == i);
            int w = 140;
            if (on) {
                gfx_fill(g, px, chip_y, w, 22, g->colors.bg);
                gfx_rect(g, px, chip_y, w, 22, g->colors.accent);
                gfx_text_centered(g, px + w / 2, chip_y + 6, CD_PRESETS[i].label, g->colors.accent, 1);
            } else {
                gfx_rect(g, px, chip_y, w, 22, g->colors.dim);
                gfx_text_centered(g, px + w / 2, chip_y + 6, CD_PRESETS[i].label, g->colors.text, 1);
            }
            px += w + 16;
        }
        const char *hint = tk->cd_preset < CD_PRESET_COUNT
            ? "L2/R2:PRESET  UP/DN ADJUST  A:START  X:RELOAD"
            : "CUSTOM  L2/R2:PRESET  A:START  X:10 MIN";
        gfx_text_centered(g, cx, panel_y + 190, hint, g->colors.dim, 1);
        gfx_text_centered(g, cx, panel_y + 210, "CONTINUES ON ANY TAB + RELAUNCH", g->colors.dim, 1);
    } else {
        char buf[32];
        format_ms(tk->cd_left_ms, buf, sizeof(buf));
        gfx_text_centered(g, PP_W / 2, panel_y + 80, buf, g->colors.accent, 3);
        const char *msg = (tk->alert == TK_ALERT_COUNTDOWN) ? "DONE  START:DISMISS"
                         : (tk->cd_left_ms == 0 ? "DONE" : "A:PAUSE  B:RESET");
        gfx_text_centered(g, PP_W / 2, panel_y + 150, msg, g->colors.text, 1);
    }
}

static void draw_alarm(App *app) {
    Gfx *g = &app->gfx;
    Timekeep *tk = &app->timekeep;
    int panel_y = UI_CONTENT_Y + 20;
    gfx_panel(g, 40, panel_y, PP_W - 80, 340);
    gfx_text_centered(g, PP_W / 2, panel_y + 16, "ALARMS", g->colors.dim, 1);

    if (tk->alarm_count <= 0) {
        gfx_text_centered(g, PP_W / 2, panel_y + 100, "NO ALARMS SET", g->colors.text, 1);
        gfx_text_centered(g, PP_W / 2, panel_y + 130, "X:ADD ALARM", g->colors.dim, 1);
        return;
    }

    int y = panel_y + 48;
    int max_rows = 8;
    int start = 0;
    if (S.al_sel >= max_rows) start = S.al_sel - max_rows + 1;
    for (int i = start; i < tk->alarm_count && i < start + max_rows; i++) {
        const TkAlarm *a = &tk->alarms[i];
        bool sel = (i == S.al_sel);
        char tbuf[24], line[64];
        format_alarm_time(a->hour, a->min, tbuf, sizeof(tbuf));
        snprintf(line, sizeof(line), "%s  %s", tbuf, a->enabled ? "[ ON ]" : "[OFF]");

        int row_y = y + (i - start) * 28;
        if (sel) {
            gfx_fill(g, 56, row_y - 4, PP_W - 112, 24, g->colors.bg);
            gfx_rect(g, 56, row_y - 4, PP_W - 112, 24, g->colors.accent);
        }

        /* Highlight the editable field on the selected row */
        if (sel) {
            char hh[8], mm[8];
            int h12 = a->hour % 12; if (h12 == 0) h12 = 12;
            snprintf(hh, sizeof(hh), "%02d", h12);
            snprintf(mm, sizeof(mm), "%02d", a->min);
            int x = 72;
            Uint32 col_h = S.al_edit == 0 ? g->colors.accent : g->colors.text;
            Uint32 col_m = S.al_edit == 1 ? g->colors.accent : g->colors.text;
            gfx_text(g, x, row_y, hh, col_h, 1);
            x += gfx_text_w(g, hh, 1);
            gfx_text(g, x, row_y, ":", g->colors.dim, 1);
            x += gfx_text_w(g, ":", 1);
            gfx_text(g, x, row_y, mm, col_m, 1);
            x += gfx_text_w(g, mm, 1) + 8;
            gfx_text(g, x, row_y, a->hour < 12 ? "AM" : "PM", g->colors.text, 1);
            x += 40;
            gfx_text(g, x, row_y, a->enabled ? "[ ON ]" : "[OFF]",
                     a->enabled ? g->colors.accent : g->colors.dim, 1);
        } else {
            gfx_text(g, 72, row_y, line, g->colors.text, 1);
        }
    }

    gfx_text_centered(g, PP_W / 2, panel_y + 290,
                      "UP/DN:SEL  L/R:FIELD  L2/R2:ADJUST", g->colors.dim, 1);
    gfx_text_centered(g, PP_W / 2, panel_y + 308,
                      "A:ON/OFF  X:ADD  B/SELECT:DEL  START:DISMISS", g->colors.dim, 1);
}

/* Pure render from S + app->timekeep — no side effects (like React render). */
static void draw(App *app) {
    const char *mode =
        S.mode == TM_CLOCK ? "CLOCK" :
        S.mode == TM_STOPWATCH ? "STOPWATCH" :
        S.mode == TM_COUNTDOWN ? "COUNTDOWN" : "ALARM";
    char title[64];
    snprintf(title, sizeof(title), "POCKETPIP // TIME/%s", mode);
    ui_draw_chrome(&app->gfx, title, app->tab, app->status_clock, app_tab_hints(app->tab));
    if (S.mode == TM_CLOCK) draw_clock(app);
    else if (S.mode == TM_STOPWATCH) draw_stopwatch(app);
    else if (S.mode == TM_COUNTDOWN) draw_countdown(app);
    else draw_alarm(app);
}

/* Wire this screen into the app's ScreenFns vtable (like registering a route). */
void screen_time_register(ScreenFns *s) {
    s->enter = enter;
    s->leave = leave;
    s->update = update;
    s->draw = draw;
}
