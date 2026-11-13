/*
 * screen_cal.c — Month calendar (Gregorian or Hijri) + prayer footer.
 *
 * Two date spaces exist at once — don't confuse them:
 *   S.view_y/m + S.sel_d  — what the grid is showing (G OR H depending on hijri_view)
 *   app->focus_date       — always Gregorian; shared with journal overlay
 *
 * sync_sel_to_focus()  view ← focus   (open CAL on the journal's day)
 * focus_from_sel()     focus ← view   (after moving cursor / changing month)
 *
 * Naming:
 *   hijri_view   — true → draw an Islamic month grid; false → Gregorian
 *   jump_* / jy  — "go to date" modal (X); jy/jm/jd are the typed fields
 *   hy,hm,hd     — Hijri year/month/day out-params
 *   gy,gm,gd     — Gregorian out-params
 */
#include "../core/app.h"
#include "../core/ui.h"
#include "../core/hijri_events.h"
#include "../core/pray_times.h"

static struct {
    int view_y, view_m; /* year/month of the grid (calendar system = hijri_view) */
    bool hijri_view;    /* Y toggles; false until user asks for Hijri */
    int sel_d;          /* highlighted day 1..28..30 inside that month */
    bool jump_mode;     /* true while the jump-to-date overlay has input */
    int jump_field;     /* which digit group is selected: 0=year 1=month 2=day */
    int jy, jm, jd;     /* working values inside the jump overlay */
} S;

/* For grid cell `day`, what Hijri Y/M/D does that represent? (for event dots). */
static void cell_hijri_ymd(App *app, int day, int *hy, int *hm, int *hd) {
    if (S.hijri_view) {
        *hy = S.view_y;
        *hm = S.view_m;
        *hd = day;
        return;
    }
    settings_gregorian_to_hijri(&app->settings, S.view_y, S.view_m, day, hy, hm, hd);
}

static void cell_hijri_md(App *app, int day, int *hm, int *hd) {
    int hy;
    cell_hijri_ymd(app, day, &hy, hm, hd);
}

/* view/sel ← app->focus_date (convert to Hijri numbers if we're in Hijri view). */
static void sync_sel_to_focus(App *app) {
    if (S.hijri_view) {
        int hy, hm, hd;
        settings_gregorian_to_hijri(&app->settings, app->focus_date.y, app->focus_date.m, app->focus_date.d, &hy, &hm, &hd);
        S.view_y = hy; S.view_m = hm; S.sel_d = hd;
    } else {
        S.view_y = app->focus_date.y;
        S.view_m = app->focus_date.m;
        S.sel_d = app->focus_date.d;
    }
}

/* app->focus_date ← view/sel. Always writes Gregorian so JOURNAL can open files. */
static void focus_from_sel(App *app) {
    if (S.hijri_view) {
        int gy, gm, gd;
        settings_hijri_to_gregorian(&app->settings, S.view_y, S.view_m, S.sel_d, &gy, &gm, &gd);
        app->focus_date.y = gy; app->focus_date.m = gm; app->focus_date.d = gd;
    } else {
        app->focus_date.y = S.view_y;
        app->focus_date.m = S.view_m;
        app->focus_date.d = S.sel_d;
    }
}

/* How many day cells this month has (29/30 Hijri or 28..31 Gregorian). */
static int days_in_view(App *app) {
    (void)app;
    if (S.hijri_view) return hijri_days_in_month(S.view_y, S.view_m);
    return date_days_in_month(S.view_y, S.view_m);
}

/* Weekday of day 1 of the viewed month (0=Sun) — for left-padding the grid. */
static int first_weekday(App *app) {
    if (S.hijri_view) {
        int gy, gm, gd;
        settings_hijri_to_gregorian(&app->settings, S.view_y, S.view_m, 1, &gy, &gm, &gd);
        return date_weekday(gy, gm, gd);
    }
    return date_weekday(S.view_y, S.view_m, 1);
}

static void shift_month(App *app, int delta) {
    S.view_m += delta;
    while (S.view_m < 1) { S.view_m += 12; S.view_y--; }
    while (S.view_m > 12) { S.view_m -= 12; S.view_y++; }
    int dim = days_in_view(app);
    if (S.sel_d > dim) S.sel_d = dim;
    focus_from_sel(app);
}

static void enter(App *app) {
    S.hijri_view = false;
    S.jump_mode = false;
    sync_sel_to_focus(app);
}

static void leave(App *app) { (void)app; } /* focus_date already updated while browsing */

