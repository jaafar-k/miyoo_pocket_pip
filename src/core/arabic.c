/*
 * Arabic join + RTL prep used by gfx_text*. See arabic.h.
 * Digits stay LTR inside numbers so ١٤٤٨ doesn't become ٨٤٤١ when a run reverses.
 */
#include "arabic.h"
#include "utf8.h"

/* Presentation Forms-B: [isolated, final, initial, medial]. 0 = no form. */
static const unsigned AR_FORMS[][4] = {
    /* 0621 ء */ {0xFE80, 0xFE80, 0, 0},
    /* 0622 آ */ {0xFE81, 0xFE82, 0, 0},
    /* 0623 أ */ {0xFE83, 0xFE84, 0, 0},
    /* 0624 ؤ */ {0xFE85, 0xFE86, 0, 0},
    /* 0625 إ */ {0xFE87, 0xFE88, 0, 0},
    /* 0626 ئ */ {0xFE89, 0xFE8A, 0xFE8B, 0xFE8C},
    /* 0627 ا */ {0xFE8D, 0xFE8E, 0, 0},
    /* 0628 ب */ {0xFE8F, 0xFE90, 0xFE91, 0xFE92},
    /* 0629 ة */ {0xFE93, 0xFE94, 0, 0},
    /* 062A ت */ {0xFE95, 0xFE96, 0xFE97, 0xFE98},
    /* 062B ث */ {0xFE99, 0xFE9A, 0xFE9B, 0xFE9C},
    /* 062C ج */ {0xFE9D, 0xFE9E, 0xFE9F, 0xFEA0},
    /* 062D ح */ {0xFEA1, 0xFEA2, 0xFEA3, 0xFEA4},
    /* 062E خ */ {0xFEA5, 0xFEA6, 0xFEA7, 0xFEA8},
    /* 062F د */ {0xFEA9, 0xFEAA, 0, 0},
    /* 0630 ذ */ {0xFEAB, 0xFEAC, 0, 0},
    /* 0631 ر */ {0xFEAD, 0xFEAE, 0, 0},
    /* 0632 ز */ {0xFEAF, 0xFEB0, 0, 0},
    /* 0633 س */ {0xFEB1, 0xFEB2, 0xFEB3, 0xFEB4},
    /* 0634 ش */ {0xFEB5, 0xFEB6, 0xFEB7, 0xFEB8},
    /* 0635 ص */ {0xFEB9, 0xFEBA, 0xFEBB, 0xFEBC},
    /* 0636 ض */ {0xFEBD, 0xFEBE, 0xFEBF, 0xFEC0},
    /* 0637 ط */ {0xFEC1, 0xFEC2, 0xFEC3, 0xFEC4},
    /* 0638 ظ */ {0xFEC5, 0xFEC6, 0xFEC7, 0xFEC8},
    /* 0639 ع */ {0xFEC9, 0xFECA, 0xFECB, 0xFECC},
    /* 063A غ */ {0xFECD, 0xFECE, 0xFECF, 0xFED0},
    /* 063B */ {0, 0, 0, 0},
    /* 063C */ {0, 0, 0, 0},
    /* 063D */ {0, 0, 0, 0},
    /* 063E */ {0, 0, 0, 0},
    /* 063F */ {0, 0, 0, 0},
    /* 0640 ـ */ {0x0640, 0x0640, 0x0640, 0x0640},
    /* 0641 ف */ {0xFED1, 0xFED2, 0xFED3, 0xFED4},
    /* 0642 ق */ {0xFED5, 0xFED6, 0xFED7, 0xFED8},
    /* 0643 ك */ {0xFED9, 0xFEDA, 0xFEDB, 0xFEDC},
    /* 0644 ل */ {0xFEDD, 0xFEDE, 0xFEDF, 0xFEE0},
    /* 0645 م */ {0xFEE1, 0xFEE2, 0xFEE3, 0xFEE4},
    /* 0646 ن */ {0xFEE5, 0xFEE6, 0xFEE7, 0xFEE8},
    /* 0647 ه */ {0xFEE9, 0xFEEA, 0xFEEB, 0xFEEC},
    /* 0648 و */ {0xFEED, 0xFEEE, 0, 0},
    /* 0649 ى */ {0xFEEF, 0xFEF0, 0, 0},
    /* 064A ي */ {0xFEF1, 0xFEF2, 0xFEF3, 0xFEF4},
};

/* Lam-Alef ligatures: alef variants -> [isolated, final] */
static unsigned lam_alef_lig(unsigned alef, int joins_prev) {
    unsigned iso = 0, fin = 0;
    switch (alef) {
    case 0x0622: iso = 0xFEF5; fin = 0xFEF6; break;
    case 0x0623: iso = 0xFEF7; fin = 0xFEF8; break;
    case 0x0625: iso = 0xFEF9; fin = 0xFEFA; break;
    case 0x0627: iso = 0xFEFB; fin = 0xFEFC; break;
    default: return 0;
    }
    return joins_prev ? fin : iso;
}

bool arabic_is_letter(unsigned cp) {
    return cp >= 0x0621 && cp <= 0x064A;
}

