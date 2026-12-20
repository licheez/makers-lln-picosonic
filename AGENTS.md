# AGENTS.md — MakersLLN PicoSonic

MakersLLN PicoSonic is a lightweight Arduino library for non-blocking
ultrasonic distance measurement in educational projects. The reference
hardware is a classic Arduino Nano (ATmega328P) and an HC-SR04 sensor.

## Development workflow

- Inspect the existing code and tests before editing. Work one file at a
  time with Pierre. Discuss API changes, new abstractions and significant
  design changes before implementing them.
- Use French for conversations and reports. Write code, comments and
  documentation in English. Add Doxygen comments when declaring each type,
  field, method and interface.
- Prepare the build and test infrastructure first. Defer measurement logic
  until the infrastructure is ready and implementation is requested.
- Create branches, commit or push only on explicit request.

## Project and build conventions

- Use `makers-lln-picosonic` for the repository and `MakersLLN PicoSonic`
  for the Arduino library. The first stable release is `1.0.0`. Keep the version
  in CMake, `library.properties` and the README in sync. Use the Arduino
  category `Sensors`.
- Use the neighboring `makers-lln-picosound` project as an infrastructure
  reference. Keep PicoSonic independent of the PicoSound directory.
- Start with a CMake `STATIC` target named `picosonic` and a minimal
  `src/PicoSonic.cpp` that includes the public header.
- Use the `native-tests`, `native-coverage` and `arduino-avr` CMake presets
  in CLion and CI. Keep Google Test out of firmware builds. Use
  `MAKERS_LLN_NATIVE_TESTS` for host tests and `PICOSONIC_COVERAGE` for
  native coverage.

## Public API

Expose the following declarations through `src/PicoSonic.h` in the
`makerslln::picosonic` namespace. Use C++11 namespace syntax.

```cpp
namespace makerslln {
namespace picosonic {

enum class MeasurementStatus : uint8_t {
    Pending,
    Valid,
    Invalid
};

struct Measurement {
    bool updated = false;
    MeasurementStatus status = MeasurementStatus::Pending;
    uint16_t distanceCm = 0;
};

class PicoSonic {
public:
    PicoSonic(uint8_t triggerPin, uint8_t echoPin);

    const char* begin(uint16_t intervalMs = 100);
    const char* setInterval(uint16_t intervalMs);
    uint16_t getInterval() const;

    Measurement sync();
};

} // namespace picosonic
} // namespace makerslln
```

## Initialization and timing

- Both pins are required and immutable. The constructor performs no
  hardware access.
- `begin()` initializes the hardware and resets the measurement state.
  The default interval between triggers is 100 ms.
- `setInterval()` changes the interval between triggers. `getInterval()`
  returns the current interval in milliseconds.
- `begin()` and `setInterval()` return `nullptr` on success or an English
  error message on failure.
- The internal echo timeout is fixed at 30 ms and is not configurable.

## Measurement contract

`sync()` is non-blocking and returns a `Measurement` by value. Before
`begin()`, it returns the initial state without accessing hardware.

| Result | `updated` | `status` | `distanceCm` |
| --- | --- | --- | --- |
| Initial state | `false` | `Pending` | `0` |
| New valid measurement | `true` | `Valid` | Distance rounded to the nearest whole centimeter |
| New invalid measurement | `true` | `Invalid` | `0` |
| No new result | `false` | Previous status | Previous distance |

Set `updated` to `true` only on the call that publishes a new result,
even if it matches the previous one. Preserve the last published status
and distance while the next measurement is in progress. An invalid result
replaces a previous valid result. Invalid or unavailable distances are zero.

## Architecture and scope

- Use C++11 and avoid all dynamic allocation in the library.
- Separate measurement logic from hardware access. Native tests must run
  without Arduino hardware or the Arduino core.
- Support running PicoSonic alongside PicoSound and NAYS in the same sketch.
  Choose the echo capture strategy through experiments. Leave it open
  during infrastructure setup.
- Keep presence detection, application thresholds, music control and LED
  control in application code.

## Verification

- Use native Google Test and CTest with GCC, matching gcov and gcovr.
  Require 100% coverage of executable lines, functions and branches in
  instrumented code under `src/`. For each metric, check that the project
  total is positive and the covered count equals the total exactly.
- Keep the `src/` filter and use `--exclude-throw-branches` to omit only
  exception paths marked by gcov. The Nano build disables C++ exceptions.
  Use the raw diagnostic in the README to investigate changes in the
  excluded branches. Keep `coverage.txt` and `coverage.json` for CI.
- Use Arduino CLI to compile the integration sketch for
  `arduino:avr:nano:cpu=atmega328`.
- Report native tests, coverage, AVR builds and physical hardware checks
  separately. Identify any checks that were not run.
