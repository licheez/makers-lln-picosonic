/**
 * @file AudioTiming.ino
 * @brief Measures PicoSound timing on a classic Nano with a MAX4466 on A0.
 *
 * Use the regular PicoSound library. Connect the common-cathode RGB LED to
 * D9, D10 and D11 through individual 220 ohm resistors, as in NanoValidation.
 * Reset with a steady sound source. Open the serial monitor at 115200 baud.
 * After 100 ms of startup, each workload runs for 10 s with light counters
 * and 10 s with full timing. The report follows all six runs.
 *
 * For the separate ADC diagnostic, define AUDIO_TIMING_ADC and use the same
 * temporary PicoSound copy without ArduinoAdapter.cpp as NanoValidation.
 * That build reports the first conversion and 4000 subsequent conversions.
 * Neither build uses the ultrasonic sensor or melody player.
 */

#include <PicoSound.h>

#ifdef AUDIO_TIMING_ADC
#include <infrastructure/ArduinoAdapter.h>
#endif

namespace
{
    makerslln::picosound::PicoSoundProcessor processor(A0); ///< Microphone processor under test.
    bool finished = false; ///< Prevents further samples or reports after the batch.

    /** @brief Accumulates microsecond durations without dividing in the measured loop. */
    struct Durations
    {
        uint32_t count = 0; ///< Number of observations.
        uint32_t total = 0; ///< Sum in microseconds, bounded by the run length.
        uint32_t shortest = UINT32_MAX; ///< Minimum observed duration.
        uint32_t longest = 0; ///< Maximum observed duration.

        /** @brief Records one elapsed time in microseconds. */
        void add(uint32_t us)
        {
            ++count;
            total += us;
            if (us < shortest)
                shortest = us;
            if (us > longest)
                longest = us;
        }

        /** @brief Prints the observation count and min/mean/max after acquisition. */
        void print() const
        {
            Serial.print(count);
            if (count == 0)
            {
                Serial.println(F(" n/a"));
                return;
            }
            Serial.print(' ');
            Serial.print(shortest);
            Serial.print('/');
            Serial.print(static_cast<float>(total) / count, 2);
            Serial.print('/');
            Serial.println(longest);
        }
    };

#ifdef AUDIO_TIMING_ADC
    uint32_t firstReadUs = 0; ///< First ADC conversion after reset.
    bool firstReadSeen = false; ///< True once the initial conversion has completed.
    Durations laterReads; ///< ADC conversions after the first one.
#else
    constexpr uint32_t STARTUP_US = 100000UL; ///< Initial observation period after begin().
    constexpr uint32_t RUN_US = 10000000UL; ///< Duration of each steady-state run.
    constexpr uint8_t BIN_US = 20; ///< Width of each half-open histogram bin in microseconds.
    constexpr uint8_t OPEN_BIN = 15; ///< Index of the final bin for durations of 300 us or more.
    constexpr uint8_t WORKLOADS = 3; ///< DSP, DSP with dominant bands, then DSP with bands and RGB.
    volatile uint8_t bandSink = 0; ///< Keeps the relative band calculation observable without PWM.

    /** @brief Tracks the future PicoSonic call point immediately after each audio sync(). */
    struct Cadence
    {
        uint32_t calls = 0; ///< Number of passes through the polling point.
        uint32_t previousUs = 0; ///< Previous polling point within this run.
        uint32_t maxGapUs = 0; ///< Largest interval between consecutive polling points.
        uint32_t lastWindowUs = 0; ///< Timestamp of the most recent publication.
        uint16_t windows = 0; ///< Number of calls returning updated levels.
        Durations intervals; ///< Intervals between publications in this run only.

        /** @brief Records the polling timestamp and any new audio window. */
        void record(uint32_t nowUs, bool updated)
        {
            const uint32_t gapUs = nowUs - previousUs;
            if (calls != 0 && gapUs > maxGapUs)
                maxGapUs = gapUs;
            previousUs = nowUs;
            ++calls;
            if (!updated)
                return;

            if (windows != 0)
                intervals.add(nowUs - lastWindowUs);
            lastWindowUs = nowUs;
            ++windows;
        }

        /** @brief Reports polling and publication cadence. */
        void print() const
        {
            Serial.print(F("Calls: "));
            Serial.println(calls);
            Serial.print(F("Max poll gap (us): "));
            Serial.println(maxGapUs);
            Serial.print(F("Windows: "));
            Serial.println(windows);
            Serial.print(F("Window intervals: "));
            intervals.print();
        }
    };

    /** @brief Captures the duration of every sync(), including early returns. */
    struct Profile
    {
        Durations sync; ///< All sync() durations, excluding dominant() and PWM.
        uint32_t maxPublishUs = 0; ///< Longest call that published a window.
        uint32_t maxOtherUs = 0; ///< Longest call without a publication, including ADC work.
        uint32_t bins[OPEN_BIN + 1] = {}; ///< Counts for half-open bins and the open-ended tail.

        /** @brief Records one timed call and classifies it by publication status. */
        void record(uint32_t us, bool updated)
        {
            sync.add(us);
            uint32_t& peak = updated ? maxPublishUs : maxOtherUs;
            if (us > peak)
                peak = us;
            uint8_t bin = 0;
            if (us >= BIN_US)
                bin = us >= OPEN_BIN * BIN_US ? OPEN_BIN : static_cast<uint16_t>(us) / BIN_US;
            ++bins[bin];
        }

