# MakersLLN — PicoSonic

### Non-blocking Ultrasonic Distance Measurement for Arduino

![Arduino AVR](https://img.shields.io/badge/Arduino-AVR-00979D?logo=arduino&logoColor=white)
![C++11](https://img.shields.io/badge/C++-11-00599C?logo=cplusplus&logoColor=white)
![CMake](https://img.shields.io/badge/Build-CMake-064F8C?logo=cmake&logoColor=white)
[![License MIT](https://img.shields.io/badge/License-MIT-blue)](LICENSE)

**Contents**

[Introduction](#-introduction) · [Quick start](#-quick-start) ·
[Public API](#-public-api) · [Development](#-development) ·
[Continuous integration](#-continuous-integration) · [License and author](#-license-and-author)

## 📘 Introduction

PicoSonic is a MakersLLN project for exploring ultrasonic distance measurement
with a classic Arduino Nano (ATmega328P) and an HC-SR04 sensor. The goal is
to keep the sketch responsive while the sensor waits for an echo.

**Version 0.1.0 is under development.** The public header, native tests and
Arduino build are in place. The constructor and methods are declared only.
You can compile the integration sketch now. Measuring distance and validating
the sensor on hardware are still ahead.

## 🚀 Quick start

To check that Arduino can find PicoSonic, install Arduino CLI and run these
commands from the repository root. No board or sensor is required.

```sh
arduino-cli core update-index
arduino-cli core install arduino:avr@1.8.8
arduino-cli compile --fqbn arduino:avr:nano:cpu=atmega328 --library . examples/BuildSmokeTest
```

[BuildSmokeTest](examples/BuildSmokeTest/BuildSmokeTest.ino) includes
`<PicoSonic.h>` and leaves `setup()` and `loop()` empty. A successful build
checks library discovery and compilation without uploading firmware.

## 📖 Public API

The following contract describes the planned behavior of the declarations
in [PicoSonic.h](src/PicoSonic.h). All public types belong to
`makerslln::picosonic`.

| Member | Contract |
| --- | --- |
| `PicoSonic(triggerPin, echoPin)` | Bind two required pins for the lifetime of the instance without accessing hardware. |
| `begin(intervalMs = 100)` | Initialize the hardware and reset the measurement state. |
| `setInterval(intervalMs)` | Change the interval between triggers in milliseconds. |
| `getInterval() const` | Return the current interval in milliseconds. |
| `sync()` | Advance measurement without blocking and return a `Measurement` by value. |

`begin()` and `setInterval()` return `nullptr` on success or an English error
message on failure. The echo timeout is fixed at **30 ms**, independent of
the trigger interval.

### 📏 Reading a measurement

Check `updated` to see whether this call published a result. Check `status`
to decide whether to use `distanceCm`, rounded to the nearest centimeter.

| Example sequence of calls to `sync()` | `updated` | `status` | `distanceCm` |
| --- | --- | --- | ---: |
| Before `begin()` or waiting for the first result | `false` | `Pending` | 0 |
| First valid result | `true` | `Valid` | 42 |
| Waiting for the next result | `false` | `Valid` | 42 |
| Another result at the same distance | `true` | `Valid` | 42 |
| Invalid result | `true` | `Invalid` | 0 |
| Waiting after the invalid result | `false` | `Invalid` | 0 |

Before `begin()`, `sync()` leaves the hardware untouched. Each new result
replaces the previous one, including when a measurement fails.

## 🛠️ Development

Install CMake 3.21 or later, Ninja, Git and a C++11 compiler. Run the
commands below from the repository root. CMake fetches Google Test 1.12.1
on the first native configuration.

| [CMake preset](CMakePresets.json) | Purpose | Output directory |
| --- | --- | --- |
| `native-tests` | Build and run Google Test on the host | `build/native-tests/` |
| `native-coverage` | Measure native line coverage with GCC | `build/native-coverage/` |
| `arduino-avr` | Build the AVR library and Nano sketch | `build/arduino-avr/` |

In CLion, open the repository root and enable the three presets under
**Settings → Build, Execution, Deployment → CMake**. Select `native-tests`
and the `picosonic_tests` Google Test configuration to run or debug tests.
Keep machine-specific paths in your local toolchain settings or an ignored
`CMakeUserPresets.json`.

### 🧪 Native tests and coverage

```sh
cmake --preset native-tests
cmake --build --preset native-tests
ctest --preset native-tests
```

The [native smoke test](tests/SmokeTests.cpp) checks that the public header
compiles without the Arduino core.

For coverage, use GCC with its matching `gcov`. Install `gcovr` in your
active Python environment and make sure CLion can find it on `PATH`.

```sh
python -m pip install gcovr==8.6
cmake --preset native-coverage
cmake --build --preset native-coverage --target coverage
```

The `coverage` target clears old counters, runs CTest and writes
`coverage.txt` and `coverage.json` under `build/native-coverage/`.
It requires **100% line coverage** under `src/` once executable lines exist.
There are currently no executable lines to cover, so no percentage applies.

### 🔌 Arduino Nano

After installing Arduino CLI and the AVR core as shown in
[Quick start](#-quick-start), make sure CMake can find `arduino-cli` on `PATH`.

```sh
cmake --preset arduino-avr
cmake --build --preset arduino-avr
```

The [AVR toolchain](cmake/arduino-avr.cmake) uses Arduino CLI to locate
the compiler and board headers. CMake builds `libpicosonic.a` and runs
the `arduino-smoke` target to compile the integration sketch for the Nano.

## 🔄 Continuous integration

The [GitHub Actions workflow](.github/workflows/ci.yml) runs on pushes to
`main` and on pull requests. The native job runs tests, checks coverage and
uploads available reports as `pico-sonic-coverage`, even if the coverage
check fails. A separate job builds the library and sketch for the Nano.

## 📄 License and author

PicoSonic is distributed under the [MIT License](LICENSE).

**MakersLLN** · [https://makerslln.be](https://makerslln.be) · [contact@makerslln.be](mailto:contact@makerslln.be)
