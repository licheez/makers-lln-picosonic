# MakersLLN — PicoSonic

### Measure distance, stay responsive.

![Arduino AVR](https://img.shields.io/badge/Arduino-AVR-00979D?logo=arduino&logoColor=white)
![C++11](https://img.shields.io/badge/C++-11-00599C?logo=cplusplus&logoColor=white)
![CMake](https://img.shields.io/badge/Build-CMake-064F8C?logo=cmake&logoColor=white)
[![License MIT](https://img.shields.io/badge/License-MIT-blue)](LICENSE)

[![Arduino Library Manager](https://www.ardu-badge.com/badge/MakersLLN%20PicoSonic.svg)](#-arduino-library-manager)
[![Latest GitHub release](https://img.shields.io/github/v/release/licheez/makers-lln-picosonic?logo=github&label=Release)](https://github.com/licheez/makers-lln-picosonic/releases/latest)
[![CI on main](https://github.com/licheez/makers-lln-picosonic/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/licheez/makers-lln-picosonic/actions/workflows/ci.yml)
[![Native coverage](https://img.shields.io/badge/Native_coverage-100%25_required-brightgreen)](#-native-tests-and-coverage)

**Contents**

[Introduction](#-introduction) · [Key features](#-key-features) ·
[How it works](#-how-it-works) · [Installation](#-installation) ·
[Quick start](#-quick-start) · [Examples](#-examples) ·
[Public API](#-public-api) · [Choosing the right settings](#-choosing-the-right-settings) ·
[Performance and limitations](#-performance-and-limitations) ·
[Development](#-development) · [Continuous integration](#-continuous-integration) ·
[MakersLLN Pico family](#-makerslln-pico-family) · [License and author](#-license-and-author)

## 📘 Introduction

How can an Arduino keep an LED blinking while it waits for an echo?

PicoSonic is a lightweight Arduino library for non-blocking ultrasonic
distance measurement. With an HC-SR04 and a classic Nano (ATmega328P),
you can read distances in whole centimeters while your sketch keeps running.

PicoSonic is part of the [MakersLLN Pico family](#-makerslln-pico-family).
Start with [BasicDistance](#-quick-start) or try
[NonBlockingBlink](examples/NonBlockingBlink/NonBlockingBlink.ino) to see
the LED keep its rhythm even when an echo never arrives.

## ✨ Key features

- Receive each new result, even when the distance stays the same.
- Adjust the measurement interval while your sketch runs.
- Recover automatically from a missing echo or a busy ECHO line.
- Use cooperative polling in C++11 without dynamic allocation, blocking
  waits, capture interrupts or additional libraries.

## 📈 How it works

### 📡 From an ultrasonic pulse to a distance

A short pulse on TRIG tells the HC-SR04 to send a burst of ultrasound.
The sound travels to the object and back. The sensor reports that round-trip
time as the width of a high pulse on ECHO.

PicoSonic measures how long ECHO stays high and divides that time by
**58 µs per centimeter**. For example, a pulse lasting **1,160 µs** gives
**20 cm**. The conversion already accounts for the return trip.

### ⏱️ Cooperative measurement

Call `sensor.begin()` once in `setup()` and `sensor.sync()` on every pass
through `loop()`. When a measurement is due and ECHO is low, one call
raises TRIG. Later calls lower TRIG, detect the rising and falling edges
of ECHO and publish the result. Between calls, your sketch can read
buttons or update LEDs.

![PicoSonic timing for a 20 cm target. TRIG is high for 16 µs. ECHO rises at 200 µs and falls at 1,360 µs. Only the call that detects the fall returns updated = true. The next attempt is due at 100 ms.](extras/documentation/ultrasonic-measurement.svg)

Both views start when TRIG goes high. In this example, `sync()` detects
the ECHO edges at 200 and 1,360 µs. Their **difference** gives the pulse
width of 1,160 µs. The call that detects the falling edge publishes
`20 cm` with `updated = true`.

The lower view switches to milliseconds. The result is ready at **1.36 ms**,
well before the **30 ms** timeout. The next attempt is due **100 ms**
after the first one started. Keep calling `sync()` throughout the interval.

### 📏 Understanding measurement results

A stationary target can give the same reading twice. Each completed
measurement sets `updated` to `true` for one call, even if both readings
are 20 cm. Check `status` before using `distanceCm`.

| Status | Meaning |
| --- | --- |
| `Pending` | No result is available yet. |
| `Valid` | `distanceCm` holds the measured distance, rounded to the nearest centimeter. |
| `Invalid` | The attempt failed. A distance of zero here gives no information about the object's position. |

## 📦 Installation

This guide covers MakersLLN PicoSonic **1.0.0** for Arduino AVR.

### 📚 Arduino Library Manager

1. Open **Library Manager** in the Arduino IDE.
2. Search for **MakersLLN PicoSonic** and click **Install**.
3. Open **File → Examples → MakersLLN PicoSonic** to find all five sketches.

Choose **BasicDistance** and follow the [Quick start](#-quick-start) to
see your first readings in the Serial Monitor.

### 💻 Arduino CLI

```sh
arduino-cli lib update-index
arduino-cli lib install "MakersLLN PicoSonic"
```

### 📂 Install from a ZIP file

1. Open the [latest stable release](https://github.com/licheez/makers-lln-picosonic/releases/latest).
2. Under **Assets**, download **Source code (zip)** and leave it compressed.
3. In the Arduino IDE, choose **Sketch → Include Library → Add .ZIP Library…**
   and select the downloaded file.

### 🛠 Use a local checkout

Clone the repository into the `libraries` folder of your Arduino sketchbook
and restart the IDE. Keep the entire repository together, with
[`library.properties`](library.properties) at its root. If you already have
a checkout elsewhere, [compile with Arduino CLI](#-compile-without-hardware)
directly from that directory to avoid installing a second copy.

## 🚀 Quick start

### 📏 Read distances on the Nano

Use a classic 5 V Nano (ATmega328P), an HC-SR04, four jumper wires and a
USB data cable. Disconnect the Nano from power before wiring the sensor.

| HC-SR04 | Nano |
| --- | --- |
| VCC | 5V |
| GND | GND |
| TRIG | D4 |
| ECHO | D2 |

Connect the Nano over USB. In the Arduino IDE, open
**File → Examples → MakersLLN PicoSonic → BasicDistance**.
Select **Arduino Nano** and its serial port, then upload the sketch.
Open the Serial Monitor at **115200 baud**.
Hold a flat object about 20 cm in front of the sensor, facing the two
transducers. Move it closer and watch the distance decrease.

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

/** @brief Polls on every pass and prints only newly published results. */
void loop()
{
    const Measurement result = sensor.sync();
    // Pending and previously published results both have updated == false.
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

## 🧩 Examples

All five examples use **D4 for TRIG** and **D2 for ECHO**. The LED examples
use the Nano's built-in LED. Serial output uses **115200 baud**.

| Sketch | What to try |
| --- | --- |
| [BasicDistance](examples/BasicDistance/BasicDistance.ino) | Hold an object still and watch each new reading appear. |
| [DistanceLed](examples/DistanceLed/DistanceLed.ino) | Move an object between 10 and 30 cm to light the LED. An invalid reading turns it off. |
| [AdjustableInterval](examples/AdjustableInterval/AdjustableInterval.ino) | Watch the [interval](#-choosing-the-right-settings) switch between 100 and 500 ms every ten results. |
| [PresenceDetection](examples/PresenceDetection/PresenceDetection.ino) | Move to 20 cm or closer to trigger one entry. Only a valid reading of at least 25 cm rearms detection. |
| [NonBlockingBlink](examples/NonBlockingBlink/NonBlockingBlink.ino) | Watch the LED toggle every 500 ms while distances appear independently. |

### 🔧 Compile without hardware

To check that Arduino can find PicoSonic, install Arduino CLI and run these
commands from the repository root. No board or sensor is required.

```sh
arduino-cli core update-index
arduino-cli core install arduino:avr@1.8.8
arduino-cli compile --fqbn arduino:avr:nano:cpu=atmega328 --library . examples/BasicDistance
arduino-cli compile --fqbn arduino:avr:nano:cpu=atmega328 --library . extras/validation/BuildSmokeTest
```

[BuildSmokeTest](extras/validation/BuildSmokeTest/BuildSmokeTest.ino) checks that the
full public API compiles and links. The sketch calls `begin()`, changes the
interval to 61 ms, reads it back and polls with `sync()` without serial output.
The compile commands do not upload firmware.

## 📖 Public API

Include `<PicoSonic.h>` in your sketch. The [public header](src/PicoSonic.h)
defines `PicoSonic`, `Measurement` and `MeasurementStatus` in the
`makerslln::picosonic` namespace.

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

**Call `sync()` on every pass through `loop()`.** Even with a 100 ms
measurement interval, PicoSonic needs frequent calls to detect both edges
of the ECHO pulse.

- The first attempt is due one interval after `begin()`. Later attempts use
  the last attempt start as their timing reference. Missed attempts are skipped.
- `setInterval()` uses that same reference, even during a capture. The time
  between publications can vary as the echo travel time changes.
- If ECHO is already high, PicoSonic publishes `Invalid` and leaves TRIG low.
- Otherwise, TRIG goes high. The first call at or after 16 µs lowers it.
  Both ECHO edges must be observed strictly before **30 ms** have elapsed
  since TRIG went high. A timeout publishes `Invalid`.
- Keep calling `sync()` after an error. The next attempt starts automatically.

### 📏 Reading a measurement

Check `updated` to see whether this call published a result. Check `status`
to decide whether to use `distanceCm`. A result that rounds to zero is
`Invalid`.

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

An invalid measurement cannot tell you whether an object has left a zone.
[PresenceDetection](examples/PresenceDetection/PresenceDetection.ino) waits
for a valid distance at or beyond the exit threshold before rearming.

## 🎛 Choosing the right settings

The measurement interval sets the minimum time between the starts of two
attempts. **Keep calling `sync()` on every pass through `loop()`**, even
when you only want one measurement per second.

| Interval | Maximum attempt rate | What to try |
| ---: | ---: | --- |
| 61 ms | ≈ 16.4 Hz | Try the shortest supported interval. |
| **100 ms** | **10 Hz** | Start with the default and move a hand toward the sensor. |
| 250 ms | 4 Hz | Follow a slowly moving object. |
| 500 ms | 2 Hz | Read individual values in the Serial Monitor. |
| 1,000 ms | 1 Hz | Check a stationary target once per second. |

In [AdjustableInterval](examples/AdjustableInterval/AdjustableInterval.ino),
hold the target still. Every ten results, the sketch calls `setInterval()`
to switch between 100 and 500 ms. The printed distance should stay about
the same while the time between lines changes. Both valid and invalid
results count toward the ten.

## 📊 Performance and limitations

### ⏱️ Polling frequency

At 8 cm, the expected ECHO pulse lasts about **464 µs**. Even a 1 ms pause
in `loop()` can hide the entire pulse. Use `millis()` for timed tasks and
keep serial output short.

### 📏 Measurements on a classic Nano

| Observation | Result with the HC-SR04 |
| --- | --- |
| Reference distances | 8, 20, 35 and 50 cm |
| Measurements at each distance | 3 runs of 100 |
| Valid readings | 1,200 out of 1,200 |
| Deviation from the reference | Within 1 cm for every reading |
| Longest observed `sync()` call | 36 µs |

These observations apply to this setup at the four distances tested.
They do not establish an accuracy guarantee or a maximum range.
Check timing again with the other tasks in your own sketch.

## 🛠 Development

Install CMake 3.21 or later, Ninja, Git and a C++11 compiler. Run the
commands below from the repository root. CMake fetches Google Test 1.12.1
on the first native configuration.

| [CMake preset](CMakePresets.json) | Purpose | Output directory |
| --- | --- | --- |
| `native-tests` | Build and run Google Test on the host | `build/native-tests/` |
| `native-coverage` | Check line, function and branch coverage with GCC | `build/native-coverage/` |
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
The build requires **100% coverage of executable lines, functions and
branches** in instrumented code under `src/`. Each project-wide total
must be positive and match its covered count exactly.

The Nano build disables C++ exceptions. The native report uses
`--exclude-throw-branches` to omit exception paths marked by gcov.
To inspect all branches, including those paths, run the following command
from the repository root after the coverage build. Use the same `gcov`
on `PATH` as the build. This command leaves the two reports intact.

```sh
gcovr --root . --filter "src/" --txt-metric branch build/native-coverage
```

### 🔌 Arduino Nano

After installing Arduino CLI and the AVR core as shown in
[Compile without hardware](#-compile-without-hardware), make sure CMake can
find `arduino-cli` on `PATH`.

```sh
cmake --preset arduino-avr
cmake --build --preset arduino-avr
```

The [AVR toolchain](cmake/arduino-avr.cmake) uses Arduino CLI to locate
the compiler and board headers. CMake builds `libpicosonic.a` and runs
the `arduino-smoke` target to compile the integration sketch for the Nano.

### 💡 Hardware validation

The [hardware validation sketch](extras/validation/PicoSonicValidation/PicoSonicValidation.ino)
records measurements for regression testing. Its default mode uses the
wiring above. For simulated faults, disconnect the HC-SR04 before connecting
D7 to D2 through a 1 kΩ resistor. See the sketch header for mode selection.

## 🔄 Continuous integration

The [GitHub Actions workflow](https://github.com/licheez/makers-lln-picosonic/blob/main/.github/workflows/ci.yml)
runs on pushes to `main` and on pull requests. The native job runs tests,
checks [line, function and branch coverage](#-native-tests-and-coverage)
and uploads available reports as `pico-sonic-coverage` even if the coverage
check fails. The AVR job builds the library and
[BuildSmokeTest](extras/validation/BuildSmokeTest/BuildSmokeTest.ino)
for the classic Nano.

## 🔗 MakersLLN Pico family

Each library works independently. Search for **MakersLLN** in the Arduino
Library Manager to find all three.

| Library | What you can do |
| --- | --- |
| **MakersLLN PicoSonic** | Measure distance with an HC-SR04 ultrasonic sensor while your sketch keeps running. |
| [MakersLLN PicoSound](https://github.com/licheez/makers-lln-picosound) | Measure how sound levels change in low, mid and high frequency bands. |
| [MakersLLN PicoPulse](https://github.com/licheez/makers-lln-picopulse) | Turn a rise in an 8-bit signal into a pulse with instant attack and gradual decay. |

## 📄 License and author

PicoSonic is distributed under the [MIT License](LICENSE). © 2026 pvWay.

**MakersLLN** · [makerslln.be](https://makerslln.be) · [contact@makerslln.be](mailto:contact@makerslln.be)
