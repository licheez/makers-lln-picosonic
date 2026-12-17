/**
 * @file FakeArduino.h
 * @brief Controls the simulated Arduino clock and pins in native PicoSonic tests.
 *
 * Only calls to the Arduino core functions are recorded. Test helpers neither
 * add entries to the history nor generate echo pulses in response to TRIG.
 */

#ifndef MAKERSLLN_PICOSONIC_TESTS_SUPPORT_FAKEARDUINO_H
#define MAKERSLLN_PICOSONIC_TESTS_SUPPORT_FAKEARDUINO_H

#include <stddef.h>
#include <stdint.h>

namespace makerslln
{
    namespace picosonic
    {
        namespace fakeArduino
        {
            /** @brief Identifies a call to the simulated Arduino core. */
            enum class Operation : uint8_t
            {
                PinMode, ///< Configures a pin.
                DigitalWrite, ///< Writes a digital level.
                DigitalRead, ///< Reads a digital level.
                Micros ///< Reads the clock.
            };

            /** @brief Records one core call in execution order. */
            struct Call
            {
                Operation operation; ///< Core function called.
                uint32_t timeUs; ///< Simulated time at the call.
                uint8_t pin; ///< Pin number, unused for Micros.
                uint8_t value; ///< Mode or digital level written or read, unused for Micros.
            };

            /** @brief Clears the history, sets time to zero and resets all pins to INPUT with LOW levels. */
            void reset();

            /**
             * @brief Sets the simulated clock. Reading the clock never advances it.
             * @param timeUs Clock value in microseconds.
             */
            void setTimeUs(uint32_t timeUs);

            /**
             * @brief Advances the clock with 32-bit unsigned rollover.
             * @param elapsedUs Number of microseconds to add.
             */
            void advanceTimeUs(uint32_t elapsedUs);

            /**
             * @brief Sets the external input level independently of the output latch.
             * @param pin Arduino digital pin number.
             * @param high True for HIGH, false for LOW.
             */
            void setInputLevel(uint8_t pin, bool high);

            /**
             * @brief Inspects the current configuration of a pin.
             * @param pin Arduino digital pin number.
             * @return INPUT or OUTPUT.
             */
            uint8_t getPinMode(uint8_t pin);

            /**
             * @brief Inspects the output latch even before output mode is enabled.
             * @param pin Arduino digital pin number.
             * @return True for HIGH, false for LOW.
             */
            bool outputLevel(uint8_t pin);

            /** @return Total number of core calls since reset(). */
            size_t callCount();

            /**
             * @brief Counts calls to a specific core function since reset().
             * @param operation Core function to count.
             * @return Number of matching calls.
             */
            size_t callCount(Operation operation);

            /**
             * @brief Retrieves a recorded core call in chronological order.
             * @param index Zero-based position in the history.
             * @pre index is less than callCount().
             * @return A copy of the recorded call.
             */
            Call callAt(size_t index);
        } // fakeArduino
    } // picosonic
} // makerslln

#endif // MAKERSLLN_PICOSONIC_TESTS_SUPPORT_FAKEARDUINO_H
