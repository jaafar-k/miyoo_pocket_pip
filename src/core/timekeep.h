#ifndef POCKETPIP_TIMEKEEP_H
#define POCKETPIP_TIMEKEEP_H

/*
 * Stopwatch + countdown + alarms — data owned by App, UI owned by TIME screen.
 *
 * Prefix cheat-sheet:
 *   sw_*  — stopwatch
 *   cd_*  — countdown
 *   alert — something is beeping until START (or timeout) dismisses it
 *
 * Why both cd_deadline_tick and cd_deadline_unix?
 *   tick  = SDL_GetTicks() based (precise while the app is open)
 *   unix  = wall-clock time_t so a relaunch can resume an in-progress countdown
 *
 * sw_acc + sw_start: while running, elapsed = sw_acc + (now - sw_start).
 * Pausing folds (now - sw_start) into sw_acc and clears the running flag.
 */

#include "common.h"
#include "storage.h"

#define PP_MAX_ALARMS 8

typedef enum {
    TK_ALERT_NONE = 0,
    TK_ALERT_COUNTDOWN,
    TK_ALERT_ALARM
} TkAlert;

typedef struct {
    int hour; /* 0..23 */
    int min;  /* 0..59 */
    int enabled;
    int last_fired_ymd; /* YYYYMMDD of last fire; 0 = never (prevents all-day spam) */
} TkAlarm;

typedef struct {
    bool sw_running;
    Uint32 sw_acc;       /* accumulated ms while paused / between resumes */
    Uint32 sw_start;     /* SDL tick when we last pressed start */
    Uint32 laps[PP_MAX_LAPS];
    int lap_count;

    int cd_h, cd_m, cd_s; /* editor fields (what you set before Start) */
    int cd_edit;          /* which field L/R adjusts: 0=h 1=m 2=s */
    int cd_preset;        /* 0..2 = named preset, 3 = custom numbers */
    bool cd_running;
    Uint32 cd_left_ms;         /* remaining when paused / just finished */
    Uint32 cd_deadline_tick;   /* SDL ticks target while running */
    time_t cd_deadline_unix;   /* wall-clock target for relaunch */

    TkAlarm alarms[PP_MAX_ALARMS];
    int alarm_count;

    TkAlert alert;
    int alert_alarm_idx;    /* which alarms[] entry fired (−1 for countdown) */
    Uint32 alert_started;
    Uint32 alert_last_beep;
} Timekeep;

void timekeep_init(Timekeep *tk);
void timekeep_load(Timekeep *tk, Storage *st);
void timekeep_save(Timekeep *tk, Storage *st);

void timekeep_tick(Timekeep *tk, Uint32 ticks);

Uint32 timekeep_sw_ms(const Timekeep *tk, Uint32 ticks);
void timekeep_sw_start_stop(Timekeep *tk, Uint32 ticks);
void timekeep_sw_reset(Timekeep *tk);
void timekeep_sw_lap(Timekeep *tk, Uint32 ticks);

void timekeep_cd_apply_preset(Timekeep *tk, int idx);
void timekeep_cd_mark_custom(Timekeep *tk);
void timekeep_cd_start(Timekeep *tk, Uint32 ticks);
void timekeep_cd_pause(Timekeep *tk, Uint32 ticks);
void timekeep_cd_reset(Timekeep *tk);

int timekeep_alarm_add(Timekeep *tk, int hour, int min);
void timekeep_alarm_delete(Timekeep *tk, int idx);
void timekeep_alarm_toggle(Timekeep *tk, int idx);

void timekeep_dismiss_alert(Timekeep *tk);
const char *timekeep_alert_label(const Timekeep *tk);

#endif
