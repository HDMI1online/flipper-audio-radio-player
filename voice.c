#include "voice.h"
#include "tembed_compat.h"
#include "dsp.h"
#include "preview.h"
#include <math.h>
#include <string.h>
#include <boards/board.h>
#include <driver/gpio.h>
#include <driver/i2s_std.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

// The CC1101 has no audio output. In asynchronous mode its data pin only tells whether
// the signal is above or below the middle frequency: speech cut down to one bit. That
// sounds harsh, but it can be understood. I2S samples the pin at 512 kHz by DMA.
#define RX_RATE 16000 // stereo 16 bit frames of raw bits, 64 bits per audio sample
#define RX_FRAMES 240 // 15 ms

// The microphone sends PDM: one bit at 1.536 MHz, turned into 8 kHz samples here.
#define MIC_RATE 48000
#define MIC_FRAMES 480 // 10 ms
#define MIC_STEP 24 // bytes per audio sample
#define MIC_TAPS 768 // low-pass length in bits
#define MIC_BYTES (MIC_TAPS / 8)
#define BLOCKS 6

// The firmware exports the I2S driver without i2s_channel_read(). The driver's interrupt
// still puts every finished buffer into a queue, so take them from there. This is the
// start of i2s_channel_obj_t in ESP-IDF 5.4.1 (i2s_private.h).
typedef struct {
    void* controller;
    int mode, role, dir;
    struct {
        void* channel;
        uint32_t blocks, frames, size;
        bool clear_after, clear_before;
        uint32_t position;
        void *buffer, *descriptor, *descriptors, *buffers;
    } dma;
    int state, priority;
    void* info;
    bool etm_start, etm_stop;
    uint32_t active_slot, total_slot;
    void *mutex, *binary;
    QueueHandle_t queue;
} I2sChannel;

static i2s_chan_handle_t channel;
static FuriThread* thread;
static volatile bool run, open;
static volatile uint8_t volume = 2, level;
static Dsp dsp;
static Rf* radio;
static int16_t (*table)[16];
static bool mic_inverted;

static void input_close(void) {
    if(!channel) return;
    i2s_channel_disable(channel);
    i2s_del_channel(channel);
    channel = NULL;
}

static bool input_open(int data, int clock, bool invert, uint32_t rate, uint32_t frames) {
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);
    chan.dma_desc_num = BLOCKS;
    chan.dma_frame_num = frames;
    if(i2s_new_channel(&chan, NULL, &channel) != ESP_OK) {
        channel = NULL;
        return false;
    }
    i2s_std_config_t std = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(rate),
        .slot_cfg =
            I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = clock,
            .ws = I2S_GPIO_UNUSED,
            .dout = I2S_GPIO_UNUSED,
            .din = data,
            .invert_flags = {.bclk_inv = invert},
        }};
    if(i2s_channel_init_std_mode(channel, &std) == ESP_OK) {
        // Another firmware may be built with another driver: do not touch its memory.
        const I2sChannel* c = (const I2sChannel*)channel;
        if(c->dma.blocks == BLOCKS && c->dma.frames == frames && c->dma.size == frames * 4 &&
           c->queue && i2s_channel_enable(channel) == ESP_OK)
            return true;
    }
    i2s_del_channel(channel);
    channel = NULL;
    return false;
}

// The bits in the order they arrived: high byte of each half-word first.
static const uint16_t* input_block(void) {
    void* block;
    if(xQueueReceive(((const I2sChannel*)channel)->queue, &block, furi_ms_to_ticks(100)) != pdTRUE)
        return NULL;
    return block;
}

static uint32_t ones(uint32_t x) {
    x -= (x >> 1) & 0x55555555;
    x = (x & 0x33333333) + ((x >> 2) & 0x33333333);
    return (((x + (x >> 4)) & 0x0F0F0F0F) * 0x01010101) >> 24;
}

static int32_t listener(void* ctx) {
    UNUSED(ctx);
    int32_t fade = 0; // 0-256, so that the squelch does not click
    while(run) {
        const uint32_t* block = (const uint32_t*)input_block();
        if(!block) continue;
        for(int i = 0; i < RX_FRAMES; i += 2) {
            int32_t s = ((int32_t)(ones(block[i]) + ones(block[i + 1])) - 32) * 180;
            s = dspsample(&dsp, s);
            fade = CLAMP(fade + (open ? 4 : -4), 256, 0);
            s = s * fade / 256 * volume / 2;
            preview_put(CLAMP(s, 32767, -32768));
        }
    }
    return 0;
}

// Low-pass at 3 kHz as a table: one entry for every value of every group of 4 bits.
static void make_table(void) {
    static const float tau = 6.283185307f;
    float sum = 0.0f;
    for(int pass = 0; pass < 2; pass++) {
        for(int n = 0; n < MIC_TAPS / 4; n++) {
            float h[4];
            for(int b = 0; b < 4; b++) {
                float t = n * 4 + b - (MIC_TAPS - 1) / 2.0f;
                float x = tau * 3000.0f / (MIC_RATE * 32) * t;
                h[b] = sinf(x) / x * (0.54f + 0.46f * cosf(tau * t / (MIC_TAPS - 1)));
                if(!pass) sum += h[b];
            }
            if(!pass) continue;
            for(int v = 0; v < 16; v++) {
                float y = 0.0f;
                for(int b = 0; b < 4; b++)
                    y += v & (8 >> b) ? h[b] : -h[b];
                table[n][v] = y / sum * 524288.0f; // full scale = 32768 * 16
            }
        }
    }
}

