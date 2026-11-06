/*
 * screen_system.c — Settings form (theme, fonts, Hijri, location, backup…).
 *
 * Values live in app->settings (saved to settings.cfg). This file only owns
 * which row is selected and whether a modal is open.
 *
 * SysItem = one settings row. Order in the enum ≈ order on screen.
 * S.sel = highlighted SysItem; S.scroll = list window when there are many rows.
 *
 * Modals (mutually exclusive in practice):
 *   show_controls  — button legend overlay
 *   edit_hijri     — type a manual Hijri anchor date (ey/em/ed)
 *   confirm_backup — "really copy data/?" prompt
 */
#include "../core/app.h"
#include "../core/ui.h"

typedef enum {
    SYS_THEME = 0,
    SYS_FONT,
    SYS_FONT_EN,   /* only meaningful when font_size == 4 (custom) */
    SYS_FONT_AR,
    SYS_SCAN,
    SYS_VIGNETTE,
    SYS_SECONDS,   /* show seconds on the status clock */
    SYS_HIJRI_ENABLE,
    SYS_HIJRI_LANG,
    SYS_HIJRI_MODE,   /* AUTO vs MANUAL */
    SYS_HIJRI_OFFSET, /* AUTO day tweak −3..+3 */
    SYS_HIJRI_DATE,   /* opens manual anchor editor */
    SYS_LAT,
    SYS_LON,
    SYS_TZ,
    SYS_BATTERY,
    SYS_STORAGE,
    SYS_BACKUP,
    SYS_CONTROLS,
    SYS_ABOUT,
    SYS_COUNT
} SysItem;

/* font_size 4 = "custom" → EN/AR px rows become editable. */
static int font_custom(const App *app) { return app->settings.font_size >= 4; }

/* When using a preset (1..3), overwrite en_px/ar_px from the preset table. */
static void sync_font_px(App *app) {
    if (app->settings.font_size <= 3)
        settings_font_preset_px(app->settings.font_size,
                                &app->settings.font_en_px, &app->settings.font_ar_px);
}

/* dir = +1/−1 from L/R; step is degrees. */
static void nudge_coord(double *v, double dir, double step, double lo, double hi) {
    *v += dir * step;
    if (*v < lo) *v = lo;
    if (*v > hi) *v = hi;
}

static struct {
    int sel;              /* SysItem currently highlighted */
    int scroll;           /* first visible row when list is taller than the panel */
    int ctrl_scroll;      /* scroll inside the controls help overlay */
    bool show_controls;
    bool edit_hijri;
    bool confirm_backup;
    int edit_field;       /* 0=y 1=m 2=d inside Hijri date modal */
    int ey, em, ed;       /* Hijri date modal working copy */
    char last_backup[48]; /* stamp string after a successful backup */
} S;

static int hijri_on(const App *app) { return app->settings.hijri_enabled; }

static void enter(App *app) {
    (void)app;
    memset(&S, 0, sizeof(S));
}

static void leave(App *app) {
    app_save_settings(app); /* ensure disk matches in-memory settings */
}

/* Seed modal fields from today's converted Hijri date. */
static void open_hijri_editor(App *app) {
    DateYMD today = date_today();
    settings_gregorian_to_hijri(&app->settings, today.y, today.m, today.d, &S.ey, &S.em, &S.ed);
    S.edit_field = 0;
    S.edit_hijri = true;
}

