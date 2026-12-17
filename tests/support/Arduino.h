/**
 * @file Arduino.h
 * @brief Declares the Arduino AVR core subset used by PicoSonic in native tests.
 */

#ifndef MAKERSLLN_PICOSONIC_TESTS_SUPPORT_ARDUINO_H
#define MAKERSLLN_PICOSONIC_TESTS_SUPPORT_ARDUINO_H

#include <stdint.h>

#define LOW 0x0             ///< Digital low level.
#define HIGH 0x1            ///< Digital high level.
#define INPUT 0x0           ///< Input without an internal pull-up.
#define OUTPUT 0x1          ///< Digital output.
#define NUM_DIGITAL_PINS 20 ///< Classic Nano digital pins D0 to D13 and A0 to A5.

extern "C"
{
    /**
     * @brief Configures a simulated digital pin.
     * @param pin Arduino digital pin number.
     * @param mode Pin mode, either INPUT or OUTPUT.
     */
    void pinMode(uint8_t pin, uint8_t mode);

    /**
     * @brief Sets the output level of a simulated digital pin.
     * @param pin Arduino digital pin number.
     * @param value Output level, either LOW or HIGH.
     */
    void digitalWrite(uint8_t pin, uint8_t value);

    /**
     * @brief Reads the level of a simulated digital pin.
     * @param pin Arduino digital pin number.
     * @return LOW or HIGH.
     */
    int digitalRead(uint8_t pin);

    /**
     * @brief Reads the simulated Arduino uptime counter.
     * @return Elapsed microseconds, wrapping at the 32-bit boundary.
     */
    unsigned long micros(void);
}

#endif // MAKERSLLN_PICOSONIC_TESTS_SUPPORT_ARDUINO_H
