# Unit tests of the MultiSensorAktor

Host build (x64, Linux or Windows with MinGW) against the sblib repository: its `test/sblib` emulates the registers
of the LPC11xx as plain memory (`cpu-emu`), its `Catch` is the test framework. Nothing of the application's
`setup()`/`loop()` runs; the tests use single classes of `../src`.

```sh
cmake --workflow --preset test-x64                                  # configure, build and run (Debug)
./cmake-build/x64/Debug/MultiSensorAktor-test_x64 "[PWMPin]"        # by tag
./cmake-build/x64/Debug/MultiSensorAktor-test_x64 --order rand --rng-seed 1
```

Presets as in `tests/actuators/outputs/out8-bcu1-test`: configure `x64`, build `debug-x64`/`release-x64`, test
`test-debug-x64`/`test-release-x64`; `x64-spi` (workflow `test-x64-spi`) compiles the sources for the user EEPROM in
an SPI EEPROM (`MSA_USER_EEPROM=M95512R`, as the application). `SB_PATH_TO_SBLIB_REPO` defaults to the submodule
`software-arm-lib` of this repository (`../../../software-arm-lib`, as for the application); set it for an sblib
repository somewhere else.

| File | Tests |
| --- | --- |
| `src/test_arm_pin_item.cpp` | `[ARMPinItem]` SSP1 pins reserved only with the user EEPROM in an SPI chip |
| `src/test_bme688_item.cpp` | `[BME688Item]` state machine with a register level stand-in of the sensor, conversion into the DPTs, sensor missing, wrong chip id, overflow of `millis()` |
| `src/test_com_object_layout.cpp` | `[MsaComObjectLayout]` types and value addresses of the com objects kept in RAM (unknown objects, growing, replacing, flags table) |
| `src/test_config_memory.cpp` | `[ConfigMemory]` layout of `inc/ConfigMemory.h` in SPI EEPROM, FRAM and flash |
| `src/test_output_pin.cpp` | `[OutputPin]` level of a switching output (invert) |
| `src/test_pwm_pin.cpp` | `[PWMPin]` value selection of a PWM channel (object value, lock, fixed values) |
| `src/test_pwm_controller.cpp` | `[PwmController]` hardware channels of the pins, timer registers, software schedule and its interrupt, all 16 IOs and all 36 pins at once; `[PWMPin]` invert as ETS writes it |

In the emulation a timer does not count and writing its interrupt register does not clear flags; the tests set the
counter and the flags themselves and call the interrupt handler directly.