static void update_hijri_editor(App *app) {
    int *slot = S.edit_field == 0 ? &S.ey : (S.edit_field == 1 ? &S.em : &S.ed);
    int maxv = S.edit_field == 0 ? 1600 : (S.edit_field == 1 ? 12 : hijri_days_in_month(S.ey, S.em));
    int minv = S.edit_field == 0 ? 1300 : 1;

    if (input_repeat(&app->input, PP_KEY_LEFT)) S.edit_field = (S.edit_field + 2) % 3;
    if (input_repeat(&app->input, PP_KEY_RIGHT)) S.edit_field = (S.edit_field + 1) % 3;
    if (S.edit_field == 2) maxv = hijri_days_in_month(S.ey, S.em);

    if (input_repeat(&app->input, PP_KEY_UP)) {
        (*slot)++;
        if (*slot > maxv) *slot = minv;
    }
    if (input_repeat(&app->input, PP_KEY_DOWN)) {
        (*slot)--;
        if (*slot < minv) *slot = maxv;
    }
    if (S.ed > hijri_days_in_month(S.ey, S.em)) S.ed = hijri_days_in_month(S.ey, S.em);

    if (input_pressed(&app->input, PP_KEY_A) || input_pressed(&app->input, PP_KEY_START)) {
        settings_set_manual_hijri(&app->settings, S.ey, S.em, S.ed);
        app->settings.hijri_enabled = 1;
        app_save_settings(app);
        S.edit_hijri = false;
    }
    if (input_pressed(&app->input, PP_KEY_B)) S.edit_hijri = false;
}

static void run_backup(App *app) {
    /* Flush live state so the snapshot is current. */
    app_save_settings(app);
    timekeep_save(&app->timekeep, &app->storage);

    StorageBackupResult r;
    bool ok = storage_backup_data(&app->storage, &r);
    S.confirm_backup = false;
    if (ok) {
        snprintf(S.last_backup, sizeof(S.last_backup), "%s", r.stamp);
        app_flash_status(app, "BACKUP OK");
    } else {
        S.last_backup[0] = 0;
        app_flash_status(app, "BACKUP FAIL");
    }
}

