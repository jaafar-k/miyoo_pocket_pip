#ifndef POCKETPIP_HIJRI_EVENTS_H
#define POCKETPIP_HIJRI_EVENTS_H

/*
 * Static table of Islamic calendar observances (month+day → labels).
 * Used by TIME (today's events) and CAL (event dots / fasting "f" / day detail).
 */

#include "common.h"

typedef enum {
    HEV_BIRTH = 0,
    HEV_DEATH,
    HEV_NIGHT,
    HEV_EID,
    HEV_OTHER
} HijriEventKind;

typedef struct {
    int month; /* 1..12 Hijri */
    int day;   /* 1..30 */
    HijriEventKind kind;
    const char *name_en; /* short UI label (English) */
    const char *name_ar; /* short UI label (Arabic) */
} HijriEvent;

int hijri_events_for_day(int month, int day, const HijriEvent **out, int max);
bool hijri_day_has_event(int month, int day);
/* Recommended voluntary fasts (white days, 3-day pattern, fixed days, Nowruz). */
bool hijri_day_is_fasting(const Settings *s, int gy, int gm, int gd);
const char *hijri_event_kind_tag(HijriEventKind k, int arabic);
const char *hijri_event_name(const HijriEvent *ev, int arabic);
const char *hijri_events_none_label(int arabic);
/* "[tag] name" — Arabic mode rewrites digits/punct to Adir-mapped Unicode. */
void hijri_format_event_line(char *buf, size_t n, const HijriEvent *ev, int arabic);

#endif
