in4-bcu2
========

This application is still built against the current library and maintained. It becomes legacy as soon as
[in16-bim112](../in16-bim112/README) covers its board. in16-bim112 offers the same basic functions for
4, 8 or 16 inputs: switching (edges, toggle, state, cyclic), short/long press, dimming, blinds, send value,
lock object, start-up delay and bus power return, plus scenes, counters, logic and LED.

### Known gaps of in16-bim112 compared to this application

- The in4-bcu2 board reads its inputs on P2.0 - P2.3 (`inputPins[]` in `src/config.h`); in16-bim112 does not
  support this board.
- The RP2350 build (Pico 2, preset `rp2350-pico2`) exists only for in4-bcu2; in16-bim112 builds only for the LPC1115.
- in16-bim112 emulates the MDT binary inputs (BE-xxxxx.01). Devices configured with the ABB TSU/4.2 product
  database must be configured again with the MDT product database.

Note: in4-bcu2 currently only implements "switch"; dimming, blinds and the dim value encoder are still `\todo`
(`channelType` switch in `src/app_in4.cpp`).

The emulated device is a ABB TSU/4.2 with 4 digital inputs.

Please use the ABB TSU/4.2 VD for ETS configuration from this site:
http://www.knx-gebaeudesysteme.de/sto_g/_All/ETS/TSU42.VD1

Used IO Ports
-------------

P2.0 - P2.3  Input pins

P0.0         Reset
P0.10        LPC-Link clock
P1.3         LPC-Link data I/O
P1.5         EIB programming mode led and button
P1.8         EIB input
P1.10        EIB output

Build
-----

CMake presets (in addition to the MCUXpresso project):

- `arm`: LPC1115, Debug and Release (workflow `build-arm-all`)
- `rp2350-pico2`: RP2350 on the Pico 2 test board, sblib RP2350 port with Pico SDK 2.2.0
  from `PICO_SDK_PATH` (workflow `build-rp2350-pico2-all`)

```
cmake --workflow --preset build-arm-all
```

LPC1115 target `in4-bcu2_all`, output `in4-bcu2_v<version>.axf`, `.hex`, `.bin`, `.map` in
`cmake-build/<preset>/<config>/`, created by `sb_lpc11xx_add_app_variant()` in
`software-arm-lib/lpc11xx/lpc11xx_firmware.cmake`.

Pico 2 test board (RP2350): input channel 1..4 on GPIO2, GPIO3, GPIO6, GPIO7 (pull-up, contact
to GND), LED on GPIO25 (on-board LED). KNX and programming button as defined by the sblib board
(`gpio_rp2350_pico2_testboard.h`). No serial debug output on the RP2350 yet.
