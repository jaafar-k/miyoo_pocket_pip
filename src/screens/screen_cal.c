#include "../core/app.h"
#include "../core/ui.h"

static struct {
    int view_y, view_m; /* Gregorian month being viewed (or Hijri when hijri_view) */
    bool hijri_view;
    int sel_d;
    bool jump_mode;
    int jump_field; /* 0=y 1=m 2=d */
    int jy, jm, jd;
} S;

static void sync_sel_to_focus(App *app) {
    if (S.hijri_view) {
        int hy, hm, hd;
        gregorian_to_hijri(app->focus_date.y, app->focus_date.m, app->focus_date.d,
                           app->settings.hijri_offset, &hy, &hm, &hd);
        S.view_y = hy; S.view_m = hm; S.sel_d = hd;
    } else {
        S.view_y = app->focus_date.y;
        S.view_m = app->focus_date.m;
        S.sel_d = app->focus_date.d;
    }
}

static void focus_from_sel(App *app) {
    if (S.hijri_view) {
        int gy, gm, gd;
        hijri_to_gregorian(S.view_y, S.view_m, S.sel_d, app->settings.hijri_offset, &gy, &gm, &gd);
        app->focus_date.y = gy; app->focus_date.m = gm; app->focus_date.d = gd;
    } else {
        app->focus_date.y = S.view_y;
        app->focus_date.m = S.view_m;
        app->focus_date.d = S.sel_d;
    }
}

static int days_in_view(App *app) {
    (void)app;
    if (S.hijri_view) return hijri_days_in_month(S.view_y, S.view_m);
    return date_days_in_month(S.view_y, S.view_m);
}

static int first_weekday(App *app) {
    if (S.hijri_view) {
        int gy, gm, gd;
        hijri_to_gregorian(S.view_y, S.view_m, 1, app->settings.hijri_offset, &gy, &gm, &gd);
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

static void leave(App *app) { (void)app; }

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

    /* L/R are also tab switches in app.c — use Select+L/R for year, and
       intercept month nav with UP/DOWN on weeks; use Start for month? 
       Plan said L/R month — conflict with tab. Use Select held? Simpler: use
       UP/DOWN for week, LEFT/RIGHT for day, Y toggle, X jump, A journal.
       Month via Start+L/R won't work. Use X jump for month/year and also:
       PP_KEY_L2 / R2 for month. */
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
    if (input_pressed(&app->input, PP_KEY_Y)) {
        focus_from_sel(app);
        S.hijri_view = !S.hijri_view;
        sync_sel_to_focus(app);
    }
    if (input_pressed(&app->input, PP_KEY_X)) {
        S.jump_mode = true;
        S.jump_field = 0;
        S.jy = S.view_y; S.jm = S.view_m; S.jd = S.sel_d;
    }
    if (input_pressed(&app->input, PP_KEY_A)) {
        focus_from_sel(app);
        app->open_journal_for_focus = true;
    }
}

static void draw(App *app) {
    Gfx *g = &app->gfx;
    char title[64];
    snprintf(title, sizeof(title), "POCKETPIP // CALENDAR/%s", S.hijri_view ? "HIJRI" : "GREG");
    ui_draw_chrome(g, title, app->tab, app->status_clock, "L2/R2:MONTH  Y:G/H  X:JUMP  A:JOURNAL");

    gfx_panel(g, 24, 50, PP_W - 48, 380);
    char header[64];
    if (S.hijri_view) {
        snprintf(header, sizeof(header), "%s %04d AH", date_hijri_month_name(S.view_m), S.view_y);
    } else {
        snprintf(header, sizeof(header), "%s %04d", date_month_name(S.view_m), S.view_y);
    }
    gfx_text_centered(g, PP_W / 2, 64, header, g->colors.accent, 2);

    const char *wd[] = { "S", "M", "T", "W", "T", "F", "S" };
    int ox = 60, oy = 100, cw = 70, rh = 36;
    for (int i = 0; i < 7; i++) {
        gfx_text_centered(g, ox + i * cw + cw / 2, oy, wd[i], g->colors.dim, 1);
    }

    int start = first_weekday(app);
    int dim = days_in_view(app);
    DateYMD today = date_today();
    for (int d = 1; d <= dim; d++) {
        int idx = start + d - 1;
        int row = idx / 7;
        int col = idx % 7;
        int x = ox + col * cw;
        int y = oy + 20 + row * rh;
        char num[8];
        snprintf(num, sizeof(num), "%02d", d);
        bool sel = (d == S.sel_d);
        bool is_today = false;
        if (!S.hijri_view) {
            is_today = (S.view_y == today.y && S.view_m == today.m && d == today.d);
        } else {
            int hy, hm, hd;
            gregorian_to_hijri(today.y, today.m, today.d, app->settings.hijri_offset, &hy, &hm, &hd);
            is_today = (S.view_y == hy && S.view_m == hm && d == hd);
        }
        if (sel) {
            gfx_fill(g, x + 8, y - 2, cw - 16, 18, g->colors.bg);
            gfx_rect(g, x + 8, y - 2, cw - 16, 18, g->colors.accent);
        }
        Uint32 colc = sel ? g->colors.accent : (is_today ? g->colors.border : g->colors.text);
        gfx_text_centered(g, x + cw / 2, y, num, colc, 1);
    }

    char foot[80];
    snprintf(foot, sizeof(foot), "FOCUS %04d-%02d-%02d  OFFSET %+d",
             app->focus_date.y, app->focus_date.m, app->focus_date.d, app->settings.hijri_offset);
    gfx_text_centered(g, PP_W / 2, 400, foot, g->colors.dim, 1);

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
}
