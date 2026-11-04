#include "../core/app.h"
#include "../core/ui.h"
#include "../core/hijri_events.h"
#include "../core/audio.h"

typedef enum { TM_CLOCK = 0, TM_STOPWATCH, TM_COUNTDOWN } TimeMode;

static struct {
    TimeMode mode;
    /* stopwatch */
    bool sw_running;
    Uint32 sw_acc;      /* accumulated ms when paused */
    Uint32 sw_start;    /* tick when started/resumed */
    Uint32 laps[PP_MAX_LAPS];
    int lap_count;
    /* countdown */
    int cd_h, cd_m, cd_s;
    int cd_edit; /* 0=h 1=m 2=s */
    int cd_preset; /* 0=10m 1=30m 2=1h 3=custom */
    bool cd_running;
    Uint32 cd_left_ms;
    Uint32 cd_last;
} S;

static const struct { int h, m, s; const char *label; } CD_PRESETS[] = {
    { 0, 10, 0, "10 MIN" },
    { 0, 30, 0, "30 MIN" },
    { 1,  0, 0, "1 HOUR" },
};
static const int CD_PRESET_COUNT = 3;

static void apply_preset(int idx) {
    if (idx < 0 || idx >= CD_PRESET_COUNT) return;
    S.cd_preset = idx;
    S.cd_h = CD_PRESETS[idx].h;
    S.cd_m = CD_PRESETS[idx].m;
    S.cd_s = CD_PRESETS[idx].s;
    S.cd_edit = 1;
}

static void mark_custom(void) {
    S.cd_preset = CD_PRESET_COUNT; /* custom */
}

