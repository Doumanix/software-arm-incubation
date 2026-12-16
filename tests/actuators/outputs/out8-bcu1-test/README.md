# out8 host tests

Host tests of the out8-bcu1 application (Catch2). The application is compiled unchanged from
`actuators/outputs/out8-bcu1` and runs on the emulated LPC11xx of the sblib test project; the common part
is in `tests/common` (see its README).

## Build and run

```
cmake --preset x64
cmake --build --preset debug-x64
ctest --preset test-debug-x64
```

The configure presets are `x64` and `x86` (build directory `cmake-build/<preset>`), the build presets
`debug-x64`, `release-x64` and `debug-x86`. The sblib is the neighbour folder `software-arm-lib` next to
the apps repository; another checkout is set with `-DSB_PATH_TO_SBLIB_REPO=<path>` (or the environment
variable). CTest runs each case in its own process and all cases together in one process
(`out8_complete_suite`). The test program `out8-bcu1-test_x64` in `cmake-build/x64/Debug` takes the usual
Catch options, e.g. a case name or `--order rand`.

## What the cases check

Page numbers refer to the manual of the Jung 2138.10 REG (application "Schalten RM, VK, ZF 206001").

| Case | Checks |
|---|---|
| `OUT8 - Simple`, `Simple Inverted` | switching and feedback, normally closed outputs, inverted feedback |
| `OUT8 - Simple Delay`, `Simple Timed` | switch-on and switch-off delays, timed function |
| `OUT8 - Locking`, `OUT8 - Logic` | lock objects; logic objects with OR, AND, AND with feedback (p. 300) |
| `OUT8 - Logic behind the switch-on delay`, `... the timed function` | the logic works on the output of the time function (p. 296) |
| `OUT8 - Logic truth table` | OR, AND, AND with feedback behind a switch-on delay, both orders of the telegrams (pp. 296, 300) |
| `OUT8 - Switch-off during the switch-on delay` | an OFF telegram ends the switch-on delay of the timed function (p. 299) |
| `OUT8 - Switch-on delay runs once` | an expired switch-on delay does not start again (p. 298) |
| `OUT8 - Forced positioning after the timed function` | the switching object holds the state after the timed function (p. 300) |
| `OUT8 - A running delay ends with the case` | a delay still running at the end of a case does not fire in the next one (fixture, `stopApplication()`) |
| `OUT8 - Opener after bus voltage return` | "Kontakt schließen/öffnen" sets the contact of a normally closed output (p. 298) |

Each case starts from the power-on state (`Out8TestFixture`). The newer cases build their EEPROM image from
named parameters (`src/out8_scenario.*`) and check the relay contacts. The values of the parameters, the
device type 0x2060, version 1 and original manufacturer 0x000A are those of the ETS product database of Jung
for the 2138.10, application program "Schalten RM, VK, ZF 206001".

## Bus voltage failure (BUSFAIL)

The second test program `out8-bcu1-busfail-test_x64` builds the application with `BUSFAIL`, the bus voltage
monitor and the bus fail storage of `common/bus_voltage` on the emulated ADC and flash (sources in `busfail/`,
outside the `src` folder of the MCUXpresso project). A case sets the bus voltage; every wait of the application
samples it once and lasts 1 ms, so the monitor qualifies failure (20 ms) and return (1500 ms) itself. Probes
(linker option `--wrap`) count the reads and writes of the stored relay state, `bcu.begin()`,
`BusVoltage::enable()`, `bcu.stopImmediately()` and `Outputs::begin()`, and let the ADC interrupt come in at fixed
points of the start. The interrupt mask of the main loop (`busReturnLock()`, `common/bus_voltage/bus_return.h`) is
modelled: an ADC interrupt waits until the section ends. The host does not show the preemption or the energy reserve
of the device.

| Case | Checks |
|---|---|
| `Cold start reports no return` | setup() starts the application and the monitor once, UNKNOWN to OK is no return |
| `Failure and return restore the relays` | the stored relay state comes back after the return |
| `The ADC interrupt only reports the return` | the first pass of `loop()` or `loop_noapp()` starts the application once |
| `Failure before the return is taken up` | no start, no second storing or stop; the next return starts once |
| `A falling voltage defers the return` | a mean voltage below the return threshold leaves the return for later |
| `Failure during the start` | during recall, inside `bcu.begin()`, in the delayed start, before the relay release: no relay action, stored state kept, BCU stopped once by the main loop |
| `Failure at the relay release` | a failure while the relays are released waits, then saves the new state and stops |
| `Failure and return during the cold start` | setup() ends its start, the main loop starts once |
| `Short dips` | dips below 20 ms are no failure; a dip in the return time starts it again |
| `Damaged stored relay state` | a wrong check sum gives the default state, one start |
| `Late main loop` | a main loop long after the return starts once |

## Test data

The tables and EEPROM images in the `.cpp` files are the test data.
