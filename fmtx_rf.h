#ifndef yo3gnd_rf_08a1
#define yo3gnd_rf_08a1

#include <stdbool.h>
#include <stdint.h>
#include <lib/subghz/devices/devices.h>

#define RINGSZ 8192U

typedef struct {
    uint32_t hz;
    const SubGhzDevice* device;
    volatile uint16_t head;
    volatile uint16_t tail;
    int16_t ring[RINGSZ];
    volatile bool on;
    volatile bool prime;
    volatile bool drain;
    uint16_t lock_decisions;
    int16_t s;
    int32_t err;
    uint8_t sphase;
    uint8_t sample_decisions;
    uint8_t slot;
    volatile uint8_t gain;
    bool bit;
} Rf;

void rfinit(Rf* rf, uint32_t hz);
bool rfstart(Rf* rf);
bool rfresume(Rf* rf);
void rfpause(Rf* rf);
void rfstop(Rf* rf);
bool rfput(Rf* rf, int16_t s);
uint16_t rfused(const Rf* rf);
void rfgain(Rf* rf, uint8_t gain);
bool rfdrain(Rf* rf, uint32_t timeout_ms);

#endif
