#include "fmtx_rf.h"

#include <string.h>
#include "tembed_compat.h"
#include <lib/drivers/cc1101_regs.h>
#include <driver/i2s_std.h>
#include <furi_hal_spi_bus.h>
#include <soc/gpio_reg.h>
#include <soc/gpio_sig_map.h>

// The firmware's async TX asks for every single bit in an interrupt. At 48000 bits
// per second on one 160 MHz core that starves the screen, the wheel and the LED
// driver. Here a thread prepares the bits in blocks and I2S clocks them into the
// CC1101 data pin by DMA. Every decision becomes 8 equal bits, one byte.
#define TX_RATE 12000 // stereo 16 bit frames: 4 decisions each = 48000 per second
#define TX_FRAMES 240 // 20 ms
#define TX_BLOCKS 4

static const uint8_t fmtx_preset[] = {
    CC1101_IOCFG0,
    0x0D,
    CC1101_FSCTRL1,
    0x06,
    CC1101_PKTCTRL0,
    0x32,
    CC1101_PKTCTRL1,
    0x04,
    CC1101_MDMCFG0,
    0x00,
    CC1101_MDMCFG1,
    0x02,
    CC1101_MDMCFG2,
    0x04,
    CC1101_MDMCFG3,
    0xE4,
    CC1101_MDMCFG4,
    0x6A,
    CC1101_DEVIATN,
    0x04,
    CC1101_MCSM0,
    0x18,
    CC1101_FOCCFG,
    0x16,
    CC1101_AGCCTRL0,
    0x91,
    CC1101_AGCCTRL1,
    0x00,
    CC1101_AGCCTRL2,
    0x07,
    CC1101_WORCTRL,
    0xFB,
    CC1101_FREND0,
    0x10,
    CC1101_FREND1,
    0x56,
    0x00,
    0x00,
    0xC0,
    0x00,
    0x00,
    0x00,
    0x00,
    0x00,
    0x00,
    0x00,
};

void rfinit(Rf* rf, uint32_t hz) {
    memset(rf, 0, sizeof(*rf));
    rf->hz = hz;
    rf->regs = fmtx_preset;
    rf->sample_decisions = 3U;
    rf->gain = 2;
    rf->prebuffer = 2048U;
    rf->selected = FmtxRadioAuto;
}

const uint8_t* rfregs(void) {
    return fmtx_preset;
}

uint16_t rfused(const Rf* rf) {
    return (rf->head - rf->tail) & (RINGSZ - 1U);
}

void rfhold(Rf* rf, uint8_t decisions) {
    if(rf->on || decisions == 0) return;
    rf->sample_decisions = decisions;
    rf->sphase = 0;
}

static int16_t rfpop(Rf* rf) {
    uint16_t t;
    if(!rf->prime) {
        uint16_t threshold = rf->drain ? 1U : rf->prebuffer;
        if(rfused(rf) < threshold) return 0;
        rf->prime = true;
    }
    t = rf->tail;
    if(t == rf->head) {
        rf->prime = false;
        return 0;
    }
    int32_t x = rf->ring[t] * rf->gain / 2;
    if(x > 32767) x = 32767;
    if(x < -32768) x = -32768;
    __DMB();
    rf->tail = (t + 1U) & (RINGSZ - 1U);
    if(rf->played_samples != UINT32_MAX) rf->played_samples++;
    return x;
}

void rfgain(Rf* rf, uint8_t gain) {
    if(!rf) return;
    rf->gain = gain;
    __DMB();
}

// One delta-sigma decision. Plays silence while the radio is paused.
static bool rfbit(Rf* rf) {
    if(!rf->on) {
        rf->s = 0;
    } else if(rf->lock_decisions) {
        rf->lock_decisions--;
        rf->s = 0;
    } else {
        if(rf->sphase == 0) {
            if(rf->drain && rf->tail == rf->head) rf->ended = true;
            rf->s = rf->ended ? 0 : rfpop(rf);
        }
        rf->sphase++;
        if(rf->sphase == rf->sample_decisions) rf->sphase = 0;
    }
    rf->err += rf->s;
    rf->bit = rf->err >= 0;
    rf->err += rf->bit ? -32767 : 32768;
    return rf->bit;
}

