/**
 * @file NonBlockingBlink.ino
 * @brief Blinks the built-in LED while PicoSonic measures distance.
 *
 * Connect the HC-SR04 to the Nano (5V, GND, TRIG on D4, ECHO on D2).
 * Open the Serial Monitor at 115200 baud. The LED keeps blinking at the
 * same rate while the sensor waits for an echo or reports an invalid result.
 */

#include <PicoSonic.h>

using makerslln::picosonic::Measurement;
using makerslln::picosonic::MeasurementStatus;
using makerslln::picosonic::PicoSonic;

constexpr unsigned long TOGGLE_MS = 500; ///< Time between LED state changes.

PicoSonic sensor(4, 2); ///< TRIG on D4 and ECHO on D2.
unsigned long lastToggleMs = 0; ///< Time of the last LED change.
bool ledOn = false; ///< Current state of the built-in LED.

/** @brief Starts the LED and sensor independently. */
void setup()
{
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, LOW);
    Serial.begin(115200);
    const char* error = sensor.begin();
    if (error)
        Serial.println(error);
}

/** @brief Checks the LED timer on every pass, even when no distance is ready. */
void loop()
{
    const Measurement result = sensor.sync();

    const unsigned long nowMs = millis();
    // Unsigned subtraction also works when millis() wraps around.
    if (nowMs - lastToggleMs >= TOGGLE_MS)
    {
        lastToggleMs = nowMs;
        ledOn = !ledOn;
        digitalWrite(LED_BUILTIN, ledOn ? HIGH : LOW);
    }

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
