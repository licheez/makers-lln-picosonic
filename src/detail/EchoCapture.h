/**
 * @file EchoCapture.h
 * @brief Declares the cooperative trigger and echo capture state machine.
 */

#ifndef PICOSONIC_DETAIL_ECHO_CAPTURE_H
#define PICOSONIC_DETAIL_ECHO_CAPTURE_H

#include <stdint.h>

namespace makerslln
{
    namespace picosonic
    {
        namespace detail
        {
            /** @brief Describes the outcome of one call to EchoCapture::poll(). */
            enum class CaptureStatus : uint8_t
            {
                None, ///< No new result is available.
                Captured, ///< Both echo edges were observed before the deadline.
                Busy, ///< ECHO was already high when the attempt was due.
                RiseTimeout, ///< The deadline expired before a rising edge was observed.
                FallTimeout ///< The deadline expired after the rise but before the fall.
            };

            /** @brief Reports a raw echo pulse or the reason capture failed. */
            struct CaptureResult
            {
                CaptureStatus status; ///< Outcome of the current poll.
                uint16_t widthUs; ///< Pulse width in microseconds for Captured, zero otherwise.
            };

            /** @brief Schedules trigger pulses and samples ECHO without blocking. */
            class EchoCapture
            {
            public:
                /**
                 * @brief Binds both pins without accessing hardware.
                 * @param triggerPin Arduino digital output connected to TRIG.
                 * @param echoPin Arduino digital input connected to ECHO.
                 */
                EchoCapture(uint8_t triggerPin, uint8_t echoPin);

                /**
                 * @brief Validates TRIG and ECHO in that order, then checks that they differ.
                 * @return nullptr on success or an English error message on failure.
                 * @note Validation leaves the pins and capture state unchanged.
                 */
                const char* validatePins() const;

                /**
                 * @brief Cancels any active capture and starts the initial wait.
                 * @pre Both pins have passed validatePins().
                 * @details Configures TRIG as a low output and ECHO as an input
                 * without a pull-up. The first attempt is due one interval later.
                 */
                void reset();

                /**
                 * @brief Checks whether capture has been initialized.
                 * @return True once reset() has initialized the pins and timing.
                 */
                bool isInitialized() const;

                /**
                 * @brief Advances capture by one step without waiting for an edge.
                 * @param intervalMs Minimum time between attempt starts in milliseconds.
                 * @return At most one new result. Before reset(), returns None with
                 * zero width without accessing hardware.
                 *
                 * @details A busy ECHO line consumes the attempt without asserting TRIG.
                 * Missed attempts are skipped. Changing the interval preserves the
                 * timing origin and any capture in progress.
                 *
                 * TRIG is lowered on the first poll at or after 16 us. A single 30 ms deadline runs
                 * from TRIG assertion and takes priority over an edge observed at
                 * the deadline. After success or failure, polling resumes automatically.
                 */
                CaptureResult poll(uint16_t intervalMs);

            private:
                /** @brief Tracks the current phase of a capture attempt. */
                enum class State : uint8_t
                {
                    Uninitialized, ///< Waiting for the first reset().
                    Idle, ///< Waiting for the next attempt.
                    TriggerHigh, ///< Holding TRIG high.
                    WaitingForRise, ///< Waiting for the first high ECHO sample.
                    WaitingForFall ///< Waiting for the first low sample after the rise.
                };

                const uint8_t _triggerPin; ///< TRIG output bound at construction.
                const uint8_t _echoPin; ///< ECHO input bound at construction.
                State _state; ///< Current capture phase.
                uint32_t _attemptStartUs; ///< Start of the initial wait or the latest attempt.
                uint32_t _riseUs; ///< Time of the first high ECHO sample in the active pulse.
            };
        } // detail
    } // picosonic
} // makerslln

#endif // PICOSONIC_DETAIL_ECHO_CAPTURE_H
