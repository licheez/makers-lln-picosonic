/**
 * @file DistanceLed.ino
 * @brief Lights the built-in LED when an object is between 10 and 30 cm away.
 *
 * Connect the HC-SR04 to the Nano (5V, GND, TRIG on D4, ECHO on D2).
 * Move an object through both ends of the range. No external LED is needed.
 */

#include <PicoSonic.h>

using makerslln::picosonic::Measurement;
using makerslln::picosonic::MeasurementStatus;
using makerslln::picosonic::PicoSonic;

constexpr uint16_t MIN_CM = 10; ///< Nearest distance that lights the LED.
constexpr uint16_t MAX_CM = 30; ///< Farthest distance that lights the LED.

PicoSonic sensor(4, 2); ///< TRIG on D4 and ECHO on D2.

/** @brief Starts with the LED off and reports setup errors at 115200 baud. */
void setup()
{
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, LOW);
    Serial.begin(115200);
    const char* error = sensor.begin();
    if (error)
        Serial.println(error);
}

/** @brief Keeps the LED steady between results and turns it off on invalid data. */
void loop()
{
    const Measurement result = sensor.sync();
    if (!result.updated)
        return;

    const bool inRange = result.status == MeasurementStatus::Valid
        && result.distanceCm >= MIN_CM
        && result.distanceCm <= MAX_CM;
    digitalWrite(LED_BUILTIN, inRange ? HIGH : LOW);
}
