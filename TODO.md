# esp32cpc roadmap

Proposed work in priority order. See [Development](README.md#development) for the current project.

1. **Run the Plus workflow on the Tab5.** Boot the system cartridge, drive
   Burnin’ Rubber with a physical keyboard, and capture a raster split and
   sprite checkpoint against the host. Check the speaker, then use a scratch
   6128 disk to verify SAVE, eject, remount and LOAD.

2. **Compare CRTC behavior with a small diagnostic.** Done (2026-12-20, host):
   added `components/cpc/host/crtc_diag_test.c` (6/6 checks) verifying
   `video.c`'s current Type 0 (HD6845S) readback (`R12..R17` readable with
   masks, `R0..R11` read 0, port 2 `&BExx` = `0xFF`). Key variant differences
   for future selectable CRTC support: Type 1 (UM6845R) exposes VBlank status
   on `&BExx` bit 5 and only `R14..R17` readable; Type 2 (MC6845) has no
   `&BExx` status and only `R14..R17` readable.

3. **Sketch a CDT pulse player for the 464.** Done (2026-12-20, host): added
   `components/cpc/cdt.c` + `include/cpc_cdt.h` supporting blocks `0x10`
   (standard), `0x11` (turbo), `0x12` (pure tone), `0x13` (pulse sequence),
   `0x14` (pure data), `0x20` (pause), metadata skipping, and graceful
   truncated-block handling (`host/cdt_test.c` 17/17 checks); wired into
   `cpc.c` PPI Port B bit 7 (cassette input) / Port C bit 4 (motor control)
   with 4.0 MHz → 3.5 MHz TZX clock scaling (`cpc_tape_insert()` /
   `cpc_tape_eject()` / `cpc_tape_playing()`) and added the `Tape` slot
   (`.cdt`/`.tzx`) in `sdlcpc/src/main.c`.
