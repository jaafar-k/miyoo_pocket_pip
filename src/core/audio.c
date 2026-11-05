/*
 * Procedural beeps via SDL's audio callback.
 *
 * Web analogy: AudioContext oscillator, but we fill PCM buffers ourselves.
 * The callback runs on a separate audio thread — that's why audio_beep_done
 * locks with SDL_LockAudio before mutating shared state A.
 */
#include "audio.h"

#define AUDIO_RATE 22050
#define BEEP_HZ 880
#define BEEP_MS 160
#define GAP_MS 120
#define BEEP_COUNT 3 /* alarm repeats three times */

static struct {
    bool ok;
    int phase;          /* sample phase within square wave */
    int samples_left;   /* remaining samples in current segment */
    int beeps_left;     /* beeps still to play (including current) */
    int in_gap;         /* 0=tone, 1=silence gap */
    int amp;
} A;

/* SDL calls this when it needs more samples. Keep it allocation-free / fast. */
static void audio_callback(void *userdata, Uint8 *stream, int len) {
    (void)userdata;
    Sint16 *out = (Sint16 *)stream;
    int samples = len / (int)sizeof(Sint16);
    int period = AUDIO_RATE / BEEP_HZ;
    if (period < 2) period = 2;

    for (int i = 0; i < samples; i++) {
        if (A.beeps_left <= 0) {
            out[i] = 0;
            continue;
        }
        if (A.samples_left <= 0) {
            if (A.in_gap) {
                /* gap finished → next beep or done */
                A.beeps_left--;
                if (A.beeps_left <= 0) {
                    out[i] = 0;
                    continue;
                }
                A.in_gap = 0;
                A.samples_left = AUDIO_RATE * BEEP_MS / 1000;
                A.phase = 0;
            } else {
                /* tone finished → gap (unless last beep) */
                if (A.beeps_left <= 1) {
                    A.beeps_left = 0;
                    out[i] = 0;
                    continue;
                }
                A.in_gap = 1;
                A.samples_left = AUDIO_RATE * GAP_MS / 1000;
            }
        }
        if (A.in_gap) {
            out[i] = 0;
        } else {
            /* Classic square wave: +amp for half period, −amp for the other half. */
            out[i] = (A.phase < period / 2) ? (Sint16)A.amp : (Sint16)(-A.amp);
            A.phase = (A.phase + 1) % period;
        }
        A.samples_left--;
    }
}

bool audio_init(void) {
    memset(&A, 0, sizeof(A));
    A.amp = 6000; /* moderate volume square wave */
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "audio: SDL_InitSubSystem: %s\n", SDL_GetError());
        return false;
    }
    SDL_AudioSpec want, have;
    memset(&want, 0, sizeof(want));
    want.freq = AUDIO_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 512;
    want.callback = audio_callback;
    if (SDL_OpenAudio(&want, &have) != 0) {
        fprintf(stderr, "audio: SDL_OpenAudio: %s\n", SDL_GetError());
        return false;
    }
    A.ok = true;
    SDL_PauseAudio(0); /* start the stream (paused by default after Open) */
    return true;
}

void audio_shutdown(void) {
    if (!A.ok) return;
    SDL_PauseAudio(1);
    SDL_CloseAudio();
    A.ok = false;
}

void audio_beep_done(void) {
    if (!A.ok) return;
    SDL_LockAudio(); /* sync with callback thread */
    A.beeps_left = BEEP_COUNT;
    A.in_gap = 0;
    A.samples_left = AUDIO_RATE * BEEP_MS / 1000;
    A.phase = 0;
    SDL_UnlockAudio();
}
