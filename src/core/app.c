/*
 * App lifecycle + main loop.
 *
 * Frame pipeline:
 *   1. Poll SDL events → InputState
 *   2. If VKB open: only the keyboard gets input; else handle global L/R tabs + screen update
 *   3. Draw + Flip only when something changed or animation is active
 *   4. Cap to PP_FPS while animating; sleep longer (PP_IDLE_MS) when static
 */
#include "app.h"
#include "ui.h"
#include "audio.h"

/* Hint strip under the chrome — kept in sync with README controls. */
const char *app_tab_hints(TabId tab) {
    switch (tab) {
    case TAB_TIME: return "L/R:TAB  Y:MODE  A:ACTION  X:LAP/ADD  START:DISMISS  MENU:QUIT";
    case TAB_CAL: return "L2/R2:MONTH  Y:G/H  X:JUMP  A:JOURNAL  MENU:QUIT";
    case TAB_NOTES: return "L2:PIN  R2:GRP  L/R:FILTER  Y:NEW  SELECT:DEL";
    case TAB_QUESTS: return "A:TOGGLE  Y:NEW  X:EDIT  R2:DUE  SELECT:DEL  L2:CLR DONE  L/R:TAB";
    case TAB_PLAY: return "UP/DN:ITEM  A:PLAY  B:BACK  MENU:QUIT";
    case TAB_UTIL: return "UP/DN:ITEM  A:OPEN  B:BACK  MENU:QUIT";
    case TAB_SYSTEM: return "UP/DN:ITEM  L/R:VALUE  A:APPLY  MENU:QUIT";
    default: return "MENU:QUIT";
    }
}

/* Rebuild ThemeColors + push scanlines/fonts into Gfx after a SYS change. */
void app_apply_theme(App *app) {
    theme_apply(app->settings.theme, &app->theme);
    gfx_set_theme(&app->gfx, &app->theme, app->settings.scanlines, app->settings.vignette);
    gfx_set_fonts(&app->gfx, app->settings.font_size,
                  app->settings.font_en_px, app->settings.font_ar_px);
}

void app_save_settings(App *app) {
    storage_save_settings(&app->storage, &app->settings);
}

/* Show a short Pip-Boy-style flash (SAVED, etc.) in the top-right corner. */
void app_flash_status(App *app, const char *msg) {
    if (!msg || !msg[0]) {
        app->status_tick[0] = 0;
        app->status_tick_until = 0;
        return;
    }
    snprintf(app->status_tick, sizeof(app->status_tick), "%s", msg);
    app->status_tick_until = app->ticks + 900; /* ~0.9s */
}

/* Draw a short status tick in the top-right corner. */
void app_draw_status_tick(App *app) {
    if (!app->status_tick[0] || app->ticks >= app->status_tick_until) {
        if (app->ticks >= app->status_tick_until) app->status_tick[0] = 0;
        return;
    }
    /* Blink off every other ~150ms for a terminal flash feel. */
    if (((app->status_tick_until - app->ticks) / 150) & 1) return;

    Gfx *g = &app->gfx;
    /* Temporarily bump font so the tick stays readable regardless of SYS size. */
    int saved_scale = g->font_scale, saved_en = g->en_px, saved_ar = g->ar_px;
    gfx_set_fonts(g, 2, 12, 30);
    int tw = gfx_text_w(g, app->status_tick, 1);
    int x = PP_W - tw - 10;
    int y = 6;
    gfx_fill(g, x - 4, y - 2, tw + 8, gfx_line_h(g), g->colors.panel);
    gfx_rect(g, x - 4, y - 2, tw + 8, gfx_line_h(g), g->colors.accent);
    gfx_text(g, x, y, app->status_tick, g->colors.accent, 1);
    gfx_set_fonts(g, saved_scale, saved_en, saved_ar);
}

bool app_init(App *app, const char *argv0) {
    memset(app, 0, sizeof(*app));
    app->running = true;
    app->tab = TAB_TIME;
    app->focus_date = date_today();

    if (!gfx_init(&app->gfx, "Miyoo PocketPip")) return false;
    if (!audio_init()) {
        /* Non-fatal: device still usable without countdown beeps. */
        fprintf(stderr, "audio init failed (countdown beeps disabled)\n");
    }
    input_init(&app->input);
    if (!storage_init(&app->storage, argv0)) {
        fprintf(stderr, "storage init failed\n");
    }
    storage_load_settings(&app->storage, &app->settings);
    timekeep_load(&app->timekeep, &app->storage);
    app_apply_theme(app);

    /* Wire tab ids → screen modules (order must match TabId enum). */
    screen_time_register(&app->screens[TAB_TIME]);
    screen_cal_register(&app->screens[TAB_CAL]);
    screen_notes_register(&app->screens[TAB_NOTES]);
    screen_quests_register(&app->screens[TAB_QUESTS]);
    screen_play_register(&app->screens[TAB_PLAY]);
    screen_util_register(&app->screens[TAB_UTIL]);
    screen_system_register(&app->screens[TAB_SYSTEM]);
    screen_journal_register(&app->journal);

    /* enter() all tabs once so they can load files / cache lists up front. */
    for (int i = 0; i < TAB_COUNT; i++) {
        if (app->screens[i].enter) app->screens[i].enter(app);
    }
    return true;
}

