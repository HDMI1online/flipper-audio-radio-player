// Bridges the gap between the Momentum API the app was written for and the FAP
// API of the Flipper-Zero-ESP32-Port v2.0.0. Everything here replaces a symbol
// that the stock port firmware does not export to FAPs.
#pragma once
#include <furi.h>
#include <furi_hal.h>
#include <esp_heap_caps.h>
#include <storage/storage.h>
#include <lib/subghz/devices/devices.h>
#include <lib/subghz/devices/cc1101_int/cc1101_int_interconnect.h>

#define __DMB() __sync_synchronize()

// The async TX calls are only reachable through the built-in radio's table.
const SubGhzDeviceInterconnect* tembed_radio(void);
#define furi_hal_subghz_start_async_tx(cb, ctx) \
    tembed_radio()->start_async_tx((void*)(cb), (ctx))
#define furi_hal_subghz_stop_async_tx() tembed_radio()->stop_async_tx()
#define furi_hal_subghz_is_async_tx_complete() tembed_radio()->is_async_complete_tx()

// Same ranges as furi_hal_subghz.c in the port. The firmware checks again when
// a transmission starts, so it always has the last word.
static inline bool tembed_frequency_valid(uint32_t hz) {
    return (hz >= 281000000 && hz <= 361000000) || (hz >= 378000000 && hz <= 481000000) ||
           (hz >= 749000000 && hz <= 962000000);
}
static inline bool tembed_tx_allowed(uint32_t hz) {
    return (hz >= 299999755 && hz <= 350000335) || (hz >= 386999938 && hz <= 467750000) ||
           (hz >= 778999847 && hz <= 928000000);
}
#define furi_hal_subghz_is_frequency_valid tembed_frequency_valid
#define furi_hal_subghz_is_tx_allowed tembed_tx_allowed

// The port has no region lock (its own check always says yes), so the app keeps to
// the bands a Flipper with EU region allows. Other regions: adapt to your own rules.
static inline bool tembed_region_allowed(uint32_t hz) {
    return (hz >= 433050000 && hz <= 434790000) || (hz >= 868150000 && hz <= 868550000);
}
#define furi_hal_region_is_frequency_allowed tembed_region_allowed

// The port never sleeps on its own while an app runs.
#define furi_hal_power_insomnia_enter() ((void)0)
#define furi_hal_power_insomnia_exit() ((void)0)

#define memmgr_heap_get_max_free_block() heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT)
#define file_info_is_dir(info) (((info)->flags & FSF_DIRECTORY) != 0)