static Uint32 sw_now(App *app) {
    if (!S.sw_running) return S.sw_acc;
    return S.sw_acc + (app->ticks - S.sw_start);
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

static void enter(App *app) {
    (void)app;
    memset(&S, 0, sizeof(S));
    apply_preset(0); /* default 10 minutes */
}

static void leave(App *app) { (void)app; }

static void update_clock(App *app) { (void)app; }

static void update_stopwatch(App *app) {
    if (input_pressed(&app->input, PP_KEY_A)) {
        if (S.sw_running) {
            S.sw_acc = sw_now(app);
            S.sw_running = false;
        } else {
            S.sw_start = app->ticks;
            S.sw_running = true;
        }
    }
    if (input_pressed(&app->input, PP_KEY_B)) {
        S.sw_running = false;
        S.sw_acc = 0;
        S.lap_count = 0;
    }
    if (input_pressed(&app->input, PP_KEY_X) && S.sw_running) {
        if (S.lap_count < PP_MAX_LAPS) S.laps[S.lap_count++] = sw_now(app);
    }
}

static void update_countdown(App *app, Uint32 dt) {
    if (!S.cd_running) {
        if (input_pressed(&app->input, PP_KEY_L2))
            apply_preset((S.cd_preset + CD_PRESET_COUNT - 1) % CD_PRESET_COUNT);
        if (input_pressed(&app->input, PP_KEY_R2))
            apply_preset((S.cd_preset + 1) % CD_PRESET_COUNT);
        if (input_repeat(&app->input, PP_KEY_LEFT)) S.cd_edit = (S.cd_edit + 2) % 3;
        if (input_repeat(&app->input, PP_KEY_RIGHT)) S.cd_edit = (S.cd_edit + 1) % 3;
        int *slot = S.cd_edit == 0 ? &S.cd_h : (S.cd_edit == 1 ? &S.cd_m : &S.cd_s);
        int maxv = S.cd_edit == 0 ? 99 : 59;
        if (input_repeat(&app->input, PP_KEY_UP)) { *slot = (*slot + 1) % (maxv + 1); mark_custom(); }
        if (input_repeat(&app->input, PP_KEY_DOWN)) { *slot = (*slot + maxv) % (maxv + 1); mark_custom(); }
        if (input_pressed(&app->input, PP_KEY_A)) {
            S.cd_left_ms = (Uint32)((S.cd_h * 3600 + S.cd_m * 60 + S.cd_s) * 1000);
            if (S.cd_left_ms > 0) {
                S.cd_running = true;
                S.cd_last = app->ticks;
            }
        }
        if (input_pressed(&app->input, PP_KEY_X)) {
            apply_preset(S.cd_preset < CD_PRESET_COUNT ? S.cd_preset : 0);
        }
    } else {
        Uint32 elapsed = app->ticks - S.cd_last;
        S.cd_last = app->ticks;
        if (elapsed > S.cd_left_ms) S.cd_left_ms = 0;
        else S.cd_left_ms -= elapsed;
        (void)dt;
        if (S.cd_left_ms == 0) {
            if (S.cd_running) audio_beep_done();
            S.cd_running = false;
        }
        if (input_pressed(&app->input, PP_KEY_A)) S.cd_running = false;
        if (input_pressed(&app->input, PP_KEY_B)) {
            S.cd_running = false;
            S.cd_left_ms = (Uint32)((S.cd_h * 3600 + S.cd_m * 60 + S.cd_s) * 1000);
        }
    }
}

static void update(App *app, Uint32 dt) {
    if (input_pressed(&app->input, PP_KEY_Y)) {
        S.mode = (TimeMode)((S.mode + 1) % 3);
    }
    if (S.mode == TM_CLOCK) update_clock(app);
    else if (S.mode == TM_STOPWATCH) update_stopwatch(app);
    else update_countdown(app, dt);
}

static void draw_clock(App *app) {
    Gfx *g = &app->gfx;
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    char big[32], gline[64], hline[96];
    date_format_time12(tm->tm_hour, tm->tm_min, tm->tm_sec, big, sizeof(big));
    DateYMD d = { tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday };
    snprintf(gline, sizeof(gline), "%s  %s %02d %04d",
             date_weekday_name(date_weekday(d.y, d.m, d.d)),
             date_month_name(d.m), d.d, d.y);

    int nev = 0;
    const HijriEvent *evs[4];
    int ar = app->settings.hijri_arabic;
    hline[0] = 0;
    if (app->settings.hijri_enabled) {
        int hy, hm, hd;
        settings_gregorian_to_hijri(&app->settings, d.y, d.m, d.d, &hy, &hm, &hd);
        date_format_hijri_ex(hline, sizeof(hline), hy, hm, hd, ar,
                             !app->settings.hijri_manual, app->settings.hijri_offset);
        nev = hijri_events_for_day(hm, hd, evs, 4);
    }

    int panel_h = 200;
    if (hline[0]) panel_h = 228;
    gfx_panel(g, 40, 70, PP_W - 80, panel_h);
    gfx_text_centered(g, PP_W / 2, 100, "ROBCO TIMEKEEPING", g->colors.dim, 1);
    gfx_text_centered(g, PP_W / 2, 140, big, g->colors.accent, 3);
    gfx_text_centered(g, PP_W / 2, 200, gline, g->colors.text, 1);
    if (hline[0]) gfx_text_centered(g, PP_W / 2, 218, hline, g->colors.text, 1);

    /* Events sit below the main clock panel */
    if (nev > 0) {
        int evy = 70 + panel_h + 16;
        int lh = gfx_line_h(g);
        for (int i = 0; i < nev && i < 3; i++) {
            char eline[128];
            snprintf(eline, sizeof(eline), "[%s] %s",
                     hijri_event_kind_tag(evs[i]->kind, ar),
                     hijri_event_name(evs[i], ar));
            gfx_text_centered(g, PP_W / 2, evy + i * (lh + 2), eline, g->colors.accent, 1);
        }
    }
}

static void draw_stopwatch(App *app) {
    Gfx *g = &app->gfx;
    char buf[32];
    format_ms(sw_now(app), buf, sizeof(buf));
    gfx_panel(g, 40, 70, PP_W - 80, 320);
    gfx_text_centered(g, PP_W / 2, 90, "STOPWATCH", g->colors.dim, 1);
    gfx_text_centered(g, PP_W / 2, 130, buf, g->colors.accent, 3);
    gfx_text_centered(g, PP_W / 2, 180, S.sw_running ? "[ RUNNING ]" : "[ STOPPED ]", g->colors.text, 1);
    int y = 210;
    for (int i = 0; i < S.lap_count && i < 10; i++) {
        char line[48];
        char tbuf[24];
        format_ms(S.laps[S.lap_count - 1 - i], tbuf, sizeof(tbuf));
        snprintf(line, sizeof(line), "LAP %02d  %s", S.lap_count - i, tbuf);
        gfx_text(g, 80, y, line, g->colors.text, 1);
        y += 14;
    }
}

static void draw_countdown(App *app) {
    Gfx *g = &app->gfx;
    gfx_panel(g, 40, 70, PP_W - 80, 300);
    gfx_text_centered(g, PP_W / 2, 90, "COUNTDOWN", g->colors.dim, 1);
    if (!S.cd_running) {
        char h[8], m[8], s[8];
        snprintf(h, sizeof(h), "%02d", S.cd_h);
        snprintf(m, sizeof(m), "%02d", S.cd_m);
        snprintf(s, sizeof(s), "%02d", S.cd_s);
        int cx = PP_W / 2;
        const char *segs[5] = { h, ":", m, ":", s };
        Uint32 cols[5] = {
            S.cd_edit == 0 ? g->colors.accent : g->colors.text,
            g->colors.dim,
            S.cd_edit == 1 ? g->colors.accent : g->colors.text,
            g->colors.dim,
            S.cd_edit == 2 ? g->colors.accent : g->colors.text
        };
        int tw = 0, ww[5];
        for (int i = 0; i < 5; i++) {
            ww[i] = gfx_text_w(g, segs[i], 3);
            tw += ww[i];
        }
        int x = cx - tw / 2;
        for (int i = 0; i < 5; i++) {
            gfx_text(g, x, 140, segs[i], cols[i], 3);
            x += ww[i];
        }

        /* preset chips */
        int px = 80;
        for (int i = 0; i < CD_PRESET_COUNT; i++) {
            bool on = (S.cd_preset == i);
            int w = 140;
            if (on) {
                gfx_fill(g, px, 210, w, 22, g->colors.bg);
                gfx_rect(g, px, 210, w, 22, g->colors.accent);
                gfx_text_centered(g, px + w / 2, 216, CD_PRESETS[i].label, g->colors.accent, 1);
            } else {
                gfx_rect(g, px, 210, w, 22, g->colors.dim);
                gfx_text_centered(g, px + w / 2, 216, CD_PRESETS[i].label, g->colors.text, 1);
            }
            px += w + 16;
        }
        const char *hint = S.cd_preset < CD_PRESET_COUNT
            ? "L2/R2:PRESET  UP/DN ADJUST  A:START  X:RELOAD"
            : "CUSTOM  L2/R2:PRESET  A:START  X:10 MIN";
        gfx_text_centered(g, cx, 260, hint, g->colors.dim, 1);
    } else {
        char buf[32];
        format_ms(S.cd_left_ms, buf, sizeof(buf));
        gfx_text_centered(g, PP_W / 2, 150, buf, g->colors.accent, 3);
        gfx_text_centered(g, PP_W / 2, 220, S.cd_left_ms == 0 ? "DONE" : "A:PAUSE  B:RESET", g->colors.text, 1);
    }
}

static void draw(App *app) {
    const char *mode = S.mode == TM_CLOCK ? "CLOCK" : (S.mode == TM_STOPWATCH ? "STOPWATCH" : "COUNTDOWN");
    char title[64];
    snprintf(title, sizeof(title), "POCKETPIP // TIME/%s", mode);
    ui_draw_chrome(&app->gfx, title, app->tab, app->status_clock, app_tab_hints(app->tab));
    if (S.mode == TM_CLOCK) draw_clock(app);
    else if (S.mode == TM_STOPWATCH) draw_stopwatch(app);
    else draw_countdown(app);
}

void screen_time_register(ScreenFns *s) {
    s->enter = enter;
    s->leave = leave;
    s->update = update;
    s->draw = draw;
}
