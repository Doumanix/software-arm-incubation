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

- Clone the library repository `software-arm-lib` next to this repository (both in the same folder), or set
  `SB_PATH_TO_SBLIB_REPO` to a library clone somewhere else (see
  [Path to the sblib repository](#path-to-the-sblib-repository)). There is no submodule.  
  `git clone <url-of-this-repository> software-arm-incubation`  
  `git clone -b RP235x-compatibility <url-of-the-library> software-arm-lib`
- The library must be a state that contains `cmake/toolchains/arm-none-eabi.cmake`; for this apps branch that is
  the library branch of the same name, `RP235x-compatibility`. With an older state `cmake --preset arm` stops with
  `Toolchain file not found: .../software-arm-lib/cmake/toolchains/arm-none-eabi.cmake`.
- Install the Arm GNU Toolchain (reference: 14.2.rel1) and set `ARM_TOOLCHAIN_PATH` to its directory.
- In the folder of an app, e.g. `sensors/misc/dustsensor-bcu1`, run `cmake --workflow --preset build-arm-all`.
- A library clone somewhere else works the same way, the toolchain file comes from the same clone:  
  `cmake --preset arm -DSB_PATH_TO_SBLIB_REPO=<lib>` (or the environment variable `SB_PATH_TO_SBLIB_REPO=<lib>`)  
  `cmake --build --preset release-arm`  
  A `CMakeUserPresets.json` with a preset that inherits `arm` and sets `SB_PATH_TO_SBLIB_REPO` does the same.

### Path to the sblib repository

`cmake/sblib_repo.cmake` selects the sblib repository for the apps and their host tests, in this order:

1. CMake variable `SB_PATH_TO_SBLIB_REPO` (`-DSB_PATH_TO_SBLIB_REPO=<path>`, preset, IDE); a relative path is relative
   to the folder of the app (or test project).
2. Environment variable `SB_PATH_TO_SBLIB_REPO`; it must be an absolute path, otherwise the configure stops.
3. The neighbour folder `software-arm-lib` next to this repository (`<apps>/../software-arm-lib`), with a CMake
   warning.

Build folders from before keep the former default `../../../software-arm-lib` (the removed submodule folder inside
this repository) in the cache. It still counts as CMake variable, so neither the environment variable nor the
neighbour folder is used: if that folder has no sblib, the configure stops, otherwise it warns. Configure with
`--fresh` to drop it. A clone left in the former submodule folder is ignored by Git; after the update remove it or
move it next to this repository.

The configure log shows `sblib repository: <path> (cache|environment|neighbour)`. For LPC1115 builds without a given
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
  image check come from the same folder (`${workspace_loc:/${ProjName}/src/lpc11xx}`).
- For a library clone somewhere else, put a link named `software-arm-lib` next to this repository (Windows:
  `mklink /J <parent folder>\software-arm-lib <library>`). A workspace path variable `SBLIB_LOC` does not override
  the one in the `.project`, and the IDE does not read the environment variable `SB_PATH_TO_SBLIB_REPO` of the
  CMake build.
- If the library clone is missing, the link stops: `cannot open linker script file`.

**Two library states:** only `libsblib.a` and the include files come from the workspace project `sblib`; start-up
code, linker scripts and image check come from `SBLIB_LOC`. If `sblib` was imported from another checkout than the one
next to the apps, the IDE builds both states together without a message. Import `sblib` and `CMSIS_CORE_LPC11xx` from
the library clone next to the apps (see also `lpc11xx/README.md` of the library).
