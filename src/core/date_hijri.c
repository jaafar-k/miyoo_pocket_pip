/*
 * Date conversions + EN/AR formatters used by TIME, CAL, JOURNAL, SYS.
 * See date_hijri.h for the JDN / civil-Hijri mental model.
 */
#include "date_hijri.h"
#include "utf8.h"

static const char *MONTHS[] = {
    "", "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
    "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"
};
static const char *HMONTHS[] = {
    "", "MUH", "SAF", "RAB1", "RAB2", "JUM1", "JUM2",
    "RAJ", "SHA", "RAM", "SHAW", "DHU_Q", "DHU_H"
};
static const char *HMONTHS_AR[] = {
    "",
    "محرم",
    "صفر",
    "ربيع الأول",
    "ربيع الثاني",
    "جمادى الأولى",
    "جمادى الآخرة",
    "رجب",
    "شعبان",
    "رمضان",
    "شوال",
    "ذو القعدة",
    "ذو الحجة"
};
static const char *WDAYS[] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
static const char *WDAYS_AR[] = {
    "الأحد", "الإثنين", "الثلاثاء", "الأربعاء", "الخميس", "الجمعة", "السبت"
};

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

/* Gregorian → Julian Day Number (Fliegel–Van Flandern style integer math). */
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

/* Kuwaiti algorithm (civil Islamic) — tabular months, not moon observation. */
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

/* AUTO: civil Hijri + offset. MANUAL: day delta from the anchored Gregorian↔Hijri pair. */
void settings_gregorian_to_hijri(const Settings *s, int gy, int gm, int gd,
                                 int *hy, int *hm, int *hd) {
    if (!s || !s->hijri_manual) {
        gregorian_to_hijri(gy, gm, gd, s ? s->hijri_offset : 0, hy, hm, hd);
        return;
    }
    long delta = date_to_jdn(gy, gm, gd)
               - date_to_jdn(s->hijri_anchor_y, s->hijri_anchor_m, s->hijri_anchor_d);
    int gy0, gm0, gd0;
    hijri_to_gregorian(s->hijri_y, s->hijri_m, s->hijri_d, 0, &gy0, &gm0, &gd0);
    long j = date_to_jdn(gy0, gm0, gd0) + delta;
    date_from_jdn(j, &gy0, &gm0, &gd0);
    gregorian_to_hijri(gy0, gm0, gd0, 0, hy, hm, hd);
}

void settings_hijri_to_gregorian(const Settings *s, int hy, int hm, int hd,
                                 int *gy, int *gm, int *gd) {
    if (!s || !s->hijri_manual) {
        hijri_to_gregorian(hy, hm, hd, s ? s->hijri_offset : 0, gy, gm, gd);
        return;
    }
    int gy0, gm0, gd0, agy, agm, agd;
    hijri_to_gregorian(hy, hm, hd, 0, &gy0, &gm0, &gd0);
    hijri_to_gregorian(s->hijri_y, s->hijri_m, s->hijri_d, 0, &agy, &agm, &agd);
    long j = date_to_jdn(s->hijri_anchor_y, s->hijri_anchor_m, s->hijri_anchor_d)
           + (date_to_jdn(gy0, gm0, gd0) - date_to_jdn(agy, agm, agd));
    date_from_jdn(j, gy, gm, gd);
}

void settings_set_manual_hijri(Settings *s, int hy, int hm, int hd) {
    if (!s) return;
    if (hy < 1) hy = 1;
    if (hm < 1) hm = 1;
    if (hm > 12) hm = 12;
    int dim = hijri_days_in_month(hy, hm);
    if (hd < 1) hd = 1;
    if (hd > dim) hd = dim;
    DateYMD today = date_today();
    s->hijri_manual = 1;
    s->hijri_y = hy;
    s->hijri_m = hm;
    s->hijri_d = hd;
    s->hijri_anchor_y = today.y;
    s->hijri_anchor_m = today.m;
    s->hijri_anchor_d = today.d;
}

