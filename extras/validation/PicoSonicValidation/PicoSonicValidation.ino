/**
 * @file PicoSonicValidation.ino
 * @brief Records one batch through the public PicoSonic API on a classic Nano.
 *
 * Fixed, Intervals and Restart use an HC-SR04 on D4 (TRIG) and D2 (ECHO).
 * For Faults and Persistent, disconnect the sensor first and connect D7
 * through 1 kOhm to D2. Only PicoSonic drives D4. The generator observes it.
 * Select a run with -DPICOSONIC_RUN=Faults, for example. Reset to repeat.
 * All timestamps are in microseconds. Serial output starts after acquisition.
 */

#include <Arduino.h>
#include <PicoSonic.h>
#include <math.h>

#ifndef PICOSONIC_RUN
#define PICOSONIC_RUN Fixed
#endif

namespace
{
    using makerslln::picosonic::Measurement;
    using makerslln::picosonic::MeasurementStatus;
    using makerslln::picosonic::PicoSonic;

    /** @brief Selects the experiment at compile time. */
    enum class Run { Fixed, Intervals, Restart, Faults, Persistent };
    constexpr Run RUN = Run::PICOSONIC_RUN; ///< Selected experiment.
    constexpr bool SIMULATED = RUN == Run::Faults || RUN == Run::Persistent; ///< Use D7.
    constexpr uint8_t COUNT = RUN == Run::Persistent ? 20 : 100; ///< Expected publications.
    constexpr uint8_t TRIG = 4; ///< Sensor trigger output owned by PicoSonic.
    constexpr uint8_t ECHO = 2; ///< Sensor input owned by PicoSonic.
    constexpr uint8_t SIM = 7; ///< Independent stimulus output for simulated runs only.
    PicoSonic sensor(TRIG, ECHO); ///< Public interface under test.

    /** @brief Preserves the order and contents of actual publications. */
    struct Publication
    {
        uint32_t timeUs; ///< Time of return from sync(), relative to the first begin().
        uint16_t cm; ///< Published distance, including zero on error.
        MeasurementStatus status; ///< Status returned by the library.
    };

    Publication history[COUNT]; ///< Buffered until acquisition stops.
    uint8_t count = 0; ///< Number of buffered publications.
    uint32_t originUs = 0; ///< Batch time origin.
    uint32_t restartUs = 0; ///< Return time of the second begin(), relative to origin.
    bool restartPending = false; ///< A Pending result was observed after the second begin().
    uint32_t previousUs = 0; ///< Previous sync() entry timestamp.
    uint32_t maxGapUs = 0; ///< Largest entry-to-entry interval.
    uint32_t maxOrdinaryGapUs = 0; ///< Largest gap after a call without a publication.
    uint32_t maxSyncUs = 0; ///< Largest bracketed sync() duration.
    uint32_t clockCostUs = 0; ///< Largest of 100 back-to-back micros() differences.
    bool first = true; ///< No preceding call on the first iteration.
    bool afterUpdate = false; ///< Identifies gaps that include publication handling.
    bool finished = false; ///< Prevents another acquisition after reporting.
    bool contractError = false; ///< Unexpected status, distance or retained result.
    Measurement previous; ///< Expected retained result between publications.
    const char* error = nullptr; ///< Configuration failure or acquisition guard.

    /** @brief Returns the requested interval for a one-based publication number. */
    uint16_t intervalFor(uint8_t index)
    {
        if (RUN == Run::Intervals && index > 25 && index <= 50)
            return 150;
        if (RUN == Run::Intervals && index > 50 && index <= 75)
            return 61;
        return 100;
    }

    /** @brief Selects the physical input independently of any library result. */
    enum class Input : uint8_t { Normal, Late8, Silent, Late15, Busy };

    /** @brief Replays the slot sequence of EchoCaptureRobustness. */
    Input inputFor(uint8_t index)
    {
        if (RUN == Run::Persistent)
            return index >= 6 && index <= 15 ? Input::Busy : Input::Normal;
        switch (index % 10)
        {
            case 2: return Input::Late8;
            case 4: return Input::Silent;
            case 6: return Input::Late15;
            case 8: return Input::Busy;
            default: return Input::Normal;
        }
    }

    /** @brief Observations indexed by stimulus slot, independently of publication order. */
    struct Trace
    {
        uint16_t triggerUs; ///< First D4 rise relative to slot opening, 20 ms before due time.
        uint8_t edges; ///< Observed D4 rising edges.
    };

    Trace trace[SIMULATED ? COUNT : 1] = {}; ///< Independent stimulus history.
    uint8_t slot = 0; ///< One-based stimulus index, zero before the first slot.
    uint32_t nextSlotUs = 80000UL; ///< First slot opens 20 ms before the first attempt.
    uint32_t highUs = 0; ///< Actual time of the latest D7 assertion.
    uint32_t busyUs = 0; ///< Duration of the last continuous busy period.
    uint16_t minDrivenUs = UINT16_MAX; ///< Shortest normal D7 pulse.
    uint16_t maxDrivenUs = 0; ///< Longest normal D7 pulse.
    bool high = false; ///< Current D7 level.
    bool lastTrigger = false; ///< Previous D4 sample.
    bool sent = false; ///< At most one response per slot.
    Input input = Input::Normal; ///< Selected stimulus.
    bool stimulusError = false; ///< A late slot or malformed response was observed.

