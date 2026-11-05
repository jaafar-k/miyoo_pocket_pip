#include "app.h"
#include "ui.h"
#include "audio.h"

const char *app_tab_hints(TabId tab) {
    switch (tab) {
    case TAB_TIME: return "L/R:TAB  Y:MODE  A:ACTION  X:LAP/EDIT  MENU:QUIT";
    case TAB_CAL: return "L/R:MONTH  Y:G/H  X:JUMP  A:JOURNAL  MENU:QUIT";
    case TAB_JOURNAL: return "A:EDIT  X:SEARCH  Y:TODAY  L/R:DAY  MENU:QUIT";
    case TAB_NOTES: return "L2:PIN  R2:GRP  L/R:FILTER  Y:NEW  SELECT:DEL";
    case TAB_CALC: return "D-PAD:MOVE  A:KEY  Y:CLEAR  X:HISTORY  MENU:QUIT";
    case TAB_SYSTEM: return "UP/DN:ITEM  L/R:VALUE  A:APPLY  MENU:QUIT";
    default: return "MENU:QUIT";
    }
}

void app_apply_theme(App *app) {
    theme_apply(app->settings.theme, app->settings.brightness, &app->theme);
    gfx_set_theme(&app->gfx, &app->theme, app->settings.scanlines);
    gfx_set_fonts(&app->gfx, app->settings.font_size,
                  app->settings.font_en_px, app->settings.font_ar_px);
}

void app_save_settings(App *app) {
    storage_save_settings(&app->storage, &app->settings);
}

bool app_init(App *app, const char *argv0) {
    memset(app, 0, sizeof(*app));
    app->running = true;
    app->tab = TAB_TIME;
    app->focus_date = date_today();

    if (!gfx_init(&app->gfx, "Miyoo PocketPip")) return false;
    if (!audio_init()) {
        fprintf(stderr, "audio init failed (countdown beeps disabled)\n");
    }
    input_init(&app->input);
    if (!storage_init(&app->storage, argv0)) {
        fprintf(stderr, "storage init failed\n");
    }
    storage_load_settings(&app->storage, &app->settings);
    app_apply_theme(app);

    screen_time_register(&app->screens[TAB_TIME]);
    screen_cal_register(&app->screens[TAB_CAL]);
    screen_journal_register(&app->screens[TAB_JOURNAL]);
    screen_notes_register(&app->screens[TAB_NOTES]);
    screen_calc_register(&app->screens[TAB_CALC]);
    screen_system_register(&app->screens[TAB_SYSTEM]);

    for (int i = 0; i < TAB_COUNT; i++) {
        if (app->screens[i].enter) app->screens[i].enter(app);
    }
    return true;
}

void app_shutdown(App *app) {
    app_save_settings(app);
    for (int i = 0; i < TAB_COUNT; i++) {
        if (app->screens[i].leave) app->screens[i].leave(app);
    }
    audio_shutdown();
    gfx_shutdown(&app->gfx);
}

static void update_clock_str(App *app) {
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    date_format_time12(tm->tm_hour, tm->tm_min, tm->tm_sec,
                       app->status_clock, sizeof(app->status_clock));
}

void app_run(App *app) {
    Uint32 last = SDL_GetTicks();
    while (app->running) {
        Uint32 now = SDL_GetTicks();
        Uint32 dt = now - last;
        if (dt < (1000 / PP_FPS)) {
            SDL_Delay((1000 / PP_FPS) - dt);
            now = SDL_GetTicks();
            dt = now - last;
        }
        last = now;
        app->ticks = now;
        update_clock_str(app);

        input_begin_frame(&app->input);
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) app->running = false;
            input_handle_event(&app->input, &ev);
        }
        input_end_frame(&app->input, dt);

        if (app->vkb.active) {
            vkb_update(&app->vkb, &app->input);
        } else {
            if (input_pressed(&app->input, PP_KEY_MENU)) app->running = false;
            bool tabbed = false;
            if (input_pressed(&app->input, PP_KEY_L)) {
                app->tab = (TabId)((app->tab + TAB_COUNT - 1) % TAB_COUNT);
                tabbed = true;
            }
            if (input_pressed(&app->input, PP_KEY_R)) {
                app->tab = (TabId)((app->tab + 1) % TAB_COUNT);
                tabbed = true;
            }
            if (app->open_journal_for_focus) {
                app->open_journal_for_focus = false;
                app->tab = TAB_JOURNAL;
            }
            if (!tabbed && app->screens[app->tab].update)
                app->screens[app->tab].update(app, dt);
        }

        gfx_begin(&app->gfx);
        if (app->screens[app->tab].draw) app->screens[app->tab].draw(app);
        if (app->vkb.active) vkb_draw(&app->gfx, &app->vkb);
        gfx_end(&app->gfx);
    }
}
