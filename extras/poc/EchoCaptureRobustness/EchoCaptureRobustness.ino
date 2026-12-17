/**
 * @file EchoCaptureRobustness.ino
 * @brief Tests cooperative echo capture and recovery on one classic Nano.
 *
 * Disconnect the HC-SR04 before wiring D7 through 1 kOhm to D2. Leave D4
 * unconnected. The generator observes D4 and drives D7 on its own schedule.
 * Three 100-attempt batches and one 20-attempt R3 batch run automatically.
 * Read the CSV history at 115200 baud. Serial output occurs between batches
 * and after R3 only. No reset or reinitialization is needed after a fault.
 */
#include <Arduino.h>

namespace
{
    constexpr uint8_t TRIG = 4; ///< Trigger output, also read back by the observer.
    constexpr uint8_t ECHO = 2; ///< Input under test.
    constexpr uint8_t SIM = 7; ///< Simulated echo output.
    constexpr uint32_t INTERVAL_US = 100000UL; ///< Minimum interval between attempts.
    constexpr uint32_t TIMEOUT_US = 30000UL; ///< Global deadline from trigger assertion.
    constexpr uint16_t TRIGGER_US = 16; ///< Minimum trigger pulse duration.
    constexpr uint16_t NORMAL_US = 1160; ///< Nominal echo width for 20 cm.
    constexpr uint8_t MAIN_RUNS = 3; ///< Number of complete main batches.
    constexpr uint8_t MAIN_SIZE = 100; ///< Ten repetitions of the ten-slot program.
    constexpr uint8_t R3_SIZE = 20; ///< Five normal, ten busy, five normal.

    /** @brief Input program, selected by elapsed time alone. */
    enum class Stimulus : uint8_t
    {
        Normal, ///< Rise at 1 ms and send a normal pulse.
        LateFall8, ///< High from 8 to 45 ms after TRIG.
        Silent, ///< No rising edge.
        LateFall15, ///< High from 15 to 50 ms after TRIG.
        Busy ///< Already high when the attempt becomes due.
    };

    /** @brief Result recorded independently of the expected stimulus. */
    enum class Result : uint8_t
    {
        Missing, ///< No completed attempt.
        Valid, ///< Both edges captured.
        RiseTimeout, ///< Deadline reached before a rise.
        FallTimeout, ///< Deadline reached after a rise.
        Busy ///< ECHO already high before TRIG.
    };

    /** @brief One chronological record. Output events use the generator slot,
     * while capture data use the actual attempt number. */
    struct Record
    {
        uint16_t riseUs; ///< Observed rise relative to trigger, zero if absent.
        uint16_t resultUs; ///< Completion relative to trigger, zero for busy.
        uint16_t drivenUs; ///< Actual D7 high duration for a triggered pulse.
        uint8_t slipUs; ///< Excess over 100 ms, saturated at 255.
        uint8_t commands; ///< Commands to assert D4.
        uint8_t edges; ///< Independently observed rising edges on D4.
        Result result; ///< Capture outcome.
    };
    static_assert(sizeof(Record) <= 10, "Keep the history within 1000 bytes.");

    Record history[MAIN_SIZE]; ///< Reused only after sending the entire batch.
    uint8_t batch = 1; ///< Batches 1 to 3 are main runs, 4 is R3.
    uint8_t count = MAIN_SIZE; ///< Scheduled attempts in this batch.

    /** @brief Returns the programmed stimulus for a one-based slot. */
    Stimulus program(uint8_t slot)
    {
        if (batch > MAIN_RUNS)
            return slot >= 6 && slot <= 15 ? Stimulus::Busy : Stimulus::Normal;

        switch (slot % 10)
        {
            case 2: return Stimulus::LateFall8;
            case 4: return Stimulus::Silent;
            case 6: return Stimulus::LateFall15;
            case 8: return Stimulus::Busy;
            default: return Stimulus::Normal;
        }
    }

