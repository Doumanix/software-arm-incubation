# in4 host tests

Host tests (Catch2) of the in4-bcu2 application, the ABB TSU/4.2 with 4 inputs. The application is
built from sensors/binary-inputs/in4-bcu2/src without change, with `__LPC11XX__` (IAP_EMULATION and
DEBUG come from tests/common/host_test.cmake). There is no IDE project for this test.

## Layout

| File | Content |
|---|---|
| src/in4_device.h/.cpp | `In4Device`: BCU2 user EEPROM image built for the test, steps and observations |
| src/channel_type.cpp | the channel type of each input decides whether it sends |

`In4Device` builds on `ScenarioDevice` of tests/common. Its image holds the tables as the sblib BCU2
reads them, with a 1 bit object and the group address 1/0/(k + 1) for every object number k the
application uses (primary, secondary and lock object of each input). Every input is parameterised
as a switch (rising edge ON, falling edge OFF on the primary object); a scenario only chooses the
channel type of each input, 4 bits per input from `EE_INPUT1_TYPE` (params.h), input 1 and 3 in the
low half of their byte, input 2 and 4 in the high half.

The application keeps the default programming pin of the library (`PIN_PROG` = PIO2_0), which is
also the pin of input 4. The test sets `bcu.progPin` to 0, so that the library does not drive the
pin and input 4 can be tested.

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
| `cmake-build/x64/Debug/in4-bcu2-test_x64` | all cases, must pass |

## Tags

`[in4]` every scenario, `[channel-type]` the channel type scenarios.
