/*
 * Graphics backend — see gfx.h for the big picture.
 *
 * Sections below:
 *   FONT8          — tiny CRT bitmap for ASCII
 *   init / theme   — SDL surface setup
 *   primitives     — pixel/line/rect/fill/panel/clip
 *   post-process   — vignette + scanlines + Miyoo 180° rotate in gfx_end
 *   text           — Latin blit + Adir glyphs + UTF-8 / RTL helpers
 *
 * font_book.h is generated (tools/gen_font_book.py); don't hand-edit it.
 */
#include "gfx.h"
#include "utf8.h"
#include "arabic.h"
#include "font_book.h"

/* 8x8 ASCII font (32..127), row-major — LSB is the leftmost pixel */
static const unsigned char FONT8[96][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* space */
    {0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00},
    {0x36,0x36,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x36,0x36,0x7F,0x36,0x7F,0x36,0x36,0x00},
    {0x0C,0x3E,0x03,0x1E,0x30,0x1F,0x0C,0x00},
    {0x00,0x63,0x33,0x18,0x0C,0x66,0x63,0x00},
    {0x1C,0x36,0x1C,0x6E,0x3B,0x33,0x6E,0x00},
    {0x06,0x06,0x03,0x00,0x00,0x00,0x00,0x00},
    {0x18,0x0C,0x06,0x06,0x06,0x0C,0x18,0x00},
    {0x06,0x0C,0x18,0x18,0x18,0x0C,0x06,0x00},
    {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00},
    {0x00,0x0C,0x0C,0x3F,0x0C,0x0C,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C,0x06},
    {0x00,0x00,0x00,0x3F,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C,0x00},
    {0x60,0x30,0x18,0x0C,0x06,0x03,0x01,0x00},
    {0x3E,0x63,0x73,0x7B,0x6F,0x67,0x3E,0x00},
    {0x0C,0x0E,0x0C,0x0C,0x0C,0x0C,0x3F,0x00},
    {0x1E,0x33,0x30,0x1C,0x06,0x33,0x3F,0x00},
    {0x1E,0x33,0x30,0x1C,0x30,0x33,0x1E,0x00},
    {0x38,0x3C,0x36,0x33,0x7F,0x30,0x78,0x00},
    {0x3F,0x03,0x1F,0x30,0x30,0x33,0x1E,0x00},
    {0x1C,0x06,0x03,0x1F,0x33,0x33,0x1E,0x00},
    {0x3F,0x33,0x30,0x18,0x0C,0x0C,0x0C,0x00},
    {0x1E,0x33,0x33,0x1E,0x33,0x33,0x1E,0x00},
    {0x1E,0x33,0x33,0x3E,0x30,0x18,0x0E,0x00},
    {0x00,0x0C,0x0C,0x00,0x00,0x0C,0x0C,0x00},
    {0x00,0x0C,0x0C,0x00,0x00,0x0C,0x0C,0x06},
    {0x18,0x0C,0x06,0x03,0x06,0x0C,0x18,0x00},
    {0x00,0x00,0x3F,0x00,0x00,0x3F,0x00,0x00},
    {0x06,0x0C,0x18,0x30,0x18,0x0C,0x06,0x00},
    {0x1E,0x33,0x30,0x18,0x0C,0x00,0x0C,0x00},
    {0x3E,0x63,0x7B,0x7B,0x7B,0x03,0x1E,0x00},
    {0x0C,0x1E,0x33,0x33,0x3F,0x33,0x33,0x00},
    {0x3F,0x66,0x66,0x3E,0x66,0x66,0x3F,0x00},
    {0x3C,0x66,0x03,0x03,0x03,0x66,0x3C,0x00},
    {0x1F,0x36,0x66,0x66,0x66,0x36,0x1F,0x00},
    {0x7F,0x46,0x16,0x1E,0x16,0x46,0x7F,0x00},
    {0x7F,0x46,0x16,0x1E,0x16,0x06,0x0F,0x00},
    {0x3C,0x66,0x03,0x03,0x73,0x66,0x7C,0x00},
    {0x33,0x33,0x33,0x3F,0x33,0x33,0x33,0x00},
    {0x1E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0x00},
    {0x78,0x30,0x30,0x30,0x33,0x33,0x1E,0x00},
    {0x67,0x66,0x36,0x1E,0x36,0x66,0x67,0x00},
    {0x0F,0x06,0x06,0x06,0x46,0x66,0x7F,0x00},
    {0x63,0x77,0x7F,0x7F,0x6B,0x63,0x63,0x00},
    {0x63,0x67,0x6F,0x7B,0x73,0x63,0x63,0x00},
    {0x1C,0x36,0x63,0x63,0x63,0x36,0x1C,0x00},
    {0x3F,0x66,0x66,0x3E,0x06,0x06,0x0F,0x00},
    {0x1E,0x33,0x33,0x33,0x3B,0x1E,0x38,0x00},
    {0x3F,0x66,0x66,0x3E,0x36,0x66,0x67,0x00},
    {0x1E,0x33,0x07,0x0E,0x38,0x33,0x1E,0x00},
    {0x3F,0x2D,0x0C,0x0C,0x0C,0x0C,0x1E,0x00},
    {0x33,0x33,0x33,0x33,0x33,0x33,0x3F,0x00},
    {0x33,0x33,0x33,0x33,0x33,0x1E,0x0C,0x00},
    {0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00},
    {0x63,0x63,0x36,0x1C,0x1C,0x36,0x63,0x00},
    {0x33,0x33,0x33,0x1E,0x0C,0x0C,0x1E,0x00},
    {0x7F,0x63,0x31,0x18,0x4C,0x66,0x7F,0x00},
    {0x1E,0x06,0x06,0x06,0x06,0x06,0x1E,0x00},
    {0x03,0x06,0x0C,0x18,0x30,0x60,0x40,0x00},
    {0x1E,0x18,0x18,0x18,0x18,0x18,0x1E,0x00},
    {0x08,0x1C,0x36,0x63,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF},
    {0x0C,0x0C,0x18,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x1E,0x30,0x3E,0x33,0x6E,0x00},
    {0x07,0x06,0x06,0x3E,0x66,0x66,0x3B,0x00},
    {0x00,0x00,0x1E,0x33,0x03,0x33,0x1E,0x00},
    {0x38,0x30,0x30,0x3e,0x33,0x33,0x6E,0x00},
    {0x00,0x00,0x1E,0x33,0x3f,0x03,0x1E,0x00},
    {0x1C,0x36,0x06,0x0f,0x06,0x06,0x0F,0x00},
    {0x00,0x00,0x6E,0x33,0x33,0x3E,0x30,0x1F},
    {0x07,0x06,0x36,0x6E,0x66,0x66,0x67,0x00},
    {0x0C,0x00,0x0E,0x0C,0x0C,0x0C,0x1E,0x00},
    {0x30,0x00,0x30,0x30,0x30,0x33,0x33,0x1E},
    {0x07,0x06,0x66,0x36,0x1E,0x36,0x67,0x00},
    {0x0E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0x00},
    {0x00,0x00,0x33,0x7F,0x7F,0x6B,0x63,0x00},
    {0x00,0x00,0x1F,0x33,0x33,0x33,0x33,0x00},
    {0x00,0x00,0x1E,0x33,0x33,0x33,0x1E,0x00},
    {0x00,0x00,0x3B,0x66,0x66,0x3E,0x06,0x0F},
    {0x00,0x00,0x6E,0x33,0x33,0x3E,0x30,0x78},
    {0x00,0x00,0x3B,0x6E,0x66,0x06,0x0F,0x00},
    {0x00,0x00,0x3E,0x03,0x1E,0x30,0x1F,0x00},
    {0x08,0x0C,0x3E,0x0C,0x0C,0x2C,0x18,0x00},
    {0x00,0x00,0x33,0x33,0x33,0x33,0x6E,0x00},
    {0x00,0x00,0x33,0x33,0x33,0x1E,0x0C,0x00},
    {0x00,0x00,0x63,0x6B,0x7F,0x7F,0x36,0x00},
    {0x00,0x00,0x63,0x36,0x1C,0x36,0x63,0x00},
    {0x00,0x00,0x33,0x33,0x33,0x3E,0x30,0x1F},
    {0x00,0x00,0x3F,0x19,0x0C,0x26,0x3F,0x00},
    {0x38,0x0C,0x0C,0x07,0x0C,0x0C,0x38,0x00},
    {0x18,0x18,0x18,0x00,0x18,0x18,0x18,0x00},
    {0x07,0x0C,0x0C,0x38,0x0C,0x0C,0x07,0x00},
    {0x6E,0x3B,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x08,0x1C,0x36,0x63,0x63,0x7F,0x00},
};

