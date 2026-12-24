#include <furi.h>
#include <furi_hal.h>
#include <gui/gui.h>
#include <gui/elements.h>
#include <dialogs/dialogs.h>
#include "audio.h"
#include "preview.h"
#include "dsp.h"
#include "fmtx_rf.h"

typedef enum { Menu, Info, Freq, Play, Settings, Credits } Screen;

typedef struct {
    Screen screen;
    FuriString* path;
    uint32_t size, hz;
    uint8_t cursor, digit, set_row, gain;
    bool filter, tx, running;
    bool ok_held, ok_long, ok_turned;
    volatile bool stop, done;
    volatile uint8_t progress;
    const char* status;
    FuriThread* thread;
    Rf rf;
    Dsp dsp;
} App;

static const char* const menu[] = {
    "Select Audio File", "Select Frequency", "Audio Preview", "Transmit", "Settings", "Credits"};

static const uint32_t steps[] = {100000000, 10000000, 1000000, 100000, 10000, 1000, 100, 10};

/* The ESP32 port has no region lock, so the app enforces the EU short range device
 * bands that the original got from the Flipper region table. */
static const char* freq_state(uint32_t hz) {
    if(!((hz >= 281000000 && hz <= 361000000) || (hz >= 378000000 && hz <= 481000000) ||
         (hz >= 749000000 && hz <= 962000000)))
        return "Not supported by CC1101";
    if((hz >= 433050000 && hz <= 434790000) || (hz >= 868150000 && hz <= 868550000))
        return "TX allowed";
    return "TX outside EU SRD bands";
}

static const char* file_name(App* a) {
    const char* p = furi_string_get_cstr(a->path);
    const char* s = strrchr(p, '/');
    return s ? s + 1 : "(no file)";
}

static void draw(Canvas* c, void* ctx) {
    App* a = ctx;
    char t[64];
    canvas_clear(c);
    canvas_set_font(c, FontSecondary);
    if(a->screen == Menu) {
        int first = a->cursor == 5 ? 1 : 0;
        for(int i = first; i < first + 5; i++) {
            snprintf(t, sizeof(t), "%s %s", i == a->cursor ? ">" : "  ", menu[i]);
            canvas_draw_str(c, 4, 8 + (i - first) * 9, t);
        }
        canvas_draw_line(c, 0, 46, 127, 46);
        canvas_draw_str(c, 2, 55, file_name(a));
        snprintf(t, sizeof(t), "%lu.%05lu MHz", a->hz / 1000000, (a->hz % 1000000) / 10);
        canvas_draw_str(c, 2, 63, t);
    } else if(a->screen == Credits) {
        static const char* const lines[] = {
            "Audio Radio Player v1.5 TE",
            "by Cybersecpwnerrr",
            "Inspired by, with code from:",
            "github.com/yo3gnd/fmtx",
            "MP3: minimp3 by lieff",
            "License: GPL-3.0"};
        for(int i = 0; i < 6; i++) canvas_draw_str(c, 2, 9 + i * 10, lines[i]);
    } else if(a->screen == Info) {
        canvas_draw_str(c, 2, 10, file_name(a));
        snprintf(t, sizeof(t), "Size: %lu KB", (a->size + 1023) / 1024);
        canvas_draw_str(c, 2, 24, t);
        canvas_draw_str(c, 2, 36, a->status);
        elements_button_center(c, "Confirm");
    } else if(a->screen == Freq) {
        snprintf(t, sizeof(t), "%03lu.%05lu", a->hz / 1000000, (a->hz % 1000000) / 10);
        canvas_set_font(c, FontBigNumbers);
        for(int i = 0; t[i]; i++) {
            char one[2] = {t[i], 0};
            canvas_draw_str(c, 2 + i * 11, 30, one);
        }
        int pos = a->digit < 3 ? a->digit : a->digit + 1;
        canvas_draw_box(c, 2 + pos * 11, 33, 10, 2);
        canvas_set_font(c, FontSecondary);
        canvas_draw_str(c, 106, 30, "MHz");
        canvas_draw_str(c, 4, 45, freq_state(a->hz));

        uint32_t real = (uint64_t)a->hz * 65536 / 26000000 * 26000000 / 65536;
        snprintf(t, sizeof(t), "Tunes %lu.%06lu", real / 1000000, real % 1000000);
        canvas_draw_str(c, 4, 54, t);
        canvas_draw_str(c, 4, 63, "turn: change  OK: next digit");
    } else if(a->screen == Play) {
        canvas_draw_str(c, 2, 9, file_name(a));
        snprintf(
            t, sizeof(t), "%lu.%05lu MHz %s", a->hz / 1000000, (a->hz % 1000000) / 10,
            a->tx ? "TX" : "PRE");
        canvas_draw_str(c, 2, 19, t);
        snprintf(t, sizeof(t), "Gain %u/8  Filter %s", a->gain, a->filter ? "on" : "off");
        canvas_draw_str(c, 2, 29, t);
        canvas_draw_str(c, 2, 39, a->status);
        canvas_draw_str(c, 2, 53, a->tx ? "hold+turn: tune 1 kHz" : "turn: gain");
        canvas_draw_frame(c, 2, 42, 124, 4);
        canvas_draw_box(c, 2, 42, a->progress * 124 / 100, 4);
        elements_button_center(c, a->running ? "Stop" : "Start");
    } else {
        char rows[2][32];
        snprintf(rows[0], 32, "Voice filter: %s", a->filter ? "On" : "Off");
        snprintf(rows[1], 32, "Audio gain: %u/8", a->gain);
        for(int i = 0; i < 2; i++) {
            if(i == a->set_row) canvas_draw_str(c, 2, 12 + i * 13, ">");
            canvas_draw_str(c, 10, 12 + i * 13, rows[i]);
        }
        canvas_draw_str(c, 2, 63, "OK: change");
    }
}

