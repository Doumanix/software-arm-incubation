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
