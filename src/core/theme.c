#include "theme.h"

static Uint8 scale8(Uint8 v, int brightness) {
    int n = (v * brightness) / 100;
    if (n > 255) n = 255;
    return (Uint8)n;
}

static Uint32 rgb(SDL_PixelFormat *fmt, Uint8 r, Uint8 g, Uint8 b, int brightness) {
    (void)fmt;
    return (Uint32)((scale8(r, brightness) << 16) | (scale8(g, brightness) << 8) | scale8(b, brightness));
}

void theme_apply(ThemeId id, int brightness, ThemeColors *out) {
    if (brightness < 50) brightness = 50;
    if (brightness > 100) brightness = 100;
    SDL_PixelFormat fake;
    memset(&fake, 0, sizeof(fake));

    switch (id) {
    case THEME_AMBER:
        out->bg = rgb(&fake, 8, 6, 0, brightness);
        out->panel = rgb(&fake, 18, 12, 0, brightness);
        out->border = rgb(&fake, 200, 140, 20, brightness);
        out->text = rgb(&fake, 255, 180, 40, brightness);
        out->dim = rgb(&fake, 140, 90, 20, brightness);
        out->accent = rgb(&fake, 255, 210, 80, brightness);
        out->danger = rgb(&fake, 255, 80, 40, brightness);
        out->shadow = rgb(&fake, 40, 20, 0, brightness);
        break;
    case THEME_BLUE:
        out->bg = rgb(&fake, 0, 8, 14, brightness);
        out->panel = rgb(&fake, 0, 16, 28, brightness);
        out->border = rgb(&fake, 40, 160, 220, brightness);
        out->text = rgb(&fake, 80, 210, 255, brightness);
        out->dim = rgb(&fake, 30, 100, 140, brightness);
        out->accent = rgb(&fake, 140, 230, 255, brightness);
        out->danger = rgb(&fake, 255, 90, 90, brightness);
        out->shadow = rgb(&fake, 0, 20, 40, brightness);
        break;
    case THEME_GREEN:
    default:
        out->bg = rgb(&fake, 0, 10, 4, brightness);
        out->panel = rgb(&fake, 0, 20, 8, brightness);
        out->border = rgb(&fake, 20, 180, 70, brightness);
        out->text = rgb(&fake, 40, 255, 100, brightness);
        out->dim = rgb(&fake, 20, 110, 50, brightness);
        out->accent = rgb(&fake, 120, 255, 160, brightness);
        out->danger = rgb(&fake, 255, 70, 50, brightness);
        out->shadow = rgb(&fake, 0, 30, 10, brightness);
        break;
    }
}

const char *theme_name(ThemeId id) {
    switch (id) {
    case THEME_AMBER: return "AMBER";
    case THEME_BLUE: return "COLD BLUE";
    default: return "PIP GREEN";
    }
}
