/**
 * @file FakeArduino.cpp
 * @brief Simulates the Arduino clock and digital pins for native PicoSonic tests.
 * @see FakeArduino.h
 * @see Arduino.h
 */

#include "FakeArduino.h"
#include "Arduino.h"

#include <array>
#include <vector>

namespace
{
    using makerslln::picosonic::fakeArduino::Call;
    using makerslln::picosonic::fakeArduino::Operation;

    /** @brief Keeps the external signal separate from the output latch. */
    struct Pin
    {
        uint8_t mode = INPUT; ///< Current pin configuration.
        uint8_t input = LOW; ///< External level supplied by the test.
        uint8_t output = LOW; ///< Last level stored in the output latch.
    };

    uint32_t clockUs = 0; ///< Simulated time, advanced only by test helpers.
    std::array<Pin, NUM_DIGITAL_PINS> pins{}; ///< State of each digital pin.
    std::vector<Call> history; ///< Core calls in execution order, even across clock rollover.
}

namespace makerslln
{
    namespace picosonic
    {
        namespace fakeArduino
        {
            void reset()
            {
                clockUs = 0;
                pins.fill(Pin{});
                history.clear();
            }

            void setTimeUs(const uint32_t timeUs)
            {
                clockUs = timeUs;
            }

            void advanceTimeUs(const uint32_t elapsedUs)
            {
                clockUs += elapsedUs;
            }

            void setInputLevel(const uint8_t pin, const bool high)
            {
                pins.at(pin).input = high ? HIGH : LOW;
            }

            uint8_t getPinMode(const uint8_t pin)
            {
                return pins.at(pin).mode;
            }

            bool outputLevel(const uint8_t pin)
            {
                return pins.at(pin).output == HIGH;
            }

            size_t callCount()
            {
                return history.size();
            }

            size_t callCount(const Operation operation)
            {
                size_t count = 0;
                for (const Call& call : history)
                {
                    if (call.operation == operation)
                        ++count;
                }
                return count;
            }

            Call callAt(const size_t index)
            {
                return history.at(index);
            }
        } // fakeArduino
    } // picosonic
} // makerslln

extern "C"
{
    void pinMode(const uint8_t pin, const uint8_t mode)
    {
        Pin& state = pins.at(pin);
        state.mode = mode;
        // On AVR, selecting INPUT clears the pull-up bit in the output latch.
        if (mode == INPUT)
            state.output = LOW;
        history.push_back({Operation::PinMode, clockUs, pin, mode});
    }

    void digitalWrite(const uint8_t pin, const uint8_t value)
    {
        pins.at(pin).output = value;
        history.push_back({Operation::DigitalWrite, clockUs, pin, value});
    }

    int digitalRead(const uint8_t pin)
    {
        const Pin& state = pins.at(pin);
        const uint8_t level = state.mode == OUTPUT ? state.output : state.input;
        history.push_back({Operation::DigitalRead, clockUs, pin, level});
        return level;
    }

    unsigned long micros(void)
    {
        history.push_back({Operation::Micros, clockUs, 0, 0});
        return clockUs;
    }
}
