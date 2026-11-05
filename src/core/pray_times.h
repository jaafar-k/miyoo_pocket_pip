#ifndef POCKETPIP_PRAY_TIMES_H
#define POCKETPIP_PRAY_TIMES_H

/*
 * Prayer-time math (Tehran / Institute of Geophysics angles) + a small drawer.
 * Inputs: Gregorian date, lat/lon from Settings, local TZ offset (DST-aware
 * when the OS knows it). Outputs are minutes-from-midnight for each prayer.
 */

#include "common.h"
#include "gfx.h"

/* Tehran / Institute of Geophysics solar times (minutes from local midnight). */
typedef struct {
    int fajr;
    int sunrise;
    int dhuhr;
    int maghrib;
    int midnight;
} PrayTimes;

/* Device local UTC offset in hours for y-m-d (handles DST when OS knows it). */
double pray_tz_offset_hours(int y, int m, int d);

/* Settings tz_auto → OS offset; else fixed tz_hours. */
double pray_effective_tz(const Settings *s, int y, int m, int d);

/* Compute times for Gregorian y-m-d at lat/lon (degrees) with tz hours from UTC. */
bool pray_times_compute(PrayTimes *out, int y, int m, int d,
                        double lat, double lon, double tz_hours);

/* "H:MM" / Arabic-Indic digits when arabic != 0. No AM/PM (prayer context). */
void pray_format_hm(char *buf, size_t n, int minutes, int arabic);

/* Short header labels; arabic uses Adir-friendly Arabic script. */
const char *pray_label_fajr(int arabic);
const char *pray_label_sunrise(int arabic);
const char *pray_label_dhuhr(int arabic);
const char *pray_label_maghrib(int arabic);
const char *pray_label_midnight(int arabic);

/* Draw header+time rows in [x,y,w]. Arabic = RTL (Fajr on the right).
 * Returns pixel height used (0 if pt is NULL). */
int pray_draw_block(Gfx *g, int x, int y, int w, const PrayTimes *pt, int arabic);

#endif
