#pragma once
#include <furi.h>
#include "fmtx_rf.h"
typedef struct {
    uint32_t from, to;
} Range;
typedef struct {
    const Range* ranges;
    uint8_t range_count;
    uint32_t step, pos, current;
    bool found;
    uint32_t hz, ignore, ignore_until;
    float rssi;
    char name[16];
    const char* note;
} Scan;
void scan_reset(Scan* s, const Range* ranges, uint8_t range_count, uint32_t step);
void scan_step(Scan* s, Rf* rf);
void scan_next(Scan* s);
// The walkie channel above or below hz, and the name of the channel at hz ("" if none).
uint32_t scan_neighbor(uint32_t hz, bool up);
void scan_name(uint32_t hz, char* name);
