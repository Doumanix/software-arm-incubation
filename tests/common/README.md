# Common base of the application host tests

The host tests of the applications (e.g. `tests/actuators/outputs/out8-bcu1-test`) run the unchanged
application with the emulated LPC11xx of the sblib-test project and Catch2. This directory holds the
part that is the same for all of them, so each test project keeps only what belongs to its application.

| File | Content |
|---|---|
| `host_test.h`, `host_test.cpp` | `HostTestFixture` (resets emulated hardware and system time), `resetGlobalBcu()` for BCU1 and BCU2/MASK0701, `startBusAfterSetup()` (bus timer after `setup()`, no group telegram rate limit), `loopBcuUntilTelegramQueued()`, declaration of `executeTestOnBcu()`, which older sblib versions define without declaring it in `protocol.h` |
| `host_test.cmake` | sblib path from `cmake/sblib_repo.cmake` (`SB_PATH_TO_SBLIB_REPO` as CMake or environment variable, otherwise the neighbour folder `../software-arm-lib` next to the apps repository with a warning; a relative path is relative to the test project), Catch, `sblib-test_<arch>`, architecture x64/x86, `TARGET`, `host_test_add_executable()` (compile and link options, `HOST_TEST_SOURCE_DIR` = source directory of the test project), `host_test_add_cases()` (one CTest test per case plus the complete suite, JUnit reports) |
| `host_test_presets.json` | Configure presets `x64`/`x86` with build directory `cmake-build/<preset>`, hidden build presets, test presets |
| `scenario_device.h`, `scenario_device.cpp` | `ScenarioDevice` for scenario tests (see below), `groupAddress()`; sources in `HOST_TEST_SCENARIO_SOURCES` |
| `eeprom_image.h`, `eeprom_image.cpp` | `loadEepromImage()`: EEPROM image from a text file (see below), `bcu1GroupAddressOfObject()`, `mask0701GroupAddressOfObject()`; sources in `HOST_TEST_SCENARIO_SOURCES` |
| `scenario-test/` | Host test of `ScenarioDevice` with a minimal BCU1 application (group write and group response with data bytes, DPT 9) and of the EEPROM image text format (`images/test-app.eep.txt`, `images/mask0701-tables.eep.txt`) |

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
    stopApplication(); // as on a bus voltage failure; setup() of the case starts the application again
    resetGlobalBcu(&bcu);
}

void _afterSetup(Telegram* tel, uint16_t telCount) { startBusAfterSetup(bcuUnderTest); }
void _loop(Out8TestState* refState) { loopBcuUntilTelegramQueued(&bcu); loop(); }
```

Build and run, e.g.: `cmake --preset x64`, `cmake --build --preset debug-x64`,
`ctest --preset test-debug-x64`.

## What stays in the test project

- Reset of the application state through its public functions, as the device does (e.g. `stopApplication()`
  before each case, then `setup()` with `initApplication()`).
- Test state, `_gatherState`, the step functions for outputs and inputs, the setup functions of the cases.
- Test cases, telegram tables, EEPROM data, list of the cases for CTest.
- Paths, sources, include directories and build variables of the application.

## Scenario tests

A scenario test describes the behaviour of the application in Catch `SCENARIO` steps: a group telegram
arrives, time passes, then the test checks the sent telegrams and the outputs. `ScenarioDevice` runs
the application with its global BCU (any `BcuDefault`: BCU1, BCU2, MASK0701):

| Kind | Function | Meaning |
|---|---|---|
| Step | `start(image, manufacturer, deviceType, version)` | EEPROM image into the user EEPROM and its flash sector, `bcu.begin()`, `setup()`, bus start; the power-up traffic is discarded |
| Step | `startKeepingSent(image, manufacturer, deviceType, version)` | as `start()`, the power-up traffic stays observable |
| Step | `receiveWrite(address, value)` | group write with a 6 bit value (DPT 1, 2, 3) |
| Step | `receiveWriteData(address, data)` | group write with 1 to 14 data bytes (DPT 5, 7, 9, ...) |
| Step | `receiveResponse(address, value)` | group response with a 6 bit value, e.g. the answer to a read request of the device; taken only by an object with the update flag |
| Step | `receiveResponseData(address, data)` | group response with 1 to 14 data bytes |
| Step | `receiveRead(address)` | group read request |
| Step | `advanceTime(ms)` | lets the simulated time pass |
| Observation | `sentValues(address, apci)`, `sentCount(address, apci)` | values and number of the telegrams sent on an address since `clearSent()` |
| Observation | `sentCount()`, `sentTelegrams()`, `clearSent()` | all sent telegrams (destination, APCI, value, data bytes) |

Time only passes in `advanceTime()`. After every step the application cycle runs until nothing more is
sent (at most 64 passes, then the case fails); every sent telegram is logged and acknowledged.
Add `${HOST_TEST_SCENARIO_SOURCES}` to `host_test_add_executable()`. Parameters, EEPROM layout,
outputs and inputs stay in a class of the test project that derives from `ScenarioDevice`:

```cpp
class DimmerDevice : public ScenarioDevice
{
public:
    explicit DimmerDevice(const std::vector<uint8_t>& image) : ScenarioDevice(&bcu)
    {
        start(image, MANUFACTURER, DEVICETYPE, APPVERSION); // after the fixture member is constructed
    }
    bool on(unsigned output) const; // reads the output pin

private:
    DimmerTestFixture fixture; // resets application and global BCU, see above
};

SCENARIO("Switching on reports the new state", "[catalogue]")
{
    DimmerDevice device(DimmerConfig().eepromImage());
    WHEN("1/0/1 receives ON")
    {
        device.receiveWrite(groupAddress(1, 0, 1), 1);
        THEN("output 1 is on and reports it once on 1/0/21")
        {
            CHECK(device.on(1));
            CHECK(device.sentValues(groupAddress(1, 0, 21), APCI_GROUP_VALUE_WRITE_PDU) == std::vector<unsigned>{1});
        }
    }
}
```

`scenario-test/` is a complete example with a minimal application.

## EEPROM images from a device

An EEPROM image read from a device after an ETS download is kept as a text file in the test project,
e.g. `images/setB.eep.txt`, not as a binary file. Lines starting with `#` are comments; they name the
source of the image (run, device, ETS project, date) and the SHA-256 of the read bytes. Every other
line holds 16 bytes in hex after their address; only the last one may hold fewer, if the image ends
before a multiple of 16 (MASK0701 images up to 0x4905):

```
# Read from 1.1.103 after the ETS download, 2026-11-20
# SHA-256 of the bytes: bef17dfd...
0100: ff 32 9f 00 04 20 60 01 fe 11 40 00 00 ff e0 63
0110: a7 39 9a 00 00 00 11 11 67 10 01 10 02 10 03 10
```

`loadEepromImage(HOST_TEST_SOURCE_DIR "/images/setB.eep.txt")` returns the start address and the
bytes for `ScenarioDevice::start()`. The first data line gives the start address; a gap between two
lines, a byte that is not two hex digits, a line with more than 16 bytes or a short line that is not
the last one fails the test case with the file name and line. `bcu1GroupAddressOfObject(image, object)`
returns the group address a BCU1 sends an object on, from the address and association tables of the
image, so a scenario uses the group addresses of the ETS project instead of fixed ones.
`mask0701GroupAddressOfObject(image, object)` does the same for a MASK0701 (BIM112) image from 0x3f00,
with the tables where the pointers 0x3f78 and 0x3f7a of the image point to.
