/**
 * @file PicoSonic.h
 * @brief Declares the public interface for ultrasonic distance measurement.
 */

#ifndef PICOSONIC_H
#define PICOSONIC_H

#include <stdint.h>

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
         * @details Call begin() to initialize the sensor, then call sync()
         * repeatedly from the sketch loop. The echo timeout is fixed at 30 ms.
         */
        class PicoSonic
        {
        public:
            /**
             * @brief Binds the sensor to two pins for the lifetime of the instance.
             * @param triggerPin Arduino output connected to the trigger input.
             * @param echoPin Arduino input connected to the echo output.
             * @note Construction does not access hardware.
             */
            PicoSonic(uint8_t triggerPin, uint8_t echoPin);

            /**
             * @brief Initializes the hardware and resets the measurement state.
             * @param intervalMs Interval between triggers in milliseconds. Defaults to 100 ms.
             * @return nullptr on success, or an English error message on failure.
             */
            const char* begin(uint16_t intervalMs = 100);

            /**
             * @brief Changes the interval between triggers.
             * @param intervalMs Interval between triggers in milliseconds.
             * @return nullptr on success, or an English error message on failure.
             */
            const char* setInterval(uint16_t intervalMs);

            /**
             * @brief Returns the current trigger interval.
             * @return Interval between triggers in milliseconds.
             */
            uint16_t getInterval() const;

            /**
             * @brief Advances measurement without waiting for a trigger or an echo.
             * @return A Measurement by value. Measurement::updated is true only
             * when this call publishes a result, even if it matches the previous one.
             *
             * @details Before begin(), returns the initial state without accessing
             * hardware. Until the first result, the status is Pending, the distance
             * is zero and updated is false.
             *
             * Between publications, the last status and distance are preserved.
             * An invalid result replaces any previous valid distance with zero.
             */
            Measurement sync();
        };
    }
}

#endif // PICOSONIC_H