static void update(App *app, Uint32 dt) {
    (void)dt;
    /* Modal overlays first — same idea as a dialog trapping focus. */
    if (S.edit_hijri) { update_hijri_editor(app); return; }
    if (S.confirm_backup) {
        if (input_pressed(&app->input, PP_KEY_A) || input_pressed(&app->input, PP_KEY_START))
            run_backup(app);
        if (input_pressed(&app->input, PP_KEY_B)) S.confirm_backup = false;
        return;
    }
    if (S.show_controls) {
        if (input_pressed(&app->input, PP_KEY_B) || input_pressed(&app->input, PP_KEY_A))
            S.show_controls = false;
        if (input_repeat(&app->input, PP_KEY_UP))
            S.ctrl_scroll = ui_clamp(S.ctrl_scroll - 1, 0, 40);
        if (input_repeat(&app->input, PP_KEY_DOWN))
            S.ctrl_scroll = ui_clamp(S.ctrl_scroll + 1, 0, 40);
        return;
    }
    if (input_repeat(&app->input, PP_KEY_UP)) S.sel = (S.sel + SYS_COUNT - 1) % SYS_COUNT;
    if (input_repeat(&app->input, PP_KEY_DOWN)) S.sel = (S.sel + 1) % SYS_COUNT;

    /* L/R adjusts the focused field; switch maps row → setter. */
    if (input_repeat(&app->input, PP_KEY_LEFT) || input_repeat(&app->input, PP_KEY_RIGHT)) {
        int dir = input_repeat(&app->input, PP_KEY_RIGHT) ? 1 : -1;
        switch (S.sel) {
        case SYS_THEME:
            app->settings.theme = (ThemeId)((app->settings.theme + THEME_COUNT + dir) % THEME_COUNT);
            app_apply_theme(app);
            break;
        case SYS_FONT:
            app->settings.font_size = ui_clamp(app->settings.font_size + dir, 1, 4);
            sync_font_px(app);
            app_apply_theme(app);
            break;
        case SYS_FONT_EN:
            if (!font_custom(app)) break;
            app->settings.font_en_px = ui_clamp(app->settings.font_en_px + dir, 6, 32);
            app_apply_theme(app);
            break;
        case SYS_FONT_AR:
            if (!font_custom(app)) break;
            app->settings.font_ar_px = ui_clamp(app->settings.font_ar_px + dir, 12, 48);
            app_apply_theme(app);
            break;
        case SYS_SCAN:
            app->settings.scanlines = app->settings.scanlines ? 0 : 1;
            app_apply_theme(app);
            break;
        case SYS_VIGNETTE:
            app->settings.vignette = app->settings.vignette ? 0 : 1;
            app_apply_theme(app);
            break;
        case SYS_SECONDS:
            app->settings.show_seconds = app->settings.show_seconds ? 0 : 1;
            break;
        case SYS_HIJRI_ENABLE:
            app->settings.hijri_enabled = app->settings.hijri_enabled ? 0 : 1;
            break;
        case SYS_HIJRI_LANG:
            if (hijri_on(app))
                app->settings.hijri_arabic = app->settings.hijri_arabic ? 0 : 1;
            break;
        case SYS_HIJRI_MODE:
            if (!hijri_on(app)) break;
            if (app->settings.hijri_manual) settings_clear_manual_hijri(&app->settings);
            else { open_hijri_editor(app); return; }
            break;
        case SYS_HIJRI_OFFSET:
            if (hijri_on(app) && !app->settings.hijri_manual)
                app->settings.hijri_offset = ui_clamp(app->settings.hijri_offset + dir, -3, 3);
            break;
        case SYS_LAT: {
            double step = input_down(&app->input, PP_KEY_SELECT) ? 0.01 : 0.1;
            nudge_coord(&app->settings.latitude, dir, step, -90.0, 90.0);
            break;
        }
        case SYS_LON: {
            double step = input_down(&app->input, PP_KEY_SELECT) ? 0.01 : 0.1;
            nudge_coord(&app->settings.longitude, dir, step, -180.0, 180.0);
            break;
        }
        case SYS_TZ:
            /* Cycle AUTO ↔ UTC-12 … UTC+14 */
            if (app->settings.tz_auto) {
                app->settings.tz_auto = 0;
                app->settings.tz_hours = (dir > 0) ? -12 : 14;
            } else {
                int h = app->settings.tz_hours + dir;
                if (h > 14 || h < -12) app->settings.tz_auto = 1;
                else app->settings.tz_hours = h;
            }
            break;
        default: break;
        }
        app_save_settings(app);
    }

    if (input_pressed(&app->input, PP_KEY_A)) {
        if (S.sel == SYS_BACKUP) { S.confirm_backup = true; return; }
        if (S.sel == SYS_CONTROLS) { S.show_controls = true; S.ctrl_scroll = 0; }
        if (S.sel == SYS_SCAN) {
            app->settings.scanlines = app->settings.scanlines ? 0 : 1;
            app_apply_theme(app);
            app_save_settings(app);
        }
        if (S.sel == SYS_VIGNETTE) {
            app->settings.vignette = app->settings.vignette ? 0 : 1;
            app_apply_theme(app);
            app_save_settings(app);
        }
        if (S.sel == SYS_SECONDS) {
            app->settings.show_seconds = app->settings.show_seconds ? 0 : 1;
            app_save_settings(app);
        }
        if (S.sel == SYS_FONT) {
            app->settings.font_size = app->settings.font_size % 4 + 1;
            sync_font_px(app);
            app_apply_theme(app);
            app_save_settings(app);
        }
        if (S.sel == SYS_HIJRI_ENABLE) {
            app->settings.hijri_enabled = app->settings.hijri_enabled ? 0 : 1;
            app_save_settings(app);
        }
        if (S.sel == SYS_HIJRI_LANG && hijri_on(app)) {
            app->settings.hijri_arabic = app->settings.hijri_arabic ? 0 : 1;
            app_save_settings(app);
        }
        if (S.sel == SYS_HIJRI_MODE && hijri_on(app)) {
            if (app->settings.hijri_manual) settings_clear_manual_hijri(&app->settings);
            else { open_hijri_editor(app); return; }
            app_save_settings(app);
        }
        if (S.sel == SYS_HIJRI_DATE && hijri_on(app)) open_hijri_editor(app);
    }
}

