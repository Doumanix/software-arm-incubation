# Common base of the application host tests

The host tests of the applications (e.g. `tests/actuators/outputs/out8-bcu1-test`) run the unchanged
application with the emulated LPC11xx of the sblib-test project and Catch2. This directory holds the
part that is the same for all of them, so each test project keeps only what belongs to its application.

| File | Content |
|---|---|
| `host_test.h`, `host_test.cpp` | `HostTestFixture` (resets emulated hardware and system time), `resetGlobalBcu()` for BCU1 and BCU2/MASK0701, `startBusAfterSetup()` (bus timer after `setup()`, no group telegram rate limit), `loopBcuUntilTelegramQueued()`, declaration of `executeTestOnBcu()` |
| `host_test.cmake` | sblib path (`SB_PATH_TO_SBLIB_REPO`, default the submodule `software-arm-lib` of the apps repository, a relative path is relative to the test project), Catch, `sblib-test_<arch>`, architecture x64/x86, `TARGET`, `host_test_add_executable()` (compile and link options), `host_test_add_cases()` (one CTest test per case plus the complete suite, JUnit reports) |
| `host_test_presets.json` | Configure presets `x64`/`x86` with build directory `cmake-build-<preset>`, hidden build presets, test presets |

## Use in a test project

`CMakeLists.txt`:

```cmake
project(out8-bcu1-test LANGUAGES CXX)
include(${CMAKE_CURRENT_SOURCE_DIR}/../../../common/host_test.cmake)
host_test_add_executable(${TARGET} <test sources> <application sources>)
target_include_directories(${TARGET} PRIVATE <application include directories>)
target_compile_definitions(${TARGET} PRIVATE <build variables of the application>)
host_test_add_cases(${TARGET} out8 "OUT8 - Simple" ...)
```

`CMakePresets.json` includes `host_test_presets.json` and adds the build presets `debug-x64`,
`release-x64`, `debug-x86`, each inheriting `host-test-<config>-<arch>` with its own target.

Fixture and step functions:

```cpp
struct Out8TestFixture : HostTestFixture { Out8TestFixture(); };

Out8TestFixture::Out8TestFixture()
{
    // reset the state of the application here, then
    resetGlobalBcu(&bcu);
}

void _afterSetup(Telegram* tel, uint16_t telCount) { startBusAfterSetup(bcuUnderTest); }
void _loop(Out8TestState* refState) { loopBcuUntilTelegramQueued(&bcu); loop(); }
```

Build and run, e.g.: `cmake --preset x64`, `cmake --build --preset debug-x64`,
`ctest --preset test-debug-x64`.

## What stays in the test project

- Reset of the application state (usually by compiling the application file in `app_fixture.cpp`).
- Test state, `_gatherState`, the step functions for outputs and inputs, the setup functions of the cases.
- Test cases, telegram tables, EEPROM data, list of the cases for CTest.
- Paths, sources, include directories and build variables of the application.
