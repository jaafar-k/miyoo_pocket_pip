#ifndef POCKETPIP_DATE_HIJRI_H
#define POCKETPIP_DATE_HIJRI_H

/*
 * Gregorian + Hijri date math and formatting.
 *
 * Internally we convert via Julian Day Numbers (JDN) — a single "day serial"
 * that makes offsets and calendar swaps easy. Hijri here is the civil/tabular
 * (Kuwaiti) algorithm, not moon-sighting; Settings can add a ±3 day offset or
 * MANUAL-anchor a Hijri Y/M/D to a Gregorian day.
 */

#include "common.h"

bool date_valid_gregorian(int y, int m, int d);
int date_days_in_month(int y, int m);
int date_weekday(int y, int m, int d); /* 0=Sun .. 6=Sat */
long date_to_jdn(int y, int m, int d);
void date_from_jdn(long jdn, int *y, int *m, int *d);

/* Civil/tabular Islamic calendar + day offset */
void gregorian_to_hijri(int gy, int gm, int gd, int offset, int *hy, int *hm, int *hd);
void hijri_to_gregorian(int hy, int hm, int hd, int offset, int *gy, int *gm, int *gd);
int hijri_days_in_month(int hy, int hm);

/* Respect Settings AUTO (offset) vs MANUAL (anchored Y/M/D) */
void settings_gregorian_to_hijri(const Settings *s, int gy, int gm, int gd, int *hy, int *hm, int *hd);
void settings_hijri_to_gregorian(const Settings *s, int hy, int hm, int hd, int *gy, int *gm, int *gd);
void settings_set_manual_hijri(Settings *s, int hy, int hm, int hd); /* anchors to today, enables manual */
void settings_clear_manual_hijri(Settings *s);

DateYMD date_today(void);
void date_format(const DateYMD *d, char *buf, size_t n);
/* show_sec=0 → "H:MM AM"; show_sec=1 → "H:MM:SS AM" */
void date_format_time12(int hour24, int min, int sec, int show_sec, char *buf, size_t n);
const char *date_month_name(int m);
const char *date_hijri_month_name(int m, int arabic);
/* Zero-padded Arabic-Indic digits (U+0660..) so Adir renders them. */
int date_put_ar_digits(char *buf, size_t n, int value, int width);
/* "MUH 10 1446 AH" or "١٠ محرم ١٤٤٦ هـ" (Adir digits when arabic) */
void date_format_hijri(char *buf, size_t n, int hy, int hm, int hd, int arabic);
/* Appends " (+n)" offset when show_offset is set */
void date_format_hijri_ex(char *buf, size_t n, int hy, int hm, int hd,
                          int arabic, int show_offset, int offset);
/* "MUH 1446 AH" / "محرم ١٤٤٦ هـ" */
void date_format_hijri_month_year(char *buf, size_t n, int hy, int hm, int arabic);
const char *date_weekday_name(int wd);
const char *date_weekday_name_lang(int wd, int arabic);

#endif
