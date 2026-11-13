#ifndef POCKETPIP_HADITH_QUOTES_H
#define POCKETPIP_HADITH_QUOTES_H

/*
 * Daily quote picker for the TIME screen + browse catalog for UTIL → Hadiths.
 * Quote tables live in hadith_quotes.c (and can be regenerated via
 * tools/gen_hadith_quotes.py). Logic here is deliberately deterministic so
 * the same Gregorian day always shows the same quote.
 */

#include "common.h"

/* Stable daily quote for Gregorian y/m/d.
 * Friday → Mahdi pool (fixed order); other days → shuffled weekday pool
 * (Fridays do not advance the weekday cursor). */
void hadith_quote_for_day(int y, int m, int d,
                          const char **speaker, const char **text);

/* Full catalog (weekday + Friday pools) for browsing. */
int hadith_count(void);
void hadith_get(int i, const char **speaker, const char **text);

/* Imam filter list in Ahl al-Bayt order (Prophet → … → Mahdi). */
int hadith_speaker_count(void);
const char *hadith_speaker_at(int i); /* display label for filter chip */
bool hadith_speaker_match(int i, const char *sp); /* true if quote speaker belongs to filter i */

#endif
