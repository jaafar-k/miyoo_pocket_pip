#ifndef POCKETPIP_VKB_H
#define POCKETPIP_VKB_H

#include "gfx.h"
#include "input.h"

typedef struct {
    bool active;
    char *target;
    size_t capacity;
    size_t cursor;
    int row, col;
    bool shift;
    bool done;
    bool cancelled;
    char title[64];
} Vkb;

void vkb_open(Vkb *v, const char *title, char *target, size_t capacity);
void vkb_close(Vkb *v);
bool vkb_update(Vkb *v, const InputState *in);
void vkb_draw(Gfx *g, const Vkb *v);

#endif
