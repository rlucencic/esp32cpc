/*
 * cdt_test.c: unit tests for the CPC 464 CDT pulse player (standard block,
 * pause block, turbo block with custom pilot/sync/used_bits, and truncated
 * block recovery).
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "cpc_cdt.h"

static int s_checks, s_failed;

static void check(bool ok, const char *name)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        fprintf(stderr, "FAIL: %s\n", name);
    }
}

int main(void)
{
    /* 1. Invalid header rejected */
    cpc_cdt_t cdt;
    const uint8_t bad_hdr[] = "NotATape!!";
    check(!cpc_cdt_open(&cdt, bad_hdr, sizeof(bad_hdr)), "invalid CDT header rejected");

    /* 2. Standard block (0x10): 1 data byte 0xA5 (10100101b), 10 ms pause,
     *    followed by Pause block (0x20) of 5 ms. First byte >= 0x80 -> 3223 pilot pulses. */
    const uint8_t std_cdt[] = {
        'Z','X','T','a','p','e','!',0x1A, 1, 20,
        0x10, 10, 0, 1, 0, 0xA5,
        0x20, 5, 0,
    };
    check(cpc_cdt_open(&cdt, std_cdt, sizeof(std_cdt)), "standard CDT opens");
    uint32_t pt = 0;
    bool lvl = false;
    int pilot_cnt = 0;
    while (pilot_cnt < 3223 && cpc_cdt_next_pulse(&cdt, &pt, &lvl)) {
        if (pt != 2168) break;
        pilot_cnt++;
    }
    check(pilot_cnt == 3223, "standard data block emits 3223 pilot pulses (2168 T)");
    check(cpc_cdt_next_pulse(&cdt, &pt, &lvl) && pt == 667, "sync1 = 667 T");
    check(cpc_cdt_next_pulse(&cdt, &pt, &lvl) && pt == 735, "sync2 = 735 T");
    /* 0xA5 = 10100101 -> bits: 1,0,1,0,0,1,0,1 (2 pulses each) */
    const uint32_t want_bits[8] = { 1710, 855, 1710, 855, 855, 1710, 855, 1710 };
    bool bits_ok = true;
    for (int i = 0; i < 8; i++) {
        uint32_t p1 = 0, p2 = 0;
        if (!cpc_cdt_next_pulse(&cdt, &p1, &lvl) || !cpc_cdt_next_pulse(&cdt, &p2, &lvl) ||
            p1 != want_bits[i] || p2 != want_bits[i]) {
            bits_ok = false;
        }
    }
    check(bits_ok, "standard data byte 0xA5 pulse sequence matches");
    check(cpc_cdt_next_pulse(&cdt, &pt, &lvl) && pt == 10 * 3500u && !lvl, "block pause = 10 ms low");
    check(cpc_cdt_next_pulse(&cdt, &pt, &lvl) && pt == 5 * 3500u && !lvl, "0x20 pause = 5 ms low");
    check(!cpc_cdt_next_pulse(&cdt, &pt, &lvl) && !cdt.truncated, "clean EOF, not truncated");

    /* 3. Turbo block (0x11): 4 pilot pulses (1000 T), sync 400/500, zero=300, one=600,
     *    used_last=3, pause=0, 1 byte 0xC0 (top 3 bits: 1,1,0). */
    const uint8_t turbo_cdt[] = {
        'Z','X','T','a','p','e','!',0x1A, 1, 20,
        0x11,
        0xE8, 0x03, /* pilot 1000 */
        0x90, 0x01, /* sync1 400 */
        0xF4, 0x01, /* sync2 500 */
        0x2C, 0x01, /* zero 300 */
        0x58, 0x02, /* one 600 */
        0x04, 0x00, /* pilot_len 4 */
        0x03,       /* used_last 3 */
        0x00, 0x00, /* pause 0 */
        0x01, 0x00, 0x00, /* len 1 */
        0xC0,
    };
    check(cpc_cdt_open(&cdt, turbo_cdt, sizeof(turbo_cdt)), "turbo CDT opens");
    int tp = 0;
    while (tp < 4 && cpc_cdt_next_pulse(&cdt, &pt, &lvl) && pt == 1000) tp++;
    check(tp == 4, "turbo pilot = 4 x 1000 T");
    check(cpc_cdt_next_pulse(&cdt, &pt, &lvl) && pt == 400, "turbo sync1 = 400 T");
    check(cpc_cdt_next_pulse(&cdt, &pt, &lvl) && pt == 500, "turbo sync2 = 500 T");
    uint32_t tbits[6];
    for (int i = 0; i < 6; i++) cpc_cdt_next_pulse(&cdt, &tbits[i], &lvl);
    check(tbits[0] == 600 && tbits[1] == 600 && tbits[2] == 600 && tbits[3] == 600 &&
          tbits[4] == 300 && tbits[5] == 300, "turbo 3-bit payload 110 matches");
    check(!cpc_cdt_next_pulse(&cdt, &pt, &lvl) && !cdt.truncated, "turbo EOF clean");

    /* 4. Truncated block stops cleanly and sets truncated flag */
    const uint8_t trunc_cdt[] = {
        'Z','X','T','a','p','e','!',0x1A, 1, 20,
        0x10, 0, 0, 10, 0, 0x00, 0x01, /* claims 10 bytes, only 2 present */
    };
    check(cpc_cdt_open(&cdt, trunc_cdt, sizeof(trunc_cdt)), "truncated CDT opens");
    check(!cpc_cdt_next_pulse(&cdt, &pt, &lvl) && cdt.truncated && !cdt.playing,
          "truncated block stops playback and flags truncated");

    printf("cdt_test  %d checks, %d failed\n", s_checks, s_failed);
    return s_failed ? 1 : 0;
}
