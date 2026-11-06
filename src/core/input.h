#ifndef POCKETPIP_INPUT_H
#define POCKETPIP_INPUT_H

/*
 * Abstract pad layer — screens only see PP_KEY_*, never raw SDL scancodes.
 *
 * Which helper to call:
 *   input_pressed  — "just went down this frame" (menus, toggles, one-shots)
 *   input_repeat   — pressed OR hold-to-repeat (scrolling lists, nudging values)
 *   input_down     — currently held (rare; continuous actions)
 *
 * Arrays are indexed by PP_KEY_* (0..PP_KEY_COUNT-1).
 * hold_ms tracks how long each key has been down (feeds the repeat timer).
 */

#include "common.h"

/* Miyoo Mini SDL1 mapping (steward-fu / Onion). Desktop aliases in input.c. */
enum {
    PP_KEY_UP = 0,
    PP_KEY_DOWN,
    PP_KEY_LEFT,
    PP_KEY_RIGHT,
    PP_KEY_A,       /* confirm */
    PP_KEY_B,       /* back / cancel */
    PP_KEY_X,       /* context (lap, jump, rename, …) */
    PP_KEY_Y,       /* mode / clear / new / today */
    PP_KEY_L,       /* previous tab (shoulder) */
    PP_KEY_R,       /* next tab */
    PP_KEY_L2,
    PP_KEY_R2,
    PP_KEY_START,
    PP_KEY_SELECT,
    PP_KEY_MENU,    /* quit */
    PP_KEY_COUNT
};

typedef struct {
    bool down[PP_KEY_COUNT];
    bool pressed[PP_KEY_COUNT];
    bool released[PP_KEY_COUNT];
    bool repeat[PP_KEY_COUNT];
    Uint32 hold_ms[PP_KEY_COUNT];
} InputState;

void input_init(InputState *in);
void input_begin_frame(InputState *in); /* wipe pressed/released/repeat */
void input_handle_event(InputState *in, const SDL_Event *ev);
void input_end_frame(InputState *in, Uint32 dt_ms); /* advance hold-repeat */
bool input_pressed(const InputState *in, int key);
bool input_repeat(const InputState *in, int key);
bool input_down(const InputState *in, int key);
bool input_any_edge(const InputState *in);

#endif
