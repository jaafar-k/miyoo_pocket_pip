/*
 * Lookup table of Hijri month/day observances + EN/AR format helpers.
 * Linear scan is fine — the table is small and queried a few times per frame.
 */
#include "hijri_events.h"
#include "date_hijri.h"
#include "utf8.h"

/* Major Twelver Shia observances — fixed Hijri month/day (recurring yearly). */
static const HijriEvent EVENTS[] = {
    /* Muharram */
    { 1,  1, HEV_OTHER, "Muharram begins",              "بداية محرم" },
    { 1,  2, HEV_OTHER, "Husayn (as) enters Karbala",   "دخول الحسين (ع) كربلاء" },
    { 1,  9, HEV_NIGHT, "Eve of Ashura",                "ليلة عاشوراء" },
    { 1, 10, HEV_DEATH, "Ashura - Imam Husayn (as) Martyrdom",    "عاشوراء - شهادة الإمام الحسين (ع)" },
    { 1, 25, HEV_DEATH, "Imam Sajjad (as) Martyrdom",    "شهادة الإمام السجاد (ع)" },

    /* Safar */
    { 2,  7, HEV_BIRTH, "Imam Kazim (as) Birth",      "ولادة الإمام الكاظم (ع)" },
    { 2, 20, HEV_OTHER, "Arbaeen of Imam Husayn (as)",  "أربعين الإمام الحسين (ع)" },
    { 2, 28, HEV_DEATH, "Prophet (s) & Imam Hasan (as) Martyrdom","شهادة النبي (ص) والإمام الحسن (ع)" },
    { 2, 29, HEV_DEATH, "Imam Rida (as) Martyrdom",      "شهادة الإمام الرضا (ع)" },

    /* Rabi' al-Awwal */
    { 3,  8, HEV_DEATH, "Imam Askari (as) Martyrdom",    "شهادة الإمام العسكري (ع)" },
    { 3,  9, HEV_EID,   "Eid-e-Zahra",                  " (ع) عيد الزهراء" },
    { 3, 17, HEV_BIRTH, "Prophet (s) & Imam Sadiq (as) Birth","ولادة النبي (ص) والإمام الصادق (ع)" },

    /* Rabi' ath-Thani */
    { 4,  8, HEV_BIRTH, "Imam Askari (as) Birth",     "ولادة الإمام العسكري (ع)" },
    { 4,  9, HEV_DEATH, "Lady Fatima (sa) Martyrdom - 1st narration", "شهادة السيدة فاطمة (ع) - رواية 1" },
    { 4, 10, HEV_DEATH, "Lady Fatima Masuma (sa) Martyrdom",      "وفاة السيدة المعصومة (ع)" },

    /* Jumada al-Ula */
    { 5,  5, HEV_BIRTH, "Lady Zaynab (sa) Birth",     "ولادة السيدة زينب (ع)" },
    { 5, 13, HEV_DEATH, "Lady Fatima (sa) Martyrdom - 2nd narration", "شهادة السيدة فاطمة (ع) - رواية 2" },
    { 5, 15, HEV_BIRTH, "Imam Sajjad (as) Birth",     "ولادة الإمام السجاد (ع)" },

    /* Jumada ath-Thaniya */
    { 6,  3, HEV_DEATH, "Lady Fatima (sa) Martyrdom - 3rd narration",       "شهادة السيدة فاطمة (ع) - رواية 3" },
    { 6, 20, HEV_BIRTH, "Lady Fatima (sa) Birth",     "ولادة السيدة فاطمة (ع)" },

    /* Rajab */
    { 7,  1, HEV_BIRTH, "Imam Baqir (as) Birth",      "ولادة الإمام الباقر (ع)" },
    { 7,  3, HEV_DEATH, "Imam Hadi (as) Martyrdom",      "شهادة الإمام الهادي (ع)" },
    { 7, 10, HEV_BIRTH, "Imam Jawad (as) Birth",      "ولادة الإمام الجواد (ع)" },
    { 7, 13, HEV_BIRTH, "Imam Ali (as) Birth",        "ولادة الإمام علي (ع)" },
    { 7, 15, HEV_DEATH, "Lady Zaynab (sa) Martyrdom",       "وفاة السيدة زينب (ع)" },
    { 7, 25, HEV_DEATH, "Imam Kazim (as) Martyrdom",     "شهادة الإمام الكاظم (ع)" },
    { 7, 27, HEV_OTHER, "Mab'ath - Prophetic mission",  "المبعث النبوي" },

    /* Sha'ban */
    { 8,  3, HEV_BIRTH, "Imam Husayn (as) Birth",     "ولادة الإمام الحسين (ع)" },
    { 8,  4, HEV_BIRTH, "Abbas (as) Birth",           "ولادة العباس (ع)" },
    { 8,  5, HEV_BIRTH, "Imam Sajjad (as) Birth",     "ولادة الإمام السجاد (ع)" },
    { 8, 15, HEV_BIRTH, "Mid-Sha'ban / Imam Mahdi (aj)","النصف من شعبان / المهدي (عج)" },

    /* Ramadan */
    { 9, 10, HEV_DEATH, "Lady Khadija (sa) Passing",      "وفاة السيدة خديجة (ع)" },
    { 9, 15, HEV_BIRTH, "Imam Hasan (as) Birth",      "ولادة الإمام الحسن (ع)" },
    { 9, 19, HEV_NIGHT, "Laylat al-Qadr / Ali (as) struck",  "ليلة القدر الأولى / ضرب علي (ع)" },
    { 9, 21, HEV_DEATH, "Imam Ali (as) Martyrdom / Qadr","شهادة الإمام علي (ع) / ليلة القدر الثانية" },
    { 9, 23, HEV_NIGHT, "Laylat al-Qadr",               "ليلة القدر الكبرى" },

    /* Shawwal */
    {10,  1, HEV_EID,   "Eid al-Fitr",                  "عيد الفطر" },
    {10, 25, HEV_DEATH, "Imam Sadiq (as) Martyrdom",     "شهادة الإمام الصادق (ع)" },

    /* Dhu al-Qa'dah */
    {11, 11, HEV_BIRTH, "Imam Rida (as) Birth",       "ولادة الإمام الرضا (ع)" },
    {11, 29, HEV_DEATH, "Imam Jawad (as) Martyrdom",     "شهادة الإمام الجواد (ع)" },

    /* Dhu al-Hijjah */
    {12,  7, HEV_DEATH, "Imam Baqir (as) Martyrdom",     "شهادة الإمام الباقر (ع)" },
    {12,  9, HEV_OTHER, "Day of Arafah",                "يوم عرفة" },
    {12, 10, HEV_EID,   "Eid al-Adha",                  "عيد الأضحى" },
    {12, 15, HEV_BIRTH, "Imam Hadi (as) Birth",       "ولادة الإمام الهادي (ع)" },
    {12, 18, HEV_EID,   "Eid al-Ghadir",                "عيد الغدير" },
    {12, 24, HEV_EID,   "Eid al-Mubahala",              "عيد المباهلة" },
};

