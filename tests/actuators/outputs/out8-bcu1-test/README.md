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
| `Failure in the pause between two outputs` | a failure in the wait after output 1: output 2 is not switched, no coil stays energised, the return restores both |
| `Failure before an output is switched` | the same with the failure just before the section that switches output 2 |

The third test program `out8-bcu1-busfail-bi-test_x64` builds the same sources with `BI_STABLE` as well and runs only
the two cases of `busfail/failure_while_switching.cpp`: they watch the relay driver pins, a bistable relay closes with
a pulse on its ON pin and opens with one on its OFF pin. The other cases read the contacts of monostable relays.

## Test data

The tables and EEPROM images in the `.cpp` files are the test data.

## Scenario catalogue tests

70 further tests implement the host scenarios derived from the manual of the out8 (Jung 2138.10 REG, documentation
`de_2138.10reg_td.pdf` as measure, not the code). They are `SCENARIO` tests tagged `[out8][katalog]` plus the group
`[G]`, `[R]`, `[T]`, `[V]`, `[S]`, `[Z]`, `[A]` or `[K]`; the scenario ID (e.g. `G-01`) starts the name and a comment
names the documentation page ("D p. 296" is page 296 of `de_2138.10reg_td.pdf`; "assumption:" marks a reading where the
documentation is silent or ambiguous).

| File | Groups | Parameter set |
|---|---|---|
| `src/catalog_basic.cpp` | G, R | A |
| `src/catalog_timing.cpp` | T | B |
| `src/catalog_logic.cpp` | V, S | C, C2, C4 |
| `src/catalog_forced.cpp` | Z, K | C2, C3, C5, C6 |
| `src/catalog_startup.cpp` | A | C, D, D2 |

`Out8Device` and `Out8Config` (`src/out8_device.*`) are the helper: `Out8Config` builds the EEPROM image from the default
image of the ETS product database (`ets2.vd_`, SHA-256 `C6EE38BC...0C20BD`), the parameter locations used by the
scenarios and their group addresses; `Out8Device` runs the application on the emulated BCU with readable steps
(`receiveSwitching`, `receiveAdditional`, `receiveOn`, `receiveRead`, `advanceTime`, `restartAfterPowerLoss`,
`restartAfterPowerLossKeepingSent`) and observations (`on`, `contactClosed`, `onMask`, `sentFeedback`, `sentResponses`,
`sentCount`). The test framework of the sblib is not changed.

Run only the catalogue: `out8-bcu1-test_x64 "[katalog]~[out8-abweichung]"`. A tag filter such as `"[katalog]"` alone
also selects the hidden tests and therefore includes the deviations (the run then fails). The standard run (CTest
`out8_complete_suite`) leaves out the hidden tests. One scenario is a hidden deviation of the product: A-03.

Rules:

- The expectation is the documentation (the expected result of the scenario), never the behaviour of the code. A
  scenario that fails against the code keeps its expectation and gets the hidden tags `[.][out8-abweichung]`. It does not run in the standard
  run, so CTest stays green, and it is no expected failure. Run these deviations with `"[out8-abweichung]"`. A hidden
  test that passes loses the hidden tags.
- T-05 expects 130 ms * 2^3 * 3 = 3.12 s.
- The logic combines the output of the time function (function diagram, D p. 296), which keeps the old value while an
  on or off delay runs. The timed function works on the switching object only: an ON starts it and an OFF ends it
  whatever the logic does. No scenario sends a second ON while the time runs. With "OFF switches off" an OFF during the
  on delay of a timed function keeps the output off (T-12); no scenario covers "ignore OFF".
- Not implemented: R-04, V-07 and A-07 to A-09 (test bench only). The host build has no hand actuation, so it has no
  scenario.
- The bus power loss (A-01 to A-04) is reproduced as a restart of the application with the kept relay state:
  `restartAfterPowerLoss()` calls `stopApplication()` as on a bus voltage failure, starts the bus again and calls
  `initApplication()` with the kept state. Builds without `BUSFAIL` do not keep the relay state, see A-03.
- A lock outlives the case (see the fixture), so `Out8Device` releases every lock object at the end of a scenario.
- S-04: the lock object is released (1) before the scenario. A lock object at its power-up value 0 is a lock when "locked"
  is 0; the scenario does not state this start state.
- A-02: output 2 is switched off first, because set D closes it at power-up already.
- A-05, A-06, A-10, A-11 and A-12 reproduce the return like A-01 to A-04 and are subject to the same reservation (host build
  without BUSFAIL, no kept relay state). A-05 observes the telegrams sent while the application starts again; A-11 holds
  for the lock object value 0 after the return only as far as the host shows it, the read requests of the application
  get no answer.
- A-06 and A-12: `initApplication()` applies "open" and "close" after the return to the contact, for openers it swaps
  them before the opener mode is applied.

## ETS images

`images/setB.eep.txt`, `setC3`, `setC5` and `setC6` are the EEPROM range 0x100..0x1FF read from the test board after
the ETS download of the set (text format of `tests/common/README.md`; the header names the source and the
SHA-256 of the read bytes). They use the group addresses of the ETS project: switching n = 2/0/n, feedback n =
2/0/(20+n), the additional objects as the ETS assigned them.

`src/out8_config_ets_image.cpp` compares `Out8Config::setB()`, `setC3()`, `setC5()` and `setC6()` with these images,
only in the bits a parameter sets (masks of the expected bytes of the ETS download). Tags `[out8][ets-abbild]`, in the
standard run. For 0x1F6 and 0x1F7 (reaction after bus voltage return, 2 bits per output) the default image of the
product database holds 0x00 (last value), the ETS writes 0x55 (open); `Out8Config` therefore starts with 0x55. An opener
output thus starts on after download, G-03, G-05 and Z-06 switch it off first, Z-08 expects it on.

`src/catalog_ets_image.cpp` runs catalogue scenarios once more on these images: T-01 and T-11 (set B), Z-07 (C3), K-04
(C5) and K-08 (C6), with the steps and expectations of the scenario of the same number. `Out8Device(EepromImage)` loads
the image and takes the group addresses of the switching, additional and feedback objects from its address and
association tables (`bcu1GroupAddressOfObject()`), not from the fixed addresses of `Out8Config`. Tags
`[out8][katalog][<group>][ets-abbild]`.