void app_shutdown(App *app) {
    app_save_settings(app);
    timekeep_save(&app->timekeep, &app->storage);
    if (app->journal_open && app->journal.leave) app->journal.leave(app);
    for (int i = 0; i < TAB_COUNT; i++) {
        if (app->screens[i].leave) app->screens[i].leave(app);
    }
    audio_shutdown();
    gfx_shutdown(&app->gfx);
}

/* Status-bar clock text; while an alarm/countdown fires, show that label instead. */
static void update_clock_str(App *app) {
    const char *alert = timekeep_alert_label(&app->timekeep);
    if (alert) {
        snprintf(app->status_clock, sizeof(app->status_clock), "%s", alert);
        return;
    }
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    date_format_time12(tm->tm_hour, tm->tm_min, tm->tm_sec,
                       app->settings.show_seconds,
                       app->status_clock, sizeof(app->status_clock));
}

/* Fallout-style termlink boot: ROBCO line → POCKETPIP version → tabs. */
static void draw_boot_splash(Gfx *g, int phase) {
    int saved_scale = g->font_scale, saved_en = g->en_px, saved_ar = g->ar_px;
    gfx_set_fonts(g, 2, 12, 30);
    gfx_clear(g, g->colors.bg);
    gfx_rect(g, 0, 0, PP_W, PP_H, g->colors.border);
    gfx_rect(g, 2, 2, PP_W - 4, PP_H - 4, g->colors.dim);

    int cy = PP_H / 2 - gfx_line_h(g);
    if (phase == 0) {
        gfx_text_centered(g, PP_W / 2, cy - 10,
                          "ROBCO INDUSTRIES (TM) TERMLINK PROTOCOL",
                          g->colors.accent, 1);
        gfx_text_centered(g, PP_W / 2, cy + gfx_line_h(g) + 4,
                          ">_", g->colors.text, 1);
    } else {
        char line[48];
        snprintf(line, sizeof(line), "POCKETPIP v%s", PP_APP_VERSION);
        gfx_text_centered(g, PP_W / 2, cy - 10, line, g->colors.accent, 1);
        gfx_text_centered(g, PP_W / 2, cy + gfx_line_h(g) + 4,
                          "INITIALIZING...", g->colors.dim, 1);
    }
    gfx_set_fonts(g, saved_scale, saved_en, saved_ar);
}

static bool boot_splash_skip(const InputState *in) {
    return input_pressed(in, PP_KEY_A) || input_pressed(in, PP_KEY_B) ||
           input_pressed(in, PP_KEY_X) || input_pressed(in, PP_KEY_Y) ||
           input_pressed(in, PP_KEY_START) || input_pressed(in, PP_KEY_SELECT);
}

/* Shared FPS limiter used by boot/quit splash mini-loops. */
static void splash_frame_delay(Uint32 *last, Uint32 *now, Uint32 *dt) {
    *now = SDL_GetTicks();
    *dt = *now - *last;
    if (*dt < (1000 / PP_FPS)) {
        SDL_Delay((1000 / PP_FPS) - *dt);
        *now = SDL_GetTicks();
        *dt = *now - *last;
    }
    *last = *now;
}

static void app_boot_splash(App *app) {
    enum { PHASE_MS = 500, PHASES = 2 };
    Uint32 phase_start = SDL_GetTicks();
    int phase = 0;
    Uint32 last = phase_start;

    while (app->running && phase < PHASES) {
        Uint32 now, dt;
        splash_frame_delay(&last, &now, &dt);
        app->ticks = now;

        input_begin_frame(&app->input);
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) app->running = false;
            input_handle_event(&app->input, &ev);
        }
        input_end_frame(&app->input, dt);

        if (input_pressed(&app->input, PP_KEY_MENU)) {
            app->running = false;
            break;
        }
        /* Any face button skips the current phase early. */
        if (boot_splash_skip(&app->input) || (now - phase_start) >= PHASE_MS) {
            phase++;
            phase_start = now;
            if (phase >= PHASES) break;
        }

        gfx_begin(&app->gfx);
        draw_boot_splash(&app->gfx, phase);
        gfx_end(&app->gfx);
    }
}

/* Fallout-style halt: SYSTEM HALTED / POWERING DOWN… then exit. */
static void draw_quit_splash(Gfx *g) {
    int saved_scale = g->font_scale, saved_en = g->en_px, saved_ar = g->ar_px;
    gfx_set_fonts(g, 2, 12, 30);
    gfx_clear(g, g->colors.bg);
    gfx_rect(g, 0, 0, PP_W, PP_H, g->colors.border);
    gfx_rect(g, 2, 2, PP_W - 4, PP_H - 4, g->colors.dim);

    int cy = PP_H / 2 - gfx_line_h(g);
    gfx_text_centered(g, PP_W / 2, cy - 10, "SYSTEM HALTED", g->colors.accent, 1);
    gfx_text_centered(g, PP_W / 2, cy + gfx_line_h(g) + 4,
                      "POWERING DOWN...", g->colors.dim, 1);
    gfx_set_fonts(g, saved_scale, saved_en, saved_ar);
}

