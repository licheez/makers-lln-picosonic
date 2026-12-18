/**
 * @file AdjustableInterval.ino
 * @brief Alternates between fast and slow measurements every ten results.
 *
 * Connect the HC-SR04 to the Nano (5V, GND, TRIG on D4, ECHO on D2).
 * Open the Serial Monitor at 115200 baud and watch the output rate change.
 */

#include <PicoSonic.h>

using makerslln::picosonic::Measurement;
using makerslln::picosonic::MeasurementStatus;
using makerslln::picosonic::PicoSonic;

constexpr uint16_t FAST_MS = 100; ///< Short interval between attempts.
constexpr uint16_t SLOW_MS = 500; ///< Long interval between attempts.
constexpr uint8_t RESULTS_PER_INTERVAL = 10; ///< Count valid and invalid results alike.

PicoSonic sensor(4, 2); ///< TRIG on D4 and ECHO on D2.
uint8_t resultCount = 0; ///< Results published at the current interval.

/** @brief Starts the sensor at the faster rate. */
void setup()
{
    Serial.begin(115200);
    const char* error = sensor.begin(FAST_MS);
    if (error)
        Serial.println(error);
}

/** @brief Shows the active interval and changes it without restarting the sensor. */
void loop()
{
    const Measurement result = sensor.sync();
    if (!result.updated)
        return;

    const uint16_t intervalMs = sensor.getInterval();
    Serial.print(intervalMs);
    Serial.print(F(" ms - "));
    if (result.status == MeasurementStatus::Valid)
    {
        Serial.print(result.distanceCm);
        Serial.println(F(" cm"));
    }
    else
        Serial.println(F("Invalid measurement"));

    ++resultCount;
    if (resultCount < RESULTS_PER_INTERVAL)
        return;

    resultCount = 0;
    const uint16_t nextMs = intervalMs == FAST_MS ? SLOW_MS : FAST_MS;
    const char* error = sensor.setInterval(nextMs);
    if (error)
        Serial.println(error);
}
