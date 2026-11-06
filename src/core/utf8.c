/* UTF-8 encode/decode — see utf8.h. No ICU; just the RFC patterns. */
#include "utf8.h"
#include <string.h>

int utf8_seq_len(const char *s) {
    unsigned char c = (unsigned char)*s;
    if (c == 0) return 0;
    if (c < 0x80) return 1;
    if ((c & 0xE0) == 0xC0) return 2;
    if ((c & 0xF0) == 0xE0) return 3;
    if ((c & 0xF8) == 0xF0) return 4;
    return 1;
}

unsigned utf8_next(const char **s) {
    const unsigned char *p = (const unsigned char *)*s;
    if (!p || !*p) return 0;
    unsigned char c0 = p[0];
    if (c0 < 0x80) {
        *s = (const char *)(p + 1);
        return c0;
    }
    if ((c0 & 0xE0) == 0xC0 && p[1]) {
        unsigned cp = ((c0 & 0x1F) << 6) | (p[1] & 0x3F);
        *s = (const char *)(p + 2);
        return cp;
    }
    if ((c0 & 0xF0) == 0xE0 && p[1] && p[2]) {
        unsigned cp = ((c0 & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
        *s = (const char *)(p + 3);
        return cp;
    }
    if ((c0 & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) {
        unsigned cp = ((c0 & 0x07) << 18) | ((p[1] & 0x3F) << 12) |
                      ((p[2] & 0x3F) << 6) | (p[3] & 0x3F);
        *s = (const char *)(p + 4);
        return cp;
    }
    *s = (const char *)(p + 1);
    return 0xFFFD;
}

int utf8_put(char *out, size_t cap, unsigned cp) {
    if (!out || cap < 2) return 0;
    int n = 0;
    if (cp < 0x80) {
        if (cap < 2) return 0;
        out[0] = (char)cp;
        n = 1;
    } else if (cp < 0x800) {
        if (cap < 3) return 0;
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        n = 2;
    } else if (cp < 0x10000) {
        if (cap < 4) return 0;
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        n = 3;
    } else if (cp < 0x110000) {
        if (cap < 5) return 0;
        out[0] = (char)(0xF0 | (cp >> 18));
        out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[3] = (char)(0x80 | (cp & 0x3F));
        n = 4;
    } else {
        return 0;
    }
    out[n] = 0;
    return n;
}

size_t utf8_prev_off(const char *start, size_t cur) {
    if (cur == 0) return 0;
    size_t i = cur - 1;
    while (i > 0 && ((unsigned char)start[i] & 0xC0) == 0x80) i--;
    return i;
}

int utf8_count(const char *s) {
    int n = 0;
    while (s && *s) {
        utf8_next(&s);
        n++;
    }
    return n;
}

static int is_wrap_space(unsigned cp) {
    return cp == ' ' || cp == '\t';
}

const char *utf8_copy_line(const char *s, char *out, size_t out_cap, int max_cols) {
    if (!s || !out || out_cap == 0) return s;
    size_t o = 0;
    int cols = 0;
    /* Last space glyph: out byte index of the space, input pointer at that space. */
    size_t last_space_o = (size_t)-1;
    const char *last_space_s = NULL;
    out[0] = 0;

    while (*s) {
        if (*s == '\n') {
            s++;
            break;
        }
        if (*s == '\r') { s++; continue; }

        /* Line is full — soft-wrap at last space so the next word stays intact. */
        if (cols >= max_cols) {
            if (*s == ' ' || *s == '\t') {
                while (*s == ' ' || *s == '\t') s++;
                break;
            }
            if (last_space_s) {
                out[last_space_o] = 0;
                s = last_space_s;
                utf8_next(&s); /* consume the wrap space */
                while (*s == ' ' || *s == '\t') s++;
            }
            break;
        }

        const char *before = s;
        unsigned cp = utf8_next(&s);
        size_t n = (size_t)(s - before);
        if (o + n >= out_cap) {
            s = before;
            break;
        }
        if (is_wrap_space(cp)) {
            last_space_o = o;
            last_space_s = before;
        }
        memcpy(out + o, before, n);
        o += n;
        out[o] = 0;
        cols++;
    }
    return s;
}