void settings_clear_manual_hijri(Settings *s) {
    if (!s) return;
    s->hijri_manual = 0;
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

void date_format_time12(int hour24, int min, int sec, int show_sec, char *buf, size_t n) {
    const char *ampm = hour24 >= 12 ? "PM" : "AM";
    int h = hour24 % 12;
    if (h == 0) h = 12;
    if (show_sec)
        snprintf(buf, n, "%d:%02d:%02d %s", h, min, sec, ampm);
    else
        snprintf(buf, n, "%d:%02d %s", h, min, ampm);
}

const char *date_month_name(int m) {
    if (m < 1 || m > 12) return "???";
    return MONTHS[m];
}

const char *date_hijri_month_name(int m, int arabic) {
    if (m < 1 || m > 12) return arabic ? "؟؟؟" : "???";
    return arabic ? HMONTHS_AR[m] : HMONTHS[m];
}

int date_put_ar_digits(char *buf, size_t n, int value, int width) {
    if (!buf || n == 0) return 0;
    if (value < 0) value = -value;
    if (width < 1) width = 1;
    if (width > 12) width = 12;
    int digs[12];
    int nd = 0;
    int v = value;
    do {
        digs[nd++] = v % 10;
        v /= 10;
    } while (v > 0 && nd < 12);
    while (nd < width) digs[nd++] = 0;
    size_t pos = 0;
    for (int i = nd - 1; i >= 0; i--) {
        int wrote = utf8_put(buf + pos, n - pos, 0x0660u + (unsigned)digs[i]);
        if (wrote <= 0) break;
        pos += (size_t)wrote;
    }
    if (pos < n) buf[pos] = 0;
    else if (n) buf[n - 1] = 0;
    return (int)pos;
}

static size_t cat_str(char *buf, size_t n, size_t pos, const char *s) {
    if (!s || pos >= n) return pos;
    while (*s && pos + 1 < n) buf[pos++] = *s++;
    buf[pos] = 0;
    return pos;
}

static size_t cat_ar_num(char *buf, size_t n, size_t pos, int value, int width) {
    if (pos >= n) return pos;
    char tmp[32];
    int w = date_put_ar_digits(tmp, sizeof(tmp), value, width);
    if (w <= 0) return pos;
    return cat_str(buf, n, pos, tmp);
}

void date_format_hijri(char *buf, size_t n, int hy, int hm, int hd, int arabic) {
    date_format_hijri_ex(buf, n, hy, hm, hd, arabic, 0, 0);
}

void date_format_hijri_ex(char *buf, size_t n, int hy, int hm, int hd,
                          int arabic, int show_offset, int offset) {
    if (!buf || n == 0) return;
    const char *mon = date_hijri_month_name(hm, arabic);
    if (arabic) {
        /* Arabic-Indic digits → Adir glyphs, same baseline as month name */
        size_t pos = 0;
        pos = cat_ar_num(buf, n, pos, hd, 2);
        pos = cat_str(buf, n, pos, " ");
        pos = cat_str(buf, n, pos, mon);
        pos = cat_str(buf, n, pos, " ");
        pos = cat_ar_num(buf, n, pos, hy, 4);
        pos = cat_str(buf, n, pos, " هـ");
        if (show_offset) {
            /* Fullwidth/Unicode punct → Adir; ASCII +/- stays Latin in SYS OFFSET */
            char tmp[8];
            pos = cat_str(buf, n, pos, " ");
            if (utf8_put(tmp, sizeof(tmp), 0xFF08) > 0) pos = cat_str(buf, n, pos, tmp);
            if (utf8_put(tmp, sizeof(tmp), offset >= 0 ? 0xFF0Bu : 0x2212u) > 0)
                pos = cat_str(buf, n, pos, tmp);
            pos = cat_ar_num(buf, n, pos, offset < 0 ? -offset : offset, 1);
            if (utf8_put(tmp, sizeof(tmp), 0xFF09) > 0) pos = cat_str(buf, n, pos, tmp);
        }
        (void)pos;
    } else {
        if (show_offset)
            snprintf(buf, n, "%s %02d %04d AH (%+d)", mon, hd, hy, offset);
        else
            snprintf(buf, n, "%s %02d %04d AH", mon, hd, hy);
    }
}

void date_format_hijri_month_year(char *buf, size_t n, int hy, int hm, int arabic) {
    if (!buf || n == 0) return;
    const char *mon = date_hijri_month_name(hm, arabic);
    if (arabic) {
        size_t pos = 0;
        pos = cat_str(buf, n, pos, mon);
        pos = cat_str(buf, n, pos, " ");
        pos = cat_ar_num(buf, n, pos, hy, 4);
        pos = cat_str(buf, n, pos, " هـ");
        (void)pos;
    } else {
        snprintf(buf, n, "%s %04d AH", mon, hy);
    }
}

const char *date_weekday_name(int wd) {
    return date_weekday_name_lang(wd, 0);
}

const char *date_weekday_name_lang(int wd, int arabic) {
    if (wd < 0 || wd > 6) return "???";
    return arabic ? WDAYS_AR[wd] : WDAYS[wd];
}
