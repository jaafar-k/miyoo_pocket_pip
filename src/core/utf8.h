#ifndef POCKETPIP_UTF8_H
#define POCKETPIP_UTF8_H

/*
 * Minimal UTF-8 helpers (C strings are bytes; Arabic needs codepoints).
 *
 * Important: cursor offsets in journal/notes/VKB are *byte* offsets into the
 * buffer — use utf8_prev_off / utf8_seq_len when moving the caret so we never
 * land mid-character.
 */

#include <stddef.h>

/* Decode one codepoint; advances *s. Returns 0 on NUL/invalid (still advances 1 on invalid). */
unsigned utf8_next(const char **s);

/* Encode codepoint into out (max 4 bytes + NUL space). Returns bytes written, 0 on fail. */
int utf8_put(char *out, size_t cap, unsigned cp);

/* Byte length of one UTF-8 sequence at s (1..4), or 1 if invalid. */
int utf8_seq_len(const char *s);

/* Move cursor back one codepoint within [start, cur). Returns new cursor offset. */
size_t utf8_prev_off(const char *start, size_t cur);

/* Count Unicode codepoints (not bytes). */
int utf8_count(const char *s);

/* Copy one display line into out (up to max_cols codepoints, or until newline).
 * Prefers wrapping at the last space so words stay intact; only hard-breaks a
 * word if it alone exceeds max_cols. Returns pointer past consumed input
 * (newline and the wrap space are consumed but not copied). */
const char *utf8_copy_line(const char *s, char *out, size_t out_cap, int max_cols);

#endif