bool arabic_is_rtl_char(unsigned cp) {
    if (arabic_is_letter(cp)) return true;
    if (cp == 0x0640) return true; /* tatweel */
    if (cp >= 0x060C && cp <= 0x061F) return true; /* punctuation */
    if (cp >= 0xFE70 && cp <= 0xFEFF) return true;
    /* Arabic-Indic digits are LTR within the number (like Latin digits) —
     * marking them RTL flipped ١٤٤٨ → ٨٤٤١ during run reversal. */
    return false;
}

bool arabic_line_needs_rtl(const char *utf8) {
    const char *p = utf8;
    while (p && *p) {
        unsigned cp = utf8_next(&p);
        if (arabic_is_rtl_char(cp)) return true;
    }
    return false;
}

unsigned arabic_base_letter(unsigned cp) {
    if (cp >= 0x0621 && cp <= 0x064A) return cp;
    if (cp == 0x0640) return 0x0640;
    /* Presentation Forms-B → approximate base (for glyph lookup) */
    static const struct { unsigned lo, hi, base; } map[] = {
        {0xFE80, 0xFE80, 0x0621},
        {0xFE81, 0xFE82, 0x0622},
        {0xFE83, 0xFE84, 0x0623},
        {0xFE85, 0xFE86, 0x0624},
        {0xFE87, 0xFE88, 0x0625},
        {0xFE89, 0xFE8C, 0x0626},
        {0xFE8D, 0xFE8E, 0x0627},
        {0xFE8F, 0xFE92, 0x0628},
        {0xFE93, 0xFE94, 0x0629},
        {0xFE95, 0xFE98, 0x062A},
        {0xFE99, 0xFE9C, 0x062B},
        {0xFE9D, 0xFEA0, 0x062C},
        {0xFEA1, 0xFEA4, 0x062D},
        {0xFEA5, 0xFEA8, 0x062E},
        {0xFEA9, 0xFEAA, 0x062F},
        {0xFEAB, 0xFEAC, 0x0630},
        {0xFEAD, 0xFEAE, 0x0631},
        {0xFEAF, 0xFEB0, 0x0632},
        {0xFEB1, 0xFEB4, 0x0633},
        {0xFEB5, 0xFEB8, 0x0634},
        {0xFEB9, 0xFEBC, 0x0635},
        {0xFEBD, 0xFEC0, 0x0636},
        {0xFEC1, 0xFEC4, 0x0637},
        {0xFEC5, 0xFEC8, 0x0638},
        {0xFEC9, 0xFECC, 0x0639},
        {0xFECD, 0xFED0, 0x063A},
        {0xFED1, 0xFED4, 0x0641},
        {0xFED5, 0xFED8, 0x0642},
        {0xFED9, 0xFEDC, 0x0643},
        {0xFEDD, 0xFEE0, 0x0644},
        {0xFEE1, 0xFEE4, 0x0645},
        {0xFEE5, 0xFEE8, 0x0646},
        {0xFEE9, 0xFEEC, 0x0647},
        {0xFEED, 0xFEEE, 0x0648},
        {0xFEEF, 0xFEF0, 0x0649},
        {0xFEF1, 0xFEF4, 0x064A},
        {0xFEF5, 0xFEF6, 0x0622}, /* lam-alef madda → show as آ-ish via ل overlay; use آ */
        {0xFEF7, 0xFEF8, 0x0623},
        {0xFEF9, 0xFEFA, 0x0625},
        {0xFEFB, 0xFEFC, 0x0627},
    };
    for (unsigned i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        if (cp >= map[i].lo && cp <= map[i].hi) return map[i].base;
    }
    return 0;
}

static int can_join(unsigned cp) {
    if (!arabic_is_letter(cp) && cp != 0x0640) return 0;
    if (cp == 0x0640) return 1;
    unsigned idx = cp - 0x0621;
    if (idx >= sizeof(AR_FORMS) / sizeof(AR_FORMS[0])) return 0;
    return AR_FORMS[idx][2] != 0; /* has initial → dual-joining */
}

static unsigned shape_one(unsigned prev, unsigned cp, unsigned next) {
    if (!arabic_is_letter(cp) && cp != 0x0640) return cp;
    if (cp == 0x0640) return cp;

    /* Lam + Alef ligature */
    if (cp == 0x0644 && (next == 0x0622 || next == 0x0623 || next == 0x0625 || next == 0x0627)) {
        return lam_alef_lig(next, can_join(prev));
    }
    /* Skip alef consumed by previous lam */
    if ((cp == 0x0622 || cp == 0x0623 || cp == 0x0625 || cp == 0x0627) && prev == 0x0644)
        return 0; /* marker: skip */

    unsigned idx = cp - 0x0621;
    if (idx >= sizeof(AR_FORMS) / sizeof(AR_FORMS[0])) return cp;
    int join_prev = can_join(prev) && arabic_is_letter(prev);
    int join_next = can_join(cp) && (arabic_is_letter(next) || next == 0x0640);
    /* If next is alef after lam we already handled; for join_next after lam before alef, lam becomes lig */
    if (cp == 0x0644 && (next == 0x0622 || next == 0x0623 || next == 0x0625 || next == 0x0627))
        join_next = 0;

    int form = (join_next ? 2 : 0) | (join_prev ? 1 : 0);
    /* form: 0 iso, 1 final, 2 initial, 3 medial */
    unsigned shaped = AR_FORMS[idx][form];
    if (!shaped) shaped = AR_FORMS[idx][join_prev ? 1 : 0];
    if (!shaped) shaped = cp;
    return shaped;
}

