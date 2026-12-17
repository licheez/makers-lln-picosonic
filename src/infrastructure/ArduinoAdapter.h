/**
 * @file ArduinoAdapter.h
 * @brief Declares the digital I/O and timing operations used for echo capture.
 */

#ifndef MAKERSLLN_PICOSONIC_ARDUINOADAPTER_H
#define MAKERSLLN_PICOSONIC_ARDUINOADAPTER_H

#include <stdint.h>

namespace makerslln
{
    namespace picosonic
    {
        namespace infrastructure
        {
            namespace arduino
            {
                /**
                 * @brief Checks whether a pin supports digital I/O without changing its configuration.
                 * @param pin Arduino pin number to check.
                 * @return True if the board supports digital I/O on this pin.
                 */
                bool isDigitalPin(uint8_t pin);

                /**
                 * @brief Sets the output level to LOW before enabling output mode.
                 * @param pin Arduino digital pin connected to TRIG.
                 */
                void configureOutputLow(uint8_t pin);

                /**
                 * @brief Configures a digital input with the internal pull-up disabled.
                 * @param pin Arduino digital pin connected to ECHO.
                 */
                void configureInput(uint8_t pin);

                /**
                 * @brief Sets the level of a digital output.
                 * @param pin Arduino pin configured as an output.
                 * @param high True for HIGH, false for LOW.
                 */
                void writeDigital(uint8_t pin, bool high);

                /**
                 * @brief Samples a digital input once.
                 * @param pin Arduino pin configured as an input.
                 * @return True for HIGH, false for LOW.
                 */
                bool readDigital(uint8_t pin);

                /**
                 * @brief Reads the Arduino uptime counter.
                 * @return Elapsed microseconds, wrapping at the 32-bit boundary.
                 */
                uint32_t micros();
            } // arduino
        } // infrastructure
    } // picosonic
} // makerslln

#endif // MAKERSLLN_PICOSONIC_ARDUINOADAPTER_H
