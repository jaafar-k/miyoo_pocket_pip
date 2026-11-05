/*
 * Timer engine for TIME tab (and global START-to-dismiss alerts).
 *
 * Stopwatch: accumulate SDL ticks while running.
 * Countdown: store a deadline tick (+ unix time so relaunch can resume).
 * Alarms: each frame compare local clock; fire once per calendar day.
 */
#include "timekeep.h"
#include "audio.h"

static const struct { int h, m, s; } CD_PRESETS[] = {
    { 0, 10, 0 },
    { 0, 30, 0 },
    { 1,  0, 0 },
};
static const int CD_PRESET_COUNT = 3;

static void join_timekeep_path(Storage *st, char *out, size_t n) {
    snprintf(out, n, "%s%ctimekeep.cfg", st->data, PATH_SEP);
}

static void fire_alert(Timekeep *tk, TkAlert kind, int alarm_idx, Uint32 ticks) {
    tk->alert = kind;
    tk->alert_alarm_idx = alarm_idx;
    tk->alert_started = ticks;
    tk->alert_last_beep = ticks;
    audio_beep_done();
}

void timekeep_init(Timekeep *tk) {
    memset(tk, 0, sizeof(*tk));
    timekeep_cd_apply_preset(tk, 0);
}

void timekeep_cd_apply_preset(Timekeep *tk, int idx) {
    if (idx < 0 || idx >= CD_PRESET_COUNT) return;
    tk->cd_preset = idx;
    tk->cd_h = CD_PRESETS[idx].h;
    tk->cd_m = CD_PRESETS[idx].m;
    tk->cd_s = CD_PRESETS[idx].s;
    tk->cd_edit = 1;
}

void timekeep_cd_mark_custom(Timekeep *tk) {
    tk->cd_preset = CD_PRESET_COUNT;
}

Uint32 timekeep_sw_ms(const Timekeep *tk, Uint32 ticks) {
    if (!tk->sw_running) return tk->sw_acc;
    return tk->sw_acc + (ticks - tk->sw_start);
}

void timekeep_sw_start_stop(Timekeep *tk, Uint32 ticks) {
    if (tk->sw_running) {
        tk->sw_acc = timekeep_sw_ms(tk, ticks);
        tk->sw_running = false;
    } else {
        tk->sw_start = ticks;
        tk->sw_running = true;
    }
}

void timekeep_sw_reset(Timekeep *tk) {
    tk->sw_running = false;
    tk->sw_acc = 0;
    tk->sw_start = 0;
    tk->lap_count = 0;
}

void timekeep_sw_lap(Timekeep *tk, Uint32 ticks) {
    if (!tk->sw_running) return;
    if (tk->lap_count < PP_MAX_LAPS)
        tk->laps[tk->lap_count++] = timekeep_sw_ms(tk, ticks);
}

void timekeep_cd_start(Timekeep *tk, Uint32 ticks) {
    Uint32 ms = (Uint32)((tk->cd_h * 3600 + tk->cd_m * 60 + tk->cd_s) * 1000);
    if (ms == 0) return;
    tk->cd_left_ms = ms;
    tk->cd_running = true;
    tk->cd_deadline_tick = ticks + ms;
    tk->cd_deadline_unix = time(NULL) + (time_t)(ms / 1000);
    if (tk->alert == TK_ALERT_COUNTDOWN) timekeep_dismiss_alert(tk);
}

void timekeep_cd_pause(Timekeep *tk, Uint32 ticks) {
    if (!tk->cd_running) return;
    if (ticks >= tk->cd_deadline_tick) tk->cd_left_ms = 0;
    else tk->cd_left_ms = tk->cd_deadline_tick - ticks;
    tk->cd_running = false;
    tk->cd_deadline_unix = 0;
}

void timekeep_cd_reset(Timekeep *tk) {
    tk->cd_running = false;
    tk->cd_left_ms = (Uint32)((tk->cd_h * 3600 + tk->cd_m * 60 + tk->cd_s) * 1000);
    tk->cd_deadline_unix = 0;
    if (tk->alert == TK_ALERT_COUNTDOWN) timekeep_dismiss_alert(tk);
}

int timekeep_alarm_add(Timekeep *tk, int hour, int min) {
    if (tk->alarm_count >= PP_MAX_ALARMS) return -1;
    int i = tk->alarm_count++;
    tk->alarms[i].hour = hour % 24;
    tk->alarms[i].min = min % 60;
    tk->alarms[i].enabled = 1;
    tk->alarms[i].last_fired_ymd = 0;
    return i;
}

void timekeep_alarm_delete(Timekeep *tk, int idx) {
    if (idx < 0 || idx >= tk->alarm_count) return;
    for (int i = idx; i < tk->alarm_count - 1; i++)
        tk->alarms[i] = tk->alarms[i + 1];
    tk->alarm_count--;
    if (tk->alert == TK_ALERT_ALARM && tk->alert_alarm_idx == idx)
        timekeep_dismiss_alert(tk);
    else if (tk->alert == TK_ALERT_ALARM && tk->alert_alarm_idx > idx)
        tk->alert_alarm_idx--;
}