    /** @brief Checks an inclusive tolerance without unsigned subtraction underflow. */
    bool nearUs(uint32_t actual, uint32_t target, uint8_t tolerance)
    {
        return actual >= target - tolerance && actual <= target + tolerance;
    }

    /** @brief Drives D7 from an independent clock and observed D4 edges.
     * Each slot opens 20 ms before its nominal trigger. Missing or extra
     * triggers never change the program or move subsequent slots. */
    struct Generator
    {
        uint32_t slotStartUs = 0; ///< Origin of the current 100 ms slot.
        uint32_t triggerUs = 0; ///< Observed rising edge on D4.
        uint32_t highUs = 0; ///< Actual D7 assertion time.
        uint32_t busyWidthUs = 0; ///< Last continuous busy period, including all ten R3 slots.
        uint8_t slot = 0; ///< One-based slot, zero during initial quiet time.
        Stimulus input = Stimulus::Normal; ///< Selected independently of capture.
        bool pending = false; ///< A triggered response is in progress.
        bool high = false; ///< Current D7 level.
        bool previousTrig = false; ///< Last D4 sample.
        bool fault = false; ///< Wiring, schedule or stimulus error.
        uint8_t busyPeriods = 0; ///< Number of uninterrupted busy periods.

        /** @brief Drives D7, checks D2 and returns the timestamp immediately after the write. */
        uint32_t drive(bool level)
        {
            digitalWrite(SIM, level ? HIGH : LOW);
            const uint32_t edgeUs = micros();
            high = level;
            if (level)
                highUs = edgeUs;
            if ((digitalRead(ECHO) == HIGH) != level)
                fault = true;
            return edgeUs;
        }

        /** @brief Advances the fixed schedule and stops 80 ms after the last due time. */
        bool tick()
        {
            const uint32_t now = micros();
            if (now - slotStartUs >= 100000UL)
            {
                slotStartUs += 100000UL;
                if (pending || now - slotStartUs > 100)
                    fault = true;
                pending = false;
                if (++slot > count)
                    return false;

                input = program(slot);
                if (input == Stimulus::Busy && !high)
                {
                    ++busyPeriods;
                    drive(true);
                }
                else if (input != Stimulus::Busy && high)
                {
                    fault = true;
                    drive(false);
                }
                return true;
            }

            if (input == Stimulus::Busy && high)
            {
                if (digitalRead(ECHO) != HIGH)
                    fault = true;
                // R3 holds a single continuous high across slots 6 through 15.
                if ((batch <= MAIN_RUNS || slot == 15) && now - slotStartUs >= 60000UL)
                {
                    busyWidthUs = drive(false) - highUs;
                    const uint32_t target = batch <= MAIN_RUNS ? 60000UL : 960000UL;
                    if (!nearUs(busyWidthUs, target, 100))
                        fault = true;
                }
                return true;
            }

            if (!pending)
                return true;

            const uint32_t elapsed = now - triggerUs;
            if (!high)
            {
                const uint16_t delayUs = input == Stimulus::Normal ? 1000 :
                                         input == Stimulus::LateFall8 ? 8000 : 15000;
                if (elapsed >= delayUs)
                {
                    drive(true);
                    if (!nearUs(highUs - triggerUs, delayUs, 100))
                        fault = true;
                }
                return true;
            }

            const uint16_t releaseUs = input == Stimulus::LateFall8 ? 45000 : 50000;
            if (input == Stimulus::Normal ? now - highUs < NORMAL_US : elapsed < releaseUs)
                return true;

            const uint32_t endUs = drive(false);
            const uint32_t width = endUs - highUs;
            history[slot - 1].drivenUs = static_cast<uint16_t>(width);
            if (input == Stimulus::Normal ? !nearUs(width, NORMAL_US, 40) :
                                           !nearUs(endUs - triggerUs, releaseUs, 100))
                fault = true;
            pending = false;
            return true;
        }

