/*
 * Input implementation: SDL → PP_KEY_* + edge / hold-repeat.
 *
 * Typical frame:
 *   input_begin_frame()   // wipe pressed/released/repeat
 *   SDL_PollEvent → input_handle_event()
 *   input_end_frame(dt)   // if held long enough, set repeat again
 *   screens call input_pressed / input_repeat
 */
#include "input.h"

#define HOLD_DELAY_MS 280  /* wait before first auto-repeat */
#define HOLD_REPEAT_MS 55  /* interval between repeats while held */

/* Map physical / desktop keys onto our abstract pad. Miyoo uses SDL1 codes that
 * look odd on PC (Space=A, LCtrl=B…); the letter aliases are for desktop testing. */
static int map_scancode(SDLKey key) {
    switch (key) {
    case SDLK_UP: return PP_KEY_UP;
    case SDLK_DOWN: return PP_KEY_DOWN;
    case SDLK_LEFT: return PP_KEY_LEFT;
    case SDLK_RIGHT: return PP_KEY_RIGHT;
    case SDLK_SPACE: /* A */ return PP_KEY_A;
    case SDLK_LCTRL: /* B */ return PP_KEY_B;
    case SDLK_LSHIFT: /* X */ return PP_KEY_X;
    case SDLK_LALT: /* Y */ return PP_KEY_Y;
    case SDLK_e: /* L */ return PP_KEY_L;
    case SDLK_t: /* R */ return PP_KEY_R;
    case SDLK_TAB: /* L2 */ return PP_KEY_L2;
    case SDLK_BACKSPACE: /* R2 */ return PP_KEY_R2;
    case SDLK_RETURN: /* Start */ return PP_KEY_START;
    case SDLK_RCTRL: /* Select */ return PP_KEY_SELECT;
    case SDLK_ESCAPE: /* Menu */ return PP_KEY_MENU;
    /* Desktop aliases (see README) */
    case SDLK_z: return PP_KEY_A;
    case SDLK_x: return PP_KEY_B;
    case SDLK_a: return PP_KEY_Y;
    case SDLK_s: return PP_KEY_X;
    case SDLK_q: return PP_KEY_L;
    case SDLK_w: return PP_KEY_R;
    case SDLK_c: return PP_KEY_SELECT;
    case SDLK_v: return PP_KEY_START;
    default: return -1;
    }
}

void input_init(InputState *in) {
    memset(in, 0, sizeof(*in));
}

void input_begin_frame(InputState *in) {
    memset(in->pressed, 0, sizeof(in->pressed));
    memset(in->released, 0, sizeof(in->released));
    memset(in->repeat, 0, sizeof(in->repeat));
}

void input_handle_event(InputState *in, const SDL_Event *ev) {
    if (ev->type != SDL_KEYDOWN && ev->type != SDL_KEYUP) return;
    int k = map_scancode(ev->key.keysym.sym);
    if (k < 0) return;
    if (ev->type == SDL_KEYDOWN) {
        /* SDL1 auto-repeats KEYDOWN; only treat first edge as pressed. */
        if (!in->down[k]) {
            in->pressed[k] = true;
            in->repeat[k] = true;
            in->hold_ms[k] = 0;
        }
        in->down[k] = true;
    } else {
        if (in->down[k]) in->released[k] = true;
        in->down[k] = false;
        in->hold_ms[k] = 0;
    }
}

void input_end_frame(InputState *in, Uint32 dt_ms) {
    for (int i = 0; i < PP_KEY_COUNT; i++) {
        if (!in->down[i]) continue;
        in->hold_ms[i] += dt_ms;
        if (in->hold_ms[i] >= HOLD_DELAY_MS) {
            /* Fire repeat roughly every HOLD_REPEAT_MS after the initial delay. */
            Uint32 after = in->hold_ms[i] - HOLD_DELAY_MS;
            if (after % HOLD_REPEAT_MS < dt_ms) in->repeat[i] = true;
        }
    }
}

bool input_pressed(const InputState *in, int key) { return in->pressed[key]; }
bool input_repeat(const InputState *in, int key) { return in->repeat[key]; }
bool input_down(const InputState *in, int key) { return in->down[key]; }

bool input_any_edge(const InputState *in) {
    for (int i = 0; i < PP_KEY_COUNT; i++)
        if (in->pressed[i] || in->repeat[i] || in->released[i]) return true;
    return false;
}
