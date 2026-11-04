#ifndef POCKETPIP_GFX_H
#define POCKETPIP_GFX_H

#include "common.h"
#include "theme.h"

typedef struct {
    SDL_Surface *screen;
    ThemeColors colors;
    int scanlines;
    int font_scale; /* 1 or 2 */
} Gfx;

bool gfx_init(Gfx *g, const char *title);
void gfx_shutdown(Gfx *g);
void gfx_set_theme(Gfx *g, const ThemeColors *c, int scanlines);
void gfx_begin(Gfx *g);
void gfx_end(Gfx *g);

void gfx_clear(Gfx *g, Uint32 color);
void gfx_pixel(Gfx *g, int x, int y, Uint32 color);
void gfx_hline(Gfx *g, int x, int y, int w, Uint32 color);
void gfx_vline(Gfx *g, int x, int y, int h, Uint32 color);
void gfx_rect(Gfx *g, int x, int y, int w, int h, Uint32 color);
void gfx_fill(Gfx *g, int x, int y, int w, int h, Uint32 color);
void gfx_panel(Gfx *g, int x, int y, int w, int h);

/* 8x8 bitmap font; scale 1 or 2. Returns advance width. */
int gfx_char(Gfx *g, int x, int y, char ch, Uint32 color, int scale);
int gfx_text(Gfx *g, int x, int y, const char *s, Uint32 color, int scale);
int gfx_text_w(const char *s, int scale);
int gfx_text_centered(Gfx *g, int cx, int y, const char *s, Uint32 color, int scale);
void gfx_text_clipped(Gfx *g, int x, int y, int max_w, const char *s, Uint32 color, int scale);

#endif
