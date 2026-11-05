#ifndef POCKETPIP_VKB_H
#define POCKETPIP_VKB_H

/*
 * Virtual keyboard overlay (EN QWERTY + AR 101 layouts).
 *
 * When `active`, app_run routes input here instead of the current screen.
 * `target` points at the caller's char buffer (journal body, note title, …);
 * we mutate it in place and set done/cancelled when the user finishes.
 */

#include "gfx.h"
#include "input.h"

typedef enum { VKB_LANG_EN = 0, VKB_LANG_AR = 1 } VkbLang;

typedef struct {
    bool active;
    char *target;      /* caller-owned buffer we edit */
    size_t capacity;
    size_t cursor;     /* byte offset into target */
    int row, col;      /* highlighted key */
    bool shift;
    bool done;
    bool cancelled;
    bool preview; /* false = type into screen body; no field above keys */
    VkbLang lang;
    char title[64];
} Vkb;

void vkb_open(Vkb *v, const char *title, char *target, size_t capacity);
/* Body edit: no redundant preview strip; caret lives in journal/note body. */
void vkb_open_body(Vkb *v, const char *title, char *target, size_t capacity);
void vkb_close(Vkb *v);
bool vkb_update(Vkb *v, const InputState *in);
void vkb_draw(Gfx *g, const Vkb *v);
/* Top Y of the keyboard overlay (for clipping body text above it). */
int vkb_top(const Gfx *g, const Vkb *v);

#endif
