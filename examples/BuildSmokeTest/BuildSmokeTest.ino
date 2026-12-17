/**
 * @file BuildSmokeTest.ino
 * @brief Checks that Arduino can compile and link the public PicoSonic API.
 */

#include <PicoSonic.h>

using makerslln::picosonic::Measurement;
using makerslln::picosonic::MeasurementStatus;
using makerslln::picosonic::PicoSonic;

constexpr uint8_t TRIGGER_PIN = 4; ///< TRIG on D4.
constexpr uint8_t ECHO_PIN = 2; ///< ECHO on D2.
constexpr uint16_t INTERVAL_MS = 61; ///< Minimum supported interval.

PicoSonic sensor(TRIGGER_PIN, ECHO_PIN); ///< Sensor under test.
bool ready = false; ///< True after successful initialization and configuration.
volatile uint16_t distanceCm = 0; ///< Keeps the published distance observable under optimization.

/** @brief Initializes the sensor with defaults, then checks the interval change. */
void setup()
{
    ready = sensor.begin() == nullptr
        && sensor.setInterval(INTERVAL_MS) == nullptr
        && sensor.getInterval() == INTERVAL_MS;
}

/** @brief Polls without blocking and records each new result. */
void loop()
{
    if (!ready)
        return;

    const Measurement measurement = sensor.sync();
    if (measurement.updated)
        distanceCm = measurement.status == MeasurementStatus::Valid ? measurement.distanceCm : 0;
}