static void draw_hijri_editor(App *app) {
    Gfx *g = &app->gfx;
    gfx_fill(g, 80, 140, PP_W - 160, 160, g->colors.panel);
    gfx_rect(g, 80, 140, PP_W - 160, 160, g->colors.accent);
    gfx_text_centered(g, PP_W / 2, 155, "SET HIJRI DATE (TODAY)", g->colors.accent, 1);
    gfx_text_centered(g, PP_W / 2, 175, "Anchors today's Gregorian day", g->colors.dim, 1);

    char yb[16], mb[16], db[16];
    snprintf(yb, sizeof(yb), "%04d", S.ey);
    snprintf(mb, sizeof(mb), "%02d", S.em);
    snprintf(db, sizeof(db), "%02d", S.ed);
    gfx_text(g, 160, 210, yb, S.edit_field == 0 ? g->colors.accent : g->colors.text, 2);
    gfx_text(g, 280, 210, mb, S.edit_field == 1 ? g->colors.accent : g->colors.text, 2);
    gfx_text(g, 360, 210, db, S.edit_field == 2 ? g->colors.accent : g->colors.text, 2);
    gfx_text_centered(g, PP_W / 2, 255, "L/R FIELD  UP/DN ADJUST  A:SAVE  B:CANCEL", g->colors.dim, 1);
    (void)app;
}

static void draw_section(Gfx *g, int x, int y, const char *title) {
    gfx_text(g, x, y, title, g->colors.accent, 1);
    gfx_hline(g, x, y + 12, PP_W - 100, g->colors.dim);
}

