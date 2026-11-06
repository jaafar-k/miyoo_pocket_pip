#ifndef POCKETPIP_VKB_H
#define POCKETPIP_VKB_H

/*
 * Virtual keyboard overlay (EN QWERTY + AR 101 layouts).
 *
 * Modal: while `active`, app_run feeds input only here (screens pause).
 *
 * Field meanings:
 *   target / capacity — caller's char[] we type into (journal body, title, …)
 *   cursor            — *byte* index into target (not "character index";
 *                       Arabic letters are multi-byte UTF-8)
 *   row, col          — which key cell is highlighted on the grid
 *   shift             — L2 layer (uppercase / Arabic shift glyphs)
 *   preview           — true: show an editable strip above the keys
 *                       false: body mode — caret is drawn by the screen itself
 *   done / cancelled  — set when Start confirms or B/Menu aborts; caller clears
 *   lang              — EN vs AR layout (Select toggles; remembered across opens)
 */

#include "gfx.h"
#include "input.h"

typedef enum { VKB_LANG_EN = 0, VKB_LANG_AR = 1 } VkbLang;

typedef struct {
    bool active;
    char *target;
    size_t capacity;
    size_t cursor;
    int row, col;
    bool shift;
    bool done;
    bool cancelled;
    bool preview;
    VkbLang lang;
    char title[64];
} Vkb;

void vkb_open(Vkb *v, const char *title, char *target, size_t capacity);
/* Same as open, but preview=false (journal/note body already shows the text). */
void vkb_open_body(Vkb *v, const char *title, char *target, size_t capacity);
void vkb_close(Vkb *v);
bool vkb_update(Vkb *v, const InputState *in);
void vkb_draw(Gfx *g, const Vkb *v);
/* Y pixel where the keyboard panel starts — screens clip body text above this. */
int vkb_top(const Gfx *g, const Vkb *v);

#endif
