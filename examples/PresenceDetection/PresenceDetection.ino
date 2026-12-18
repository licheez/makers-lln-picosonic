/**
 * @file PresenceDetection.ino
 * @brief Reports one entry when an object comes within 20 cm.
 *
 * Connect the HC-SR04 to the Nano (5V, GND, TRIG on D4, ECHO on D2).
 * Open the Serial Monitor at 115200 baud. Hold an object close, move it
 * back to at least 25 cm, then bring it close again to trigger a new entry.
 */

#include <PicoSonic.h>

using makerslln::picosonic::Measurement;
using makerslln::picosonic::MeasurementStatus;
using makerslln::picosonic::PicoSonic;

constexpr uint16_t ENTRY_CM = 20; ///< Trigger at or below this distance.
constexpr uint16_t EXIT_CM = 25; ///< Rearm at or above this distance.

PicoSonic sensor(4, 2); ///< TRIG on D4 and ECHO on D2.
bool armed = true; ///< An object already in the zone at startup counts as an entry.

/** @brief Starts the sensor and the Serial Monitor output. */
void setup()
{
    Serial.begin(115200);
    const char* error = sensor.begin();
    if (error)
        Serial.println(error);
}

/** @brief Requires a confirmed exit before reporting another entry. */
void loop()
{
    const Measurement result = sensor.sync();
    // A missing echo cannot confirm that the object has left.
    if (!result.updated || result.status != MeasurementStatus::Valid)
        return;

    // Separate thresholds prevent repeated events near the entry distance.
    if (armed && result.distanceCm <= ENTRY_CM)
    {
        armed = false;
        Serial.println(F("Object entered the zone"));
    }
    else if (!armed && result.distanceCm >= EXIT_CM)
        armed = true;
}