    /** @brief Drives only D7 and timestamps the output change. */
    uint32_t drive(bool level)
    {
        digitalWrite(SIM, level ? HIGH : LOW);
        high = level;
        return micros() - originUs;
    }

    /** @brief Advances the independent clock program without consulting sync() results. */
    void stimulate(uint32_t now)
    {
        if (now >= nextSlotUs && slot < COUNT)
        {
            if (now - nextSlotUs > 100)
                stimulusError = true;
            nextSlotUs += 100000UL;
            input = inputFor(++slot);
            sent = false;
            if (high && input != Input::Busy)
            {
                stimulusError = true;
                drive(false);
            }
        }
        if (!slot)
            return;

        const uint32_t offset = now - (nextSlotUs - 100000UL);
        Trace& sample = trace[slot - 1];
        const bool triggered = digitalRead(TRIG) == HIGH;
        if (triggered && !lastTrigger)
        {
            if (++sample.edges == 1)
                sample.triggerUs = static_cast<uint16_t>(offset);
            if (offset >= 60000UL)
                stimulusError = true;
        }
        lastTrigger = triggered;

        if (input == Input::Busy)
        {
            if (!high && !sent)
                highUs = drive(true);
            sent = true;
            if (high && offset >= 60000UL && (RUN != Run::Persistent || slot == 15))
            {
                busyUs = drive(false) - highUs;
                const uint32_t expected = RUN == Run::Persistent ? 960000UL : 60000UL;
                if (busyUs < expected - 100 || busyUs > expected + 100)
                    stimulusError = true;
            }
            return;
        }
        if (!sample.edges || input == Input::Silent)
            return;

        const uint32_t triggerTime = nextSlotUs - 100000UL + sample.triggerUs;
        const uint32_t age = now - triggerTime;
        // Schedule both edges from the same observation to avoid accumulating polling delays.
        const uint16_t rise = input == Input::Normal ? 1000 : input == Input::Late8 ? 8000 : 15000;
        const uint16_t fall = input == Input::Normal ? 2160 : input == Input::Late8 ? 45000 : 50000;
        if (!sent && age >= rise)
        {
            highUs = drive(true);
            sent = true;
            if (highUs - triggerTime - rise > 100)
                stimulusError = true;
        }
        else if (high && age >= fall)
        {
            const uint32_t endUs = drive(false);
            if (endUs - triggerTime - fall > 100)
                stimulusError = true;
            const uint32_t width = endUs - highUs;
            if (input == Input::Normal)
            {
                if (width < minDrivenUs)
                    minDrivenUs = width;
                if (width > maxDrivenUs)
                    maxDrivenUs = width;
                if (width < 1120 || width > 1200)
                    stimulusError = true;
            }
        }
    }

    /** @brief Checks public results and performs the selected configuration changes. */
    void record(const Measurement& result, uint32_t timeUs)
    {
        if (!result.updated)
        {
            if (result.status != previous.status || result.distanceCm != previous.distanceCm)
                contractError = true;
            if (RUN == Run::Restart && count == 50 && result.status == MeasurementStatus::Pending)
                restartPending = true;
            return;
        }
        if (result.status == MeasurementStatus::Pending ||
            (result.status == MeasurementStatus::Valid) != (result.distanceCm != 0))
            contractError = true;
        if (count == COUNT)
        {
            error = "Extra publication";
            return;
        }
        history[count++] = {timeUs, result.distanceCm, result.status};
        if (RUN == Run::Intervals && count % 25 == 0 && count < COUNT)
        {
            const uint16_t interval = intervalFor(count + 1);
            error = sensor.setInterval(interval);
            if (!error && sensor.getInterval() != interval)
                error = "Interval mismatch";
        }
        if (RUN == Run::Restart && count == 50)
        {
            error = sensor.begin();
            restartUs = micros() - originUs;
            previous = Measurement{};
            if (!error && sensor.getInterval() != 100)
                error = "Restart interval mismatch";
            return;
        }
        previous = result;
    }

    /** @brief Writes a numeric CSV field followed by a separator. */
    void field(uint32_t value)
    {
        Serial.print(value);
        Serial.print(',');
    }