static int32_t rfwriter(void* ctx) {
    Rf* rf = ctx;
    uint16_t block[TX_FRAMES * 2];
    uint8_t flushed = 0;
    while(rf->writing) {
        for(size_t i = 0; i < COUNT_OF(block); i++) {
            uint16_t first = rfbit(rf) ? 0xFF00 : 0;
            block[i] = first | (rfbit(rf) ? 0x00FF : 0);
        }
        size_t written;
        if(i2s_channel_write(rf->i2s, block, sizeof(block), &written, 200) != ESP_OK)
            furi_delay_ms(5);
        // Done once the last samples have left the DMA buffers.
        if(rf->ended && !rf->complete && ++flushed > TX_BLOCKS) rf->complete = true;
    }
    return 0;
}

static uint32_t rfpin(void) {
    return tembed_radio()->get_data_gpio()->pin;
}

// While receiving, the CC1101 drives the data pin itself, so let go of it.
static void rfattach(Rf* rf, bool attach) {
    uint32_t pin = rfpin();
    uint32_t out = GPIO_FUNC0_OUT_SEL_CFG_REG + pin * 4;
    if(attach) {
        REG_WRITE(out, rf->routing);
        REG_WRITE(GPIO_ENABLE_W1TS_REG, 1UL << pin);
    } else {
        REG_WRITE(GPIO_ENABLE_W1TC_REG, 1UL << pin);
        REG_WRITE(out, SIG_GPIO_OUT_IDX | GPIO_FUNC0_OEN_SEL);
    }
}

static bool rfopen(Rf* rf) {
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);
    i2s_chan_handle_t handle;
    chan.dma_desc_num = TX_BLOCKS;
    chan.dma_frame_num = TX_FRAMES;
    chan.auto_clear = true;
    if(i2s_new_channel(&chan, &handle, NULL) != ESP_OK) return false;
    i2s_std_config_t std = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(TX_RATE),
        .slot_cfg =
            I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = I2S_GPIO_UNUSED,
            .ws = I2S_GPIO_UNUSED,
            .dout = rfpin(),
            .din = I2S_GPIO_UNUSED,
        }};
    if(i2s_channel_init_std_mode(handle, &std) != ESP_OK ||
       i2s_channel_enable(handle) != ESP_OK) {
        i2s_del_channel(handle);
        furi_hal_gpio_init(
            tembed_radio()->get_data_gpio(), GpioModeInput, GpioPullNo, GpioSpeedLow);
        return false;
    }
    rf->i2s = handle;
    rf->routing = REG_READ(GPIO_FUNC0_OUT_SEL_CFG_REG + rfpin() * 4);
    rf->ended = rf->complete = false;
    rf->writing = true;
    rf->writer = furi_thread_alloc_ex("ArpRadio", 4 * 1024, rfwriter, rf);
    furi_thread_set_priority(rf->writer, FuriThreadPriorityHigh);
    furi_thread_start(rf->writer);
    return true;
}

static void rfclose(Rf* rf) {
    if(!rf->i2s) return;
    rf->writing = false;
    furi_thread_join(rf->writer);
    furi_thread_free(rf->writer);
    rf->writer = NULL;
    i2s_channel_disable(rf->i2s);
    i2s_del_channel(rf->i2s);
    rf->i2s = NULL;
    furi_hal_gpio_init(tembed_radio()->get_data_gpio(), GpioModeInput, GpioPullNo, GpioSpeedLow);
}

static bool rfkey(Rf* rf) {
    rfattach(rf, true);
    if(tembed_radio()->set_tx()) {
        rf->on = true;
        return true;
    }
    rfattach(rf, false);
    furi_hal_subghz_idle();
    return false;
}

