#include "../core/app.h"
#include "../core/ui.h"

typedef enum {
    SYS_THEME = 0,
    SYS_BRIGHT,
    SYS_SCAN,
    SYS_HIJRI,
    SYS_BATTERY,
    SYS_STORAGE,
    SYS_CONTROLS,
    SYS_ABOUT,
    SYS_COUNT
} SysItem;

static struct {
    int sel;
    bool show_controls;
} S;

static void enter(App *app) {
    (void)app;
    memset(&S, 0, sizeof(S));
}

static void leave(App *app) {
    app_save_settings(app);
}

static void update(App *app, Uint32 dt) {
    (void)dt;
    if (S.show_controls) {
        if (input_pressed(&app->input, PP_KEY_B) || input_pressed(&app->input, PP_KEY_A))
            S.show_controls = false;
        return;
    }
    if (input_repeat(&app->input, PP_KEY_UP)) S.sel = (S.sel + SYS_COUNT - 1) % SYS_COUNT;
    if (input_repeat(&app->input, PP_KEY_DOWN)) S.sel = (S.sel + 1) % SYS_COUNT;

    if (input_repeat(&app->input, PP_KEY_LEFT) || input_repeat(&app->input, PP_KEY_RIGHT)) {
        int dir = input_repeat(&app->input, PP_KEY_RIGHT) ? 1 : -1;
        switch (S.sel) {
        case SYS_THEME:
            app->settings.theme = (ThemeId)((app->settings.theme + THEME_COUNT + dir) % THEME_COUNT);
            app_apply_theme(app);
            break;
        case SYS_BRIGHT:
            app->settings.brightness = ui_clamp(app->settings.brightness + dir * 5, 50, 100);
            app_apply_theme(app);
            break;
        case SYS_SCAN:
            app->settings.scanlines = app->settings.scanlines ? 0 : 1;
            app_apply_theme(app);
            break;
        case SYS_HIJRI:
            app->settings.hijri_offset = ui_clamp(app->settings.hijri_offset + dir, -3, 3);
            break;
        default: break;
        }
        app_save_settings(app);
    }

    if (input_pressed(&app->input, PP_KEY_A)) {
        if (S.sel == SYS_CONTROLS) S.show_controls = true;
        if (S.sel == SYS_SCAN) {
            app->settings.scanlines = app->settings.scanlines ? 0 : 1;
            app_apply_theme(app);
            app_save_settings(app);
        }
    }
}

static void draw(App *app) {
    Gfx *g = &app->gfx;
    ui_draw_chrome(g, "POCKETPIP // SYSTEM", app->tab, app->status_clock, app_tab_hints(app->tab));
    gfx_panel(g, 24, 50, PP_W - 48, 380);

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
            "START         Keyboard OK / search",
            "SELECT        Delete confirm (notes)",
            "L2 / R2       Calendar month prev/next",
            "MENU          Quit PocketPip",
            "",
            "DESKTOP KEYS: Z/X/A/S/Q/W/C/V arrows"
        };
        for (int i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); i++) {
            gfx_text(g, 60, 70 + i * 14, lines[i], i == 0 ? g->colors.accent : g->colors.text, 1);
        }
        return;
    }

    int bat = -1; bool charging = false;
    storage_battery(&bat, &charging);
    long free_mb = -1, total_mb = -1;
    storage_free_mb(app->storage.data, &free_mb, &total_mb);

    char theme_v[32], bright_v[32], scan_v[16], hijri_v[16], bat_v[32], stor_v[48];
    snprintf(theme_v, sizeof(theme_v), "%s", theme_name(app->settings.theme));
    snprintf(bright_v, sizeof(bright_v), "%d%%", app->settings.brightness);
    snprintf(scan_v, sizeof(scan_v), "%s", app->settings.scanlines ? "ON" : "OFF");
    snprintf(hijri_v, sizeof(hijri_v), "%+d day", app->settings.hijri_offset);
    if (bat < 0) snprintf(bat_v, sizeof(bat_v), "N/A");
    else snprintf(bat_v, sizeof(bat_v), "%d%%%s", bat, charging ? " CHG" : "");
    if (free_mb < 0) snprintf(stor_v, sizeof(stor_v), "N/A");
    else snprintf(stor_v, sizeof(stor_v), "%ld / %ld MB free", free_mb, total_mb);

    const char *labels[SYS_COUNT] = {
        "THEME", "BRIGHTNESS", "SCANLINES", "HIJRI OFFSET",
        "BATTERY", "STORAGE", "CONTROLS", "ABOUT"
    };
    const char *values[SYS_COUNT] = {
        theme_v, bright_v, scan_v, hijri_v, bat_v, stor_v, "VIEW", "v1.0"
    };

    gfx_text(g, 48, 70, "SETTINGS", g->colors.accent, 1);
    for (int i = 0; i < SYS_COUNT; i++) {
        ui_draw_field(g, 48, 100 + i * 28, PP_W - 120, labels[i], values[i], i == S.sel);
    }

    gfx_text(g, 48, 360, "RobCo Industries (TM) 64k RAM System", g->colors.dim, 1);
    gfx_text(g, 48, 376, "Miyoo Mini / OnionOS personal terminal", g->colors.dim, 1);
}

void screen_system_register(ScreenFns *s) {
    s->enter = enter;
    s->leave = leave;
    s->update = update;
    s->draw = draw;
}