static bool sink(void* ctx, int16_t s) {
    App* a = ctx;
    s = dspsample(&a->dsp, s);
    if(!a->tx) s = CLAMP(s * a->gain / 2, 32767, -32768);
    while(!a->stop) {
        if(a->tx) {
            if(a->rf.on && rfused(&a->rf) < RINGSZ - 1) return rfput(&a->rf, s);
        } else if(preview_put(s)) {
            return true;
        }
        furi_delay_ms(2);
    }
    return false;
}

static int32_t worker(void* ctx) {
    App* a = ctx;
    const char* err = audio_run(furi_string_get_cstr(a->path), sink, a, &a->progress);
    if(!err && !a->stop) {
        if(a->tx)
            rfdrain(&a->rf, 2000);
        else
            while(!a->stop && !preview_drain()) {
            }
    }
    a->status = err ? err : a->stop ? "Stopped" : "Finished";
    a->done = true;
    return 0;
}

static void stop(App* a) {
    if(!a->running) return;
    a->stop = true;
    furi_thread_join(a->thread);
    furi_thread_free(a->thread);
    if(a->tx)
        rfstop(&a->rf);
    else
        preview_stop();
    a->running = false;
}

static void start(App* a) {
    if(furi_string_empty(a->path)) {
        a->status = "Select a file first";
        return;
    }
    a->stop = a->done = false;
    a->progress = 0;
    dspinit(&a->dsp);
    a->dsp.on = a->filter;
    if(a->tx) {
        rfinit(&a->rf, a->hz);
        rfgain(&a->rf, a->gain);
        a->status = freq_state(a->hz);
        if(strcmp(a->status, "TX allowed")) return;
        if(!rfstart(&a->rf)) {
            a->status = "Radio start failed";
            return;
        }
        a->status = "On air";
    } else {
        if(!preview_start()) {
            a->status = "Speaker busy";
            return;
        }
        a->status = "Playing";
    }
    a->running = true;
    a->thread = furi_thread_alloc_ex("ArpDecode", 20 * 1024, worker, a);
    furi_thread_start(a->thread);
}

static void pick_file(App* a) {
    DialogsApp* dialogs = furi_record_open(RECORD_DIALOGS);
    DialogsFileBrowserOptions o;
    dialog_file_browser_set_basic_options(&o, "*", NULL);
    o.base_path = "/ext";
    FuriString* result = furi_string_alloc_set("/ext");
    if(dialog_file_browser_show(dialogs, result, result, &o)) {
        Storage* storage = furi_record_open(RECORD_STORAGE);
        FileInfo info;
        furi_string_set(a->path, result);
        a->size = 0;
        if(storage_common_stat(storage, furi_string_get_cstr(result), &info) == FSE_OK)
            a->size = info.size;
        furi_record_close(RECORD_STORAGE);
        a->status = audio_supported(furi_string_get_cstr(result)) ? "WAV/MP3 file" :
                                                                    "Unsupported format";
        a->screen = Info;
    }
    furi_string_free(result);
    furi_record_close(RECORD_DIALOGS);
}

static void tune(App* a, InputKey k) {
    if(!a->tx) return;
    bool down = k == InputKeyLeft || k == InputKeyUp;
    uint32_t next = down ? a->hz - 1000 : a->hz + 1000;
    if(strcmp(freq_state(next), "TX allowed")) return;
    a->hz = next;
    if(a->running) {
        rfpause(&a->rf);
        a->rf.hz = next;
        if(!rfresume(&a->rf)) {
            stop(a);
            a->status = "Retune failed";
        }
    }
}

