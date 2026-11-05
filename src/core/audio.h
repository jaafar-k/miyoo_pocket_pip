#ifndef POCKETPIP_AUDIO_H
#define POCKETPIP_AUDIO_H

/*
 * Tiny SDL audio helper: countdown/alarm "done" beeps.
 * Generated in a callback (square wave) — no WAV files.
 */

#include "common.h"

bool audio_init(void);
void audio_shutdown(void);

/* Queue a short Pip-Boy style alert (three beeps). Safe to call anytime. */
void audio_beep_done(void);

#endif
