/* ROM-free cassette test. The Z80 switches the PPI motor on, samples two
 * successive half waves through port B, then switches the motor off. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "cpc.h"

void z80_host_hook(void) {}

static uint8_t ram[65536], rom[CPC_ROM_SIZE] = {
    0x01, 0x00, 0xf6, 0x3e, 0x10, 0xed, 0x79,  /* LD BC,F600 / LD A,10 / OUT (C),A */
    0x05, 0xed, 0x78, 0x32, 0x00, 0x40,        /* DEC B / IN A,(C) / LD (4000),A */
    0x16, 0x20, 0x15, 0x20, 0xfd,              /* 32 iterations of DEC D / JR NZ */
    0xed, 0x78, 0x32, 0x01, 0x40,              /* second sample */
    0x04, 0xaf, 0xed, 0x79, 0x76,              /* INC B / XOR A / OUT (C),A / HALT */
};
static uint16_t frame[CPC_SCREEN_WIDTH * CPC_SCREEN_HEIGHT];

int main(void)
{
    const cpc_config_t cfg = {
        .model = CPC_MODEL_464, .ram = ram, .ram_size = sizeof(ram),
        .frame = frame, .os = rom, .basic = rom,
    };
    /* 350 T-states at 3.5 MHz per pulse, 100 microseconds. */
    const uint8_t tape[] = { 'Z','X','T','a','p','e','!',0x1a,1,20, 0x12,0x5e,1,100,0 };
    char path[] = "/tmp/cpc-tape-XXXXXX";
    int fd = mkstemp(path);
    if (fd < 0) return 1;
    bool ok = write(fd, tape, sizeof(tape)) == sizeof(tape);
    close(fd);
    ok = ok && cpc_init(&cfg) && cpc_tape_insert(path);
    unlink(path);
    if (!ok || cpc_tape_insert(path) || !cpc_tape_path() || strcmp(path, cpc_tape_path())) return 1;
    for (int pass = 0; pass < 3; pass++) {
        if (pass == 2) cpc_tape_eject();
        cpc_reset();
        ram[0x4000] = ram[0x4001] = 0;
        cpc_run_frame();
        if (cpc_tape_playing() || (ram[0x4000] & 0xfe) != (pass == 2 ? 0x5e : 0xde) ||
            (ram[0x4001] & 0xfe) != 0x5e) {
            fprintf(stderr, "pass %d: port B %02x %02x\n", pass, ram[0x4000], ram[0x4001]);
            return 1;
        }
    }
    puts("CPC cassette motor, input, reset and eject passed");
    return 0;
}
