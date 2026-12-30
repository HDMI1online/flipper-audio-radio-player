#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "fmtx_rf.h"

// Walkie-talkie audio, one direction at a time.
// Listen: CC1101 data pin -> speaker. The radio has to receive (rfvoiceopen).
bool voice_listen(void);
// Talk: microphone -> rf. The radio has to transmit (rfstart).
bool voice_talk(Rf* rf);
void voice_stop(void);

void voice_open(bool open); // squelch: lets the received audio through
void voice_gain(uint8_t gain); // speaker, 1-8
uint8_t voice_level(void); // microphone, 0-100
