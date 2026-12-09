# software-arm-incubation

This repository contains Selfbus software projects for the ARM microcontrollers (e.g. NXP LPC1115).

## Contributing

- Contributions are welcome!
- Please submit a pull request or open an issue for any bugs or feature requests.
- Please try to follow the existing code style and conventions when contributing.
- An MCUxpresso code style formatter can be found [here](mcuxpresso-code-style-formatter.xml).
  It can be imported into the MCUxpresso IDE via:  
  `Window -> Preferences -> C/C++ -> Code Style -> Formatter -> Import...`.

## Building with CMake

- Clone with the library submodule `software-arm-lib`; the CMake presets use its toolchain files
  (`${sourceDir}/../../../software-arm-lib/cmake/toolchains/...`, `../../software-arm-lib` for apps two levels deep, e.g. `misc/ft12`):  
  `git clone --recurse-submodules <url-of-this-repository>`
- The submodule pointer still is an older library state without `cmake/toolchains/arm-none-eabi.cmake`. There,
  `cmake --preset arm` stops with
  `Could not find toolchain file: .../software-arm-lib/cmake/toolchains/arm-none-eabi.cmake`
  (also if the folder is empty because the submodule was not fetched; then run `git submodule update --init` first).
  The library must be a state that contains `cmake/toolchains/arm-none-eabi.cmake`; for this apps branch that is
  the library branch of the same name, `RP235x-compatibility`:  
  `git -C software-arm-lib fetch`  
  `git -C software-arm-lib checkout RP235x-compatibility`  
  The submodule pointer will be updated as soon as the library change is merged at Selfbus.
- Install the Arm GNU Toolchain (reference: 14.2.rel1) and set `ARM_TOOLCHAIN_PATH` to its directory.
- In the folder of an app, e.g. `sensors/misc/dustsensor-bcu1`, run `cmake --workflow --preset build-arm-all`.
- A library clone somewhere else works without the submodule:  
  `cmake --preset arm --toolchain <lib>/cmake/toolchains/arm-none-eabi.cmake -DSB_PATH_TO_SBLIB_REPO=<lib>`  
  `cmake --build --preset release-arm`  
  A `CMakeUserPresets.json` with a preset that inherits `arm` and sets `toolchainFile` and `SB_PATH_TO_SBLIB_REPO`
  does the same.

### Path to the sblib repository

`cmake/sblib_repo.cmake` selects the sblib repository for the apps and their host tests, in this order:

1. CMake variable `SB_PATH_TO_SBLIB_REPO` (`-DSB_PATH_TO_SBLIB_REPO=<path>`, preset, IDE); a relative path is relative
   to the folder of the app (or test project).
2. Environment variable `SB_PATH_TO_SBLIB_REPO`; it must be an absolute path, otherwise the configure stops.
3. The submodule `software-arm-lib`, with a CMake warning.

The configure log shows `sblib repository: <path> (cache|environment|submodule)`. For LPC1115 builds without a given
toolchain file the toolchain file comes from the same library, `<lib>/cmake/toolchains/arm-none-eabi.cmake`; a toolchain
file given with `-DCMAKE_TOOLCHAIN_FILE`, `--toolchain`, a preset or an IDE is kept. RP2350 builds take the toolchain
from `cmake/rp2350/pico_sdk_setup.cmake` of the library.