static void rfunkey(Rf* rf) {
    rf->on = false;
    furi_hal_subghz_idle();
    if(rf->i2s) rfattach(rf, false);
}

void rfhog(bool hog) {
    if(hog)
        furi_hal_spi_bus_lock();
    else
        furi_hal_spi_bus_unlock();
}

// LED ring colors as 0xRRGGBB, chosen in the settings.
static uint32_t led_idle = 0x0000FF, led_tx = 0xFF6000;

static void txled(bool on) {
    uint32_t rgb = on ? led_tx : led_idle;
    furi_hal_light_set(LightRed, rgb >> 16);
    furi_hal_light_set(LightGreen, rgb >> 8 & 0xFF);
    furi_hal_light_set(LightBlue, rgb & 0xFF);
}

void rfledcolors(uint32_t idle, uint32_t tx) {
    led_idle = idle;
    led_tx = tx;
}

void rfledtx(void) {
    txled(true);
}

void rfledidle(void) {
    txled(false);
}

void rfledoff(void) {
    furi_hal_light_set(LightRed | LightGreen | LightBlue, 0);
}

void rfselect(Rf* rf, FmtxRadio radio) {
    if(!rf || rf->on || rf->awake) return;
    rf->selected = radio <= FmtxRadioInternal ? radio : FmtxRadioAuto;
}

// The port's "cc1101_ext" device is an alias of the built-in chip and always
// reports "connected", so there is no external module to find on the T-Embed.
bool rfexternal(Rf* rf) {
    if(rf) rf->ext_err = "nochip";
    return false;
}

static bool rflisten(Rf* rf) {
    if(rf->limit == 0.0f) return false;
    furi_hal_subghz_rx();
    furi_delay_ms(5);
    float rssi = furi_hal_subghz_get_rssi();
    furi_hal_subghz_idle();
    return rssi > rf->limit;
}

static bool rfstartint(Rf* rf) {
    furi_hal_subghz_reset();
    furi_hal_subghz_idle();
    furi_hal_subghz_load_custom_preset(rf->regs);
    (void)furi_hal_subghz_set_frequency_and_path(rf->hz);
    rf->drain = false;

    if(rflisten(rf)) {
        rf->busy = true;
        return false;
    }
    rf->lock_decisions = 4800U;
    if(!rfopen(rf)) {
        rf->int_err = "i2s";
        return false;
    }
    txled(true);
    rf->lit = true;
    if(!rfkey(rf)) rf->int_err = "refused";
    return rf->on;
}

bool rfstart(Rf* rf) {
    if(rf->on) return true;
    if(!furi_hal_subghz_is_frequency_valid(rf->hz) ||
       !furi_hal_region_is_frequency_allowed(rf->hz))
        return false;
    furi_hal_power_insomnia_enter();
    rf->awake = true;
    rf->drain = false;
    rf->lock_decisions = 4800U;
    rfexternal(rf);
    if(rf->selected != FmtxRadioExternal) {
        // Keep the screen off the shared SPI bus until the radio is set up.
        rfhog(true);
        bool on = rfstartint(rf);
        rfhog(false);
        if(on) return true;
    }
    rfstop(rf);
    return rf->on;
}

bool rfresume(Rf* rf) {
    if(rf->on) return true;
    if(!rf->awake || !rf->i2s) return false;
    rf->drain = false;
    furi_hal_subghz_idle();
    (void)furi_hal_subghz_set_frequency_and_path(rf->hz);
    if(!rf->lit) txled(true);
    rf->lit = true;
    return rfkey(rf);
}

void rfpause(Rf* rf) {
    rfunkey(rf);
    txled(false);
    rf->lit = false;
}

// Only listens for a moment: the data stream and the LED stay as they are.
bool rfbusy(Rf* rf) {
    rfunkey(rf);
    return rflisten(rf);
}

