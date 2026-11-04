#ifndef POCKETPIP_DATE_HIJRI_H
#define POCKETPIP_DATE_HIJRI_H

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

DateYMD date_today(void);
void date_format(const DateYMD *d, char *buf, size_t n);
const char *date_month_name(int m);
const char *date_hijri_month_name(int m);
const char *date_weekday_name(int wd);

#endif
