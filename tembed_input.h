#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <input/input.h>

typedef struct {
    InputEvent event;
    uint32_t at;
} RawInput;

typedef enum {
    InputScreenOther,
    InputScreenPreview,
    InputScreenTransmit,
} InputScreen;

typedef struct {
    bool ok_held, back_held; // held past the long-press threshold
    bool ok_play, back_play; // ... and the hold began on the play screen
    bool sideways; // this hold already sent Left/Right
    bool turned;
    bool side_seen;
    uint32_t side_at;
} InputMap;

// Turns the T-Embed's wheel and side key into the events a Flipper D-pad would
// send. Returns false if the raw event has no meaning on its own.
bool input_map(InputMap* m, const RawInput* raw, InputScreen screen, InputEvent* out);