        /** @brief Prints sync() durations and histogram counts in increasing bin order. */
        void print() const
        {
            Serial.print(F("Sync: "));
            sync.print();
            Serial.print(F("Max published/other (us): "));
            if (maxPublishUs)
                Serial.print(maxPublishUs);
            else
                Serial.print(F("n/a"));
            Serial.print('/');
            Serial.println(maxOtherUs);
            Serial.print(F("Bins:"));
            for (uint8_t i = 0; i <= OPEN_BIN; ++i)
            {
                Serial.print(' ');
                Serial.print(bins[i]);
            }
            Serial.println();
        }
    };

    Cadence cadence[1 + 2 * WORKLOADS]; ///< Startup, then light and full runs for each workload.
    Profile profiles[1 + WORKLOADS]; ///< Detailed startup and steady-state timing.
    uint8_t phase = 0; ///< Zero for startup, odd for light runs, even for full runs.
    uint32_t phaseStartUs = 0; ///< Time origin for the current phase.

    /** @brief Adds the selected application work only when a new window is available. */
    void processBands(const makerslln::picosound::SoundLevels& levels)
    {
        if (phase <= 2)
            return;

        const auto bands = levels.dominant();
        if (phase <= 4)
        {
            bandSink = bands.low ^ bands.mid ^ bands.high;
            return;
        }
        analogWrite(9, bands.low);
        analogWrite(10, bands.mid);
        analogWrite(11, bands.high);
    }

    /** @brief Times a batch of empty polling passes with the same counters but no DSP. */
    uint32_t benchmark(Cadence& control, Profile* histogram)
    {
        const uint32_t startUs = micros();
        for (uint16_t i = 0; i < 4096; ++i)
        {
            const uint32_t beforeUs = histogram ? micros() : 0;
            const uint32_t nowUs = micros();
            control.record(nowUs, false);
            if (histogram)
                histogram->record(nowUs - beforeUs, false);
        }
        return micros() - startUs;
    }

    /** @brief Reports all workload pairs after the last acquisition. */
    void report()
    {
        Cadence light;
        Cadence full;
        Profile empty;
        const uint32_t lightUs = benchmark(light, nullptr);
        const uint32_t fullUs = benchmark(full, &empty);

        Serial.begin(115200);
        Serial.println(F("Durations: count min/mean/max (us)"));
        Serial.println(F("Sync bins (us): [0,20) [20,40) ... [280,300) [300,+inf)"));
        for (uint8_t i = 0; i <= 2 * WORKLOADS; ++i)
        {
            if (i == 0)
                Serial.println(F("Startup (100 ms)"));
            else
            {
                Serial.print('T');
                Serial.print((i + 1) / 2);
                Serial.println(i % 2 ? F(" light") : F(" full"));
            }
            cadence[i].print();
            if (i % 2 == 0)
                profiles[i / 2].print();
        }
        Serial.println(F("Control: light"));
        light.print();
        Serial.println(F("Control: full"));
        full.print();
        empty.print();
        Serial.print(F("Empty pass light/full (us): "));
        Serial.print(lightUs / 4096.0f, 2);
        Serial.print('/');
        Serial.println(fullUs / 4096.0f, 2);
        Serial.println(F("Done"));
    }
#endif
}

#ifdef AUDIO_TIMING_ADC
namespace makerslln
{
    namespace infrastructure
    {
        namespace arduino
        {
            /** @brief Preserves the standard Arduino clock for PicoSound scheduling. */
            uint32_t micros()
            {
                return ::micros();
            }

            /** @brief Times the ADC call and isolates the first conversion after reset. */
            uint16_t analogRead(uint8_t pin)
            {
                const uint32_t startUs = ::micros();
                const uint16_t sample = ::analogRead(pin);
                const uint32_t durationUs = ::micros() - startUs;
                if (!firstReadSeen)
                {
                    firstReadUs = durationUs;
                    firstReadSeen = true;
                }
                else
                    laterReads.add(durationUs);
                return sample;
            }
        }
    }
}
#endif

/** @brief Starts the processor with the same microphone and RGB pins as NanoValidation. */
void setup()
{
    pinMode(9, OUTPUT);
    pinMode(10, OUTPUT);
    pinMode(11, OUTPUT);
    if (const char* error = processor.begin())
    {
        finished = true;
        Serial.begin(115200);
        Serial.println(error);
        return;
    }
#ifndef AUDIO_TIMING_ADC
    phaseStartUs = micros();
#endif
}

/** @brief Runs one audio pass and defers all serial output until acquisition ends. */
void loop()
{
    if (finished)
        return;

#ifdef AUDIO_TIMING_ADC
    processor.sync();
    if (laterReads.count >= 4000)
    {
        finished = true;
        Serial.begin(115200);
        Serial.print(F("First ADC (us): "));
        Serial.println(firstReadUs);
        Serial.print(F("Later ADC count min/mean/max (us): "));
        laterReads.print();
        Serial.println(F("Done"));
    }
#else
    const bool detailed = phase % 2 == 0;
    const uint32_t beforeUs = detailed ? micros() : 0;
    const auto levels = processor.sync();
    const uint32_t pollUs = micros();
    cadence[phase].record(pollUs, levels.updated);
    if (detailed)
        profiles[phase / 2].record(pollUs - beforeUs, levels.updated);
    if (levels.updated)
        processBands(levels);

    if (pollUs - phaseStartUs < (phase == 0 ? STARTUP_US : RUN_US))
        return;

    phaseStartUs = pollUs;
    if (++phase > 2 * WORKLOADS)
    {
        finished = true;
        report();
    }
#endif
}
