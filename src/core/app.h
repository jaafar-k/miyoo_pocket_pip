#ifndef POCKETPIP_APP_H
#define POCKETPIP_APP_H

#include "common.h"
#include "input.h"
#include "gfx.h"
#include "theme.h"
#include "storage.h"
#include "vkb.h"
#include "date_hijri.h"
#include "timekeep.h"

typedef struct App App;

typedef struct {
    void (*enter)(App *app);
    void (*leave)(App *app);
    void (*update)(App *app, Uint32 dt);
    void (*draw)(App *app);
} ScreenFns;

struct App {
    bool running;
    Gfx gfx;
    InputState input;
    Storage storage;
    Settings settings;
    ThemeColors theme;
    Vkb vkb;
    Timekeep timekeep;
    TabId tab;
    ScreenFns screens[TAB_COUNT];
    Uint32 ticks;
    char status_clock[32];
    /* Brief corner tick (e.g. SAVED) — until millis, 0 = idle */
    char status_tick[16];
    Uint32 status_tick_until;
    /* Shared navigation between CAL and JOURNAL */
    DateYMD focus_date;
    bool open_journal_for_focus;
};

bool app_init(App *app, const char *argv0);
void app_shutdown(App *app);
void app_run(App *app);
void app_apply_theme(App *app);
void app_save_settings(App *app);
void app_flash_status(App *app, const char *msg); /* corner tick ~0.9s */
void app_draw_status_tick(App *app);
const char *app_tab_hints(TabId tab);

void screen_time_register(ScreenFns *s);
void screen_cal_register(ScreenFns *s);
void screen_journal_register(ScreenFns *s);
void screen_notes_register(ScreenFns *s);
void screen_quests_register(ScreenFns *s);
void screen_calc_register(ScreenFns *s);
void screen_system_register(ScreenFns *s);

#endif
