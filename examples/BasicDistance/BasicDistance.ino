/**
 * @file BasicDistance.ino
 * @brief Prints one line for each new distance, even when it stays the same.
 *
 * Connect the HC-SR04 to the Nano (5V, GND, TRIG on D4, ECHO on D2).
 * Open the Serial Monitor at 115200 baud and move a flat object closer.
 */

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
