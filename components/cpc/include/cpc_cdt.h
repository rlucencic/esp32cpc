/*
 * CDT (TZX 1.x) pulse player for Amstrad CPC 464 cassette loading.
 * Supports standard data (0x10), turbo data (0x11), pure tone (0x12),
 * pulse sequence (0x13), pure data (0x14), pause (0x20), and skips
 * informational/group blocks cleanly. Truncated blocks stop playback
 * without corrupting state.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    const uint8_t *data;
    size_t size;
    size_t pos;
    bool playing;
    bool truncated;
    bool level;                 /* current cassette ear level (0/1) */
    uint32_t t_rem;             /* T-states remaining in current pulse (3.5 MHz TZX clock) */
    /* active block state */
    uint8_t stage;              /* 0=idle, 1=pilot, 2=sync1, 3=sync2, 4=data, 5=pause, 6=pulses */
    uint16_t pilot_t, sync1_t, sync2_t, zero_t, one_t, pause_ms;
    uint32_t pilot_rem;
    uint32_t data_rem;          /* bytes remaining in current data block */
    uint8_t used_last;          /* valid bits in final byte (1..8) */
    uint8_t cur_byte;
    uint8_t bit_rem;            /* bits left in cur_byte */
    uint8_t half_rem;           /* 2 halves per data bit */
    uint8_t pulse_rem;          /* pulses left in 0x13 block */
} cpc_cdt_t;

/* Initialize and validate a CDT image buffer (buffer stays owned by caller). */
bool cpc_cdt_open(cpc_cdt_t *cdt, const uint8_t *data, size_t size);

/* Advance playback by `tstates` (3.5 MHz TZX ticks) and return current ear level. */
bool cpc_cdt_advance(cpc_cdt_t *cdt, uint32_t tstates);

/* Pull the next single pulse duration (T-states) and its level; false when done. */
bool cpc_cdt_next_pulse(cpc_cdt_t *cdt, uint32_t *tstates, bool *level);
