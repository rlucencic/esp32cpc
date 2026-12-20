/*
 * CDT (TZX 1.x) pulse player for Amstrad CPC 464.
 */
#include <string.h>
#include "cpc_cdt.h"

enum {
    ST_IDLE = 0, ST_PILOT, ST_SYNC1, ST_SYNC2, ST_DATA, ST_PAUSE, ST_PULSES
};

static uint16_t le16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t le24(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16);
}

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

bool cpc_cdt_open(cpc_cdt_t *cdt, const uint8_t *data, size_t size)
{
    memset(cdt, 0, sizeof(*cdt));
    if (!data || size < 10 || memcmp(data, "ZXTape!\x1A", 8) != 0) {
        return false;
    }
    cdt->data = data;
    cdt->size = size;
    cdt->pos = 10;
    cdt->playing = true;
    return true;
}

static bool need(cpc_cdt_t *cdt, size_t n)
{
    if (cdt->size - cdt->pos < n) {
        cdt->truncated = true;
        cdt->playing = false;
        cdt->stage = ST_IDLE;
        return false;
    }
    return true;
}

static bool start_next_block(cpc_cdt_t *cdt)
{
    while (cdt->pos < cdt->size) {
        uint8_t id = cdt->data[cdt->pos++];
        switch (id) {
        case 0x10: { /* Standard Speed Data */
            if (!need(cdt, 4)) return false;
            uint16_t pause = le16(cdt->data + cdt->pos);
            uint16_t len = le16(cdt->data + cdt->pos + 2);
            cdt->pos += 4;
            if (!need(cdt, len)) return false;
            cdt->pilot_t = 2168;
            cdt->sync1_t = 667;
            cdt->sync2_t = 735;
            cdt->zero_t = 855;
            cdt->one_t = 1710;
            cdt->pilot_rem = (len > 0 && cdt->data[cdt->pos] >= 0x80) ? 3223 : 8063;
            cdt->used_last = 8;
            cdt->pause_ms = pause;
            cdt->data_rem = len;
            cdt->bit_rem = 0;
            cdt->half_rem = 0;
            cdt->stage = ST_PILOT;
            return true;
        }
        case 0x11: { /* Turbo Speed Data */
            if (!need(cdt, 18)) return false;
            const uint8_t *p = cdt->data + cdt->pos;
            cdt->pilot_t = le16(p + 0);
            cdt->sync1_t = le16(p + 2);
            cdt->sync2_t = le16(p + 4);
            cdt->zero_t = le16(p + 6);
            cdt->one_t = le16(p + 8);
            cdt->pilot_rem = le16(p + 10);
            cdt->used_last = p[12] ? p[12] : 8;
            cdt->pause_ms = le16(p + 13);
            uint32_t len = le24(p + 15);
            cdt->pos += 18;
            if (!need(cdt, len)) return false;
            cdt->data_rem = len;
            cdt->bit_rem = 0;
            cdt->half_rem = 0;
            cdt->stage = cdt->pilot_rem ? ST_PILOT : ST_SYNC1;
            return true;
        }
        case 0x12: { /* Pure Tone */
            if (!need(cdt, 4)) return false;
            cdt->pilot_t = le16(cdt->data + cdt->pos);
            cdt->pilot_rem = le16(cdt->data + cdt->pos + 2);
            cdt->pos += 4;
            cdt->sync1_t = cdt->sync2_t = 0;
            cdt->data_rem = 0;
            cdt->pause_ms = 0;
            cdt->stage = cdt->pilot_rem ? ST_PILOT : ST_IDLE;
            if (cdt->stage != ST_IDLE) return true;
            break;
        }
        case 0x13: { /* Pulse Sequence */
            if (!need(cdt, 1)) return false;
            uint8_t n = cdt->data[cdt->pos++];
            if (!need(cdt, (size_t)n * 2)) return false;
            cdt->pulse_rem = n;
            cdt->stage = n ? ST_PULSES : ST_IDLE;
            if (cdt->stage != ST_IDLE) return true;
            break;
        }
        case 0x14: { /* Pure Data */
            if (!need(cdt, 10)) return false;
            const uint8_t *p = cdt->data + cdt->pos;
            cdt->zero_t = le16(p + 0);
            cdt->one_t = le16(p + 2);
            cdt->used_last = p[4] ? p[4] : 8;
            cdt->pause_ms = le16(p + 5);
            uint32_t len = le24(p + 7);
            cdt->pos += 10;
            if (!need(cdt, len)) return false;
            cdt->data_rem = len;
            cdt->bit_rem = 0;
            cdt->half_rem = 0;
            cdt->stage = ST_DATA;
            return true;
        }
        case 0x20: { /* Pause / Stop Tape */
            if (!need(cdt, 2)) return false;
            cdt->pause_ms = le16(cdt->data + cdt->pos);
            cdt->pos += 2;
            if (cdt->pause_ms == 0) {
                cdt->playing = false;
                return false;
            }
            cdt->stage = ST_PAUSE;
            return true;
        }
        case 0x21: /* Group Start */
        case 0x30: { /* Text Description */
            if (!need(cdt, 1)) return false;
            uint8_t n = cdt->data[cdt->pos++];
            if (!need(cdt, n)) return false;
            cdt->pos += n;
            break;
        }
        case 0x22: /* Group End */
            break;
        case 0x32: { /* Archive Info */
            if (!need(cdt, 2)) return false;
            uint16_t n = le16(cdt->data + cdt->pos);
            cdt->pos += 2;
            if (!need(cdt, n)) return false;
            cdt->pos += n;
            break;
        }
        default: { /* Unknown TZX 1.20 block: 4-byte length prefix */
            if (!need(cdt, 4)) return false;
            uint32_t n = le32(cdt->data + cdt->pos);
            cdt->pos += 4;
            if (!need(cdt, n)) return false;
            cdt->pos += n;
            break;
        }
        }
    }
    cdt->playing = false;
    return false;
}

