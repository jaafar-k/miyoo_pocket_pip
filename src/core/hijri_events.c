#include "hijri_events.h"

/* Major Twelver Shia observances — fixed Hijri month/day (recurring yearly). */
static const HijriEvent EVENTS[] = {
    /* Muharram */
    { 1,  1, HEV_OTHER, "Muharram begins",              "بداية محرم" },
    { 1,  2, HEV_OTHER, "Husayn (as) enters Karbala",   "دخول الحسين (ع) كربلاء" },
    { 1,  9, HEV_NIGHT, "Eve of Ashura",                "ليلة عاشوراء" },
    { 1, 10, HEV_DEATH, "Ashura - Imam Husayn (as)",    "عاشوراء - الإمام الحسين (ع)" },
    { 1, 25, HEV_DEATH, "Imam Sajjad (as) shahadat",    "شهادة الإمام السجاد (ع)" },

    /* Safar */
    { 2,  7, HEV_BIRTH, "Imam Kazim (as) wiladat",      "ولادة الإمام الكاظم (ع)" },
    { 2, 20, HEV_OTHER, "Arbaeen of Imam Husayn (as)",  "أربعين الإمام الحسين (ع)" },
    { 2, 28, HEV_DEATH, "Prophet (s) & Imam Hasan (as)","وفاة النبي (ص) والحسن (ع)" },
    { 2, 29, HEV_DEATH, "Imam Rida (as) shahadat",      "شهادة الإمام الرضا (ع)" },

    /* Rabi' al-Awwal */
    { 3,  8, HEV_DEATH, "Imam Askari (as) shahadat",    "شهادة الإمام العسكري (ع)" },
    { 3,  9, HEV_EID,   "Eid-e-Zahra",                  "عيد الزهراء" },
    { 3, 17, HEV_BIRTH, "Prophet (s) & Imam Sadiq (as)","ولادة النبي (ص) والصادق (ع)" },

    /* Rabi' ath-Thani */
    { 4,  8, HEV_BIRTH, "Imam Askari (as) wiladat",     "ولادة الإمام العسكري (ع)" },
    { 4, 10, HEV_DEATH, "Lady Fatima Masuma (sa)",      "وفاة فاطمة المعصومة (س)" },

    /* Jumada al-Ula */
    { 5,  5, HEV_BIRTH, "Lady Zaynab (sa) wiladat",     "ولادة السيدة زينب (س)" },
    { 5, 13, HEV_DEATH, "Lady Fatima (sa) - narration", "وفاة فاطمة (س) - رواية" },
    { 5, 15, HEV_BIRTH, "Imam Sajjad (as) wiladat",     "ولادة الإمام السجاد (ع)" },

    /* Jumada ath-Thaniya */
    { 6,  3, HEV_DEATH, "Lady Fatima (sa) wafat",       "وفاة السيدة فاطمة (س)" },
    { 6, 13, HEV_DEATH, "Lady Fatima (sa) - narration", "وفاة فاطمة (س) - رواية" },
    { 6, 20, HEV_BIRTH, "Lady Fatima (sa) wiladat",     "ولادة السيدة فاطمة (س)" },

    /* Rajab */
    { 7,  1, HEV_BIRTH, "Imam Baqir (as) wiladat",      "ولادة الإمام الباقر (ع)" },
    { 7,  3, HEV_DEATH, "Imam Hadi (as) shahadat",      "شهادة الإمام الهادي (ع)" },
    { 7, 10, HEV_BIRTH, "Imam Jawad (as) wiladat",      "ولادة الإمام الجواد (ع)" },
    { 7, 13, HEV_BIRTH, "Imam Ali (as) wiladat",        "ولادة الإمام علي (ع)" },
    { 7, 15, HEV_DEATH, "Lady Zaynab (sa) wafat",       "وفاة السيدة زينب (س)" },
    { 7, 25, HEV_DEATH, "Imam Kazim (as) shahadat",     "شهادة الإمام الكاظم (ع)" },
    { 7, 27, HEV_OTHER, "Mab'ath - Prophetic mission",  "المبعث النبوي" },

    /* Sha'ban */
    { 8,  3, HEV_BIRTH, "Imam Husayn (as) wiladat",     "ولادة الإمام الحسين (ع)" },
    { 8,  4, HEV_BIRTH, "Abbas (as) wiladat",           "ولادة العباس (ع)" },
    { 8,  5, HEV_BIRTH, "Imam Sajjad (as) wiladat",     "ولادة الإمام السجاد (ع)" },
    { 8, 15, HEV_BIRTH, "Mid-Sha'ban / Imam Mahdi (aj)","النصف من شعبان / المهدي (عج)" },

    /* Ramadan */
    { 9, 10, HEV_DEATH, "Lady Khadija (sa) wafat",      "وفاة السيدة خديجة (س)" },
    { 9, 15, HEV_BIRTH, "Imam Hasan (as) wiladat",      "ولادة الإمام الحسن (ع)" },
    { 9, 19, HEV_NIGHT, "Laylat al-Qadr / Ali struck",  "ليلة القدر / ضرب علي (ع)" },
    { 9, 21, HEV_DEATH, "Imam Ali (as) shahadat / Qadr","شهادة الإمام علي (ع) / القدر" },
    { 9, 23, HEV_NIGHT, "Laylat al-Qadr",               "ليلة القدر" },

    /* Shawwal */
    {10,  1, HEV_EID,   "Eid al-Fitr",                  "عيد الفطر" },
    {10, 25, HEV_DEATH, "Imam Sadiq (as) shahadat",     "شهادة الإمام الصادق (ع)" },

    /* Dhu al-Qa'dah */
    {11, 11, HEV_BIRTH, "Imam Rida (as) wiladat",       "ولادة الإمام الرضا (ع)" },
    {11, 29, HEV_DEATH, "Imam Jawad (as) shahadat",     "شهادة الإمام الجواد (ع)" },

    /* Dhu al-Hijjah */
    {12,  7, HEV_DEATH, "Imam Baqir (as) shahadat",     "شهادة الإمام الباقر (ع)" },
    {12,  9, HEV_OTHER, "Day of Arafah",                "يوم عرفة" },
    {12, 10, HEV_EID,   "Eid al-Adha",                  "عيد الأضحى" },
    {12, 15, HEV_BIRTH, "Imam Hadi (as) wiladat",       "ولادة الإمام الهادي (ع)" },
    {12, 18, HEV_EID,   "Eid al-Ghadir",                "عيد الغدير" },
    {12, 24, HEV_EID,   "Eid al-Mubahila",              "عيد المباهلة" },
};

#define N_EVENTS ((int)(sizeof(EVENTS) / sizeof(EVENTS[0])))

const char *hijri_event_kind_tag(HijriEventKind k, int arabic) {
    if (arabic) {
        switch (k) {
        case HEV_BIRTH: return "و"; /* wiladat */
        case HEV_DEATH: return "ش"; /* shahadat */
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
    return arabic ? "لا مناسبات إسلامية بارزة" : "No major Islamic event";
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