/* Pack authoring RGB24 into the surface's native pixel format. */
static Uint32 map_color(SDL_Surface *s, Uint32 rgb24) {
    Uint8 r = (Uint8)((rgb24 >> 16) & 0xFF);
    Uint8 g = (Uint8)((rgb24 >> 8) & 0xFF);
    Uint8 b = (Uint8)(rgb24 & 0xFF);
    return SDL_MapRGB(s->format, r, g, b);
}

bool gfx_init(Gfx *g, const char *title) {
    memset(g, 0, sizeof(*g));
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return false;
    }
    SDL_WM_SetCaption(title, title);
    /* Software surface (SWSURFACE): we poke pixels ourselves.
     * Never SDL_LockSurface across FillRect — that was the green-corruption bug.
     * Onion Flip does not correct panel mount for us; we rotate 180° in gfx_end. */
#ifdef MIYOO
    g->screen = SDL_SetVideoMode(PP_W, PP_H, 32, SDL_SWSURFACE);
#else
    g->screen = SDL_SetVideoMode(PP_W, PP_H, 16, SDL_SWSURFACE);
#endif
    if (!g->screen) {
        fprintf(stderr, "SDL_SetVideoMode: %s\n", SDL_GetError());
        return false;
    }
    SDL_ShowCursor(SDL_DISABLE);
    g->font_scale = 1;
    g->en_px = 8;
    g->ar_px = 23;
    g->latin_bump = 0;
    g->scanlines = 1;
    g->vignette = 0;
    return true;
}

