/**
 * @file PicoSonic.h
 * @brief Declares the public interface for ultrasonic distance measurement.
 */

#ifndef PICOSONIC_H
#define PICOSONIC_H

#include <stdint.h>

#include "detail/EchoCapture.h"

namespace makerslln
{
    namespace picosonic
    {
        /** @brief Describes the latest result returned by PicoSonic::sync(). */
        enum class MeasurementStatus : uint8_t
        {
            Pending, ///< No result has been published since initialization.
            Valid, ///< The latest measurement produced a valid distance.
            Invalid ///< The latest measurement failed to produce a valid distance.
        };

        /** @brief Holds the measurement returned by PicoSonic::sync(). */
        struct Measurement
        {
            bool updated = false; ///< True only when this call publishes a new result.
            MeasurementStatus status = MeasurementStatus::Pending; ///< Latest result status.
            uint16_t distanceCm = 0; ///< Distance rounded to the nearest centimeter, or zero if invalid or unavailable.
        };

        /**
         * @brief Measures distance using an ultrasonic sensor such as the HC-SR04.
         *
         * @details Call begin() to initialize the sensor, then call sync() on
         * every pass through loop(). Capture uses cooperative polling. Long
         * gaps between calls can distort the measured width or miss an echo.
         */
        class PicoSonic
        {
        public:
            /**
             * @brief Binds two distinct digital pins for the lifetime of the instance.
             * @param triggerPin Arduino output connected to the trigger input.
             * @param echoPin Arduino input connected to the echo output.
             * @note Construction does not access hardware.
             */
            PicoSonic(uint8_t triggerPin, uint8_t echoPin);

            /**
             * @brief Initializes the hardware and resets the measurement state.
             * @param intervalMs Minimum interval between attempt starts, in milliseconds
             * (61 to 65535 inclusive, default 100).
             * @return nullptr on success, or an English error message on failure.
             * @details A successful call cancels any active capture, restores the
             * initial Pending result and schedules the first attempt one interval later.
             */
            const char* begin(uint16_t intervalMs = 100);

            /**
             * @brief Changes the interval without interrupting an active capture.
             * @param intervalMs Minimum interval between attempt starts, in milliseconds
             * (61 to 65535 inclusive).
             * @return nullptr on success, or an English error message on failure.
             * @details The new interval is measured from the last attempt start
             * or from initialization if no attempt has started. An invalid
             * interval leaves the previous setting unchanged.
             */
            const char* setInterval(uint16_t intervalMs);

            /**
             * @brief Returns the configured measurement interval.
             * @return Minimum interval between attempt starts in milliseconds,
             * initially 100 ms.
             */
            uint16_t getInterval() const;

            /**
             * @brief Advances measurement without waiting for a trigger or an echo.
             * @return A Measurement by value. Measurement::updated is true only
             * when this call publishes a result, even if it matches the previous one.
             *
             * @details Until begin() succeeds, sync() returns the initial state
             * without accessing hardware. Until the first result, the status is
             * Pending, the distance is zero and updated is false.
             *
             * If ECHO is already high when an attempt is due, the attempt is
             * invalid and TRIG stays low. Both echo edges must be observed
             * strictly before the 30 ms deadline measured from TRIG going high.
             * A timeout publishes an invalid result. Attempts resume automatically
             * after an error. Missed attempts are skipped.
             *
             * Between publications, the last status and distance are preserved.
             * An invalid result replaces any previous valid distance with zero.
             */
            Measurement sync();

        private:
            detail::EchoCapture _capture; ///< Owns the pin bindings and capture state.
            uint16_t _intervalMs = 100; ///< Minimum time between attempt starts in milliseconds.
            MeasurementStatus _lastStatus = MeasurementStatus::Pending; ///< Last published status.
            uint16_t _lastDistanceCm = 0; ///< Last distance in centimeters, or zero if unavailable.
        };
    }
}

#endif // PICOSONIC_H
