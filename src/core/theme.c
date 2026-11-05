/*
 * Palette tables for each ThemeId. Values are authoring-time RGB; brightness
 * scales them at apply time so SYS "BRIGHTNESS" doesn't need separate palettes.
 */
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
    case THEME_PHOSPHOR_WHITE:
        /* CRT P4 — warm paper-white phosphor on deep black. */
        out->bg = rgb(&fake, 6, 6, 5, brightness);
        out->panel = rgb(&fake, 14, 14, 12, brightness);
        out->border = rgb(&fake, 180, 180, 160, brightness);
        out->text = rgb(&fake, 230, 230, 210, brightness);
        out->dim = rgb(&fake, 110, 110, 100, brightness);
        out->accent = rgb(&fake, 255, 255, 240, brightness);
        out->danger = rgb(&fake, 220, 80, 60, brightness);
        out->shadow = rgb(&fake, 28, 28, 24, brightness);
        break;
    case THEME_PHOSPHOR_ICE:
        /* CRT ice — cool blue-white afterglow. */
        out->bg = rgb(&fake, 2, 6, 10, brightness);
        out->panel = rgb(&fake, 6, 14, 22, brightness);
        out->border = rgb(&fake, 120, 190, 220, brightness);
        out->text = rgb(&fake, 190, 230, 255, brightness);
        out->dim = rgb(&fake, 70, 120, 150, brightness);
        out->accent = rgb(&fake, 220, 245, 255, brightness);
        out->danger = rgb(&fake, 255, 100, 110, brightness);
        out->shadow = rgb(&fake, 10, 24, 36, brightness);
        break;
    case THEME_HIGH_CONTRAST:
        /* Stark black with near-max FG for readability. */
        out->bg = rgb(&fake, 0, 0, 0, brightness);
        out->panel = rgb(&fake, 8, 8, 8, brightness);
        out->border = rgb(&fake, 255, 255, 255, brightness);
        out->text = rgb(&fake, 255, 255, 255, brightness);
        out->dim = rgb(&fake, 160, 160, 160, brightness);
        out->accent = rgb(&fake, 255, 255, 0, brightness);
        out->danger = rgb(&fake, 255, 40, 40, brightness);
        out->shadow = rgb(&fake, 40, 40, 40, brightness);
        break;
    case THEME_MONO:
        /* Pure greyscale monochrome terminal. */
        out->bg = rgb(&fake, 4, 4, 4, brightness);
        out->panel = rgb(&fake, 12, 12, 12, brightness);
        out->border = rgb(&fake, 160, 160, 160, brightness);
        out->text = rgb(&fake, 210, 210, 210, brightness);
        out->dim = rgb(&fake, 90, 90, 90, brightness);
        out->accent = rgb(&fake, 255, 255, 255, brightness);
        out->danger = rgb(&fake, 180, 180, 180, brightness);
        out->shadow = rgb(&fake, 24, 24, 24, brightness);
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
    case THEME_PHOSPHOR_WHITE: return "CRT WHITE";
    case THEME_PHOSPHOR_ICE: return "CRT ICE";
    case THEME_HIGH_CONTRAST: return "HI-CONTRAST";
    case THEME_MONO: return "MONOCHROME";
    default: return "PIP GREEN";
    }
}
