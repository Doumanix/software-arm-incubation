# Bosch BME68x Sensor API

Driver of the Bosch Sensortec BME680/BME688 gas sensor, used by `BME688Item` (forced mode, one heater step).

| | |
| --- | --- |
| Source | https://github.com/boschsensortec/BME68x_SensorAPI |
| Version | v4.4.8, commit `80ea120a8b8ac987d7d79eb68a9ed796736be845` (2023-05-17) |
| Files | `bme68x.c`, `bme68x.h`, `bme68x_defs.h`, `LICENSE`, unchanged (line endings LF as in the source) |
| License | BSD-3-Clause, Copyright (c) 2023 Bosch Sensortec GmbH, see `LICENSE` |

The files are kept as they are and don't follow the code style of the application. Settings only by macros in the
build: the application uses the defaults, floating point output (`BME68X_DO_NOT_USE_FPU` not set). Debug builds
compile `bme68x.c` with `-Os` as well (`../../MultiSensorAktor.cmake`, `../../.cproject`). With the flags of the
application the files compile without warnings; should a later version warn, disable the warning for these files in
`../../MultiSensorAktor.cmake` instead of changing the code.

Binary distributions of the firmware have to reproduce the copyright notice and the license conditions of `LICENSE`
(clause 2) in their documentation.
