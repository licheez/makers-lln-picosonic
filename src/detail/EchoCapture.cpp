/**
 * @file EchoCapture.cpp
 * @brief Implements cooperative trigger scheduling and echo pulse capture.
 * @see EchoCapture.h
 */

#include "EchoCapture.h"
#include "../infrastructure/ArduinoAdapter.h"

namespace
{
    namespace arduino = makerslln::picosonic::infrastructure::arduino;

    constexpr uint32_t TRIGGER_US = 16; ///< Minimum time to hold TRIG high.
    constexpr uint32_t TIMEOUT_US = 30000; ///< Global deadline measured from TRIG assertion.
}

namespace makerslln
{
    namespace picosonic
    {
        namespace detail
        {
            EchoCapture::EchoCapture(const uint8_t triggerPin, const uint8_t echoPin)
                : _triggerPin(triggerPin),
                  _echoPin(echoPin),
                  _state(State::Uninitialized),
                  _attemptStartUs(0),
                  _riseUs(0)
            {
            }

            const char* EchoCapture::validatePins() const
            {
                if (!arduino::isDigitalPin(_triggerPin))
                    return "Invalid trigger pin.";
                if (!arduino::isDigitalPin(_echoPin))
                    return "Invalid echo pin.";
                if (_triggerPin == _echoPin)
                    return "Trigger and echo pins must be different.";

                return nullptr;
            }

            void EchoCapture::reset()
            {
                arduino::configureOutputLow(_triggerPin);
                arduino::configureInput(_echoPin);
                _attemptStartUs = arduino::micros();
                _riseUs = 0;
                _state = State::Idle;
            }

            bool EchoCapture::isInitialized() const
            {
                return _state != State::Uninitialized;
            }

            CaptureResult EchoCapture::poll(const uint16_t intervalMs)
            {
                if (!isInitialized())
                    return {CaptureStatus::None, 0};

                const uint32_t nowUs = arduino::micros();
                // Unsigned subtraction keeps elapsed times valid across clock rollover.
                const uint32_t elapsedUs = nowUs - _attemptStartUs;
                if (_state == State::Idle)
                {
                    const uint32_t intervalUs = static_cast<uint32_t>(intervalMs) * 1000UL;
                    if (elapsedUs < intervalUs)
                        return {CaptureStatus::None, 0};

                    if (arduino::readDigital(_echoPin))
                    {
                        // A busy line consumes this attempt without generating a trigger.
                        _attemptStartUs = nowUs;
                        return {CaptureStatus::Busy, 0};
                    }

                    arduino::writeDigital(_triggerPin, true);
                    _attemptStartUs = arduino::micros();
                    _state = State::TriggerHigh;
                    return {CaptureStatus::None, 0};
                }

                // The same deadline covers TRIG and both edges. It wins at equality.
                if (elapsedUs >= TIMEOUT_US)
                {
                    if (_state == State::TriggerHigh)
                        arduino::writeDigital(_triggerPin, false);

                    const CaptureStatus status = _state == State::WaitingForFall
                        ? CaptureStatus::FallTimeout
                        : CaptureStatus::RiseTimeout;
                    _state = State::Idle;
                    return {status, 0};
                }

                if (_state == State::TriggerHigh)
                {
                    if (elapsedUs >= TRIGGER_US)
                    {
                        arduino::writeDigital(_triggerPin, false);
                        _state = State::WaitingForRise;
                    }
                    return {CaptureStatus::None, 0};
                }

                const bool high = arduino::readDigital(_echoPin);
                if (_state == State::WaitingForRise)
                {
                    if (high)
                    {
                        _riseUs = nowUs;
                        _state = State::WaitingForFall;
                    }
                    return {CaptureStatus::None, 0};
                }

                if (high)
                    return {CaptureStatus::None, 0};

                _state = State::Idle;
                return {CaptureStatus::Captured, static_cast<uint16_t>(nowUs - _riseUs)};
            }
        } // detail
    } // picosonic
} // makerslln
