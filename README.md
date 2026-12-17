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

MakersLLN PicoSonic measures distance in whole centimeters with an HC-SR04
and a classic Arduino Nano (ATmega328P). Call `sync()` on every pass through
`loop()` so your sketch can do other work between echo samples.

**Version 0.1.0 is under development.** The C++11 library uses cooperative
polling without dynamic allocation, blocking waits or capture interrupts.

## 🚀 Quick start

### 📏 Read distances on the Nano

Install the repository ZIP in the Arduino IDE and wire the HC-SR04 to the
classic 5 V Nano.

| HC-SR04 | Nano |
| --- | --- |
| VCC | 5V |
| GND | GND |
| TRIG | D4 |
| ECHO | D2 |

Upload this sketch and open the serial monitor at **115200 baud**.
It prints one line per result, even when the distance stays the same.

```cpp
#include <PicoSonic.h>

using makerslln::picosonic::Measurement;
using makerslln::picosonic::MeasurementStatus;
using makerslln::picosonic::PicoSonic;

PicoSonic sensor(4, 2); ///< TRIG on D4 and ECHO on D2.

/** @brief Starts the sensor with the default 100 ms interval. */
void setup()
{
    Serial.begin(115200);
    const char* error = sensor.begin();
    if (error)
        Serial.println(error);
}

/** @brief Prints each new distance or reports an invalid measurement. */
void loop()
{
    const Measurement result = sensor.sync();
    if (!result.updated)
        return;

    if (result.status == MeasurementStatus::Valid)
    {
        Serial.print(result.distanceCm);
        Serial.println(F(" cm"));
    }
    else
        Serial.println(F("Invalid measurement"));
}
```

### 🔧 Compile without hardware

To check that Arduino can find PicoSonic, install Arduino CLI and run these
commands from the repository root. No board or sensor is required.

```sh
arduino-cli core update-index
arduino-cli core install arduino:avr@1.8.8
arduino-cli compile --fqbn arduino:avr:nano:cpu=atmega328 --library . examples/BuildSmokeTest
```

[BuildSmokeTest](examples/BuildSmokeTest/BuildSmokeTest.ino) checks that the
full public API compiles and links. The sketch calls `begin()`, changes the
interval to 61 ms, reads it back and polls with `sync()` without serial output.
The compile command does not upload firmware.

## 📖 Public API

Include [PicoSonic.h](src/PicoSonic.h). All public types belong to
`makerslln::picosonic`.

| Member | Contract |
| --- | --- |
| `PicoSonic(triggerPin, echoPin)` | Bind two distinct digital pins for the lifetime of the instance without accessing hardware. |
| `begin(intervalMs = 100)` | Configure the pins, cancel any active capture and reset the result to `Pending`. |
| `setInterval(intervalMs)` | Change the minimum time between attempt starts without interrupting an active capture. |
| `getInterval() const` | Return the configured interval in milliseconds, initially 100. |
| `sync()` | Advance measurement without blocking and return a `Measurement` by value. |

`begin()` and `setInterval()` accept **61 to 65,535 ms** inclusive. They return
`nullptr` on success or an English error message on failure. A failed call
leaves the previous configuration, active capture and last result intact.
You can call `setInterval()` before initialization. Each successful `begin()`
applies its own argument, which defaults to **100 ms**.

### ⏱️ Polling and timing

**Call `sync()` on every pass through `loop()`.** The interval controls when
an attempt starts. Long gaps between calls can distort the measured pulse
width or cause the sketch to miss an echo entirely.

- The first attempt is due one interval after `begin()`. Later attempts use
  the last attempt start as their timing reference. Missed attempts are skipped.
- If ECHO is already high, PicoSonic publishes `Invalid` and leaves TRIG low.
- Otherwise, TRIG goes high. The first call at or after 16 µs lowers it.
  Both ECHO edges must be observed strictly before **30 ms** have elapsed
  since TRIG went high. A timeout publishes `Invalid`.
- Keep calling `sync()` after an error. The next attempt starts automatically.

### 📏 Reading a measurement

Check `updated` to see whether this call published a result. Check `status`
to decide whether to use `distanceCm`. PicoSonic divides the observed pulse
width by 58 µs per centimeter and rounds to the nearest whole centimeter.
A result that rounds to zero is `Invalid`.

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

The [native smoke test](tests/SmokeTests.cpp) checks the public header.
[FakeArduino](tests/support/FakeArduino.h) supplies the clock and pin levels
for the [Arduino adapter](tests/ArduinoAdapterTests.cpp),
[echo capture](tests/EchoCaptureTests.cpp) and [public API](tests/PicoSonicTests.cpp)
tests. These tests run without the Arduino core or a connected board.

For coverage, use GCC with its matching `gcov`. Install `gcovr` in your
active Python environment and make sure CLion can find it on `PATH`.

```sh
python -m pip install gcovr==8.6
cmake --preset native-coverage
cmake --build --preset native-coverage --target coverage
```

The `coverage` target clears old counters, runs CTest and writes
`coverage.txt` and `coverage.json` under `build/native-coverage/`.
The build fails if coverage falls below **100% of executable lines** under `src/`.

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
