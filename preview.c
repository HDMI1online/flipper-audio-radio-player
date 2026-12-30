#include "preview.h"
#include <furi.h>
#include <furi_hal.h>
#include <boards/board.h>
#include <driver/i2s_std.h>
#include <soc/gpio_reg.h>

// The Flipper plays 8 kHz samples with TIM16 PWM fed by DMA. The T-Embed has an
// I2S amplifier instead. The firmware's tone generator keeps I2S_NUM_0; while
// this app holds the speaker lock, I2S_NUM_1 borrows the same three pins.
#define RATE 8000
#define FRAMES 128

static const uint8_t pins[3] = {
    BOARD_PIN_SPEAKER_BCLK, BOARD_PIN_SPEAKER_WCLK, BOARD_PIN_SPEAKER_DOUT};
static uint32_t routing[3];

static int16_t* ring;
static volatile uint16_t head, tail;
static uint16_t delay;
static volatile bool started, paused, run;
static i2s_chan_handle_t channel;
static FuriThread* thread;

static int32_t writer(void* ctx) {
    UNUSED(ctx);
    int16_t frame[FRAMES * 2];
    while(run) {
        uint16_t at = tail;
        for(int i = 0; i < FRAMES; i++) {
            int16_t s = 0;
            if(started && !paused && at != head) {
                __sync_synchronize();
                s = ring[at];
                at = (at + 1) % PREVIEW_SIZE;
            }
            frame[i * 2] = frame[i * 2 + 1] = s;
        }
        tail = at;
        size_t written;
        if(i2s_channel_write(channel, frame, sizeof(frame), &written, 200) != ESP_OK)
            furi_delay_ms(5);
    }
    return 0;
}

static bool open_channel(void) {
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);
    chan.dma_desc_num = 4;
    chan.dma_frame_num = FRAMES;
    chan.auto_clear = true;
    if(i2s_new_channel(&chan, &channel, NULL) != ESP_OK) return false;
    i2s_std_config_t std = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(RATE),
        .slot_cfg =
            I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = BOARD_PIN_SPEAKER_BCLK,
            .ws = BOARD_PIN_SPEAKER_WCLK,
            .dout = BOARD_PIN_SPEAKER_DOUT,
            .din = I2S_GPIO_UNUSED,
        }};
    if(i2s_channel_init_std_mode(channel, &std) == ESP_OK &&
       i2s_channel_enable(channel) == ESP_OK)
        return true;
    i2s_del_channel(channel);
    return false;
}

static void restore_pins(void) {
    for(int i = 0; i < 3; i++) REG_WRITE(GPIO_FUNC0_OUT_SEL_CFG_REG + pins[i] * 4, routing[i]);
}

bool preview_start(void) {
    if(!furi_hal_speaker_acquire(500)) return false;
    for(int i = 0; i < 3; i++) routing[i] = REG_READ(GPIO_FUNC0_OUT_SEL_CFG_REG + pins[i] * 4);
    if(!open_channel()) {
        restore_pins();
        furi_hal_speaker_release();
        return false;
    }
    ring = malloc(PREVIEW_SIZE * sizeof(int16_t));
    head = tail = 0;
    started = paused = false;
    delay = PREVIEW_SIZE / 2;
    run = true;
    thread = furi_thread_alloc_ex("ArpSpeaker", 4 * 1024, writer, NULL);
    furi_thread_set_priority(thread, FuriThreadPriorityHigh);
    furi_thread_start(thread);
    return true;
}

bool preview_put(int16_t sample) {
    uint16_t next = (head + 1) % PREVIEW_SIZE;
    if(next == tail) return false;
    ring[head] = sample;
    __sync_synchronize();
    head = next;
    if(!paused && !started && preview_used() >= delay) started = true;
    return true;
}

void preview_delay(uint16_t samples) {
    delay = samples;
}

void preview_pause(bool pause) {
    paused = pause;
}

uint16_t preview_used(void) {
    if(!ring) return 0;
    return (head + PREVIEW_SIZE - tail) % PREVIEW_SIZE;
}

void preview_stop(void) {
    run = false;
    furi_thread_join(thread);
    furi_thread_free(thread);
    thread = NULL;
    i2s_channel_disable(channel);
    i2s_del_channel(channel);
    channel = NULL;
    restore_pins();
    furi_hal_speaker_release();
    free(ring);
    ring = NULL;
}
