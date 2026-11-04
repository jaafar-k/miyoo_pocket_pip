#ifndef POCKETPIP_INPUT_H
#define POCKETPIP_INPUT_H

#include "common.h"

/* Miyoo Mini SDL1 key mapping (steward-fu / Onion) */
enum {
    PP_KEY_UP = 0,
    PP_KEY_DOWN,
    PP_KEY_LEFT,
    PP_KEY_RIGHT,
    PP_KEY_A,
    PP_KEY_B,
    PP_KEY_X,
    PP_KEY_Y,
    PP_KEY_L,
    PP_KEY_R,
    PP_KEY_L2,
    PP_KEY_R2,
    PP_KEY_START,
    PP_KEY_SELECT,
    PP_KEY_MENU,
    PP_KEY_COUNT
};

typedef struct {
    bool down[PP_KEY_COUNT];
    bool pressed[PP_KEY_COUNT];  /* edge this frame */
    bool released[PP_KEY_COUNT];
    bool repeat[PP_KEY_COUNT];   /* initial or hold-repeat */
    Uint32 hold_ms[PP_KEY_COUNT];
} InputState;

void input_init(InputState *in);
void input_begin_frame(InputState *in);
void input_handle_event(InputState *in, const SDL_Event *ev);
void input_end_frame(InputState *in, Uint32 dt_ms);
bool input_pressed(const InputState *in, int key);
bool input_repeat(const InputState *in, int key);
bool input_down(const InputState *in, int key);

#endif
