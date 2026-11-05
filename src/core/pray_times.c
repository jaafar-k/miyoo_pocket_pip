/*
 * Solar prayer times (Tehran method) + UI helpers.
 * Port of the classic PrayTimes.org JS algorithm: julian day → sun position →
 * hour angle for each twilight angle → minutes from local midnight.
 */
#include "pray_times.h"
#include "date_hijri.h"
#include "utf8.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* PrayTimes.org-style engine — Tehran method:
 * Fajr 17.7°, Maghrib 4.5°, midnight = mid sunset→Fajr. */

static double dsin(double d) { return sin(d * (M_PI / 180.0)); }
static double dcos(double d) { return cos(d * (M_PI / 180.0)); }
static double darccos(double x) {
    if (x < -1.0) x = -1.0;
    if (x > 1.0) x = 1.0;
    return acos(x) * (180.0 / M_PI);
}

static double fix_angle(double a) {
    a = fmod(a, 360.0);
    if (a < 0) a += 360.0;
    return a;
}

static double fix_hour(double h) {
    h = fmod(h, 24.0);
    if (h < 0) h += 24.0;
    return h;
}

static double julian(int y, int m, int day) {
    if (m <= 2) {
        y -= 1;
        m += 12;
    }
    int A = y / 100;
    int B = 2 - A + A / 4;
    return floor(365.25 * (y + 4716)) + floor(30.6001 * (m + 1)) + day + B - 1524.5;
}

static void sun_position(double jd, double *decl, double *eqt) {
    double D = jd - 2451545.0;
    double g = fix_angle(357.529 + 0.98560028 * D);
    double q = fix_angle(280.459 + 0.98564736 * D);
    double L = fix_angle(q + 1.915 * dsin(g) + 0.020 * dsin(2 * g));
    double e = 23.439 - 0.00000036 * D;
    double RA = atan2(dcos(e) * dsin(L), dcos(L)) * (180.0 / M_PI) / 15.0;
    RA = fix_hour(RA);
    *decl = asin(dsin(e) * dsin(L)) * (180.0 / M_PI);
    *eqt = q / 15.0 - RA;
}

static double mid_day(double jd, double time) {
    double decl, eqt;
    sun_position(jd + time, &decl, &eqt);
    return fix_hour(12.0 - eqt);
}

static double sun_angle_time(double jd, double lat, double angle, double time, int ccw) {
    double decl, eqt;
    sun_position(jd + time, &decl, &eqt);
    double noon = fix_hour(12.0 - eqt);
    double t = (1.0 / 15.0) * darccos(
        (-dsin(angle) - dsin(decl) * dsin(lat)) / (dcos(decl) * dcos(lat)));
    return noon + (ccw ? -t : t);
}

static int round_min(double hours) {
    double t = fix_hour(hours + 0.5 / 60.0);
    int h = (int)floor(t) % 24;
    int m = (int)floor((t - floor(t)) * 60.0);
    return h * 60 + m;
}

double pray_tz_offset_hours(int y, int m, int d) {
    struct tm t;
    memset(&t, 0, sizeof(t));
    t.tm_year = y - 1900;
    t.tm_mon = m - 1;
    t.tm_mday = d;
    t.tm_hour = 12;
    t.tm_isdst = -1;
    time_t local = mktime(&t);
    if (local == (time_t)-1) return 0.0;

    struct tm loc = *localtime(&local);
    struct tm gmt = *gmtime(&local);
    int loc_sec = loc.tm_hour * 3600 + loc.tm_min * 60 + loc.tm_sec;
    int gmt_sec = gmt.tm_hour * 3600 + gmt.tm_min * 60 + gmt.tm_sec;
    int diff = loc_sec - gmt_sec;
    if (loc.tm_yday != gmt.tm_yday || loc.tm_year != gmt.tm_year) {
        int loc_ord = loc.tm_year * 366 + loc.tm_yday;
        int gmt_ord = gmt.tm_year * 366 + gmt.tm_yday;
        if (loc_ord > gmt_ord) diff += 86400;
        else diff -= 86400;
    }
    return diff / 3600.0;
}

double pray_effective_tz(const Settings *s, int y, int m, int d) {
    if (!s || s->tz_auto) return pray_tz_offset_hours(y, m, d);
    int h = s->tz_hours;
    if (h < -12) h = -12;
    if (h > 14) h = 14;
    return (double)h;
}