void gfx_shutdown(Gfx *g) {
    (void)g;
    SDL_Quit();
}

void gfx_set_theme(Gfx *g, const ThemeColors *c, int scanlines, int vignette) {
    g->colors = *c;
    g->scanlines = scanlines;
    g->vignette = vignette ? 1 : 0;
}

static int clamp_en_px(int px) {
    if (px < 6) px = 6;
    if (px > 32) px = 32;
    return px;
}

static int clamp_ar_px(int px) {
    if (px < 12) px = 12;
    if (px > 48) px = 48;
    return px;
}

void gfx_set_font_size(Gfx *g, int font_size) {
    gfx_set_fonts(g, font_size, g->en_px, g->ar_px);
}

void gfx_set_fonts(Gfx *g, int font_size, int en_px, int ar_px) {
    if (font_size < 1) font_size = 1;
    if (font_size > 4) font_size = 4;
    g->font_scale = font_size;
    if (font_size <= 3) {
        settings_font_preset_px(font_size, &g->en_px, &g->ar_px);
    } else {
        g->en_px = clamp_en_px(en_px);
        g->ar_px = clamp_ar_px(ar_px);
    }
}

/* Effective Latin cell px (optional body bump toward Adir). */
static int effective_en_px(const Gfx *g, int relative) {
    int px = g->en_px;
    if (g->latin_bump) {
        if (px <= 8) px = 12;
        else if (px <= 12) px = 16;
        else px += 4;
    }
    if (relative < 1) relative = 1;
    px *= relative;
    if (px < 1) px = 1;
    return px;
}

static int effective_ar_px(const Gfx *g, int relative) {
    int px = g->ar_px;
    if (relative < 1) relative = 1;
    px *= relative;
    if (px < 1) px = 1;
    return px;
}

void gfx_glyph_px(const Gfx *g, int relative, int *cw, int *ch) {
    int px = effective_en_px(g, relative);
    if (cw) *cw = px;
    if (ch) *ch = px;
}

void gfx_adir_cell_px(const Gfx *g, int *cw, int *ch) {
    int px = effective_ar_px(g, 1);
    if (cw) *cw = px;
    if (ch) *ch = px;
}

static int is_arabic_cp(unsigned cp) {
    if (cp == 0x060C || cp == 0x061B || cp == 0x061F || cp == 0x0640) return 1;
    /* Fullwidth / Unicode punct — Arabic UI only (ASCII stays Latin elsewhere) */
    if (cp == 0xFF08 || cp == 0xFF09 || cp == 0xFF0B || cp == 0x2212) return 1;
    if (cp == 0xFF0F || cp == 0xFF3B || cp == 0xFF3D || cp == 0xFF0A) return 1;
    if (cp == 0xFF1C || cp == 0xFF1E || cp == 0xFF1A) return 1;
    if (cp >= 0x0660 && cp <= 0x0669) return 1;
    if (cp >= 0xFE80 && cp <= 0xFEFC) return 1;
    if (arabic_base_letter(cp)) return 1;
    return 0;
}

int gfx_scale(const Gfx *g, int relative) {
    int w, h;
    gfx_glyph_px(g, relative, &w, &h);
    (void)h;
    return w;
}

