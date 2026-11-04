#ifndef POCKETPIP_AUDIO_H
#define POCKETPIP_AUDIO_H

#include "common.h"

bool audio_init(void);
void audio_shutdown(void);

/* Queue a short Pip-Boy style alert (three beeps). Safe to call anytime. */
void audio_beep_done(void);

#endif