void timekeep_alarm_toggle(Timekeep *tk, int idx) {
    if (idx < 0 || idx >= tk->alarm_count) return;
    tk->alarms[idx].enabled = !tk->alarms[idx].enabled;
}

void timekeep_dismiss_alert(Timekeep *tk) {
    if (tk->alert == TK_ALERT_COUNTDOWN) {
        /* Restore editor to the last set duration. */
        tk->cd_left_ms = (Uint32)((tk->cd_h * 3600 + tk->cd_m * 60 + tk->cd_s) * 1000);
    }
    tk->alert = TK_ALERT_NONE;
    tk->alert_alarm_idx = -1;
    tk->alert_started = 0;
    tk->alert_last_beep = 0;
}

const char *timekeep_alert_label(const Timekeep *tk) {
    if (tk->alert == TK_ALERT_COUNTDOWN) return "!! COUNTDOWN !!";
    if (tk->alert == TK_ALERT_ALARM) return "!! ALARM !!";
    return NULL;
}

void timekeep_tick(Timekeep *tk, Uint32 ticks) {
    /* Countdown: SDL deadline while running (works off TIME tab). */
    if (tk->cd_running) {
        if (ticks >= tk->cd_deadline_tick) {
            tk->cd_left_ms = 0;
            tk->cd_running = false;
            tk->cd_deadline_unix = 0;
            if (tk->alert == TK_ALERT_NONE)
                fire_alert(tk, TK_ALERT_COUNTDOWN, -1, ticks);
        } else {
            tk->cd_left_ms = tk->cd_deadline_tick - ticks;
        }
    }

    /* Alarms: fire once per calendar day when HH:MM matches. */
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    if (tm) {
        int ymd = (tm->tm_year + 1900) * 10000 + (tm->tm_mon + 1) * 100 + tm->tm_mday;
        for (int i = 0; i < tk->alarm_count; i++) {
            TkAlarm *a = &tk->alarms[i];
            if (!a->enabled) continue;
            if (a->hour != tm->tm_hour || a->min != tm->tm_min) continue;
            if (a->last_fired_ymd == ymd) continue;
            a->last_fired_ymd = ymd;
            if (tk->alert == TK_ALERT_NONE)
                fire_alert(tk, TK_ALERT_ALARM, i, ticks);
        }
    }

    if (tk->alert == TK_ALERT_NONE) return;

    /* Auto-dismiss after 20s if START wasn't pressed. */
    if (ticks - tk->alert_started >= 20000) {
        timekeep_dismiss_alert(tk);
        return;
    }
    /* Re-beep while alert is active (~every 4s). */
    if (ticks - tk->alert_last_beep >= 4000) {
        tk->alert_last_beep = ticks;
        audio_beep_done();
    }
}

