#include "tembed_input.h"
#include <furi.h>

// What the port's input driver sends:
//   turn                     Up / Down (Short)
//   press wheel + turn       Left / Right (Short), but only for the first 500 ms
//   hold wheel, then turn    Ok Long, Up / Down (Short) ..., Ok Release
//   hold side key, then turn Back Long, Up / Down (Short) ..., Back Repeat, Back Release
// Long presses of the four directions do not exist, so the play screen gets them
// from "hold, then turn": wheel = speed (Up/Down), side key = 10 s skip (Left/Right).

#define LONG_PRESS_MS 500

static bool emit(InputEvent* out, InputKey key, InputType type) {
    out->key = key;
    out->type = type;
    return true;
}

bool input_map(InputMap* m, const RawInput* raw, InputScreen screen, InputEvent* out) {
    const bool play = screen != InputScreenOther;
    const InputKey key = raw->event.key;
    const InputType type = raw->event.type;
    *out = raw->event;

    if(key == InputKeyOk) {
        if(type == InputTypeShort) {
            m->ok_held = false;
            return true;
        }
        if(type == InputTypeLong) {
            m->ok_held = true;
            m->ok_play = play;
            m->turned = false;
            m->sideways = m->side_seen &&
                          raw->at - m->side_at < furi_ms_to_ticks(LONG_PRESS_MS);
            // On the play screen wait for the release: it may become a turn.
            return !play && !m->sideways;
        }
        if(type == InputTypeRelease && m->ok_held) {
            m->ok_held = false;
            if(m->ok_play && play && !m->turned && !m->sideways)
                return emit(out, InputKeyOk, InputTypeLong);
        }
        return false;
    }

    if(key == InputKeyBack) {
        if(type == InputTypeShort) {
            m->back_held = false;
            return true;
        }
        if(type == InputTypeLong) {
            m->back_held = true;
            m->back_play = play;
            m->turned = false;
            return !play;
        }
        if(type == InputTypeRepeat) return !(m->back_held && m->back_play);
        if(type == InputTypeRelease && m->back_held) {
            m->back_held = false;
            if(m->back_play && play && !m->turned)
                return emit(out, InputKeyBack, InputTypeShort);
        }
        return false;
    }

    if(type != InputTypeShort) return false;

    InputKey turn = key;
    if(key == InputKeyUp || key == InputKeyDown) {
        const InputKey side = key == InputKeyDown ? InputKeyRight : InputKeyLeft;
        if(m->back_held && m->back_play && play) {
            m->turned = true;
            return emit(out, side, InputTypeLong);
        }
        if(!m->ok_held) return true;
        m->turned = true;
        if(m->ok_play && play && !m->sideways) return emit(out, key, InputTypeLong);
        turn = side; // still "press + turn", just longer than the driver allows
    } else {
        m->side_seen = true;
        m->side_at = raw->at;
    }
    // Left/Right has no short action in the preview, so it can skip there.
    return emit(out, turn, screen == InputScreenPreview ? InputTypeLong : InputTypeShort);
}