        /** @brief Samples D4 after every capture step, including busy slots. */
        void observeTrigger()
        {
            const bool level = digitalRead(TRIG) == HIGH;
            const bool rising = level && !previousTrig;
            previousTrig = level;
            if (!rising)
                return;
            if (!slot)
            {
                fault = true;
                return;
            }
            ++history[slot - 1].edges;
            if (pending)
            {
                fault = true;
                return;
            }
            triggerUs = micros();
            pending = input != Stimulus::Busy && input != Stimulus::Silent;
        }
    };

    Generator generator; ///< Independent driver and TRIG observer.

    /** @brief Instruments all trigger assertions, even if D4 is lowered in the same step. */
    void assertTrigger()
    {
        digitalWrite(TRIG, HIGH);
        if (generator.slot)
            ++history[generator.slot - 1].commands;
        else
            generator.fault = true;
    }

    /** @brief Same cooperative phases as EchoCapture, with a timed external stop. */
    enum class State : uint8_t
    {
        Idle, ///< Waiting for the next attempt.
        TriggerHigh, ///< Holding TRIG high.
        WaitingForRise, ///< Waiting for the first high sample.
        WaitingForFall ///< Waiting for the first low sample after a rise.
    };

    State state = State::Idle; ///< Capture phase.
    uint32_t attemptStartUs = 0; ///< Initial wait or last attempt origin.
    uint32_t previousReadUs = 0; ///< Last active ECHO poll.
    uint32_t maxGapUs = 0; ///< Largest gap within an active capture.
    bool hasPreviousRead = false; ///< Excludes gaps between attempts.
    uint8_t attempts = 0; ///< Actual attempts, including skipped triggers.

    /** @brief Advances the original capture logic without reading the test program. */
    void pollSensor()
    {
        const uint32_t now = micros();
        const uint32_t elapsed = now - attemptStartUs;
        if (state == State::Idle)
        {
            if (elapsed < INTERVAL_US || attempts == count)
                return;

            Record& record = history[attempts++];
            if (digitalRead(ECHO) == HIGH)
            {
                attemptStartUs = now;
                record.result = Result::Busy;
            }
            else
            {
                assertTrigger();
                attemptStartUs = micros();
                state = State::TriggerHigh;
            }
            const uint32_t slip = elapsed - INTERVAL_US + (attemptStartUs - now);
            record.slipUs = slip > 255 ? 255 : static_cast<uint8_t>(slip);
            return;
        }

        Record& record = history[attempts - 1];
        if (state == State::TriggerHigh)
        {
            if (elapsed < TRIGGER_US)
                return;

            digitalWrite(TRIG, LOW);
            if (elapsed >= TIMEOUT_US)
            {
                record.result = Result::RiseTimeout;
                record.resultUs = elapsed;
                state = State::Idle;
                return;
            }
            hasPreviousRead = false;
            state = State::WaitingForRise;
            return;
        }

        const bool high = digitalRead(ECHO) == HIGH;
        if (hasPreviousRead && now - previousReadUs > maxGapUs)
            maxGapUs = now - previousReadUs;
        previousReadUs = now;
        hasPreviousRead = true;

        if (elapsed >= TIMEOUT_US)
        {
            record.result = state == State::WaitingForRise ? Result::RiseTimeout : Result::FallTimeout;
            record.resultUs = elapsed;
            state = State::Idle;
            return;
        }
        if (state == State::WaitingForRise)
        {
            if (high)
            {
                record.riseUs = elapsed;
                state = State::WaitingForFall;
            }
            return;
        }
        if (high)
            return;

        record.result = Result::Valid;
        record.resultUs = elapsed;
        state = State::Idle;
    }

    /** @brief Returns the expected classification without controlling acquisition. */
    Result expected(Stimulus input)
    {
        switch (input)
        {
            case Stimulus::Normal: return Result::Valid;
            case Stimulus::Busy: return Result::Busy;
            case Stimulus::Silent: return Result::RiseTimeout;
            default: return Result::FallTimeout;
        }
    }