void timekeep_load(Timekeep *tk, Storage *st) {
    timekeep_init(tk);
    char path[PP_MAX_PATH];
    join_timekeep_path(st, path, sizeof(path));
    FILE *f = fopen(path, "r");
    if (!f) return;

    char line[160];
    Uint32 sw_acc = 0;
    int sw_running = 0;
    long sw_resume_unix = 0;
    int cd_running = 0;
    long cd_deadline_unix = 0;
    int cd_h = 0, cd_m = 10, cd_s = 0, cd_preset = 0;

    while (fgets(line, sizeof(line), f)) {
        int a, b, c, d;
        long lv;
        unsigned long ul;
        if (sscanf(line, "sw_running=%d", &a) == 1) sw_running = a ? 1 : 0;
        else if (sscanf(line, "sw_acc=%lu", &ul) == 1) sw_acc = (Uint32)ul;
        else if (sscanf(line, "sw_resume_unix=%ld", &lv) == 1) sw_resume_unix = lv;
        else if (sscanf(line, "sw_lap=%lu", &ul) == 1) {
            if (tk->lap_count < PP_MAX_LAPS)
                tk->laps[tk->lap_count++] = (Uint32)ul;
        } else if (sscanf(line, "cd_h=%d", &a) == 1) cd_h = a;
        else if (sscanf(line, "cd_m=%d", &a) == 1) cd_m = a;
        else if (sscanf(line, "cd_s=%d", &a) == 1) cd_s = a;
        else if (sscanf(line, "cd_preset=%d", &a) == 1) cd_preset = a;
        else if (sscanf(line, "cd_running=%d", &a) == 1) cd_running = a ? 1 : 0;
        else if (sscanf(line, "cd_deadline_unix=%ld", &lv) == 1) cd_deadline_unix = lv;
        else if (sscanf(line, "alarm=%d:%d:%d:%d", &a, &b, &c, &d) == 4) {
            if (tk->alarm_count < PP_MAX_ALARMS) {
                TkAlarm *al = &tk->alarms[tk->alarm_count++];
                al->hour = a % 24;
                al->min = b % 60;
                al->enabled = c ? 1 : 0;
                al->last_fired_ymd = d;
            }
        } else if (sscanf(line, "alarm=%d:%d:%d", &a, &b, &c) == 3) {
            if (tk->alarm_count < PP_MAX_ALARMS) {
                TkAlarm *al = &tk->alarms[tk->alarm_count++];
                al->hour = a % 24;
                al->min = b % 60;
                al->enabled = c ? 1 : 0;
                al->last_fired_ymd = 0;
            }
        }
    }
    fclose(f);

    tk->cd_h = cd_h; tk->cd_m = cd_m; tk->cd_s = cd_s;
    tk->cd_preset = cd_preset;
    tk->cd_edit = 1;
    tk->cd_left_ms = (Uint32)((cd_h * 3600 + cd_m * 60 + cd_s) * 1000);

    Uint32 now_ticks = SDL_GetTicks();
    time_t now = time(NULL);

    /* Restore stopwatch; fold wall-clock elapsed if it was running. */
    tk->sw_acc = sw_acc;
    tk->sw_running = false;
    if (sw_running) {
        if (sw_resume_unix > 0 && now > (time_t)sw_resume_unix) {
            unsigned long long extra = (unsigned long long)(now - (time_t)sw_resume_unix) * 1000ull;
            if (extra > 0xFFFFFFFFull) extra = 0xFFFFFFFFull;
            unsigned long long sum = (unsigned long long)tk->sw_acc + extra;
            tk->sw_acc = sum > 0xFFFFFFFFull ? 0xFFFFFFFFu : (Uint32)sum;
        }
        tk->sw_start = now_ticks;
        tk->sw_running = true;
    }

    /* Restore countdown from wall deadline. */
    if (cd_running && cd_deadline_unix > 0) {
        if (now >= (time_t)cd_deadline_unix) {
            tk->cd_left_ms = 0;
            tk->cd_running = false;
            tk->cd_deadline_unix = 0;
            fire_alert(tk, TK_ALERT_COUNTDOWN, -1, now_ticks);
        } else {
            Uint32 left = (Uint32)((cd_deadline_unix - (long)now) * 1000L);
            tk->cd_left_ms = left;
            tk->cd_running = true;
            tk->cd_deadline_tick = now_ticks + left;
            tk->cd_deadline_unix = (time_t)cd_deadline_unix;
        }
    }

}

void timekeep_save(Timekeep *tk, Storage *st) {
    char path[PP_MAX_PATH];
    join_timekeep_path(st, path, sizeof(path));
    FILE *f = fopen(path, "w");
    if (!f) return;

    Uint32 ticks = SDL_GetTicks();
    /* Running: save pre-segment acc + wall time of resume so relaunch continues. */
    Uint32 sw_acc = tk->sw_acc;
    long sw_resume = 0;
    if (tk->sw_running) {
        long elapsed_s = (long)((ticks - tk->sw_start) / 1000);
        sw_resume = (long)time(NULL) - elapsed_s;
        if (sw_resume < 0) sw_resume = (long)time(NULL);
    }

    fprintf(f, "sw_running=%d\n", tk->sw_running ? 1 : 0);
    fprintf(f, "sw_acc=%lu\n", (unsigned long)sw_acc);
    fprintf(f, "sw_resume_unix=%ld\n", sw_resume);
    for (int i = 0; i < tk->lap_count; i++)
        fprintf(f, "sw_lap=%lu\n", (unsigned long)tk->laps[i]);

    fprintf(f, "cd_h=%d\n", tk->cd_h);
    fprintf(f, "cd_m=%d\n", tk->cd_m);
    fprintf(f, "cd_s=%d\n", tk->cd_s);
    fprintf(f, "cd_preset=%d\n", tk->cd_preset);
    fprintf(f, "cd_running=%d\n", tk->cd_running ? 1 : 0);
    if (tk->cd_running) {
        /* Refresh wall deadline from remaining SDL time. */
        Uint32 left = (ticks >= tk->cd_deadline_tick) ? 0 : (tk->cd_deadline_tick - ticks);
        long deadline = (long)time(NULL) + (long)(left / 1000);
        fprintf(f, "cd_deadline_unix=%ld\n", deadline);
    } else {
        fprintf(f, "cd_deadline_unix=0\n");
    }

    for (int i = 0; i < tk->alarm_count; i++) {
        const TkAlarm *a = &tk->alarms[i];
        fprintf(f, "alarm=%d:%d:%d:%d\n", a->hour, a->min, a->enabled ? 1 : 0, a->last_fired_ymd);
    }
    fclose(f);
}