#define N_EVENTS ((int)(sizeof(EVENTS) / sizeof(EVENTS[0])))

const char *hijri_event_kind_tag(HijriEventKind k, int arabic) {
    if (arabic) {
        switch (k) {
        case HEV_BIRTH: return "و"; /* Birth */
        case HEV_DEATH: return "ش"; /* Martyrdom */
        case HEV_NIGHT: return "ل"; /* layla */
        case HEV_EID:   return "ع"; /* eid */
        default:        return "*";
        }
    }
    switch (k) {
    case HEV_BIRTH: return "W";
    case HEV_DEATH: return "S";
    case HEV_NIGHT: return "N";
    case HEV_EID:   return "E";
    default:        return "*";
    }
}

const char *hijri_event_name(const HijriEvent *ev, int arabic) {
    if (!ev) return "";
    if (arabic && ev->name_ar && ev->name_ar[0]) return ev->name_ar;
    return ev->name_en ? ev->name_en : "";
}

const char *hijri_events_none_label(int arabic) {
    return arabic ? "لا مناسبات إسلامية بارزة اليوم" : "No major Islamic events today";
}

/* Map ASCII digits/punct → Unicode forms that gfx draws with Adir. */
static unsigned adir_safe_cp(unsigned cp) {
    if (cp >= '0' && cp <= '9') return 0x0660u + (cp - '0');
    switch (cp) {
    case '(': return 0xFF08;
    case ')': return 0xFF09;
    case '+': return 0xFF0B;
    case '-': return 0x2212;
    case '/': return 0xFF0F;
    case '[': return 0xFF3B;
    case ']': return 0xFF3D;
    case '*': return 0xFF0A;
    case '<': return 0xFF1C;
    case '>': return 0xFF1E;
    default:  return cp;
    }
}

static size_t cat_adir_safe(char *buf, size_t n, size_t pos, const char *s) {
    if (!s || pos >= n) return pos;
    while (*s && pos + 1 < n) {
        unsigned cp = utf8_next(&s);
        if (!cp) break;
        char tmp[8];
        int w = utf8_put(tmp, sizeof(tmp), adir_safe_cp(cp));
        if (w <= 0) break;
        if (pos + (size_t)w >= n) break;
        memcpy(buf + pos, tmp, (size_t)w);
        pos += (size_t)w;
        buf[pos] = 0;
    }
    return pos;
}

