/* Speaker preview for the T-Embed: 8 kHz PCM on the I2S amplifier.
 *
 * The firmware's speaker HAL owns I2S_NUM_0 and only plays tones, so we hold its
 * mutex (nobody else can start a beep), route the speaker pins to I2S_NUM_1 and
 * re-init the HAL afterwards to give the pins back. */
#include "preview.h"
#include <furi.h>
#include <furi_hal.h>
#include <boards/board.h>
#include <driver/i2s_std.h>

#define FRAMES 128

static i2s_chan_handle_t tx;
static int16_t buf[FRAMES * 2];
static size_t fill; /* frames collected */
static size_t sent; /* bytes of a full buffer already written */
static int silence; /* frames of padding left in preview_drain */

static void restore_speaker(void) {
    furi_hal_speaker_release();
    furi_hal_speaker_deinit();
    furi_hal_speaker_init();
}

bool preview_start(void) {
    if(!furi_hal_speaker_acquire(500)) return false;
    fill = sent = 0;
    silence = 6 * 256 + FRAMES;

    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);
    chan.dma_desc_num = 6;
    chan.dma_frame_num = 256;
    chan.auto_clear = true;
    if(i2s_new_channel(&chan, &tx, NULL) != ESP_OK) {
        furi_hal_speaker_release();
        return false;
    }
    i2s_std_config_t std = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(8000),
        .slot_cfg =
            I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg =
            {
                .mclk = I2S_GPIO_UNUSED,
                .bclk = BOARD_PIN_SPEAKER_BCLK,
                .ws = BOARD_PIN_SPEAKER_WCLK,
                .dout = BOARD_PIN_SPEAKER_DOUT,
                .din = I2S_GPIO_UNUSED,
            },
    };
    if(i2s_channel_init_std_mode(tx, &std) != ESP_OK || i2s_channel_enable(tx) != ESP_OK) {
        i2s_del_channel(tx);
        tx = NULL;
        restore_speaker();
        return false;
    }
    return true;
}

static bool flush(void) {
    size_t n = 0;
    i2s_channel_write(tx, (uint8_t*)buf + sent, sizeof(buf) - sent, &n, 20);
    sent += n;
    if(sent < sizeof(buf)) return false;
    fill = sent = 0;
    return true;
}

bool preview_put(int16_t sample) {
    if(fill == FRAMES && !flush()) return false;
    buf[fill * 2] = sample;
    buf[fill * 2 + 1] = sample;
    fill++;
    return true;
}

bool preview_drain(void) {
    /* Pad with silence until the DMA queue (6 x 256 frames) has played out. */
    while(silence > 0) {
        if(!preview_put(0)) return false;
        silence--;
    }
    return true;
}

void preview_stop(void) {
    i2s_channel_disable(tx);
    i2s_del_channel(tx);
    tx = NULL;
    restore_speaker();
}
