/**
 * @file PicoSonic.cpp
 * @brief Configures echo capture and publishes ultrasonic distance measurements.
 * @see PicoSonic.h
 */

#include "PicoSonic.h"

namespace
{
    constexpr uint16_t MIN_INTERVAL_MS = 61; ///< Minimum time between attempt starts.
    constexpr uint16_t US_PER_CM = 58; ///< Nominal echo round-trip time per centimeter.
}

namespace makerslln
{
    namespace picosonic
    {
        PicoSonic::PicoSonic(const uint8_t triggerPin, const uint8_t echoPin)
            : _capture(triggerPin, echoPin)
        {
        }

        const char* PicoSonic::begin(const uint16_t intervalMs)
        {
            const char* pinError = _capture.validatePins();
            if (pinError)
                return pinError;

            const char* intervalError = setInterval(intervalMs);
            if (intervalError)
                return intervalError;

            _capture.reset();
            _lastStatus = MeasurementStatus::Pending;
            _lastDistanceCm = 0;
            return nullptr;
        }

        const char* PicoSonic::setInterval(const uint16_t intervalMs)
        {
            if (intervalMs < MIN_INTERVAL_MS)
                return "Measurement interval must be at least 61 ms.";

            _intervalMs = intervalMs;
            return nullptr;
        }

        uint16_t PicoSonic::getInterval() const
        {
            return _intervalMs;
        }

        Measurement PicoSonic::sync()
        {
            const detail::CaptureResult result = _capture.poll(_intervalMs);
            Measurement measurement;
            measurement.updated = result.status != detail::CaptureStatus::None;

            if (measurement.updated)
            {
                // Round to the nearest centimeter. Zero is reserved for invalid results.
                _lastDistanceCm = result.status == detail::CaptureStatus::Captured
                    ? static_cast<uint16_t>((result.widthUs + US_PER_CM / 2) / US_PER_CM)
                    : 0;
                _lastStatus = _lastDistanceCm == 0
                    ? MeasurementStatus::Invalid
                    : MeasurementStatus::Valid;
            }

            measurement.status = _lastStatus;
            measurement.distanceCm = _lastDistanceCm;
            return measurement;
        }
    } // picosonic
} // makerslln
