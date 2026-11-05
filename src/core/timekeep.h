#ifndef POCKETPIP_TIMEKEEP_H
#define POCKETPIP_TIMEKEEP_H

/*
 * Stopwatch + countdown + alarms — shared across tabs (owned by App).
 *
 * TIME screen is the UI; this module owns the timers so switching tabs doesn't
 * pause them. Persistence (timekeep.cfg) bridges app relaunch via wall-clock
 * deadlines where needed.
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
    int last_fired_ymd; /* YYYYMMDD; 0 = never — avoids re-firing all day */
} TkAlarm;

typedef struct {
    /* Stopwatch — lives across tabs; wall-clock bridges relaunch. */
    bool sw_running;
    Uint32 sw_acc;       /* ms when paused / folded */
    Uint32 sw_start;     /* SDL tick at last resume */
    Uint32 laps[PP_MAX_LAPS];
    int lap_count;

    /* Countdown */
    int cd_h, cd_m, cd_s;
    int cd_edit;   /* 0=h 1=m 2=s */
    int cd_preset; /* 0..2 presets, 3=custom */
    bool cd_running;
    Uint32 cd_left_ms;
    Uint32 cd_deadline_tick; /* SDL ticks when left hits 0 */
    time_t cd_deadline_unix; /* wall clock for relaunch */

    /* Alarms */
    TkAlarm alarms[PP_MAX_ALARMS];
    int alarm_count;

    /* Active alert (beep + chrome flash); START dismisses, or auto after 20s */
    TkAlert alert;
    int alert_alarm_idx;
    Uint32 alert_started;   /* SDL ticks when alert fired */
    Uint32 alert_last_beep;
} Timekeep;

void timekeep_init(Timekeep *tk);
void timekeep_load(Timekeep *tk, Storage *st);
void timekeep_save(Timekeep *tk, Storage *st);

/* Advance countdown / poll alarms. Call every frame from the app loop. */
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
