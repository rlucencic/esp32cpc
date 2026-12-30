/*
 * crtc_diag_test.c: diagnostic test of CPC CRTC register readback, masks,
 * and VSYNC/display state in components/cpc/video.c (currently CRTC Type 0:
 * HD6845S — R12..R17 readable on port 3, R0..R11 read 0, port 2 returns 0xFF).
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "cpc_internal.h"

cpc_t cpc;
asic_t asic;
uint8_t *z80_rd[4];
uint8_t *z80_wr[4];
void asic_dma(void) {}
void asic_raster_int(void) {}
void cpc_update_int(void) {}

static int s_checks, s_failed;
static void check(bool ok, const char *name)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        fprintf(stderr, "FAIL: %s\n", name);
    }
}

static void crtc_set(uint8_t r, uint8_t v)
{
    crtc_select(r);
    crtc_write(v);
}

static uint8_t crtc_get(uint8_t r, int port)
{
    crtc_select(r);
    return crtc_read(port);
}

int main(void)
{
    memset(&cpc, 0, sizeof(cpc));
    video_reset();

    /* Type 0 (HD6845S) register readback: R0..R11 write-only (read 0 on port 3),
     * R12..R15 readable with masks (R12/R14 6-bit 0x3F, R13/R15 8-bit 0xFF),
     * port 2 (status on Type 1 UM6845R) returns 0xFF. */
    crtc_set(0, 63);
    crtc_set(1, 40);
    crtc_set(2, 46);
    crtc_set(3, 0x8E);
    crtc_set(12, 0xFF);
    crtc_set(13, 0xAB);
    crtc_set(14, 0xFF);
    crtc_set(15, 0x55);

    check(crtc_get(0, 3) == 0 && crtc_get(1, 3) == 0, "Type 0: R0/R1 write-only read 0 on port 3");
    check(crtc_get(12, 3) == 0x3F, "Type 0: R12 readable and masked to 0x3F");
    check(crtc_get(13, 3) == 0xAB, "Type 0: R13 readable 0xAB");
    check(crtc_get(14, 3) == 0x3F, "Type 0: R14 readable and masked to 0x3F");
    check(crtc_get(15, 3) == 0x55, "Type 0: R15 readable 0x55");
    check(crtc_get(12, 2) == 0xFF, "Type 0: port 2 (&BExx) has no status register (0xFF)");

    /* Type 1 (UM6845R): only R14..R17 readable, port 2 exposes VBlank status bit 5 */
    cpc.cfg.crtc_type = 1;
    check(crtc_get(12, 3) == 0 && crtc_get(13, 3) == 0, "Type 1: R12/R13 write-only read 0 on port 3");
    check(crtc_get(14, 3) == 0x3F && crtc_get(15, 3) == 0x55, "Type 1: R14/R15 readable on port 3");
    check((crtc_get(14, 2) & ~0x20) == 0, "Type 1: port 2 (&BExx) returns status register");

    /* Type 2 (MC6845): only R14..R17 readable, port 2 returns 0xFF */
    cpc.cfg.crtc_type = 2;
    check(crtc_get(12, 3) == 0 && crtc_get(13, 3) == 0, "Type 2: R12/R13 write-only read 0 on port 3");
    check(crtc_get(14, 3) == 0x3F && crtc_get(15, 3) == 0x55, "Type 2: R14/R15 readable on port 3");
    check(crtc_get(14, 2) == 0xFF, "Type 2: port 2 (&BExx) returns 0xFF");

    printf("crtc_diag_test  %d checks, %d failed\n", s_checks, s_failed);
    return s_failed ? 1 : 0;
}