static void draw(App *app) {
    Gfx *g = &app->gfx;
    int lh = gfx_line_h(g);
    int gap = lh + 4;
    ui_draw_chrome(g, "POCKETPIP // SYSTEM", app->tab, app->status_clock, app_tab_hints(app->tab));
    const int px = 24, py = UI_CONTENT_Y, pw = PP_W - 48, ph = UI_CONTENT_H;
    gfx_panel(g, px, py, pw, ph);
    int cx = px + 8, cy = py + 8, cw = pw - 16, ch = ph - 16;

    if (S.edit_hijri) { draw_hijri_editor(app); return; }

    if (S.confirm_backup) {
        gfx_fill(g, 60, 130, PP_W - 120, 200, g->colors.panel);
        gfx_rect(g, 60, 130, PP_W - 120, 200, g->colors.accent);
        gfx_text_centered(g, PP_W / 2, 150, "EXPORT DATA BACKUP?", g->colors.accent, 1);
        gfx_text_centered(g, PP_W / 2, 180, "Copies data/ (notes, journal, quests…)", g->colors.text, 1);
        gfx_text_centered(g, PP_W / 2, 200, "to backup/YYYYMMDD/ on the SD.", g->colors.text, 1);
        gfx_text_centered(g, PP_W / 2, 230, "Does not touch Onion Saves/Roms.", g->colors.dim, 1);
        gfx_text_centered(g, PP_W / 2, 260, "Live data is never overwritten.", g->colors.dim, 1);
        gfx_text_centered(g, PP_W / 2, 295, "A:BACKUP  B:CANCEL", g->colors.accent, 1);
        return;
    }

    if (S.show_controls) {
        const char *lines[] = {
            "MIYOO CONTROLS",
            "",
            "L / R         Switch tabs",
            "D-PAD         Navigate / adjust",
            "A             Confirm / activate",
            "B             Back / cancel",
            "X             Context (lap/jump/rename)",
            "Y             Alternate mode / clear",
            "START         Dismiss alarm / VKB OK",
            "SELECT        Delete note/quest/alarm / VKB EN↔AR",
            "VKB           A:key X:space Y:del L2:shift",
            "VKB           L1/R1:cursor  edges wrap",
            "Y on TODAY    Clock/SW/CD/Alarm modes",
            "A on QUEST    Toggle quest complete",
            "L2 / R2       Cal month / Notes / Quest due",
            "SELECT+L/R    Fine-tune lat/lon (0.01)",
            "MENU          Quit PocketPip",
            "",
            "DESKTOP KEYS: Z/X/A/S/Q/W/C/V arrows"
        };
        int nlines = (int)(sizeof(lines) / sizeof(lines[0]));
        int vis = ch / lh;
        if (vis < 1) vis = 1;
        int max_scroll = nlines > vis ? nlines - vis : 0;
        S.ctrl_scroll = ui_clamp(S.ctrl_scroll, 0, max_scroll);
        gfx_clip_set(g, cx, cy, cw, ch);
        for (int i = 0; i < nlines; i++) {
            int y = cy + (i - S.ctrl_scroll) * lh;
            if (y + lh <= cy || y >= cy + ch) continue;
            gfx_text(g, cx + 8, y, lines[i], i == 0 ? g->colors.accent : g->colors.text, 1);
        }
        gfx_clip_clear(g);
        return;
    }

    int bat = -1; bool charging = false;
    storage_battery(&bat, &charging);
    long free_mb = -1, total_mb = -1;
    storage_free_mb(app->storage.data, &free_mb, &total_mb);

    char theme_v[32], font_v[16], font_en_v[16], font_ar_v[16], scan_v[16], vig_v[16], sec_v[8];
    char en_v[8], lang_v[12], mode_v[16], offset_v[24], date_v[64];
    char lat_v[24], lon_v[24], tz_v[24], bat_v[32], stor_v[48], bak_v[48];
    int ar = app->settings.hijri_arabic;
    int fen = app->settings.font_en_px, far = app->settings.font_ar_px;
    if (app->settings.font_size <= 3)
        settings_font_preset_px(app->settings.font_size, &fen, &far);
    snprintf(theme_v, sizeof(theme_v), "%s", theme_name(app->settings.theme));
    if (app->settings.font_size >= 4) snprintf(font_v, sizeof(font_v), "CUSTOM");
    else if (app->settings.font_size == 3) snprintf(font_v, sizeof(font_v), "LARGE");
    else if (app->settings.font_size == 2) snprintf(font_v, sizeof(font_v), "NORMAL");
    else snprintf(font_v, sizeof(font_v), "SMALL");
    if (font_custom(app)) {
        snprintf(font_en_v, sizeof(font_en_v), "%d px", fen);
        snprintf(font_ar_v, sizeof(font_ar_v), "%d px", far);
    } else {
        snprintf(font_en_v, sizeof(font_en_v), "%d (auto)", fen);
        snprintf(font_ar_v, sizeof(font_ar_v), "%d (auto)", far);
    }
    snprintf(scan_v, sizeof(scan_v), "%s", app->settings.scanlines ? "ON" : "OFF");
    snprintf(vig_v, sizeof(vig_v), "%s", app->settings.vignette ? "ON" : "OFF");
    snprintf(sec_v, sizeof(sec_v), "%s", app->settings.show_seconds ? "ON" : "OFF");
    snprintf(en_v, sizeof(en_v), "%s", hijri_on(app) ? "ON" : "OFF");
    if (!hijri_on(app)) {
        snprintf(lang_v, sizeof(lang_v), "-");
        snprintf(mode_v, sizeof(mode_v), "-");
        snprintf(offset_v, sizeof(offset_v), "-");
        snprintf(date_v, sizeof(date_v), "-");
    } else {
        DateYMD today = date_today();
        int thy, thm, thd;
        settings_gregorian_to_hijri(&app->settings, today.y, today.m, today.d, &thy, &thm, &thd);
        snprintf(lang_v, sizeof(lang_v), "%s", ar ? "AR" : "EN");
        snprintf(mode_v, sizeof(mode_v), "%s", app->settings.hijri_manual ? "MANUAL" : "AUTO");
        if (app->settings.hijri_manual) snprintf(offset_v, sizeof(offset_v), "(auto only)");
        else snprintf(offset_v, sizeof(offset_v), "%+d day", app->settings.hijri_offset);
        date_format_hijri(date_v, sizeof(date_v), thy, thm, thd, ar);
    }
    snprintf(lat_v, sizeof(lat_v), "%+.2f", app->settings.latitude);
    snprintf(lon_v, sizeof(lon_v), "%+.2f", app->settings.longitude);
    if (app->settings.tz_auto)
        snprintf(tz_v, sizeof(tz_v), "AUTO");
    else
        snprintf(tz_v, sizeof(tz_v), "UTC%+d", app->settings.tz_hours);
    if (bat < 0) snprintf(bat_v, sizeof(bat_v), "N/A");
    else snprintf(bat_v, sizeof(bat_v), "%d%%%s", bat, charging ? " CHG" : "");
    if (free_mb < 0) snprintf(stor_v, sizeof(stor_v), "N/A");
    else snprintf(stor_v, sizeof(stor_v), "%ld / %ld MB free", free_mb, total_mb);
    if (S.last_backup[0])
        snprintf(bak_v, sizeof(bak_v), "%s", S.last_backup);
    else
        snprintf(bak_v, sizeof(bak_v), "A:EXPORT");

    const char *labels[SYS_COUNT] = {
        "THEME", "FONT SIZE", "ENGLISH PX", "ARABIC PX", "SCANLINES", "VIGNETTE", "SECONDS",
        "ENABLED", "LANGUAGE", "MODE", "OFFSET", "DATE",
        "LATITUDE", "LONGITUDE", "UTC OFFSET",
        "BATTERY", "STORAGE", "BACKUP", "CONTROLS", "ABOUT"
    };
    const char *values[SYS_COUNT] = {
        theme_v, font_v, font_en_v, font_ar_v, scan_v, vig_v, sec_v,
        en_v, lang_v, mode_v, offset_v, date_v,
        lat_v, lon_v, tz_v,
        bat_v, stor_v, bak_v, "VIEW", "v" PP_APP_VERSION
    };

    /* Layout with category headers; map item -> content y (pre-scroll) */
    int y = 0;
    int item_y[SYS_COUNT];
    int sec_y[4];

    sec_y[0] = y;
    y += gap + 4;
    for (int i = SYS_THEME; i <= SYS_SECONDS; i++) {
        item_y[i] = y;
        y += gap;
    }
    y += 6;
    sec_y[1] = y;
    y += gap + 4;
    for (int i = SYS_HIJRI_ENABLE; i <= SYS_HIJRI_DATE; i++) {
        item_y[i] = y;
        y += gap;
    }
    y += 6;
    sec_y[2] = y;
    y += gap + 4;
    for (int i = SYS_LAT; i <= SYS_TZ; i++) {
        item_y[i] = y;
        y += gap;
    }
    y += 6;
    sec_y[3] = y;
    y += gap + 4;
    for (int i = SYS_BATTERY; i <= SYS_ABOUT; i++) {
        item_y[i] = y;
        y += gap;
    }
    int content_h = y;

    /* Keep selection visible */
    int sel_y = item_y[S.sel];
    if (sel_y - S.scroll < 0) S.scroll = sel_y;
    if (sel_y + gap - S.scroll > ch) S.scroll = sel_y + gap - ch;
    if (S.scroll < 0) S.scroll = 0;
    int max_scroll = content_h > ch ? content_h - ch : 0;
    if (S.scroll > max_scroll) S.scroll = max_scroll;

    gfx_clip_set(g, cx, cy, cw, ch);
    draw_section(g, cx, cy + sec_y[0] - S.scroll, "-- DISPLAY --");
    draw_section(g, cx, cy + sec_y[1] - S.scroll, "-- HIJRI --");
    draw_section(g, cx, cy + sec_y[2] - S.scroll, "-- LOCATION --");
    draw_section(g, cx, cy + sec_y[3] - S.scroll, "-- DEVICE --");

    for (int i = 0; i < SYS_COUNT; i++) {
        bool dim = (!hijri_on(app) && i >= SYS_HIJRI_LANG && i <= SYS_HIJRI_DATE)
                || (!font_custom(app) && (i == SYS_FONT_EN || i == SYS_FONT_AR));
        Uint32 save_text = g->colors.text;
        Uint32 save_dim = g->colors.dim;
        if (dim) {
            g->colors.text = g->colors.dim;
            g->colors.dim = g->colors.shadow;
        }
        ui_draw_field(g, cx, cy + item_y[i] - S.scroll, cw - 8, labels[i], values[i], i == S.sel);
        if (dim) {
            g->colors.text = save_text;
            g->colors.dim = save_dim;
        }
    }
    gfx_clip_clear(g);
}

void screen_system_register(ScreenFns *s) {
    s->enter = enter;
    s->leave = leave;
    s->update = update;
    s->draw = draw;
} /* ScreenFns vtable */
