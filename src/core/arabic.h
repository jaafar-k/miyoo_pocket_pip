#ifndef POCKETPIP_ARABIC_H
#define POCKETPIP_ARABIC_H

/*
 * Arabic shaping for our bitmap font.
 *
 * Stored text is logical UTF-8 (what you type). Before drawing we:
 *   1. pick Presentation Forms-B glyphs (isolated/final/initial/medial)
 *   2. fold Lam+Alef into ligatures
 *   3. reverse RTL runs so left-to-right blit order looks correct
 *
 * Web analogy: the browser does this via HarfBuzz; we do a minimal subset.
 */

#include <stddef.h>
#include <stdbool.h>

bool arabic_is_letter(unsigned cp);
bool arabic_is_rtl_char(unsigned cp);
bool arabic_line_needs_rtl(const char *utf8);

/* Map any Arabic/presentation codepoint to base letter 0x0621..0x064A (or 0). */
unsigned arabic_base_letter(unsigned cp);

/* Presentation join form: 0=isolated 1=final 2=initial 3=medial */
int arabic_join_form(unsigned cp);

/* Shape logical UTF-8 into visual codepoints (RTL runs reversed in LTR base).
 * Returns count written to out[]. out_cap is max codepoints. */
int arabic_prepare_draw(const char *utf8, unsigned *out, int out_cap);

#endif
