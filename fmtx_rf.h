#ifndef yo3gnd_rf_08a1
#define yo3gnd_rf_08a1

#include <stdbool.h>
#include <stdint.h>
#include <furi.h>

#define RINGSZ 4096U

typedef enum {
    FmtxRadioAuto,
    FmtxRadioExternal,
    FmtxRadioInternal,
} FmtxRadio;

typedef struct {
    uint32_t hz;
    const uint8_t* regs;
    volatile uint16_t head;
    volatile uint16_t tail;
    int16_t ring[RINGSZ];
    volatile bool on;
    volatile bool prime;
    volatile bool drain;
    uint16_t lock_decisions;
    volatile uint32_t played_samples;
    int16_t s;
    int32_t err;
    uint8_t sphase;
    uint8_t sample_decisions;
    volatile uint8_t gain;
    FmtxRadio selected;
    bool bit;
    bool awake;
    bool external;
    bool lit;
    volatile bool writing, ended, complete, quit;
    void* i2s;
    FuriThread* writer;
    uint32_t routing;
    const char* ext_err;
    const char* int_err;
    float limit;
    uint16_t prebuffer; // samples to collect before the first one is sent
    bool busy;
} Rf;

void rfinit(Rf* rf, uint32_t hz);
const uint8_t* rfregs(void);
void rfselect(Rf* rf, FmtxRadio radio);
bool rfexternal(Rf* rf);
bool rfstart(Rf* rf);
bool rfresume(Rf* rf);
void rfpause(Rf* rf);
bool rfbusy(Rf* rf);
void rfhog(bool hog);
bool rfscanopen(Rf* rf);
float rfscanread(Rf* rf, uint32_t hz);
void rfscanclose(Rf* rf);
void rfvoiceopen(uint32_t hz);
void rfvoicetune(uint32_t hz);
void rfstop(Rf* rf);
void rfledcolors(uint32_t idle, uint32_t tx);
void rfledidle(void);
void rfledtx(void);
void rfledoff(void);
bool rfput(Rf* rf, int16_t s);
uint16_t rfused(const Rf* rf);
void rfhold(Rf* rf, uint8_t decisions);
void rfgain(Rf* rf, uint8_t gain);
void rfend(Rf* rf);
bool rfdone(const Rf* rf);
bool rfdrain(Rf* rf, uint32_t timeout_ms);
uint32_t rfplayed(const Rf* rf);
void rfrst(Rf* rf);

#endif