static bool handle(App* a, InputKey k) {
    if(a->screen == Menu) {
        if(k == InputKeyBack) return false;
        if(k == InputKeyUp) a->cursor = (a->cursor + 5) % 6;
        if(k == InputKeyDown) a->cursor = (a->cursor + 1) % 6;
        if(k != InputKeyOk) return true;
        if(a->cursor == 0) pick_file(a);
        else if(a->cursor == 1) a->screen = Freq;
        else if(a->cursor == 4) a->screen = Settings;
        else if(a->cursor == 5) a->screen = Credits;
        else {
            a->tx = a->cursor == 3;
            a->progress = 0;
            a->status = "v1.5 Ready";
            a->screen = Play;
        }
    } else if(k == InputKeyBack) {
        stop(a);
        a->screen = Menu;
    } else if(a->screen == Credits) {

    } else if(a->screen == Info) {
        if(k == InputKeyOk) {
            if(!audio_supported(furi_string_get_cstr(a->path))) furi_string_reset(a->path);
            a->screen = Menu;
        }
    } else if(a->screen == Freq) {
        if(k == InputKeyOk) a->digit = (a->digit + 1) % 8;
        if(k == InputKeyLeft && a->digit) a->digit--;
        if(k == InputKeyRight && a->digit < 7) a->digit++;
        uint32_t step = steps[a->digit];
        if(k == InputKeyUp && a->hz + step <= 999999990) a->hz += step;
        if(k == InputKeyDown && a->hz >= step) a->hz -= step;
    } else if(a->screen == Play) {
        if(k == InputKeyLeft || k == InputKeyRight) {
            tune(a, k);
        } else if((k == InputKeyUp && a->gain < 8) || (k == InputKeyDown && a->gain > 1)) {
            a->gain += k == InputKeyUp ? 1 : -1;
            if(a->running && a->tx) rfgain(&a->rf, a->gain);
        }
        if(k == InputKeyOk) {
            if(a->running)
                stop(a);
            else
                start(a);
        }
    } else {
        if(k == InputKeyUp || k == InputKeyDown) a->set_row ^= 1;
        if(k == InputKeyOk) {
            if(a->set_row == 0) a->filter = !a->filter;
            if(a->set_row == 1) a->gain = a->gain % 8 + 1;
        }
    }
    return true;
}

/* T-Embed: pressing the knob and turning it reports Left/Right for the first 500 ms
 * and Up/Down after the long press. On the play screen both mean "tune"; a long
 * press released without turning toggles the voice filter. */
static bool on_input(App* a, const InputEvent* e) {
    if(e->key == InputKeyOk) {
        if(e->type == InputTypePress && !a->ok_held) {
            a->ok_held = true;
            a->ok_long = a->ok_turned = false;
        } else if(e->type == InputTypeLong) {
            a->ok_long = true;
        } else if(e->type == InputTypeRelease) {
            if(a->screen == Play && a->ok_long && !a->ok_turned) {
                a->filter = !a->filter;
                a->dsp.on = a->filter;
            }
            a->ok_held = false;
        }
    }
    if(e->type != InputTypeShort && e->type != InputTypeRepeat) return true;
    if(a->screen == Play && a->ok_held && e->key != InputKeyOk && e->key != InputKeyBack) {
        a->ok_turned = true;
        tune(a, e->key);
        return true;
    }
    return handle(a, e->key);
}

static void input(InputEvent* e, void* ctx) {
    furi_message_queue_put(ctx, e, 0);
}

int32_t audio_radio_app(void* p) {
    UNUSED(p);
    App* a = malloc(sizeof(App));
    a->path = furi_string_alloc();
    a->hz = 433500000;
    a->gain = 2;
    a->filter = true;
    a->status = "";
    FuriMessageQueue* q = furi_message_queue_alloc(32, sizeof(InputEvent));
    ViewPort* vp = view_port_alloc();
    view_port_draw_callback_set(vp, draw, a);
    view_port_input_callback_set(vp, input, q);
    Gui* gui = furi_record_open(RECORD_GUI);
    gui_add_view_port(gui, vp, GuiLayerFullscreen);
    InputEvent e;
    bool run = true;
    while(run) {
        if(furi_message_queue_get(q, &e, 100) == FuriStatusOk) run = on_input(a, &e);
        if(a->running && a->done) stop(a);
        view_port_update(vp);
    }
    stop(a);
    furi_hal_light_set(LightRed | LightGreen | LightBlue, 0);
    gui_remove_view_port(gui, vp);
    view_port_free(vp);
    furi_record_close(RECORD_GUI);
    furi_message_queue_free(q);
    furi_string_free(a->path);
    free(a);
    return 0;
}