    /** @brief Prints the chronological CSV and statistics after polling has stopped. */
    void report()
    {
        Serial.begin(115200);
        Serial.print(F("Run,"));
        Serial.println(RUN == Run::Fixed ? F("Fixed") : RUN == Run::Intervals ? F("Intervals") :
                       RUN == Run::Restart ? F("Restart") : RUN == Run::Faults ? F("Faults") : F("Persistent"));
        Serial.println(F("Index,IntervalMs,PublishedUs,DeltaUs,Status,Cm"));
        uint8_t valid = 0;
        uint8_t invalid = 0;
        uint8_t repeated = 0;
        uint16_t minimum = UINT16_MAX;
        uint16_t maximum = 0;
        float mean = 0;
        float sumSquares = 0;
        for (uint8_t i = 0; i < count; ++i)
        {
            const Publication& p = history[i];
            const bool ok = p.status == MeasurementStatus::Valid;
            field(i + 1);
            field(intervalFor(i + 1));
            field(p.timeUs);
            if (i)
                Serial.print(p.timeUs - history[i - 1].timeUs);
            Serial.print(',');
            Serial.print(ok ? F("Valid") : p.status == MeasurementStatus::Invalid ? F("Invalid") : F("Pending"));
            Serial.print(',');
            Serial.println(p.cm);
            if (!ok)
            {
                if (p.status == MeasurementStatus::Invalid)
                    ++invalid;
                continue;
            }
            if (i && history[i - 1].status == MeasurementStatus::Valid &&
                history[i - 1].cm == p.cm && !(RUN == Run::Restart && i == 50))
                ++repeated;
            if (p.cm < minimum)
                minimum = p.cm;
            if (p.cm > maximum)
                maximum = p.cm;
            const float delta = p.cm - mean;
            ++valid;
            mean += delta / valid;
            sumSquares += delta * (p.cm - mean);
        }
        Serial.println(F("Published,Valid,Invalid,EqualValidPairs,ContractError,RestartUs,RestartPending"));
        field(count);
        field(valid);
        field(invalid);
        field(repeated);
        field(contractError);
        field(restartUs);
        Serial.println(restartPending);
        Serial.println(F("MinCm,MeanCm,MaxCm,PopulationStdDevCm"));
        if (valid)
        {
            field(minimum);
            Serial.print(mean, 3);
            Serial.print(',');
            field(maximum);
            Serial.println(sqrt(sumSquares / valid), 3);
        }
        else
            Serial.println(F("NA,NA,NA,NA"));
        Serial.println(F("MaxSyncUs,MaxStartGapUs,MaxGapAfterNoUpdateUs,MaxClockPairUs"));
        field(maxSyncUs);
        field(maxGapUs);
        field(maxOrdinaryGapUs);
        Serial.println(clockCostUs);
        if (SIMULATED)
        {
            Serial.println(F("Slot,Input,TrigEdges,TriggerFromSlotUs"));
            for (uint8_t i = 0; i < slot; ++i)
            {
                const Input kind = inputFor(i + 1);
                field(i + 1);
                Serial.print(kind == Input::Normal ? F("Normal") : kind == Input::Silent ? F("Silent") :
                             kind == Input::Busy ? F("Busy") : kind == Input::Late8 ? F("Late8") : F("Late15"));
                Serial.print(',');
                field(trace[i].edges);
                Serial.println(trace[i].triggerUs);
            }
            Serial.println(F("MinNormalUs,MaxNormalUs,LastBusyUs,StimulusError"));
            field(maxDrivenUs ? minDrivenUs : 0);
            field(maxDrivenUs);
            field(busyUs);
            Serial.println(stimulusError);
        }
        if (error)
            Serial.println(error);
        Serial.println(F("END"));
    }
}

/** @brief Measures the clock baseline and initializes one acquisition. */
void setup()
{
    if (SIMULATED)
    {
        digitalWrite(SIM, LOW);
        pinMode(SIM, OUTPUT);
    }
    for (uint8_t i = 0; i < 100; ++i)
    {
        const uint32_t start = micros();
        const uint32_t elapsed = micros() - start;
        if (elapsed > clockCostUs)
            clockCostUs = elapsed;
    }
    originUs = micros();
    error = sensor.begin(100);
    if (!error && sensor.getInterval() != 100)
        error = "Initial interval mismatch";
}

/** @brief Times one sync() call per pass and bounds even a run with no results. */
void loop()
{
    if (finished)
        return;
    if (error)
    {
        finished = true;
        report();
        return;
    }
    if (SIMULATED)
        stimulate(micros() - originUs);

    const uint32_t start = micros();
    const Measurement result = sensor.sync();
    const uint32_t end = micros();
    const uint32_t duration = end - start;
    if (duration > maxSyncUs)
        maxSyncUs = duration;
    if (!first)
    {
        const uint32_t gap = start - previousUs;
        if (gap > maxGapUs)
            maxGapUs = gap;
        if (!afterUpdate && gap > maxOrdinaryGapUs)
            maxOrdinaryGapUs = gap;
    }
    first = false;
    afterUpdate = result.updated;
    previousUs = start;
    const uint32_t elapsed = end - originUs;
    record(result, elapsed);
    const bool complete = SIMULATED ? slot == COUNT && elapsed >= nextSlotUs : count == COUNT;
    if (error || complete || elapsed >= 15000000UL)
    {
        if (!error && count != COUNT)
            error = "Incomplete run";
        if (SIMULATED && high)
            drive(false);
        finished = true;
        report();
    }
}
