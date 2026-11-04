#ifndef POCKETPIP_THEME_H
#define POCKETPIP_THEME_H

#include "common.h"

typedef struct {
    Uint32 bg;
    Uint32 panel;
    Uint32 border;
    Uint32 text;
    Uint32 dim;
    Uint32 accent;
    Uint32 danger;
    Uint32 shadow;
} ThemeColors;

void theme_apply(ThemeId id, int brightness, ThemeColors *out);
const char *theme_name(ThemeId id);

#endif
