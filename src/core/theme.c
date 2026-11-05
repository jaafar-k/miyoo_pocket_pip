/*
 * Palette tables for each ThemeId. Values are authoring-time RGB packed as
 * 0xRRGGBB — device backlight is left to the OS (Onion), not software dimming.
 */
#include "theme.h"

static Uint32 rgb(Uint8 r, Uint8 g, Uint8 b) {
    return (Uint32)((r << 16) | (g << 8) | b);
}

void theme_apply(ThemeId id, ThemeColors *out) {
    switch (id) {
    case THEME_AMBER:
        out->bg = rgb(4, 2, 0);
        out->panel = rgb(12, 8, 0);
        out->border = rgb(220, 150, 20);
        out->text = rgb(255, 200, 50);
        out->dim = rgb(190, 114, 20);
        out->accent = rgb(255, 230, 100);
        out->danger = rgb(255, 80, 40);
        out->shadow = rgb(28, 14, 0);
        break;
    case THEME_BLUE:
        out->bg = rgb(0, 8, 14);
        out->panel = rgb(0, 16, 28);
        out->border = rgb(40, 160, 220);
        out->text = rgb(80, 210, 255);
        out->dim = rgb(39, 120, 167);
        out->accent = rgb(140, 230, 255);
        out->danger = rgb(255, 90, 90);
        out->shadow = rgb(0, 20, 40);
        break;
    case THEME_PHOSPHOR_WHITE:
        /* CRT P4 — warm paper-white phosphor on deep black. */
        out->bg = rgb(2, 2, 1);
        out->panel = rgb(10, 10, 8);
        out->border = rgb(200, 200, 175);
        out->text = rgb(245, 245, 225);
        out->dim = rgb(95, 95, 85);
        out->accent = rgb(255, 255, 245);
        out->danger = rgb(220, 80, 60);
        out->shadow = rgb(20, 20, 16);
        break;
    case THEME_PHOSPHOR_ICE:
        /* CRT ice — cool blue-white afterglow. */
        out->bg = rgb(0, 3, 6);
        out->panel = rgb(2, 10, 16);
        out->border = rgb(140, 210, 240);
        out->text = rgb(210, 240, 255);
        out->dim = rgb(55, 100, 130);
        out->accent = rgb(235, 250, 255);
        out->danger = rgb(255, 100, 110);
        out->shadow = rgb(6, 16, 24);
        break;
    case THEME_HIGH_CONTRAST:
        /* Stark black with near-max FG for readability. */
        out->bg = rgb(0, 0, 0);
        out->panel = rgb(8, 8, 8);
        out->border = rgb(255, 255, 255);
        out->text = rgb(255, 255, 255);
        out->dim = rgb(160, 160, 160);
        out->accent = rgb(255, 225, 0);
        out->danger = rgb(255, 40, 40);
        out->shadow = rgb(40, 40, 40);
        break;
    case THEME_MONO:
        /* Pure greyscale monochrome terminal. */
        out->bg = rgb(4, 4, 4);
        out->panel = rgb(12, 12, 12);
        out->border = rgb(160, 160, 160);
        out->text = rgb(210, 210, 210);
        out->dim = rgb(90, 90, 90);
        out->accent = rgb(255, 255, 255);
        out->danger = rgb(180, 180, 180);
        out->shadow = rgb(24, 24, 24);
        break;
    case THEME_GREEN:
    default:
        out->bg = rgb(0, 4, 1);
        out->panel = rgb(0, 12, 4);
        out->border = rgb(30, 210, 80);
        out->text = rgb(60, 255, 110);
        out->dim = rgb(28, 144, 65);
        out->accent = rgb(150, 255, 170);
        out->danger = rgb(255, 70, 50);
        out->shadow = rgb(0, 18, 6);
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
