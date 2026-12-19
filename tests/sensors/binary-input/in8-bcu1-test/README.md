# in8 host tests

Host tests (Catch2) of the in8-bcu1 application, the Jung 2118 "Universal Eingang 705402". The
application is built from sensors/binary-inputs/in8-bcu1/src without change, with the build
variables of the MCUXpresso project (BCU_TYPE=10, DIRECT_IO, __LPC11XX__; IAP_EMULATION and DEBUG
come from tests/common/host_test.cmake). app_main.cpp always selects IN8_24V_2TE, which does not
build with DIRECT_IO; src/direct_io_build.h is force-included into app_main.cpp only.

## Layout

| File | Content |
|---|---|
| src/in8_device.h/.cpp | `In8Config` (EEPROM image, parameter sets A to F) and `In8Device` (steps and observations) |
| src/catalog_switch.cpp | groups EP (debouncing), S (switching), Z (cyclic sending), set A |
| src/catalog_startup.cpp | groups W (bus voltage return, sets A to D, F) and R (telegram rate limit, sets A, F) |
| src/catalog_switch_lock.cpp | group SP (lock of switching inputs), set E |
| src/catalog_dim.cpp | groups DI (dimming) and DS (its lock), set B |
| src/catalog_blind.cpp | groups J (blind) and JS (its lock), set C |
| src/catalog_dim_encoder.cpp | groups DW (dim encoder) and DWS (its lock), set D |
| src/dim.cpp, src/dimenc.cpp | generated cases of 2014/15 (Dimmer locking, Dim Encoder, Dim Encoder Locking) |
| tests/*.tc, tests/*.device, Jung_2118.py | sources of the generated cases |

The scenarios are derived from the manual of the Jung 2118 REG. Each scenario carries its ID in its
name (`Scenario: S-01 ...`) and the source of the expectation as a comment: "D p. 110" is a page of
the technical documentation `en_2114reg_2118reg_2126reg_td.pdf`, "V 161506" a parameter ID of the
ETS product database `ets2.vd_`, "P0" to "P3" the parameter bytes of an input, and "assumption:"
marks a reading where the documentation is silent or ambiguous. `In8Config` starts from the default
image of the ETS product database and writes the parameter bytes of the scenarios; every object k
has the group address 3/(k div 8)/(k mod 8 + 1). `In8Device` builds on `ScenarioDevice` of tests/common: it sets inputs
(the edge is valid after the debounce time of 5 ms), receives group telegrams, lets the time pass in
steps of 1 ms and records the time of every sent telegram. Times are checked against the nominal
time 130 ms * 2^base * factor with a tolerance of 2 % (`withinCatalogTolerance()`).

## Build and run

As the CI, with the sblib checkout as software-arm-lib in the root of the apps repository:

```
cmake --preset x64
cmake --build --preset debug-x64
ctest --test-dir cmake-build/x64 -C Debug --output-on-failure
```

An sblib elsewhere: `cmake --preset x64 -DSB_PATH_TO_SBLIB_REPO=<sblib>`.

| Run | Content |
|---|---|
| `cmake-build/x64/Debug/in8-bcu1-test_x64` | all cases except the hidden deviations, must pass |
| `... "[katalog]~[in8-abweichung]"` | the catalogue scenarios that agree with the application, must pass |
| `... "[in8-abweichung]"` | deviations of the application from the catalogue, fail by design |
| `... "[sp]"` | one group (tags `[ep]`, `[s]`, `[z]`, `[w]`, `[r]`, `[sp]`, `[di]`, `[ds]`, `[j]`, `[js]`, `[dw]`, `[dws]`) |

CTest runs the two generated cases that agree with the catalogue one by one and the complete suite.

## Tags

`[in8]` every scenario, `[katalog]` every catalogue row, one tag per group (see above).
`[in8-abweichung]` marks a case where the application deviates from the catalogue; the expectation
stays as the catalogue gives it and the comment names the code location. These cases are hidden
(`[.]`) and run only when selected.
