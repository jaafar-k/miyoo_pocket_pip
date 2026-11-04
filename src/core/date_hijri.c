#include "date_hijri.h"

static const char *MONTHS[] = {
    "", "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
    "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"
};
static const char *HMONTHS[] = {
    "", "MUH", "SAF", "RAB1", "RAB2", "JUM1", "JUM2",
    "RAJ", "SHA", "RAM", "SHAW", "DHU_Q", "DHU_H"
};
static const char *WDAYS[] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };

bool date_valid_gregorian(int y, int m, int d) {
    if (y < 1 || m < 1 || m > 12 || d < 1) return false;
    return d <= date_days_in_month(y, m);
}

int date_days_in_month(int y, int m) {
    static const int mdays[] = { 0,31,28,31,30,31,30,31,31,30,31,30,31 };
    if (m < 1 || m > 12) return 0;
    if (m == 2) {
        bool leap = (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
        return leap ? 29 : 28;
    }
    return mdays[m];
}

long date_to_jdn(int y, int m, int d) {
    int a = (14 - m) / 12;
    int yy = y + 4800 - a;
    int mm = m + 12 * a - 3;
    return d + (153 * mm + 2) / 5 + 365L * yy + yy / 4 - yy / 100 + yy / 400 - 32045;
}

void date_from_jdn(long jdn, int *y, int *m, int *d) {
    long a = jdn + 32044;
    long b = (4 * a + 3) / 146097;
    long c = a - (146097 * b) / 4;
    long d0 = (4 * c + 3) / 1461;
    long e = c - (1461 * d0) / 4;
    long m0 = (5 * e + 2) / 153;
    *d = (int)(e - (153 * m0 + 2) / 5 + 1);
    *m = (int)(m0 + 3 - 12 * (m0 / 10));
    *y = (int)(100 * b + d0 - 4800 + m0 / 10);
}

int date_weekday(int y, int m, int d) {
    /* JDN 0 was Monday noon; civil midnight mapping: (jdn+1)%7 => 0=Sun */
    long j = date_to_jdn(y, m, d);
    return (int)((j + 1) % 7);
}

/* Kuwaiti algorithm (civil Islamic) */
static void g2h_raw(int gy, int gm, int gd, int *hy, int *hm, int *hd) {
    long jd = date_to_jdn(gy, gm, gd);
    long l = jd - 1948439 + 10632;
    long n = (l - 1) / 10631;
    l = l - 10631 * n + 354;
    long j = ((10985 - l) / 5316) * ((50 * l) / 17719) + (l / 5670) * ((43 * l) / 15238);
    l = l - ((30 - j) / 15) * ((17719 * j) / 50) - (j / 16) * ((15238 * j) / 43) + 29;
    *hm = (int)((24 * l) / 709);
    *hd = (int)(l - (709 * (*hm)) / 24);
    *hy = (int)(30 * n + j - 30);
}

static void h2g_raw(int hy, int hm, int hd, int *gy, int *gm, int *gd) {
    long jd = (long)((11 * hy + 3) / 30) + 354L * hy + 30 * hm
            - (long)((hm - 1) / 2) + hd + 1948440 - 385;
    date_from_jdn(jd, gy, gm, gd);
}

void gregorian_to_hijri(int gy, int gm, int gd, int offset, int *hy, int *hm, int *hd) {
    long jdn = date_to_jdn(gy, gm, gd) + offset;
    int y, m, d;
    date_from_jdn(jdn, &y, &m, &d);
    g2h_raw(y, m, d, hy, hm, hd);
}

void hijri_to_gregorian(int hy, int hm, int hd, int offset, int *gy, int *gm, int *gd) {
    h2g_raw(hy, hm, hd, gy, gm, gd);
    long jdn = date_to_jdn(*gy, *gm, *gd) - offset;
    date_from_jdn(jdn, gy, gm, gd);
}

int hijri_days_in_month(int hy, int hm) {
    int y1, m1, d1, y2, m2, d2;
    h2g_raw(hy, hm, 1, &y1, &m1, &d1);
    int nh = hm + 1, ny = hy;
    if (nh > 12) { nh = 1; ny++; }
    h2g_raw(ny, nh, 1, &y2, &m2, &d2);
    return (int)(date_to_jdn(y2, m2, d2) - date_to_jdn(y1, m1, d1));
}

DateYMD date_today(void) {
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    DateYMD d = { tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday };
    return d;
}

void date_format(const DateYMD *d, char *buf, size_t n) {
    snprintf(buf, n, "%04d-%02d-%02d", d->y, d->m, d->d);
}

const char *date_month_name(int m) {
    if (m < 1 || m > 12) return "???";
    return MONTHS[m];
}

const char *date_hijri_month_name(int m) {
    if (m < 1 || m > 12) return "???";
    return HMONTHS[m];
}

const char *date_weekday_name(int wd) {
    if (wd < 0 || wd > 6) return "???";
    return WDAYS[wd];
}