void rfstop(Rf* rf) {
    rfunkey(rf);
    rfclose(rf);
    furi_hal_subghz_sleep();
    txled(false);
    rf->lit = false;
    if(rf->awake) furi_hal_power_insomnia_exit();
    rf->awake = false;
}

bool rfput(Rf* rf, int16_t s) {

    while(rf && rf->on) {
        uint16_t h = rf->head;
        uint16_t n = (h + 1U) & (RINGSZ - 1U);
        if(n != rf->tail) {
            rf->ring[h] = s;
            __DMB();
            rf->head = n;
            return true;
        }
        furi_delay_tick(1U);
    }
    return false;
}

void rfend(Rf* rf) {
    __DMB();
    rf->drain = true;
}

bool rfdone(const Rf* rf) {
    return rf->drain && rf->complete;
}

bool rfdrain(Rf* rf, uint32_t timeout_ms) {
    uint32_t at;
    if(!rf || !rf->on) return false;
    if(rfused(rf)) rf->prime = true;
    rfend(rf);
    at = furi_get_tick();
    while(!rfdone(rf) && !rf->quit && furi_get_tick() - at < furi_ms_to_ticks(timeout_ms))
        furi_delay_tick(1U);
    return rfdone(rf);
}

uint32_t rfplayed(const Rf* rf) {
    if(!rf) return 0;
    __DMB();
    return rf->played_samples;
}

void rfrst(Rf* rf) {
    if(rf->on) return;
    rf->head = 0;
    rf->tail = 0;
    rf->prime = false;
    rf->drain = false;
    rf->s = 0;
    rf->lock_decisions = 0;
    rf->played_samples = 0;
    rf->sphase = 0;
    rf->err = 0;
    rf->bit = false;
}

bool rfscanopen(Rf* rf) {
    static uint8_t preset[sizeof(fmtx_preset)];
    memcpy(preset, fmtx_preset, sizeof(preset));
    for(size_t i = 0; i + 1 < sizeof(preset) && preset[i]; i += 2)
        if(preset[i] == CC1101_MDMCFG4) preset[i + 1] = 0xF6;
    if(rf->selected == FmtxRadioExternal) return false;
    furi_hal_subghz_reset();
    furi_hal_subghz_idle();
    furi_hal_subghz_load_custom_preset(preset);
    return true;
}
float rfscanread(Rf* rf, uint32_t hz) {
    UNUSED(rf);
    rfhog(true);
    furi_hal_subghz_idle();
    furi_hal_subghz_set_frequency_and_path(hz);
    furi_hal_subghz_rx();
    rfhog(false); // the screen gets its turn while the receiver settles
    furi_delay_ms(3);
    return furi_hal_subghz_get_rssi();
}
void rfscanclose(Rf* rf) {
    UNUSED(rf);
    furi_hal_subghz_idle();
    furi_hal_subghz_sleep();
}

void rfvoicetune(uint32_t hz) {
    rfhog(true);
    furi_hal_subghz_idle();
    furi_hal_subghz_set_frequency_and_path(hz);
    furi_hal_subghz_rx();
    rfhog(false);
}

// Receives speech: the narrowest filter (58 kHz), a slow data filter (9.6 kBaud) and a
// slow frequency correction, which makes up for the crystals but leaves the voice alone.
void rfvoiceopen(uint32_t hz) {
    static uint8_t preset[sizeof(fmtx_preset)];
    memcpy(preset, fmtx_preset, sizeof(preset));
    for(size_t i = 0; i + 1 < sizeof(preset) && preset[i]; i += 2) {
        if(preset[i] == CC1101_MDMCFG4) preset[i + 1] = 0xF8;
        if(preset[i] == CC1101_MDMCFG3) preset[i + 1] = 0x83;
        if(preset[i] == CC1101_FOCCFG) preset[i + 1] = 0x06;
    }
    rfhog(true);
    furi_hal_subghz_reset();
    furi_hal_subghz_idle();
    furi_hal_subghz_load_custom_preset(preset);
    rfvoicetune(hz);
    rfhog(false);
}
