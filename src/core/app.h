#ifndef POCKETPIP_APP_H
#define POCKETPIP_APP_H

/*
 * App = the whole program state + game loop.
 *
 * Think of this as a React root that owns providers (gfx, input, storage) and
 * routes to the active "page" (tab/screen). Screens are function tables, not
 * classes — each tab registers enter/leave/update/draw callbacks.
 *
 * Naming you'll see everywhere:
 *   app          — pointer to this god-object; screens receive it every call
 *   app->tab     — which top-level ScreenFns is active (L/R changes this)
 *   app->ticks   — SDL_GetTicks() copied each frame (ms since SDL init)
 *   dt           — "delta time": ms since previous frame (passed into update)
 *   focus_date   — shared Gregorian day between CAL and journal overlay
 *   journal_open — true while journal overlay is up (opened from CAL)
 *   open_journal_for_focus — CAL sets this; app_run opens journal next frame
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

/*
 * Per-tab "vtable". register() functions fill these once at boot.
 * enter/leave can be NULL; update/draw usually aren't.
 */
typedef struct {
    void (*enter)(App *app);              /* became active (also called once at boot) */
    void (*leave)(App *app);              /* left / shutting down — good place to save */
    void (*update)(App *app, Uint32 dt);  /* input + logic; dt = ms since last frame */
    void (*draw)(App *app);               /* paint into the SDL backbuffer */
} ScreenFns;

struct App {
    bool running;           /* false → leave app_run's while-loop */
    Gfx gfx;
    InputState input;
    Storage storage;        /* resolved paths under data/ */
    Settings settings;      /* user prefs; mirrored to settings.cfg */
    ThemeColors theme;      /* RGB palette derived from settings.theme + brightness */
    Vkb vkb;                /* when vkb.active, screens don't get input */
    Timekeep timekeep;      /* stopwatch/countdown/alarms (not UI cursors) */
    TabId tab;
    ScreenFns screens[TAB_COUNT];
    ScreenFns journal;      /* overlay opened from CAL — not in tab bar */
    bool journal_open;
    Uint32 ticks;
    char status_clock[32];  /* header clock text, or alert string while beeping */
    char status_tick[16];   /* short flash like "SAVED" */
    Uint32 status_tick_until; /* app->ticks deadline; 0 / past = hidden */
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
void screen_journal_register(ScreenFns *s); /* overlay, not a tab */
void screen_notes_register(ScreenFns *s);
void screen_quests_register(ScreenFns *s);
void screen_play_register(ScreenFns *s);
bool screen_play_needs_anim(void); /* Snake running — keep 30 FPS */
void screen_util_register(ScreenFns *s);
void screen_system_register(ScreenFns *s);

/* Calculator lives under UTIL (not a top-level tab). */
void calc_enter(App *app);
void calc_leave(App *app);
bool calc_update(App *app, Uint32 dt); /* true → B back to UTIL menu */
void calc_draw(Gfx *g, int py);
const char *calc_hints(void);

#endif