/* Modal input handler — early-return from update() while jump_mode. */
static void update_jump(App *app) {
    int *slot = S.jump_field == 0 ? &S.jy : (S.jump_field == 1 ? &S.jm : &S.jd);
    int maxv = S.jump_field == 0 ? 9999 : (S.jump_field == 1 ? 12 : 31);
    int minv = S.jump_field == 0 ? 1 : 1;
    if (input_repeat(&app->input, PP_KEY_LEFT)) S.jump_field = (S.jump_field + 2) % 3;
    if (input_repeat(&app->input, PP_KEY_RIGHT)) S.jump_field = (S.jump_field + 1) % 3;
    if (input_repeat(&app->input, PP_KEY_UP)) {
        (*slot)++;
        if (*slot > maxv) *slot = minv;
    }
    if (input_repeat(&app->input, PP_KEY_DOWN)) {
        (*slot)--;
        if (*slot < minv) *slot = maxv;
    }
    if (input_pressed(&app->input, PP_KEY_A)) {
        if (S.hijri_view) {
            int dim = hijri_days_in_month(S.jy, S.jm);
            if (S.jd > dim) S.jd = dim;
            S.view_y = S.jy; S.view_m = S.jm; S.sel_d = S.jd;
        } else if (date_valid_gregorian(S.jy, S.jm, S.jd)) {
            S.view_y = S.jy; S.view_m = S.jm; S.sel_d = S.jd;
        }
        focus_from_sel(app);
        S.jump_mode = false;
    }
    if (input_pressed(&app->input, PP_KEY_B) || input_pressed(&app->input, PP_KEY_X)) {
        S.jump_mode = false;
    }
}

static void update(App *app, Uint32 dt) {
    (void)dt;
    if (S.jump_mode) { update_jump(app); return; }

    /* L/R also switch tabs in app.c, so month uses L2/R2 instead.
     * D-pad moves the day cursor; wrap past month edges via shift_month.
     * Y toggles Greg/Hijri view; X opens jump modal; A opens Journal. */
    if (input_pressed(&app->input, PP_KEY_L2)) shift_month(app, -1);
    if (input_pressed(&app->input, PP_KEY_R2)) shift_month(app, 1);
    if (input_pressed(&app->input, PP_KEY_SELECT)) {
        /* year jump helper */
        shift_month(app, input_down(&app->input, PP_KEY_LEFT) ? -12 :
                         input_down(&app->input, PP_KEY_RIGHT) ? 12 : 0);
    }

    int dim = days_in_view(app);
    if (input_repeat(&app->input, PP_KEY_LEFT)) {
        S.sel_d--;
        if (S.sel_d < 1) { shift_month(app, -1); S.sel_d = days_in_view(app); }
        focus_from_sel(app);
    }
    if (input_repeat(&app->input, PP_KEY_RIGHT)) {
        S.sel_d++;
        if (S.sel_d > dim) { shift_month(app, 1); S.sel_d = 1; }
        focus_from_sel(app);
    }
    if (input_repeat(&app->input, PP_KEY_UP)) {
        S.sel_d -= 7;
        if (S.sel_d < 1) { shift_month(app, -1); S.sel_d += days_in_view(app); if (S.sel_d < 1) S.sel_d = 1; }
        focus_from_sel(app);
    }
    if (input_repeat(&app->input, PP_KEY_DOWN)) {
        S.sel_d += 7;
        if (S.sel_d > dim) { int over = S.sel_d - dim; shift_month(app, 1); S.sel_d = over; }
        focus_from_sel(app);
    }
    /* Toggle calendar "coordinate system"; keep the same civil day focused. */
    if (input_pressed(&app->input, PP_KEY_Y) && app->settings.hijri_enabled) {
        focus_from_sel(app);
        S.hijri_view = !S.hijri_view;
        sync_sel_to_focus(app);
    }
    if (input_pressed(&app->input, PP_KEY_X)) {
        S.jump_mode = true;
        S.jump_field = 0;
        S.jy = S.view_y; S.jm = S.view_m; S.jd = S.sel_d;
    }
    /* Flag for app.c to open journal overlay for the focused day. */
    if (input_pressed(&app->input, PP_KEY_A)) {
        focus_from_sel(app);
        app->open_journal_for_focus = true;
    }
}