bool cpc_cdt_next_pulse(cpc_cdt_t *cdt, uint32_t *tstates, bool *level)
{
    while (cdt->playing) {
        switch (cdt->stage) {
        case ST_IDLE:
            if (!start_next_block(cdt)) return false;
            break;
        case ST_PILOT:
            if (cdt->pilot_rem) {
                cdt->pilot_rem--;
                cdt->level = !cdt->level;
                *tstates = cdt->pilot_t;
                *level = cdt->level;
                return true;
            }
            cdt->stage = cdt->sync1_t ? ST_SYNC1 : ST_DATA;
            break;
        case ST_SYNC1:
            cdt->stage = cdt->sync2_t ? ST_SYNC2 : ST_DATA;
            cdt->level = !cdt->level;
            *tstates = cdt->sync1_t;
            *level = cdt->level;
            return true;
        case ST_SYNC2:
            cdt->stage = ST_DATA;
            cdt->level = !cdt->level;
            *tstates = cdt->sync2_t;
            *level = cdt->level;
            return true;
        case ST_DATA:
            if (cdt->half_rem == 0) {
                if (cdt->bit_rem == 0) {
                    if (cdt->data_rem == 0) {
                        cdt->stage = cdt->pause_ms ? ST_PAUSE : ST_IDLE;
                        break;
                    }
                    cdt->cur_byte = cdt->data[cdt->pos++];
                    cdt->data_rem--;
                    cdt->bit_rem = cdt->data_rem == 0 ? cdt->used_last : 8;
                }
                cdt->half_rem = 2;
            }
            uint32_t pt = (cdt->cur_byte & 0x80) ? cdt->one_t : cdt->zero_t;
            cdt->half_rem--;
            if (cdt->half_rem == 0) {
                cdt->cur_byte <<= 1;
                cdt->bit_rem--;
            }
            cdt->level = !cdt->level;
            *tstates = pt;
            *level = cdt->level;
            return true;
        case ST_PAUSE: {
            uint32_t ms = cdt->pause_ms;
            cdt->pause_ms = 0;
            cdt->stage = ST_IDLE;
            cdt->level = false;
            *tstates = ms * 3500u; /* 3.5 MHz = 3500 T-states per ms */
            *level = false;
            return true;
        }
        case ST_PULSES:
            if (cdt->pulse_rem) {
                uint16_t pt = le16(cdt->data + cdt->pos);
                cdt->pos += 2;
                cdt->pulse_rem--;
                cdt->level = !cdt->level;
                *tstates = pt;
                *level = cdt->level;
                return true;
            }
            cdt->stage = ST_IDLE;
            break;
        }
    }
    return false;
}

bool cpc_cdt_advance(cpc_cdt_t *cdt, uint32_t tstates)
{
    while (tstates > 0 && cdt->playing) {
        if (cdt->t_rem == 0) {
            uint32_t pt = 0;
            bool lvl = false;
            if (!cpc_cdt_next_pulse(cdt, &pt, &lvl)) {
                break;
            }
            cdt->t_rem = pt;
        }
        if (tstates >= cdt->t_rem) {
            tstates -= cdt->t_rem;
            cdt->t_rem = 0;
        } else {
            cdt->t_rem -= tstates;
            tstates = 0;
        }
    }
    return cdt->level;
}