int gfx_line_h(const Gfx *g) {
    int w, h;
    gfx_glyph_px(g, 1, &w, &h);
    (void)w;
    return h + 4;
}

void gfx_begin(Gfx *g) {
    /* Never lock across FillRect — that trashes Miyoo's framebuffer. */
    gfx_clip_clear(g);
}

#ifdef MIYOO
/* One linear pass, one temp row — no second framebuffer. Panel is mounted 180°. */
static void surface_rotate180_inplace(SDL_Surface *s) {
    const int w = s->w;
    const int h = s->h;
    const int bpp = s->format->BytesPerPixel;
    if (w != PP_W || h != PP_H || (bpp != 4 && bpp != 2)) return;

    if (bpp == 4) {
        static Uint32 tmp[PP_W];
        const int stride = s->pitch >> 2;
        Uint32 *base = (Uint32 *)s->pixels;
        for (int y = 0; y < h / 2; y++) {
            Uint32 *top = base + y * stride;
            Uint32 *bot = base + (h - 1 - y) * stride;
            for (int x = 0; x < w; x++) tmp[x] = top[w - 1 - x];
            for (int x = 0; x < w; x++) top[x] = bot[w - 1 - x];
            memcpy(bot, tmp, (size_t)w * 4);
        }
        if (h & 1) {
            Uint32 *mid = base + (h / 2) * stride;
            for (int x = 0; x < w / 2; x++) {
                Uint32 t = mid[x];
                mid[x] = mid[w - 1 - x];
                mid[w - 1 - x] = t;
            }
        }
    } else {
        static Uint16 tmp16[PP_W];
        const int stride = s->pitch >> 1;
        Uint16 *base = (Uint16 *)s->pixels;
        for (int y = 0; y < h / 2; y++) {
            Uint16 *top = base + y * stride;
            Uint16 *bot = base + (h - 1 - y) * stride;
            for (int x = 0; x < w; x++) tmp16[x] = top[w - 1 - x];
            for (int x = 0; x < w; x++) top[x] = bot[w - 1 - x];
            memcpy(bot, tmp16, (size_t)w * 2);
        }
        if (h & 1) {
            Uint16 *mid = base + (h / 2) * stride;
            for (int x = 0; x < w / 2; x++) {
                Uint16 t = mid[x];
                mid[x] = mid[w - 1 - x];
                mid[w - 1 - x] = t;
            }
        }
    }
}
#endif

/* Darken one pixel toward black by mul/255 (FLOOR..255). */
static void vignette_pixel(Gfx *g, Uint8 *row, int x, int bpp, int mul) {
    if (mul >= 255) return;
    if (bpp == 2) {
        Uint16 *p = (Uint16 *)(row + x * 2);
        Uint8 r, gv, b;
        SDL_GetRGB(*p, g->screen->format, &r, &gv, &b);
        *p = (Uint16)SDL_MapRGB(g->screen->format,
                                (Uint8)(r * mul / 255),
                                (Uint8)(gv * mul / 255),
                                (Uint8)(b * mul / 255));
    } else if (bpp == 4) {
        Uint32 *p = (Uint32 *)(row + x * 4);
        Uint8 r, gv, b;
        SDL_GetRGB(*p, g->screen->format, &r, &gv, &b);
        *p = SDL_MapRGB(g->screen->format,
                       (Uint8)(r * mul / 255),
                       (Uint8)(gv * mul / 255),
                       (Uint8)(b * mul / 255));
    }
}

/* Darken border/corners toward black — panel feels recessed in a chassis. */
static void apply_vignette(Gfx *g) {
    enum { R = 40, FLOOR = 55 }; /* falloff radius; min brightness at outer edge */
    const int bpp = g->screen->format->BytesPerPixel;
    const int pitch = g->screen->pitch;
    Uint8 *base = (Uint8 *)g->screen->pixels;
    const int rr = R * R;

    for (int y = 0; y < PP_H; y++) {
        int ny = y < PP_H - 1 - y ? y : PP_H - 1 - y;
        int fy = ny >= R ? R : ny;
        Uint8 *row = base + y * pitch;
        if (ny >= R) {
            /* Center rows: only left/right strips. */
            for (int pass = 0; pass < 2; pass++) {
                int x0 = pass == 0 ? 0 : PP_W - R;
                int x1 = pass == 0 ? R : PP_W;
                for (int x = x0; x < x1; x++) {
                    int nx = x < PP_W - 1 - x ? x : PP_W - 1 - x;
                    int mul = FLOOR + (nx * fy * (255 - FLOOR)) / rr;
                    vignette_pixel(g, row, x, bpp, mul);
                }
            }
        } else {
            /* Top/bottom bands: full width (corners get stronger product falloff). */
            for (int x = 0; x < PP_W; x++) {
                int nx = x < PP_W - 1 - x ? x : PP_W - 1 - x;
                int fx = nx >= R ? R : nx;
                int mul = FLOOR + (fx * fy * (255 - FLOOR)) / rr;
                vignette_pixel(g, row, x, bpp, mul);
            }
        }
    }
}