static bool is_rtl_cp(unsigned cp) {
    if (arabic_is_rtl_char(cp)) return true;
    unsigned base = arabic_base_letter(cp);
    return base != 0 && arabic_is_letter(base);
}

/* Neutrals that should ride with the RTL paragraph (not split as LTR runs). */
static bool is_rtl_neutral(unsigned cp) {
    switch (cp) {
    case '(': case ')':
    case '[': case ']':
    case '<': case '>':
    case ':':
    case 0xFF08: case 0xFF09: /* fullwidth ( ) */
    case 0xFF3B: case 0xFF3D: /* fullwidth [ ] */
    case 0xFF1C: case 0xFF1E: /* fullwidth < > */
    case 0xFF1A:              /* fullwidth : */
        return true;
    default:
        return false;
    }
}

/* Mirror paired punct after RTL run reversal (glyphs don't auto-flip). */
static unsigned mirror_pair(unsigned cp) {
    switch (cp) {
    case '(': return ')';
    case ')': return '(';
    case '[': return ']';
    case ']': return '[';
    case '<': return '>';
    case '>': return '<';
    case 0xFF08: return 0xFF09;
    case 0xFF09: return 0xFF08;
    case 0xFF3B: return 0xFF3D;
    case 0xFF3D: return 0xFF3B;
    case 0xFF1C: return 0xFF1E;
    case 0xFF1E: return 0xFF1C;
    default: return cp;
    }
}

int arabic_join_form(unsigned cp) {
    if (cp == 0x0640) return 3; /* tatweel acts medial */
    if (cp >= 0xFEF5 && cp <= 0xFEFC) return (cp & 1) ? 1 : 0; /* lam-alef iso/fina */
    if (cp < 0xFE80 || cp > 0xFEF4) return 0; /* unshaped / other → isolated look */
    for (unsigned i = 0; i < sizeof(AR_FORMS) / sizeof(AR_FORMS[0]); i++) {
        for (int f = 0; f < 4; f++) {
            if (AR_FORMS[i][f] == cp) return f;
        }
    }
    return 0;
}

int arabic_prepare_draw(const char *utf8, unsigned *out, int out_cap) {
    if (!utf8 || !out || out_cap <= 0) return 0;
    unsigned logical[512];
    int n = 0;
    const char *p = utf8;
    while (*p && n < 512) {
        unsigned cp = utf8_next(&p);
        if (cp) logical[n++] = cp;
    }

    unsigned shaped[512];
    int sn = 0;
    for (int i = 0; i < n && sn < 512; i++) {
        unsigned prev = i > 0 ? logical[i - 1] : 0;
        unsigned next = i + 1 < n ? logical[i + 1] : 0;
        unsigned s = shape_one(prev, logical[i], next);
        if (s == 0) continue; /* skipped alef in lam-alef */
        shaped[sn++] = s;
    }

    bool has_rtl = false;
    for (int i = 0; i < sn; i++) {
        if (is_rtl_cp(shaped[i])) { has_rtl = true; break; }
    }

    /* Pure LTR: keep order (UI labels, English notes). */
    if (!has_rtl) {
        int o = sn < out_cap ? sn : out_cap;
        for (int i = 0; i < o; i++) out[i] = shaped[i];
        return o;
    }

    /* RTL paragraph: segment runs, emit in reverse run order.
     * RTL runs are reversed for left-to-right blitting (first logical on the right).
     * Spaces/parens take paragraph direction so "（ع）" and "٢٣ شهر" stay intact. */
    typedef struct { int start, len; int rtl; } Run;
    Run runs[256];
    int rc = 0;
    for (int i = 0; i < sn && rc < 256; ) {
        int rtl = is_rtl_cp(shaped[i]) || shaped[i] == ' ' || is_rtl_neutral(shaped[i]);
        int j = i + 1;
        while (j < sn) {
            int r = is_rtl_cp(shaped[j]) || shaped[j] == ' ' || is_rtl_neutral(shaped[j]);
            if (r != rtl) break;
            j++;
        }
        runs[rc].start = i;
        runs[rc].len = j - i;
        runs[rc].rtl = rtl;
        rc++;
        i = j;
    }

    int o = 0;
    for (int r = rc - 1; r >= 0 && o < out_cap; r--) {
        int a = runs[r].start;
        int b = a + runs[r].len;
        if (runs[r].rtl) {
            for (int k = b - 1; k >= a && o < out_cap; k--)
                out[o++] = mirror_pair(shaped[k]); /* （ع） stays bowl-correct after reverse */
        } else {
            for (int k = a; k < b && o < out_cap; k++)
                out[o++] = shaped[k];
        }
    }
    return o;
}