void hijri_format_event_line(char *buf, size_t n, const HijriEvent *ev, int arabic) {
    if (!buf || n == 0) return;
    buf[0] = 0;
    if (!ev) return;
    const char *tag = hijri_event_kind_tag(ev->kind, arabic);
    const char *name = hijri_event_name(ev, arabic);
    if (!arabic) {
        snprintf(buf, n, "[%s] %s", tag, name);
        return;
    }
    size_t pos = 0;
    pos = cat_adir_safe(buf, n, pos, "[");
    pos = cat_adir_safe(buf, n, pos, tag);
    pos = cat_adir_safe(buf, n, pos, "] ");
    pos = cat_adir_safe(buf, n, pos, name);
    (void)pos;
}

bool hijri_day_has_event(int month, int day) {
    for (int i = 0; i < N_EVENTS; i++) {
        if (EVENTS[i].month == month && EVENTS[i].day == day) return true;
    }
    return false;
}

int hijri_events_for_day(int month, int day, const HijriEvent **out, int max) {
    int n = 0;
    if (!out || max <= 0) return 0;
    for (int i = 0; i < N_EVENTS && n < max; i++) {
        if (EVENTS[i].month == month && EVENTS[i].day == day) out[n++] = &EVENTS[i];
    }
    return n;
}

/* Weekday of a Hijri civil day via the active Gregorian↔Hijri settings. */
static int hijri_weekday(const Settings *s, int hy, int hm, int hd) {
    int gy, gm, gd;
    settings_hijri_to_gregorian(s, hy, hm, hd, &gy, &gm, &gd);
    return date_weekday(gy, gm, gd); /* 0=Sun .. 6=Sat */
}

/* First Thursday of the Hijri month. */
static bool is_first_thursday(const Settings *s, int hy, int hm, int hd) {
    if (hijri_weekday(s, hy, hm, hd) != 4) return false;
    for (int d = 1; d < hd; d++) {
        if (hijri_weekday(s, hy, hm, d) == 4) return false;
    }
    return true;
}

/* Last Thursday of the Hijri month. */
static bool is_last_thursday(const Settings *s, int hy, int hm, int hd) {
    if (hijri_weekday(s, hy, hm, hd) != 4) return false;
    int dim = hijri_days_in_month(hy, hm);
    for (int d = hd + 1; d <= dim; d++) {
        if (hijri_weekday(s, hy, hm, d) == 4) return false;
    }
    return true;
}

/* First Wednesday in the second ten days (11–20) of the Hijri month. */
static bool is_first_wednesday_second_ashra(const Settings *s, int hy, int hm, int hd) {
    if (hd < 11 || hd > 20) return false;
    if (hijri_weekday(s, hy, hm, hd) != 3) return false;
    for (int d = 11; d < hd; d++) {
        if (hijri_weekday(s, hy, hm, d) == 3) return false;
    }
    return true;
}

/*
 * Recommended voluntary fasting days:
 *   - 3 days/month: 1st Thu, last Thu, 1st Wed of days 11–20
 *   - White days 13–15 every Hijri month
 *   - Fixed: Ghadir 18/12, Mawlid 17/3, Mab'ath 27/7, Dahu al-Ard 25/11,
 *            Arafah 9/12, Muharram 1 & 3
 *   - Nowruz: 21 March Gregorian
 */
bool hijri_day_is_fasting(const Settings *s, int gy, int gm, int gd) {
    if (!s) return false;
    if (gm == 3 && gd == 21) return true; /* Nowruz */

    int hy, hm, hd;
    settings_gregorian_to_hijri(s, gy, gm, gd, &hy, &hm, &hd);

    if (hd == 13 || hd == 14 || hd == 15) return true; /* الأيام البيض */

    if (hm == 1 && (hd == 1 || hd == 3)) return true;   /* Muharram */
    if (hm == 3 && hd == 17) return true;               /* Mawlid */
    if (hm == 7 && hd == 27) return true;               /* Mab'ath */
    if (hm == 11 && hd == 25) return true;              /* Dahu al-Ard */
    if (hm == 12 && (hd == 9 || hd == 18)) return true; /* Arafah / Ghadir */

    if (is_first_thursday(s, hy, hm, hd)) return true;
    if (is_last_thursday(s, hy, hm, hd)) return true;
    if (is_first_wednesday_second_ashra(s, hy, hm, hd)) return true;
    return false;
}
