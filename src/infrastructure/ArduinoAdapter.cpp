/**
 * @file ArduinoAdapter.cpp
 * @brief Bridges echo capture operations to the Arduino core.
 * @see ArduinoAdapter.h
 */

#include "ArduinoAdapter.h"
#include <Arduino.h>

namespace makerslln
{
    namespace picosonic
    {
        namespace infrastructure
        {
            namespace arduino
            {
                bool isDigitalPin(const uint8_t pin)
                {
                    return pin < NUM_DIGITAL_PINS;
                }

                void configureOutputLow(const uint8_t pin)
                {
                    // Set the output latch first to avoid a spurious trigger pulse.
                    ::digitalWrite(pin, LOW);
                    ::pinMode(pin, OUTPUT);
                }

                void configureInput(const uint8_t pin)
                {
                    ::pinMode(pin, INPUT);
                }

                void writeDigital(const uint8_t pin, const bool high)
                {
                    ::digitalWrite(pin, high ? HIGH : LOW);
                }

                bool readDigital(const uint8_t pin)
                {
                    return ::digitalRead(pin) == HIGH;
                }

                uint32_t micros()
                {
                    return static_cast<uint32_t>(::micros());
                }
            } // arduino
        } // infrastructure
    } // picosonic
} // makerslln
