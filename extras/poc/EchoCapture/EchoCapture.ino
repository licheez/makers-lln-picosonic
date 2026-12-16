/**
 * @file EchoCapture.ino
 * @brief Measures HC-SR04 echo widths and cooperative polling gaps on a Nano.
 *
 * Connect VCC to 5V, GND to GND, TRIG to D4 and ECHO to D2. Open the serial
 * monitor at 115200 baud and reset the board to start a batch. Keep the
 * target still. The sketch prints one report after 100 attempts, then stops.
 *
 * The first attempt starts after one interval. Each trigger starts a single
 * timeout covering both edges. Unsigned time differences handle micros()
 * rollover. No other libraries or capture interrupts are required.
 */

namespace
{
    constexpr uint8_t TRIGGER_PIN = 4; ///< HC-SR04 trigger output.
    constexpr uint8_t ECHO_PIN = 2; ///< HC-SR04 echo input, polled as a digital pin.
    constexpr uint8_t ATTEMPT_COUNT = 100; ///< Number of scheduled attempts per batch.
    constexpr uint32_t INTERVAL_US = 100000UL; ///< Minimum interval between attempts.
    constexpr uint32_t TIMEOUT_US = 30000UL; ///< Global deadline measured from trigger assertion.
    constexpr uint32_t TRIGGER_US = 16; ///< Allow for the Nano's 4 us clock steps above the 10 us minimum.
    constexpr uint16_t US_PER_CM = 58; ///< Nominal round-trip time per centimeter.

    /** @brief Tracks the current phase of a single cooperative acquisition. */
    enum class State : uint8_t
    {
        Idle, ///< Wait until the next attempt is due.
        TriggerHigh, ///< Hold TRIG high without waiting in place.
        WaitingForRise, ///< Look for the first high ECHO sample.
        WaitingForFall, ///< Look for the first low sample after the rise.
        Finished ///< The batch has been reported.
    };

    State state = State::Idle; ///< Current acquisition phase.
    uint32_t attemptStartUs = 0; ///< Start of the last attempt or initial wait.
    uint32_t riseUs = 0; ///< Time of the first high sample in this attempt.
    uint32_t previousReadUs = 0; ///< Timestamp of the preceding active ECHO poll.
    bool hasPreviousRead = false; ///< False until the first poll of each echo.

    uint8_t attempts = 0; ///< Scheduled attempts, including those skipped on a busy line.
    uint8_t busy = 0; ///< Attempts skipped because ECHO was already high.
    uint8_t riseTimeouts = 0; ///< Attempts that expired before a rise was observed.
    uint8_t fallTimeouts = 0; ///< Attempts that expired after a rise was observed.
    uint8_t captured = 0; ///< Complete pulses observed before the deadline.
    uint32_t maxGapUs = 0; ///< Largest gap between consecutive polls within one capture.
    uint32_t minWidthUs = TIMEOUT_US; ///< Shortest complete pulse.
    uint32_t maxWidthUs = 0; ///< Longest complete pulse.
    uint32_t totalWidthUs = 0; ///< Sum of complete pulse widths for the batch.

    /** @brief Prints the batch summary once acquisition has stopped. */
    void report()
    {
        Serial.begin(115200);
        Serial.print(F("Attempts: "));
        Serial.println(attempts);
        Serial.print(F("Captured pulses: "));
        Serial.println(captured);
        Serial.print(F("ECHO high before trigger: "));
        Serial.println(busy);
        Serial.print(F("Rise timeouts: "));
        Serial.println(riseTimeouts);
        Serial.print(F("Fall timeouts: "));
        Serial.println(fallTimeouts);
        Serial.print(F("Max ECHO polling gap (us): "));
        if (maxGapUs > 0)
            Serial.println(maxGapUs);
        else
            Serial.println(F("n/a"));

        if (captured == 0)
            return;

        const uint32_t distanceDivisor = static_cast<uint32_t>(captured) * US_PER_CM;
        Serial.print(F("Pulse width min/mean/max (us): "));
        Serial.print(minWidthUs);
        Serial.print(F(" / "));
        Serial.print((totalWidthUs + captured / 2) / captured);
        Serial.print(F(" / "));
        Serial.println(maxWidthUs);
        Serial.print(F("Mean distance (cm, rounded): "));
        Serial.println((totalWidthUs + distanceDivisor / 2) / distanceDivisor);
    }

    /** @brief Advances the state machine by one step without waiting for an edge. */
    void pollSensor()
    {
        const uint32_t nowUs = micros();
        const uint32_t elapsedUs = nowUs - attemptStartUs;
        if (state == State::Idle)
        {
            if (elapsedUs < INTERVAL_US)
                return;

            ++attempts;
            if (digitalRead(ECHO_PIN) == HIGH)
            {
                ++busy;
                attemptStartUs = nowUs;
                return;
            }

            digitalWrite(TRIGGER_PIN, HIGH);
            attemptStartUs = micros();
            state = State::TriggerHigh;
            return;
        }

        if (state == State::TriggerHigh)
        {
            if (elapsedUs < TRIGGER_US)
                return;

            digitalWrite(TRIGGER_PIN, LOW);
            if (elapsedUs >= TIMEOUT_US)
            {
                ++riseTimeouts;
                state = State::Idle;
                return;
            }
            hasPreviousRead = false;
            state = State::WaitingForRise;
            return;
        }

        const bool high = digitalRead(ECHO_PIN) == HIGH;
        if (hasPreviousRead)
        {
            const uint32_t gapUs = nowUs - previousReadUs;
            if (gapUs > maxGapUs)
                maxGapUs = gapUs;
        }
        previousReadUs = nowUs;
        hasPreviousRead = true;

        if (elapsedUs >= TIMEOUT_US)
        {
            if (state == State::WaitingForRise)
                ++riseTimeouts;
            else
                ++fallTimeouts;
            state = State::Idle;
            return;
        }

        if (state == State::WaitingForRise)
        {
            if (high)
            {
                riseUs = nowUs;
                state = State::WaitingForFall;
            }
            return;
        }

        if (high)
            return;

        const uint32_t widthUs = nowUs - riseUs;
        ++captured;
        totalWidthUs += widthUs;
        if (widthUs < minWidthUs)
            minWidthUs = widthUs;
        if (widthUs > maxWidthUs)
            maxWidthUs = widthUs;
        state = State::Idle;
    }
}

/** @brief Sets the trigger low and starts the initial quiet interval. */
void setup()
{
    pinMode(TRIGGER_PIN, OUTPUT);
    digitalWrite(TRIGGER_PIN, LOW);
    pinMode(ECHO_PIN, INPUT);
    attemptStartUs = micros();
}

/** @brief Polls the sensor until the last attempt has completed, then reports once. */
void loop()
{
    if (state == State::Finished)
        return;

    pollSensor();
    if (attempts == ATTEMPT_COUNT && state == State::Idle)
    {
        state = State::Finished;
        report();
    }
}