bool pray_times_compute(PrayTimes *out, int y, int m, int d,
                        double lat, double lon, double tz_hours) {
    if (!out) return false;
    if (lat < -90.0 || lat > 90.0 || lon < -180.0 || lon > 180.0) return false;
    if (!date_valid_gregorian(y, m, d)) return false;

    double jd = julian(y, m, d) - lon / (15.0 * 24.0);
    const double fajr_a = 17.7;
    const double maghrib_a = 4.5;

    double fajr = 5.0, sunrise = 6.0, dhuhr = 12.0, sunset = 18.0, maghrib = 18.0;
    for (int pass = 0; pass < 2; pass++) {
        fajr = sun_angle_time(jd, lat, fajr_a, fajr / 24.0, 1);
        sunrise = sun_angle_time(jd, lat, 0.833, sunrise / 24.0, 1);
        dhuhr = mid_day(jd, dhuhr / 24.0);
        sunset = sun_angle_time(jd, lat, 0.833, sunset / 24.0, 0);
        maghrib = sun_angle_time(jd, lat, maghrib_a, maghrib / 24.0, 0);
        (void)pass;
    }

    double adj = tz_hours - lon / 15.0;
    fajr = fix_hour(fajr + adj);
    sunrise = fix_hour(sunrise + adj);
    dhuhr = fix_hour(dhuhr + adj);
    sunset = fix_hour(sunset + adj);
    maghrib = fix_hour(maghrib + adj);

    /* Jafari midnight: midpoint of sunset → Fajr */
    double night = fix_hour(fajr - sunset);
    double midnight = fix_hour(sunset + night / 2.0);

    out->fajr = round_min(fajr);
    out->sunrise = round_min(sunrise);
    out->dhuhr = round_min(dhuhr);
    out->maghrib = round_min(maghrib);
    out->midnight = round_min(midnight);
    return true;
}

void pray_format_hm(char *buf, size_t n, int minutes, int arabic) {
    if (!buf || n == 0) return;
    if (minutes < 0) minutes = 0;
    minutes %= 24 * 60;
    int h24 = minutes / 60;
    int m = minutes % 60;
    int h12 = h24 % 12;
    if (h12 == 0) h12 = 12;
    /* No AM/PM — prayer context makes period obvious. */
    if (!arabic) {
        snprintf(buf, n, "%d:%02d", h12, m);
        return;
    }
    /* Arabic-Indic digits + Adir colon (no ص/م — avoids RTL hour/min swap). */
    size_t pos = 0;
    char tmp[16];
    int w = date_put_ar_digits(tmp, sizeof(tmp), h12, 1);
    if (w > 0 && pos + (size_t)w < n) {
        memcpy(buf + pos, tmp, (size_t)w);
        pos += (size_t)w;
    }
    w = utf8_put(buf + pos, n > pos ? n - pos : 0, 0xFF1A); /* ： */
    if (w > 0) pos += (size_t)w;
    w = date_put_ar_digits(tmp, sizeof(tmp), m, 2);
    if (w > 0 && pos + (size_t)w < n) {
        memcpy(buf + pos, tmp, (size_t)w);
        pos += (size_t)w;
    }
    if (pos < n) buf[pos] = 0;
    else if (n) buf[n - 1] = 0;
}

const char *pray_label_fajr(int arabic) { return arabic ? "فجر" : "Fajr"; }
const char *pray_label_sunrise(int arabic) { return arabic ? "شروق" : "Sunrise"; }
const char *pray_label_dhuhr(int arabic) { return arabic ? "ظهر" : "Dhuhr"; }
const char *pray_label_maghrib(int arabic) { return arabic ? "مغرب" : "Maghrib"; }
const char *pray_label_midnight(int arabic) { return arabic ? "منتصف" : "Midnight"; }

static void draw_cell(Gfx *g, int cell_x, int cell_w, int y, const char *s, Uint32 col) {
    int cx = cell_x + cell_w / 2;
    if (gfx_text_w(g, s, 1) <= cell_w)
        gfx_text_centered(g, cx, y, s, col, 1);
    else
        gfx_text_clipped(g, cell_x, y, cell_w, s, col, 1);
}

int pray_draw_block(Gfx *g, int x, int y, int w, const PrayTimes *pt, int arabic) {
    if (!g || !pt || w < 40) return 0;

    int saved = g->font_scale, sen = g->en_px, sar = g->ar_px;
    /* Headers one step smaller than body; values at body size. */
    int hdr_en = sen > 8 ? sen - 4 : sen;
    int hdr_ar = sar > 16 ? sar - 6 : sar;
    if (hdr_en < 6) hdr_en = 6;
    if (hdr_ar < 12) hdr_ar = 12;

    const char *hdrs[5] = {
        pray_label_fajr(arabic), pray_label_sunrise(arabic), pray_label_dhuhr(arabic),
        pray_label_maghrib(arabic), pray_label_midnight(arabic)
    };
    int mins[5] = { pt->fajr, pt->sunrise, pt->dhuhr, pt->maghrib, pt->midnight };
    const int cols = 5;
    int col_w = w / cols;

    gfx_set_fonts(g, 4, hdr_en, hdr_ar);
    int hdr_lh = gfx_line_h(g);
    for (int i = 0; i < cols; i++) {
        int vis = arabic ? (cols - 1 - i) : i; /* RTL: Fajr on the right */
        int cell_x = x + vis * col_w + 2;
        int cell_w = col_w - 4;
        draw_cell(g, cell_x, cell_w, y, hdrs[i], g->colors.dim);
    }
    y += hdr_lh + 8;

    gfx_set_fonts(g, saved, sen, sar);
    int val_lh = gfx_line_h(g);
    for (int i = 0; i < cols; i++) {
        int vis = arabic ? (cols - 1 - i) : i;
        int cell_x = x + vis * col_w + 2;
        int cell_w = col_w - 4;
        char hm[32];
        pray_format_hm(hm, sizeof(hm), mins[i], arabic);
        draw_cell(g, cell_x, cell_w, y, hm, g->colors.text);
    }

    gfx_set_fonts(g, saved, sen, sar);
    return hdr_lh + val_lh + 8;
}
