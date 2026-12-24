#pragma once
#include <stdbool.h>
#include <stdint.h>

bool preview_start(void);
/* false = buffer full, retry the same sample */
bool preview_put(int16_t sample);
/* true once everything queued has been handed to the speaker */
bool preview_drain(void);
void preview_stop(void);
