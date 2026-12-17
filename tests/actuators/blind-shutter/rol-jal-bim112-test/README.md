# rol-jal-bim112 host tests

Host tests of the rol-jal-bim112 with bus voltage monitoring (Catch2), variant `4ch_bf_ha` (`CHANNEL_COUNT=4`,
`BUSFAIL`, `HAND_ACTUATION`). The application is compiled unchanged from `actuators/blind-shutter/rol-jal-bim112`
and runs on the emulated LPC11xx of the sblib test project; the common part is in `tests/common` (see its README).
The MCUXpresso test project in `tests/actuators/blind-shutter/rol-jal-bim112` is older and independent of this one.

## Build and run

```
cmake --preset x64
cmake --build --preset debug-x64
ctest --preset test-debug-x64
```

The presets and the path to the sblib are the same as for the out8 host tests. The probes wrap functions with the
linker option `--wrap`, which needs GNU ld (MinGW or Linux).

## Device

`src/roljal_device.*`: the user EEPROM of the MASK0701 is in the emulated flash (`UserEepromFlash`), loaded with an
image of four shutters (10 s per move) and the object "move up/down" of channel n on 1/0/n. The case sets the bus
voltage, the ADC interrupt of the real monitor (`common/bus_voltage`) qualifies it in every wait of the application;
the bus fail storage runs on the emulated flash. Probes count recall, storing, `bcu.begin()`, `initApplication()`,
stops of the BCU and starts of the monitor, and let a case come in at points of the start of the application. The
host shows neither real preemption nor the energy reserve of the device.

## What the cases check

| Case | Checks |
|---|---|
| `Cold start reports no return` | setup() starts once, the monitor starts once, no relay |
| `Failure and return restore the positions`, `Damaged stored positions` | positions stored at the failure and restored after the return; defaults on a bad check sum |
| `Motor order after the return`, `Short dips` | operation after the return; dips below 20 ms and during the return time |
| `The ADC interrupt only reports the return` | recall, `bcu.begin()`, init run in the first pass of `loop()` or `loop_noapp()`, once |
| `Failure before the return is taken up`, `A falling voltage defers the return`, `Late main loop` | when the main loop takes up a return |
| `Failure during the start`, `Failure at the release` | a new failure at recall, inside and after `bcu.begin()`, inside init, before and at the release |
| `No motor order before the release` | a telegram during the start switches a relay only after the release, never after a failure |
| `Failure and return during the cold start`, `Both loops sleep during a failure` | cold start as a start; loops idle while stopped |
| `Relays off while stopped` | `loop_noapp()` keeps the PWM pin high while the BCU is stopped |