static void app_quit_splash(App *app) {
    enum { HOLD_MS = 700 };
    Uint32 start = SDL_GetTicks();
    Uint32 last = start;

    while ((SDL_GetTicks() - start) < HOLD_MS) {
        Uint32 now, dt;
        splash_frame_delay(&last, &now, &dt);
        app->ticks = now;

        input_begin_frame(&app->input);
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            /* Already quitting — drain events, ignore further quit spam. */
            input_handle_event(&app->input, &ev);
        }
        input_end_frame(&app->input, dt);
        if (boot_splash_skip(&app->input) ||
            input_pressed(&app->input, PP_KEY_MENU))
            break;

        gfx_begin(&app->gfx);
        draw_quit_splash(&app->gfx);
        gfx_end(&app->gfx);
    }
}

/* Continuous paint at PP_FPS — marquees, timers, alerts, Snake. */
static bool app_needs_anim(const App *app) {
    if (app->timekeep.alert != TK_ALERT_NONE) return true;
    if (app->status_tick[0] && app->ticks < app->status_tick_until) return true;
    if (app->tab == TAB_TIME) return true; /* wird/hadith marquee + live clock */
    if (app->tab == TAB_PLAY && screen_play_needs_anim()) return true;
    return false;
}

void app_run(App *app) {
    app_boot_splash(app);
    Uint32 last = SDL_GetTicks();
    bool force_draw = true; /* paint once after splash */
    while (app->running) {
        Uint32 now = SDL_GetTicks();
        Uint32 dt = now - last;
        if (dt < 1) dt = 1;
        last = now;
        app->ticks = now;

        char prev_clock[32];
        snprintf(prev_clock, sizeof(prev_clock), "%s", app->status_clock);
        bool prev_vkb = app->vkb.active;
        TabId prev_tab = app->tab;
        bool prev_journal = app->journal_open;
        TkAlert prev_alert = app->timekeep.alert;

        timekeep_tick(&app->timekeep, app->ticks);
        update_clock_str(app);

        /* --- input: SDL events → edge-triggered bits --- */
        input_begin_frame(&app->input);
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) app->running = false;
            input_handle_event(&app->input, &ev);
        }
        input_end_frame(&app->input, dt);

        /* VKB is modal: screens don't see presses while it's up. */
        if (app->vkb.active) {
            vkb_update(&app->vkb, &app->input);
        } else {
            if (input_pressed(&app->input, PP_KEY_MENU)) app->running = false;
            bool skip_update = false;
            /* START dismisses alarm/countdown alert from any tab. */
            if (app->timekeep.alert != TK_ALERT_NONE &&
                input_pressed(&app->input, PP_KEY_START)) {
                timekeep_dismiss_alert(&app->timekeep);
                skip_update = true;
            }
            /* L/R cycle tabs (journal overlay keeps L/R for day nav). */
            if (!app->journal_open) {
                if (input_pressed(&app->input, PP_KEY_L)) {
                    app->tab = (TabId)((app->tab + TAB_COUNT - 1) % TAB_COUNT);
                    skip_update = true;
                }
                if (input_pressed(&app->input, PP_KEY_R)) {
                    app->tab = (TabId)((app->tab + 1) % TAB_COUNT);
                    skip_update = true;
                }
            }
            /* CAL sets this flag + focus_date; open journal overlay. */
            if (app->open_journal_for_focus) {
                app->open_journal_for_focus = false;
                app->tab = TAB_CAL;
                if (app->journal.enter) app->journal.enter(app);
                app->journal_open = true;
            }
            if (!skip_update) {
                if (app->journal_open) {
                    if (app->journal.update) app->journal.update(app, dt);
                } else if (app->screens[app->tab].update) {
                    app->screens[app->tab].update(app, dt);
                }
            }
        }

        bool anim = app_needs_anim(app);
        bool dirty = force_draw || anim || input_any_edge(&app->input)
            || prev_tab != app->tab
            || prev_journal != app->journal_open
            || prev_vkb != app->vkb.active
            || prev_alert != app->timekeep.alert
            || strcmp(prev_clock, app->status_clock) != 0;

        if (dirty) {
            gfx_begin(&app->gfx);
            if (app->journal_open) {
                if (app->journal.draw) app->journal.draw(app);
            } else if (app->screens[app->tab].draw) {
                app->screens[app->tab].draw(app);
            }
            if (app->vkb.active) vkb_draw(&app->gfx, &app->vkb);
            app_draw_status_tick(app);
            gfx_end(&app->gfx);
            force_draw = false;
        }

        /* Pace: full FPS while animating; longer sleep when the screen is static. */
        Uint32 target = anim ? (Uint32)(1000 / PP_FPS) : (Uint32)PP_IDLE_MS;
        Uint32 elapsed = SDL_GetTicks() - now;
        if (elapsed < target) SDL_Delay(target - elapsed);
    }
    app_quit_splash(app);
}
