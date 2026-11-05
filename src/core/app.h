#ifndef POCKETPIP_APP_H
#define POCKETPIP_APP_H

/*
 * App = the whole program state + game loop.
 *
 * Think of this as a React root that owns providers (gfx, input, storage) and
 * routes to the active "page" (tab/screen). Screens are function tables, not
 * classes — each tab registers enter/leave/update/draw callbacks.
 */

#include "common.h"
#include "input.h"
#include "gfx.h"
#include "theme.h"
#include "storage.h"
#include "vkb.h"
#include "date_hijri.h"
#include "timekeep.h"

typedef struct App App;

/* Virtual methods for one tab. NULL callbacks are fine (e.g. no leave cleanup). */
typedef struct {
    void (*enter)(App *app);              /* tab became active (or app booted) */
    void (*leave)(App *app);              /* tab left / app shutting down */
    void (*update)(App *app, Uint32 dt);  /* input + logic; dt = ms since last frame */
    void (*draw)(App *app);               /* paint into the backbuffer */
} ScreenFns;

struct App {
    bool running;           /* false → exit the main loop */
    Gfx gfx;                /* SDL surface + draw helpers */
    InputState input;       /* edge-triggered Miyoo / keyboard map */
    Storage storage;        /* paths under data/ next to the binary */
    Settings settings;      /* theme, Hijri, fonts — mirrored to settings.cfg */
    ThemeColors theme;      /* resolved RGB from settings.theme */
    Vkb vkb;                /* on-screen keyboard overlay (modal when active) */
    Timekeep timekeep;      /* stopwatch / countdown / alert shared across tabs */
    TabId tab;              /* currently visible screen */
    ScreenFns screens[TAB_COUNT];
    Uint32 ticks;           /* SDL_GetTicks() snapshot each frame */
    char status_clock[32];  /* top-bar clock or alert label */
    /* Brief corner tick (e.g. SAVED) — until millis, 0 = idle */
    char status_tick[16];
    Uint32 status_tick_until;
    /* Shared navigation between CAL and JOURNAL (calendar "open day" → journal). */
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

/* Each screen module fills one ScreenFns slot during app_init. */
void screen_time_register(ScreenFns *s);
void screen_cal_register(ScreenFns *s);
void screen_journal_register(ScreenFns *s);
void screen_notes_register(ScreenFns *s);
void screen_quests_register(ScreenFns *s);
void screen_calc_register(ScreenFns *s);
void screen_play_register(ScreenFns *s);
bool screen_play_needs_anim(void); /* Snake running — keep 30 FPS */
void screen_system_register(ScreenFns *s);

#endif
