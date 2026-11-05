#ifndef POCKETPIP_HADITH_QUOTES_H
#define POCKETPIP_HADITH_QUOTES_H

/*
 * Daily quote picker for the TIME screen.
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

#endif
