#ifndef POCKETPIP_GFX_H
#define POCKETPIP_GFX_H

#include "common.h"
#include "theme.h"

typedef struct {
    SDL_Surface *screen; /* draw target (always a software surface on device) */
    SDL_Surface *hw;     /* real video surface; NULL when screen is the window */
    ThemeColors colors;
    int scanlines;
    int font_scale; /* 1=small, 2=normal, 3=large */
    int font_face;  /* 0=CRT 8x8, 1=Libron+Adir */
    SDL_Rect clip;
    int clip_on;
} Gfx;

bool gfx_init(Gfx *g, const char *title);
void gfx_shutdown(Gfx *g);
void gfx_set_theme(Gfx *g, const ThemeColors *c, int scanlines);
void gfx_set_font_size(Gfx *g, int font_size); /* 1=small, 2=normal, 3=large */
void gfx_set_font_face(Gfx *g, int font_face); /* 0=CRT, 1=BOOK */
int gfx_scale(const Gfx *g, int relative);     /* glyph advance width in pixels */
int gfx_line_h(const Gfx *g);                  /* body line height */
void gfx_glyph_px(const Gfx *g, int relative, int *cw, int *ch);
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

/* Bitmap font (CRT 8x8 or BOOK 8x16). `scale` is relative (1=body); font_size applies.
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
