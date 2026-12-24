/* T-Embed port: internal CC1101 only, driven through the firmware's subghz_devices
 * API (furi_hal_subghz_start_async_tx is not exported to FAPs on the ESP32 port). */
#include "fmtx_rf.h"

#include <string.h>
#include <furi_hal.h>
#include <lib/drivers/cc1101_regs.h>

#define RADIO_NAME "cc1101_int"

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
    rf->sample_decisions = 6U; /* ~48 kbit/s decisions / 6 = 8 kHz audio */
    rf->gain = 2;
}

uint16_t rfused(const Rf* rf) {
    return (rf->head - rf->tail) & (RINGSZ - 1U);
}

static int16_t rfpop(Rf* rf) {
    uint16_t t;
    if(!rf->prime) {
        uint16_t threshold = rf->drain ? 1U : 4096U;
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
    __sync_synchronize();
    rf->tail = (t + 1U) & (RINGSZ - 1U);
    return x;
}

void rfgain(Rf* rf, uint8_t gain) {
    if(!rf) return;
    rf->gain = gain;
    __sync_synchronize();
}

static LevelDuration rfbit(void* ctx) {
    Rf* rf = ctx;
    uint32_t us;
    if(rf->lock_decisions) {
        rf->lock_decisions--;
        rf->s = 0;
    } else if(rf->sphase == 0) {
        if(rf->drain && rf->tail == rf->head) return level_duration_reset();
        rf->s = rfpop(rf);
    }
    rf->sphase++;
    if(rf->sphase == rf->sample_decisions) rf->sphase = 0;

    rf->err += rf->s;
    rf->bit = rf->err >= 0;
    rf->err += rf->bit ? -32767 : 32768;

    rf->slot++;
    if(rf->slot == 6U) {
        rf->slot = 0;
        us = 20U;
    } else {
        us = 21U;
    }
    return level_duration_make(rf->bit, us);
}

static void txled(bool on) {
    furi_hal_light_set(LightRed, on ? 160 : 0);
    furi_hal_light_set(LightGreen, on ? 40 : 0);
    furi_hal_light_set(LightBlue, 0);
}

bool rfresume(Rf* rf) {
    if(rf->on) return true;
    if(!rf->device) return false;
    rf->drain = false;
    subghz_devices_idle(rf->device);
    (void)subghz_devices_set_frequency(rf->device, rf->hz);
    rf->on = subghz_devices_start_async_tx(rf->device, rfbit, rf);
    txled(rf->on);
    return rf->on;
}

bool rfstart(Rf* rf) {
    if(rf->on) return true;
    subghz_devices_init();
    rf->device = subghz_devices_get_by_name(RADIO_NAME);
    if(!rf->device) {
        subghz_devices_deinit();
        return false;
    }
    rf->lock_decisions = 4800U;
    subghz_devices_reset(rf->device);
    subghz_devices_idle(rf->device);
    subghz_devices_load_preset(rf->device, FuriHalSubGhzPresetCustom, (uint8_t*)fmtx_preset);
    if(!rfresume(rf)) rfstop(rf);
    return rf->on;
}

void rfpause(Rf* rf) {
    if(rf->on) subghz_devices_stop_async_tx(rf->device);
    rf->on = false;
    subghz_devices_idle(rf->device);
    txled(false);
}

void rfstop(Rf* rf) {
    if(!rf->device) return;
    rfpause(rf);
    subghz_devices_sleep(rf->device);
    subghz_devices_deinit();
    rf->device = NULL;
}

bool rfput(Rf* rf, int16_t s) {
    while(rf->on) {
        uint16_t h = rf->head;
        uint16_t n = (h + 1U) & (RINGSZ - 1U);
        if(n != rf->tail) {
            rf->ring[h] = s;
            __sync_synchronize();
            rf->head = n;
            return true;
        }
        furi_delay_tick(1U);
    }
    return false;
}

bool rfdrain(Rf* rf, uint32_t timeout_ms) {
    if(!rf->on) return false;
    if(rfused(rf)) rf->prime = true;
    __sync_synchronize();
    rf->drain = true;
    uint32_t at = furi_get_tick();
    while(rfused(rf)) {
        if(furi_get_tick() - at >= furi_ms_to_ticks(timeout_ms)) return false;
        furi_delay_tick(1U);
    }
    /* the port does not export is_async_complete_tx: give the RMT buffer time to empty */
    furi_delay_ms(20);
    return true;
}