/* Present frame: optional CRT effects, then Flip (Miyoo also rotates 180°). */
void gfx_end(Gfx *g) {
    gfx_clip_clear(g);
    if (g->vignette) apply_vignette(g);
    /* Darken every other row in-place so glyphs stay readable */
    if (g->scanlines) {
        int bpp = g->screen->format->BytesPerPixel;
        for (int y = 1; y < PP_H; y += 2) {
            Uint8 *row = (Uint8 *)g->screen->pixels + y * g->screen->pitch;
            for (int x = 0; x < PP_W; x++) {
                if (bpp == 2) {
                    Uint16 *p = (Uint16 *)(row + x * 2);
                    Uint8 r, gv, b;
                    SDL_GetRGB(*p, g->screen->format, &r, &gv, &b);
                    *p = (Uint16)SDL_MapRGB(g->screen->format, (Uint8)(r * 3 / 4), (Uint8)(gv * 3 / 4), (Uint8)(b * 3 / 4));
                } else if (bpp == 4) {
                    Uint32 *p = (Uint32 *)(row + x * 4);
                    Uint8 r, gv, b;
                    SDL_GetRGB(*p, g->screen->format, &r, &gv, &b);
                    *p = SDL_MapRGB(g->screen->format, (Uint8)(r * 3 / 4), (Uint8)(gv * 3 / 4), (Uint8)(b * 3 / 4));
                }
            }
        }
    }
#ifdef MIYOO
    surface_rotate180_inplace(g->screen);
#endif
    SDL_Flip(g->screen);
}

void gfx_clear(Gfx *g, Uint32 color) {
    SDL_FillRect(g->screen, NULL, map_color(g->screen, color));
}

void gfx_clip_set(Gfx *g, int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) {
        gfx_clip_clear(g);
        return;
    }
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > PP_W) w = PP_W - x;
    if (y + h > PP_H) h = PP_H - y;
    if (w <= 0 || h <= 0) {
        gfx_clip_clear(g);
        return;
    }
    g->clip.x = (Sint16)x;
    g->clip.y = (Sint16)y;
    g->clip.w = (Uint16)w;
    g->clip.h = (Uint16)h;
    g->clip_on = 1;
    SDL_SetClipRect(g->screen, &g->clip);
}

void gfx_clip_clear(Gfx *g) {
    g->clip_on = 0;
    SDL_SetClipRect(g->screen, NULL);
}

void gfx_pixel(Gfx *g, int x, int y, Uint32 color) {
    if (x < 0 || y < 0 || x >= PP_W || y >= PP_H) return;
    if (g->clip_on) {
        if (x < g->clip.x || y < g->clip.y ||
            x >= g->clip.x + g->clip.w || y >= g->clip.y + g->clip.h)
            return;
    }
    Uint32 c = map_color(g->screen, color);
    int bpp = g->screen->format->BytesPerPixel;
    Uint8 *p = (Uint8 *)g->screen->pixels + y * g->screen->pitch + x * bpp;
    switch (bpp) {
    case 2: *(Uint16 *)p = (Uint16)c; break;
    case 4: *(Uint32 *)p = c; break;
    default: break;
    }
}