    /** @brief Prints the scenario associated with the scheduled slot. */
    void printScenario(Stimulus input)
    {
        if (batch > MAIN_RUNS)
            Serial.print(F("R3"));
        else if (input == Stimulus::Normal)
            Serial.print(F("R0"));
        else if (input == Stimulus::LateFall8)
            Serial.print(F("R1"));
        else if (input == Stimulus::Silent)
            Serial.print(F("R2.1"));
        else if (input == Stimulus::LateFall15)
            Serial.print(F("R2.2"));
        else
            Serial.print(F("R2.3"));
    }

    /** @brief Prints a classification as one CSV field. */
    void printResult(Result result)
    {
        switch (result)
        {
            case Result::Valid: Serial.print(F("Valid")); break;
            case Result::RiseTimeout: Serial.print(F("RiseTimeout")); break;
            case Result::FallTimeout: Serial.print(F("FallTimeout")); break;
            case Result::Busy: Serial.print(F("Busy")); break;
            default: Serial.print(F("Missing")); break;
        }
    }

    /** @brief Checks rise timing and the global deadline relative to TRIG. */
    bool timingOk(const Record& record, Stimulus input)
    {
        if (record.slipUs > 100)
            return false;
        if (input == Stimulus::Busy)
            return record.riseUs == 0 && record.resultUs == 0;
        if (input == Stimulus::Normal)
            return nearUs(record.riseUs, 1000, 100);

        const uint16_t rise = input == Stimulus::LateFall8 ? 8000 : 15000;
        const bool riseOk = input == Stimulus::Silent ? record.riseUs == 0 :
                                                      nearUs(record.riseUs, rise, 100);
        return riseOk && record.resultUs >= 30000 && record.resultUs <= 30100;
    }

    /** @brief Rounds a measured round trip to the nearest whole centimeter. */
    uint16_t centimeters(uint16_t width)
    {
        return (width + 29U) / 58U;
    }

    /** @brief Checks rounding independently using the half-open interval for each cm. */
    bool roundingOk(uint16_t width, uint16_t cm)
    {
        const int32_t residual = static_cast<int32_t>(width) - 58L * cm;
        return residual >= -29 && residual < 29;
    }

    /** @brief Prints a comma followed by an unsigned CSV field. */
    void field(uint32_t value)
    {
        Serial.print(',');
        Serial.print(value);
    }