// Brings quiet and loud voices to the same level without blowing up the room noise.
static int16_t loudness(float* peak, float x) {
    float size = x < 0.0f ? -x : x;
    if(size > *peak)
        *peak += (size - *peak) * 0.2f;
    else
        *peak += (size - *peak) * 0.0004f;
    x *= *peak > 200.0f ? 20000.0f / *peak : 100.0f;
    return CLAMP(x, 28000.0f, -28000.0f);
}

static int32_t talker(void* ctx) {
    uint8_t* bits = ctx;
    float peak = 1000.0f;
    while(run) {
        const uint16_t* block = input_block();
        if(!block) continue;
        for(int i = 0; i < MIC_FRAMES * 2; i++) {
            bits[MIC_BYTES + i * 2] = block[i] >> 8;
            bits[MIC_BYTES + i * 2 + 1] = block[i];
        }
        int32_t loudest = 0;
        for(int at = MIC_STEP; at <= MIC_FRAMES * 4; at += MIC_STEP) {
            int32_t sum = 0;
            for(int n = 0; n < MIC_BYTES; n++)
                sum += table[n * 2][bits[at + n] >> 4] + table[n * 2 + 1][bits[at + n] & 15];
            // Speech is far below full scale: keep one of the 4 extra bits.
            int32_t s = dspsample(&dsp, CLAMP(sum / 8, 32767, -32768));
            loudest = MAX(loudest, abs(s));
            s = loudness(&peak, s);
            if(run && radio->on) rfput(radio, s);
        }
        memmove(bits, bits + MIC_FRAMES * 4, MIC_BYTES);
        level = MIN(loudest / 25, 100);
    }
    return 0;
}

static void start(FuriThreadCallback callback, void* ctx) {
    dspinit(&dsp);
    run = true;
    thread = furi_thread_alloc_ex("ArpVoice", 4 * 1024, callback, ctx);
    furi_thread_set_priority(thread, FuriThreadPriorityHigh);
    furi_thread_start(thread);
}

bool voice_listen(void) {
    open = false;
    radio = NULL;
    if(!preview_start()) return false;
    preview_delay(640); // 80 ms
    if(!input_open(
           tembed_radio()->get_data_gpio()->pin, I2S_GPIO_UNUSED, false, RX_RATE, RX_FRAMES)) {
        preview_stop();
        return false;
    }
    start(listener, NULL);
    return true;
}

// The microphone talks during one half of the clock. A line that never changes means
// that it is the other half.
static bool mic_open(void) {
    for(int attempt = 0; attempt < 2; attempt++) {
        if(!input_open(
               BOARD_PIN_MIC_DATA, BOARD_PIN_MIC_CLK, mic_inverted, MIC_RATE, MIC_FRAMES))
            return false;
        uint32_t count = 0;
        for(int n = 0; n < 4; n++) {
            const uint32_t* block = (const uint32_t*)input_block();
            if(!block) break;
            count = 0;
            for(int i = 0; i < MIC_FRAMES; i++)
                count += ones(block[i]);
        }
        if(count > MIC_FRAMES && count < MIC_FRAMES * 31) return true;
        input_close();
        mic_inverted = !mic_inverted;
    }
    return false;
}

static uint8_t* mic_bits;

static void mic_free(void) {
    free(table);
    free(mic_bits);
    table = NULL;
    mic_bits = NULL;
    gpio_reset_pin(BOARD_PIN_MIC_CLK);
    gpio_reset_pin(BOARD_PIN_MIC_DATA);
}

bool voice_talk(Rf* rf) {
    radio = rf;
    level = 0;
    table = malloc(MIC_TAPS / 4 * sizeof(*table));
    mic_bits = malloc(MIC_BYTES + MIC_FRAMES * 4);
    memset(mic_bits, 0x55, MIC_BYTES); // silence
    make_table();
    if(!mic_open()) {
        mic_free();
        radio = NULL;
        return false;
    }
    start(talker, mic_bits);
    return true;
}

void voice_stop(void) {
    if(!thread) return;
    run = false;
    furi_thread_join(thread);
    furi_thread_free(thread);
    thread = NULL;
    input_close();
    if(radio) {
        mic_free();
    } else {
        preview_stop();
        furi_hal_gpio_init(
            tembed_radio()->get_data_gpio(), GpioModeInput, GpioPullNo, GpioSpeedLow);
    }
    radio = NULL;
}

void voice_open(bool on) {
    open = on;
}

void voice_gain(uint8_t gain) {
    volume = gain;
}

uint8_t voice_level(void) {
    return level;
}