void gfx_hline(Gfx *g, int x, int y, int w, Uint32 color) {
    if (y < 0 || y >= PP_H || w <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (x + w > PP_W) w = PP_W - x;
    if (w <= 0) return;
    SDL_Rect r = { (Sint16)x, (Sint16)y, (Uint16)w, 1 };
    SDL_FillRect(g->screen, &r, map_color(g->screen, color));
}

void gfx_vline(Gfx *g, int x, int y, int h, Uint32 color) {
    if (x < 0 || x >= PP_W || h <= 0) return;
    if (y < 0) { h += y; y = 0; }
    if (y + h > PP_H) h = PP_H - y;
    if (h <= 0) return;
    SDL_Rect r = { (Sint16)x, (Sint16)y, 1, (Uint16)h };
    SDL_FillRect(g->screen, &r, map_color(g->screen, color));
}

void gfx_rect(Gfx *g, int x, int y, int w, int h, Uint32 color) {
    gfx_hline(g, x, y, w, color);
    gfx_hline(g, x, y + h - 1, w, color);
    gfx_vline(g, x, y, h, color);
    gfx_vline(g, x + w - 1, y, h, color);
}

void gfx_fill(Gfx *g, int x, int y, int w, int h, Uint32 color) {
    if (w <= 0 || h <= 0) return;
    SDL_Rect r = { (Sint16)x, (Sint16)y, (Uint16)w, (Uint16)h };
    SDL_FillRect(g->screen, &r, map_color(g->screen, color));
}

void gfx_panel(Gfx *g, int x, int y, int w, int h) {
    gfx_fill(g, x, y, w, h, g->colors.panel);
    gfx_rect(g, x, y, w, h, g->colors.border);
    gfx_rect(g, x + 2, y + 2, w - 4, h - 4, g->colors.dim);
}

/* Scale src_w×src_h bitmap (LSB = left, row-major BPR bytes) into dst. */
static void blit_glyph(Gfx *g, int x, int y, const unsigned char *glyph, Uint32 color,
                       int src_w, int src_h, int dst_w, int dst_h) {
    if (dst_w < 1) dst_w = src_w > 0 ? src_w : 8;
    if (dst_h < 1) dst_h = src_h;
    if (src_w < 1) src_w = 8;
    if (src_h < 1) src_h = 8;
    int bpr = (src_w + 7) / 8;
    for (int row = 0; row < src_h; row++) {
        for (int col = 0; col < src_w; col++) {
            unsigned char bits = glyph[row * bpr + (col >> 3)];
            if (!(bits & (1u << (col & 7)))) continue;
            int x0 = col * dst_w / src_w;
            int x1 = (col + 1) * dst_w / src_w;
            int y0 = row * dst_h / src_h;
            int y1 = (row + 1) * dst_h / src_h;
            int w = x1 - x0;
            int h = y1 - y0;
            if (w < 1) w = 1;
            if (h < 1) h = 1;
            if (w == 1 && h == 1) gfx_pixel(g, x + x0, y + y0, color);
            else gfx_fill(g, x + x0, y + y0, w, h, color);
        }
    }
}

/* Blend rgb24 over the screen pixel with alpha 0..255. */
static void blend_pixel(Gfx *g, int x, int y, Uint32 rgb24, int a) {
    if (a >= 255) { gfx_pixel(g, x, y, rgb24); return; }
    if (a <= 0 || x < 0 || y < 0 || x >= PP_W || y >= PP_H) return;
    if (g->clip_on && (x < g->clip.x || y < g->clip.y ||
                       x >= g->clip.x + g->clip.w || y >= g->clip.y + g->clip.h))
        return;
    int bpp = g->screen->format->BytesPerPixel;
    Uint8 *p = (Uint8 *)g->screen->pixels + y * g->screen->pitch + x * bpp;
    Uint32 dst = bpp == 2 ? *(Uint16 *)p : bpp == 4 ? *(Uint32 *)p : 0;
    Uint8 dr, dg, db;
    SDL_GetRGB(dst, g->screen->format, &dr, &dg, &db);
    int sr = (rgb24 >> 16) & 0xFF, sg = (rgb24 >> 8) & 0xFF, sb = rgb24 & 0xFF;
    Uint32 c = SDL_MapRGB(g->screen->format,
                          (Uint8)(dr + (sr - dr) * a / 255),
                          (Uint8)(dg + (sg - dg) * a / 255),
                          (Uint8)(db + (sb - db) * a / 255));
    if (bpp == 2) *(Uint16 *)p = (Uint16)c;
    else if (bpp == 4) *(Uint32 *)p = c;
}

/* Baked Adir cell height (baseline + descender room) for a bake index. */
static int adir_bake_cell(int bake) {
    if (bake < 0) bake = 0;
    if (bake >= ADIR_SIZES) bake = ADIR_SIZES - 1;
    return ADIR_BASELINE[bake] + 8;
}

int gfx_adir_px_below(int ar_px) {
    int best = adir_bake_cell(0); /* floor if nothing is strictly below */
    for (int i = 0; i < ADIR_SIZES; i++) {
        int cell = adir_bake_cell(i);
        if (cell < ar_px) best = cell;
    }
    return best;
}

/* Pick largest bake that fits under target cell (then scale up). */
static int adir_pick_bake(int target_px) {
    int best = 0;
    for (int i = 0; i < ADIR_SIZES; i++) {
        if (adir_bake_cell(i) <= target_px) best = i;
    }
    return best;
}

static const AdirGlyph *adir_glyph_at(int bake, unsigned cp) {
    const AdirGlyph *set = ADIR_GLYPH[bake];
    if (cp >= 0xFEF5 && cp <= 0xFEFC) return &set[ADIR_LAMALEF + (cp - 0xFEF5)];
    if (cp == 0x060C) return &set[ADIR_COMMA];
    if (cp == 0x061B) return &set[ADIR_SEMI];
    if (cp == 0x061F) return &set[ADIR_QMARK];
    if (cp == 0xFF08) return &set[ADIR_LPAREN];
    if (cp == 0xFF09) return &set[ADIR_RPAREN];
    if (cp == 0x2212) return &set[ADIR_MINUS];
    if (cp == 0xFF0B) return &set[ADIR_PLUS];
    if (cp == 0xFF0F) return &set[ADIR_SLASH];
    if (cp == 0xFF3B) return &set[ADIR_LBRACK];
    if (cp == 0xFF3D) return &set[ADIR_RBRACK];
    if (cp == 0xFF0A) return &set[ADIR_STAR];
    if (cp == 0xFF1C) return &set[ADIR_LT];
    if (cp == 0xFF1E) return &set[ADIR_GT];
    if (cp == 0xFF1A) return &set[ADIR_COLON];
    if (cp >= 0x0660 && cp <= 0x0669) return &set[ADIR_DIGIT + (cp - 0x0660)];
    unsigned base = cp == 0x0640 ? 0x0640 : arabic_base_letter(cp);
    if (base < 0x0621 || base > 0x064A) base = 0x0621;
    return &set[(base - 0x0621) * 4 + arabic_join_form(cp)];
}

/* Draw Adir scaled so its cell height matches target_px (nearest-neighbor). */
static int adir_draw(Gfx *g, int x, int y, unsigned cp, Uint32 color, int target_px) {
    if (target_px < 1) target_px = 1;
    int bake = adir_pick_bake(target_px);
    int src_cell = adir_bake_cell(bake);
    const AdirGlyph *ag = adir_glyph_at(bake, cp);
    int bpr = (ag->w + 1) / 2;
    /* Map bake-space → target cell space. */
    int gx0 = x + ag->left * target_px / src_cell;
    int gy0 = y + (ADIR_BASELINE[bake] - ag->top) * target_px / src_cell;
    for (int row = 0; row < ag->h; row++) {
        const unsigned char *src = ADIR_BITS + ag->off + row * bpr;
        int y0 = gy0 + row * target_px / src_cell;
        int y1 = gy0 + (row + 1) * target_px / src_cell;
        int rh = y1 - y0;
        if (rh < 1) rh = 1;
        for (int col = 0; col < ag->w; col++) {
            int a = (src[col >> 1] >> ((col & 1) * 4)) & 0x0F;
            if (!a) continue;
            int x0 = gx0 + col * target_px / src_cell;
            int x1 = gx0 + (col + 1) * target_px / src_cell;
            int rw = x1 - x0;
            if (rw < 1) rw = 1;
            for (int dy = 0; dy < rh; dy++)
                for (int dx = 0; dx < rw; dx++)
                    blend_pixel(g, x0 + dx, y0 + dy, color, a * 17);
        }
    }
    return ag->adv * target_px / src_cell;
}

/* Horizontal advance of one prepared codepoint. */
static int cp_advance(const Gfx *g, unsigned cp, int scale) {
    int dw, dh;
    if (is_arabic_cp(cp)) {
        int bake = adir_pick_bake(effective_ar_px(g, scale));
        int src_cell = adir_bake_cell(bake);
        int target = effective_ar_px(g, scale);
        return adir_glyph_at(bake, cp)->adv * target / src_cell;
    }
    gfx_glyph_px(g, scale, &dw, &dh);
    return dw;
}

int gfx_codepoint(Gfx *g, int x, int y, unsigned cp, Uint32 color, int scale) {
    int dst_w, dst_h;
    gfx_glyph_px(g, scale, &dst_w, &dst_h);

    /* Route by script: Adir for Arabic (and Arabic-Indic digits / punct we remapped);
     * FONT8 CRT for ASCII. Unknown non-ASCII falls back to '?'. */
    if (is_arabic_cp(cp))
        return adir_draw(g, x, y, cp, color, effective_ar_px(g, scale));

    const unsigned char *glyph;
    if (cp < 128) {
        unsigned char c = (unsigned char)cp;
        if (c < 32) c = '?';
        glyph = FONT8[c - 32];
    } else {
        glyph = FONT8['?' - 32];
    }
    blit_glyph(g, x, y, glyph, color, 8, 8, dst_w, dst_h);
    return dst_w;
}

int gfx_char(Gfx *g, int x, int y, char ch, Uint32 color, int scale) {
    return gfx_codepoint(g, x, y, (unsigned char)ch, color, scale);
}

int gfx_text_cols(const Gfx *g, int max_w, int scale) {
    int cw = gfx_scale(g, scale);
    if (cw <= 0) return 0;
    return max_w / cw;
}

int gfx_text_w(const Gfx *g, const char *s, int scale) {
    if (!s) return 0;
    unsigned cps[512];
    int n = arabic_prepare_draw(s, cps, 512);
    int total = 0;
    for (int i = 0; i < n; i++)
        total += cp_advance(g, cps[i], scale);
    return total;
}

static int blit_cps(Gfx *g, int x, int y, const unsigned *cps, int n, Uint32 color, int scale) {
    int ox = x;
    for (int i = 0; i < n; i++)
        x += gfx_codepoint(g, x, y, cps[i], color, scale);
    return x - ox;
}

int gfx_text_line(Gfx *g, int x, int y, int w, const char *s, Uint32 color, int scale) {
    if (!s) return 0;
    unsigned cps[512];
    int n = arabic_prepare_draw(s, cps, 512);
    if (n <= 0) return 0;
    int tw = gfx_text_w(g, s, scale);
    int dx = x;
    if (arabic_line_needs_rtl(s)) {
        dx = x + w - tw;
        if (dx < x) dx = x; /* wider than box: clip from the right origin */
    }
    return blit_cps(g, dx, y, cps, n, color, scale);
}

int gfx_text(Gfx *g, int x, int y, const char *s, Uint32 color, int scale) {
    if (!s) return 0;
    int cw, ch;
    gfx_glyph_px(g, scale, &cw, &ch);
    (void)cw;
    int line_w = PP_W - x - 8;
    if (line_w < 32) line_w = 32;
    int last_w = 0;
    const char *start = s;
    while (1) {
        if (*s == '\n' || *s == 0) {
            char line[1024];
            size_t len = (size_t)(s - start);
            if (len >= sizeof(line)) len = sizeof(line) - 1;
            memcpy(line, start, len);
            line[len] = 0;
            last_w = gfx_text_line(g, x, y, line_w, line, color, scale);
            if (*s == 0) break;
            y += ch + 2;
            s++;
            start = s;
            continue;
        }
        s++;
    }
    return last_w;
}

int gfx_text_centered(Gfx *g, int cx, int y, const char *s, Uint32 color, int scale) {
    int w = gfx_text_w(g, s, scale);
    unsigned cps[512];
    int n = arabic_prepare_draw(s, cps, 512);
    return blit_cps(g, cx - w / 2, y, cps, n, color, scale);
}

void gfx_text_clipped(Gfx *g, int x, int y, int max_w, const char *s, Uint32 color, int scale) {
    if (!s || max_w <= 0) return;
    if (gfx_text_w(g, s, scale) <= max_w) {
        gfx_text_line(g, x, y, max_w, s, color, scale);
        return;
    }
    unsigned cps[512];
    int n = arabic_prepare_draw(s, cps, 512);
    int avail = max_w - cp_advance(g, '.', scale);
    if (arabic_line_needs_rtl(s)) {
        /* Keep the end (right side) of RTL text; ellipsis on the left. */
        int start = n, used = 0;
        while (start > 0 && used + cp_advance(g, cps[start - 1], scale) <= avail)
            used += cp_advance(g, cps[--start], scale);
        int dx = x + avail - used;
        dx += gfx_codepoint(g, dx, y, '.', color, scale);
        blit_cps(g, dx, y, cps + start, n - start, color, scale);
    } else {
        int cx = x;
        for (int i = 0; i < n && cx - x + cp_advance(g, cps[i], scale) <= avail; i++)
            cx += gfx_codepoint(g, cx, y, cps[i], color, scale);
        gfx_codepoint(g, cx, y, '.', color, scale);
    }
}