    /** @brief Checks each chronological result and the first normal slot after each fault. */
    void report()
    {
        Serial.begin(115200);
        Serial.print(F("Batch,"));
        Serial.println(batch);
        Serial.println(F("Attempt,Scenario,Expected,Actual,Commands,Edges,SlipUs,RiseUs,ResultUs,DrivenUs,WidthUs,Cm,WidthOK,RoundingOK,TimingOK,Pass"));
        uint16_t commands = 0;
        uint16_t edges = 0;
        uint16_t forbiddenCommands = 0;
        uint16_t forbiddenEdges = 0;
        uint8_t totals[5] = {};
        uint8_t failures = 0;
        uint8_t recoveries = 0;
        bool recovering = false;
        bool faultsOk = true;
        for (uint8_t i = 0; i < count; ++i)
        {
            const Record& r = history[i];
            const Stimulus input = program(i + 1);
            const Result wanted = expected(input);
            ++totals[static_cast<uint8_t>(r.result)];
            commands += r.commands;
            edges += r.edges;
            const uint8_t triggers = input == Stimulus::Busy ? 0 : 1;
            if (!triggers)
            {
                forbiddenCommands += r.commands;
                forbiddenEdges += r.edges;
            }

            const uint16_t width = r.result == Result::Valid ? r.resultUs - r.riseUs : 0;
            const uint16_t cm = centimeters(width);
            const bool widthOk = input != Stimulus::Normal ||
                                 (nearUs(r.drivenUs, NORMAL_US, 40) && nearUs(width, NORMAL_US, 40));
            const bool rounded = roundingOk(width, cm);
            const bool timed = timingOk(r, input);
            const bool pass = r.result == wanted && r.commands == triggers && r.edges == triggers &&
                              widthOk && rounded && timed;
            if (!pass)
                ++failures;

            if (wanted != Result::Valid)
            {
                recovering = true;
                faultsOk = faultsOk && pass;
            }
            else if (recovering)
            {
                if (faultsOk && pass)
                    ++recoveries;
                recovering = false;
                faultsOk = true;
            }

            Serial.print(i + 1);
            Serial.print(',');
            printScenario(input);
            Serial.print(',');
            printResult(wanted);
            Serial.print(',');
            printResult(r.result);
            field(r.commands);
            field(r.edges);
            field(r.slipUs);
            field(r.riseUs);
            field(r.resultUs);
            field(r.drivenUs);
            field(width);
            field(cm);
            if (input == Stimulus::Normal)
                field(widthOk);
            else
                Serial.print(',');
            if (r.result == Result::Valid)
                field(rounded);
            else
                Serial.print(',');
            field(timed);
            field(pass);
            Serial.println();
        }

        const bool persistent = batch > MAIN_RUNS;
        const uint8_t target = persistent ? 10 : 90;
        const bool ok = attempts == count && state == State::Idle && !generator.fault &&
                        !generator.high && !generator.previousTrig && failures == 0 &&
                        commands == target && edges == target &&
                        forbiddenCommands == 0 && forbiddenEdges == 0 &&
                        totals[static_cast<uint8_t>(Result::Valid)] == (persistent ? 10 : 60) &&
                        totals[static_cast<uint8_t>(Result::RiseTimeout)] == (persistent ? 0 : 10) &&
                        totals[static_cast<uint8_t>(Result::FallTimeout)] == (persistent ? 0 : 20) &&
                        totals[static_cast<uint8_t>(Result::Busy)] == 10 &&
                        recoveries == (persistent ? 1 : 40) &&
                        generator.busyPeriods == (persistent ? 1 : 10) && maxGapUs <= 50;
        Serial.println(F("Attempts,Valid,RiseTimeout,FallTimeout,Busy,Commands,Edges,ForbiddenCommands,ForbiddenEdges,BusyPeriods,LastBusyUs,Recoveries,FailedRows,GeneratorFault,MaxGapUs,Pass"));
        Serial.print(attempts);
        for (uint8_t i = 1; i <= 4; ++i)
            field(totals[i]);
        field(commands);
        field(edges);
        field(forbiddenCommands);
        field(forbiddenEdges);
        field(generator.busyPeriods);
        field(generator.busyWidthUs);
        field(recoveries);
        field(failures);
        field(generator.fault);
        field(maxGapUs);
        field(ok);
        Serial.println();
        Serial.println(F("End batch"));
        Serial.end();
    }

    /** @brief Starts a new schedule only after the previous report has drained. */
    void startBatch()
    {
        count = batch <= MAIN_RUNS ? MAIN_SIZE : R3_SIZE;
        for (Record& record : history)
            record = {};
        generator = {};
        attempts = 0;
        maxGapUs = 0;
        attemptStartUs = micros();
        generator.slotStartUs = attemptStartUs - 20000UL;
    }
}

/** @brief Configures the loopback once, before the first quiet interval. */
void setup()
{
    pinMode(ECHO, INPUT);
    digitalWrite(TRIG, LOW);
    digitalWrite(SIM, LOW);
    pinMode(TRIG, OUTPUT);
    pinMode(SIM, OUTPUT);
    startBatch();
}

/** @brief Interleaves signal generation, capture and observation until all four batches finish. */
void loop()
{
    if (batch > MAIN_RUNS + 1)
        return;

    if (generator.tick())
    {
        pollSensor();
        generator.observeTrigger();
        return;
    }

    report();
    if (state != State::Idle || generator.high || generator.previousTrig)
    {
        // A stuck machine must never seed a new batch with stale timestamps.
        digitalWrite(TRIG, LOW);
        digitalWrite(SIM, LOW);
        batch = MAIN_RUNS + 2;
        return;
    }
    ++batch;
    if (batch <= MAIN_RUNS + 1)
        startBatch();
}
