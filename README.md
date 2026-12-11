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

- Clone with the library submodule `software-arm-lib`, or set `SB_PATH_TO_SBLIB_REPO` to a library clone (see
  [Path to the sblib repository](#path-to-the-sblib-repository)):  
  `git clone --recurse-submodules <url-of-this-repository>`
- The submodule pointer still is an older library state without `cmake/toolchains/arm-none-eabi.cmake`. There,
  `cmake --preset arm` stops with `Toolchain file not found: .../software-arm-lib/cmake/toolchains/arm-none-eabi.cmake`
  (if the folder is empty because the submodule was not fetched: `sblib project not found`; then run
  `git submodule update --init` first).
  The library must be a state that contains `cmake/toolchains/arm-none-eabi.cmake`; for this apps branch that is
  the library branch of the same name, `RP235x-compatibility`:  
  `git -C software-arm-lib fetch`  
  `git -C software-arm-lib checkout RP235x-compatibility`  
  The submodule pointer will be updated as soon as the library change is merged at Selfbus.
- Install the Arm GNU Toolchain (reference: 14.2.rel1) and set `ARM_TOOLCHAIN_PATH` to its directory.
- In the folder of an app, e.g. `sensors/misc/dustsensor-bcu1`, run `cmake --workflow --preset build-arm-all`.
- A library clone somewhere else works without the submodule, the toolchain file comes from the same clone:  
  `cmake --preset arm -DSB_PATH_TO_SBLIB_REPO=<lib>` (or the environment variable `SB_PATH_TO_SBLIB_REPO=<lib>`)  
  `cmake --build --preset release-arm`  
  A `CMakeUserPresets.json` with a preset that inherits `arm` and sets `SB_PATH_TO_SBLIB_REPO` does the same.

### Path to the sblib repository

`cmake/sblib_repo.cmake` selects the sblib repository for the apps and their host tests, in this order:

1. CMake variable `SB_PATH_TO_SBLIB_REPO` (`-DSB_PATH_TO_SBLIB_REPO=<path>`, preset, IDE); a relative path is relative
   to the folder of the app (or test project).
2. Environment variable `SB_PATH_TO_SBLIB_REPO`; it must be an absolute path, otherwise the configure stops.
3. The submodule `software-arm-lib`, with a CMake warning.

Build folders from before keep the former default `../../../software-arm-lib` in the cache. It still counts as
CMake variable, so the environment variable is not used; the configure warns about the submodule. Configure with
`--fresh` to drop it.

The configure log shows `sblib repository: <path> (cache|environment|submodule)`. For LPC1115 builds without a given
toolchain file the toolchain file comes from the same library, `<lib>/cmake/toolchains/arm-none-eabi.cmake`; a toolchain
file given with `-DCMAKE_TOOLCHAIN_FILE`, `--toolchain`, a preset or an IDE is kept, with a warning if it is not
from the selected library. RP2350 builds take the toolchain from `cmake/rp2350/pico_sdk_setup.cmake` of the library.

## Building with the MCUXpresso IDE

- Clone the library next to this repository, with the default folder name `software-arm-lib`:  
  `git clone <url-of-the-library> software-arm-lib` in the folder that contains this repository.
  The IDE projects do not use the submodule.
- Import the projects `sblib` (`software-arm-lib/sblib`) and `CMSIS_CORE_LPC11xx`
  (`software-arm-lib/vendor/CMSIS_CORE_LPC11xx`) from this clone into the workspace, then the apps.
- Each app links the start-up code `src/lpc11xx` through the path variable `SBLIB_LOC`, defined in its `.project`
  as `${PARENT-<n>-PROJECT_LOC}/software-arm-lib` (the clone next to the apps). The linker scripts and the post-build
  image check come from `lpc11xx/` next to the workspace project `sblib`.
- For a library clone somewhere else, put a link named `software-arm-lib` next to this repository (Windows:
  `mklink /J <parent folder>\software-arm-lib <library>`). A workspace path variable `SBLIB_LOC` does not override
  the one in the `.project`, and the IDE does not read the environment variable `SB_PATH_TO_SBLIB_REPO` of the
  CMake build.
- If the start-up code is missing, the link stops with an error about `Reset_Handler`.

**Two library states:** the IDE takes `libsblib.a` from the workspace project `sblib`, but the start-up code from
`SBLIB_LOC`. If `sblib` was imported from another checkout than the one next to the apps, the IDE builds both states
together without a message. Import `sblib` and `CMSIS_CORE_LPC11xx` from the library clone next to the apps
(see also `lpc11xx/README.md` of the library).
