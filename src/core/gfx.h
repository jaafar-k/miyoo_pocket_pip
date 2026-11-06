#ifndef POCKETPIP_GFX_H
#define POCKETPIP_GFX_H

/*
 * Software renderer on top of an SDL 1.2 Surface (640×480).
 *
 * Think canvas 2D without a retained scene graph: clear → draw primitives/text →
 * post-process (vignette, scanlines) → Flip. Colors are 0xRRGGBB; we MapRGB
 * into whatever pixel format the surface actually uses (16-bit desktop / 32 Miyoo).
 *
 * Text: baked 8×8 CRT for Latin, 29LT Adir (from font_book.h) for Arabic.
 *
 * Gfx field cheat-sheet:
 *   screen       — the SDL_Surface we poke pixels into
 *   font_scale   — 1..3 preset, or 4 = custom (then en_px/ar_px apply)
 *   en_px/ar_px  — glyph cell height in pixels for Latin / Arabic
 *   latin_bump   — temporary +1 size step for journal/note body readability
 *   clip / clip_on — optional scissor rect (e.g. text body panels)
 *   scale arg on text fns — relative multiplier (usually 1 = body size)
 */

#include "common.h"
#include "theme.h"

typedef struct {
    SDL_Surface *screen;
    ThemeColors colors;
    int scanlines;
    int vignette;   /* 0/1 — corner/edge darken post-pass */
    int font_scale; /* 1=small..3=large (preset); 4=custom uses en_px/ar_px */
    int en_px;      /* Latin CRT cell height in pixels */
    int ar_px;      /* Arabic Adir cell height in pixels */
    int latin_bump; /* journal/note body: nudge Latin only */
    SDL_Rect clip;
    int clip_on;
} Gfx;

bool gfx_init(Gfx *g, const char *title);
void gfx_shutdown(Gfx *g);
void gfx_set_theme(Gfx *g, const ThemeColors *c, int scanlines, int vignette);
void gfx_set_font_size(Gfx *g, int font_size); /* preset 1..3 (compat) */
void gfx_set_fonts(Gfx *g, int font_size, int en_px, int ar_px); /* 4=custom */
int gfx_scale(const Gfx *g, int relative);     /* glyph advance width in pixels */
int gfx_line_h(const Gfx *g);                  /* body line height */
void gfx_glyph_px(const Gfx *g, int relative, int *cw, int *ch);
/* Adir cell size (custom ar_px, or preset). */
void gfx_adir_cell_px(const Gfx *g, int *cw, int *ch);
/* Largest baked Adir cell strictly below ar_px (1:1 draw, no NN stretch). */
int gfx_adir_px_below(int ar_px);
void gfx_begin(Gfx *g);
void gfx_end(Gfx *g);

void gfx_clear(Gfx *g, Uint32 color);
void gfx_pixel(Gfx *g, int x, int y, Uint32 color);
void gfx_hline(Gfx *g, int x, int y, int w, Uint32 color);
void gfx_vline(Gfx *g, int x, int y, int h, Uint32 color);
void gfx_rect(Gfx *g, int x, int y, int w, int h, Uint32 color);
void gfx_fill(Gfx *g, int x, int y, int w, int h, Uint32 color);
void gfx_panel(Gfx *g, int x, int y, int w, int h);
/* Clip subsequent draws to [x,y,w,h]. Pass w/h <=0 or gfx_clip_clear to disable. */
void gfx_clip_set(Gfx *g, int x, int y, int w, int h);
void gfx_clip_clear(Gfx *g);

/* CRT 8x8 for Latin; 29LT Adir for Arabic. `scale` is relative (1=body); font_size applies.
 * Text APIs accept UTF-8 (ASCII + Arabic). */
int gfx_char(Gfx *g, int x, int y, char ch, Uint32 color, int scale);
int gfx_codepoint(Gfx *g, int x, int y, unsigned cp, Uint32 color, int scale);
int gfx_text(Gfx *g, int x, int y, const char *s, Uint32 color, int scale);
/* Single line in [x, x+w). Arabic/RTL lines are right-aligned. */
int gfx_text_line(Gfx *g, int x, int y, int w, const char *s, Uint32 color, int scale);
int gfx_text_w(const Gfx *g, const char *s, int scale);
int gfx_text_centered(Gfx *g, int cx, int y, const char *s, Uint32 color, int scale);
void gfx_text_clipped(Gfx *g, int x, int y, int max_w, const char *s, Uint32 color, int scale);
/* Max display columns (glyphs) that fit in max_w pixels. */
int gfx_text_cols(const Gfx *g, int max_w, int scale);

#endif