static void draw(App *app) {
    Gfx *g = &app->gfx;
    if (!app->settings.hijri_enabled && S.hijri_view) {
        S.hijri_view = false;
        sync_sel_to_focus(app);
    }
    ui_draw_chrome(g, "POCKETPIP // Calendar + est prayer times", app->tab, app->status_clock,
                   app->settings.hijri_enabled
                       ? "L2/R2:MONTH  Y:G/H  X:JUMP  A:JOURNAL"
                       : "L2/R2:MONTH  X:JUMP  A:JOURNAL");

    int panel_x = 24, panel_y = UI_CONTENT_Y, panel_w = PP_W - 48, panel_h = UI_CONTENT_H;
    gfx_panel(g, panel_x, panel_y, panel_w, panel_h);
    int ar = app->settings.hijri_arabic;
    int lh = gfx_line_h(g);
    char header[96];
    if (S.hijri_view) {
        date_format_hijri_month_year(header, sizeof(header), S.view_y, S.view_m, ar);
    } else {
        snprintf(header, sizeof(header), "%s %04d", date_month_name(S.view_m), S.view_y);
    }
    int hy_sel = 0, hm_sel = 0, hd_sel = 0;
    if (app->settings.hijri_enabled)
        cell_hijri_ymd(app, S.sel_d, &hy_sel, &hm_sel, &hd_sel);

    int title_y = panel_y + 8;
    gfx_text_centered(g, PP_W / 2, title_y, header, g->colors.accent, 2); //
    int title_cw, title_ch;
    gfx_glyph_px(g, 2, &title_cw, &title_ch);
    int below_title = title_y + title_ch + 4;

    /* Selected day's Hijri date sits under month/year, above the grid (no offset tag). */
    if (app->settings.hijri_enabled) {
        char hdate[96];
        date_format_hijri(hdate, sizeof(hdate), hy_sel, hm_sel, hd_sel, ar);
        int saved = g->font_scale, sen = g->en_px, sar = g->ar_px;
        int ar_hijri_sm = (sar * 9) / 10;
        if (ar_hijri_sm < 12) ar_hijri_sm = 12;
        gfx_set_fonts(g, 4, sen, ar_hijri_sm);
        gfx_text_centered(g, PP_W / 2, below_title, hdate, g->colors.accent, 1);
        gfx_set_fonts(g, saved, sen, sar);
        below_title += lh + 22; /* room under Hijri before weekday row */
    } else {
        below_title += 8;
    }

    const char *wd[] = { "S", "M", "T", "W", "T", "F", "S" };
    int cell_w, cell_h;
    gfx_glyph_px(g, 1, &cell_w, &cell_h);
    int ox = 60, oy = below_title, cw = 70;
    int rh = cell_h + 16; /* day digits + event-dot breathing room */
    if (rh < 32) rh = 32;
    int grid_y = oy + 20; /* gap under weekday labels */
    for (int i = 0; i < 7; i++) {
        gfx_text_centered(g, ox + i * cw + cw / 2, oy, wd[i], g->colors.dim, 1);
    }

    int start = first_weekday(app);
    int dim = days_in_view(app);
    DateYMD today = date_today();
    int last_row = 0;
    for (int d = 1; d <= dim; d++) {
        int idx = start + d - 1;
        int row = idx / 7;
        int col = idx % 7;
        if (row > last_row) last_row = row;
        int x = ox + col * cw;
        int y = grid_y + row * rh;
        char num[8];
        snprintf(num, sizeof(num), "%02d", d);
        bool sel = (d == S.sel_d);
        bool is_today = false;
        if (!S.hijri_view) {
            is_today = (S.view_y == today.y && S.view_m == today.m && d == today.d);
        } else {
            int hy, hm, hd;
            settings_gregorian_to_hijri(&app->settings, today.y, today.m, today.d, &hy, &hm, &hd);
            is_today = (S.view_y == hy && S.view_m == hm && d == hd);
        }
        bool has_ev = false;
        bool is_fast = false;
        if (app->settings.hijri_enabled) {
            int ehm, ehd;
            cell_hijri_md(app, d, &ehm, &ehd);
            has_ev = hijri_day_has_event(ehm, ehd);
            int gy, gm, gd;
            if (S.hijri_view)
                settings_hijri_to_gregorian(&app->settings, S.view_y, S.view_m, d, &gy, &gm, &gd);
            else {
                gy = S.view_y; gm = S.view_m; gd = d;
            }
            is_fast = hijri_day_is_fasting(&app->settings, gy, gm, gd);
        }
        int box_h = cell_h + 12;
        if (sel) {
            gfx_fill(g, x + 8, y - 3, cw - 16, box_h, g->colors.bg);
            gfx_rect(g, x + 8, y - 3, cw - 16, box_h, g->colors.accent);
        }
        Uint32 colc = sel ? g->colors.accent : (is_today ? g->colors.border : g->colors.text);
        gfx_text_centered(g, x + cw / 2, y, num, colc, 1);
        /* Event = accent dot; fasting = small "f" (beside the dot when both). */
        if (has_ev || is_fast) {
            int my = y + cell_h + 1;
            int mx = x + cw / 2;
            if (has_ev && is_fast) {
                int saved = g->font_scale, sen = g->en_px, sar = g->ar_px;
                int fen = sen > 8 ? sen - 4 : (sen > 6 ? sen - 2 : sen);
                if (fen < 6) fen = 6;
                gfx_set_fonts(g, 4, fen, sar);
                int fw = gfx_text_w(g, "f", 1);
                int gap = 2, dw = 4;
                int group = dw + gap + fw;
                int gx = mx - group / 2;
                gfx_fill(g, gx, my + 1, dw, 3, g->colors.accent);
                gfx_text(g, gx + dw + gap, my - 1, "f", g->colors.accent, 1);
                gfx_set_fonts(g, saved, sen, sar);
            } else if (has_ev) {
                gfx_fill(g, mx - 2, my, 4, 3, g->colors.accent);
            } else {
                int saved = g->font_scale, sen = g->en_px, sar = g->ar_px;
                int fen = sen > 8 ? sen - 4 : (sen > 6 ? sen - 2 : sen);
                if (fen < 6) fen = 6;
                gfx_set_fonts(g, 4, fen, sar);
                int fw = gfx_text_w(g, "f", 1);
                gfx_text(g, mx - fw / 2, my - 1, "f", g->colors.accent, 1);
                gfx_set_fonts(g, saved, sen, sar);
            }
        }
    }

    /* Footer under grid: prayer times → events.
     * Tweaks (pixels):
     *           — space between last calendar row and prayer headers
     *   gap_pray_events — space between prayer values and first event line
     */
    {
        const int gap_pray_events = 12;
        // last_row + 1 to account for the weekday row, * rh to get the bottom of the grid
        int grid_bottom = grid_y + (last_row + 1) * rh; 
        int y = grid_bottom - 12;

        int gy, gm, gd; // gregorian year, month, day
        if (S.hijri_view)
            settings_hijri_to_gregorian(&app->settings, S.view_y, S.view_m, S.sel_d, &gy, &gm, &gd);
        else {
            gy = S.view_y; gm = S.view_m; gd = S.sel_d;
        }

        // clip the drawing area to the panel
        gfx_clip_set(g, panel_x + 4, panel_y + 2, panel_w - 8, panel_h - 8);

        PrayTimes pt;
        double tz = pray_effective_tz(&app->settings, gy, gm, gd);
        if (pray_times_compute(&pt, gy, gm, gd,
                               app->settings.latitude, app->settings.longitude, tz)) {
            int ph = pray_draw_block(g, panel_x + 10, y, panel_w - 20, &pt, ar);
            y += ph + gap_pray_events;
        }

        if (app->settings.hijri_enabled) {
            lh = gfx_line_h(g);
            const HijriEvent *evs[4];
            int nev = hijri_events_for_day(hm_sel, hd_sel, evs, 4);
            if (nev == 0) {
                gfx_text_centered(g, PP_W / 2, y, hijri_events_none_label(ar), g->colors.dim, 1);
            } else {
                for (int i = 0; i < nev && i < 2; i++) {
                    char line[160];
                    hijri_format_event_line(line, sizeof(line), evs[i], ar);
                    gfx_text_centered(g, PP_W / 2, y + i * (lh + 2), line, g->colors.text, 1);
                }
            }
        }
        gfx_clip_clear(g);
    }

    /* Jump modal drawn last so it overlays the grid (like a dialog portal). */
    if (S.jump_mode) {
        gfx_fill(g, 120, 160, 400, 120, g->colors.panel);
        gfx_rect(g, 120, 160, 400, 120, g->colors.accent);
        gfx_text_centered(g, PP_W / 2, 175, "QUICK JUMP", g->colors.accent, 1);
        char yb[16], mb[16], db[16];
        snprintf(yb, sizeof(yb), "%04d", S.jy);
        snprintf(mb, sizeof(mb), "%02d", S.jm);
        snprintf(db, sizeof(db), "%02d", S.jd);
        gfx_text(g, 180, 210, yb, S.jump_field == 0 ? g->colors.accent : g->colors.text, 2);
        gfx_text(g, 280, 210, mb, S.jump_field == 1 ? g->colors.accent : g->colors.text, 2);
        gfx_text(g, 360, 210, db, S.jump_field == 2 ? g->colors.accent : g->colors.text, 2);
        gfx_text_centered(g, PP_W / 2, 250, "A:GO  B:CANCEL", g->colors.dim, 1);
    }
}

void screen_cal_register(ScreenFns *s) {
    s->enter = enter;
    s->leave = leave;
    s->update = update;
    s->draw = draw;
} /* ScreenFns vtable — one "route" in the tab shell */
