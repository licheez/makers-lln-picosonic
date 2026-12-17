/**
 * @file AudioTimingT0.ino
 * @brief Measures the effect of instrumentation on PicoSound publications.
 *
 * Use a classic Nano with a MAX4466 on A0 and the unmodified PicoSound
 * library. Keep the environment quiet and the microphone gain constant.
 * Build separately with compiler.cpp.extra_flags=-DAUDIO_T0_LEVEL=1
 * through 4. Each level adds one measurement to the previous level.
 *
 * 1. Count completed DSP windows.
 * 2. Measure the longest gap between consecutive returns from sync().
 * 3. Time sync() and distinguish calls with and without a publication.
 * 4. Count calls in 20 us bins, ending with an open bin at 300 us.
 *
 * Reset to run three independent batches. Each starts with begin() after
 * the ADC has warmed up. The time limit is checked every 64 calls to keep
 * clock reads off the common path at level 1. Use the actual elapsed time
 * when comparing publication rates. Serial output starts after all batches.
 */

#include <PicoSound.h>

#ifndef AUDIO_T0_LEVEL
#define AUDIO_T0_LEVEL 1
#endif

namespace
{
    constexpr uint8_t LEVEL = AUDIO_T0_LEVEL; ///< Compile-time instrumentation level.
    static_assert(AUDIO_T0_LEVEL >= 1 && AUDIO_T0_LEVEL <= 4, "Expected T0 level 1 to 4.");
    constexpr uint8_t RUNS = 3; ///< Repetitions per firmware.
    constexpr uint32_t RUN_US = 10000000UL; ///< Minimum duration of each repetition.
    constexpr uint8_t CHECK_PERIOD = 64; ///< Calls between deadline checks.
    constexpr uint8_t BIN_US = 20; ///< Width of each finite duration bin.
    constexpr uint8_t OPEN_BIN = 15; ///< First index covering durations of 300 us or more.

    /** @brief Fixed-size measurements for one independent repetition. */
    struct Result
    {
        uint32_t elapsedUs = 0; ///< Actual duration including the final partial millisecond.
        uint16_t windows = 0; ///< Number of calls that returned updated levels.
#if AUDIO_T0_LEVEL >= 2
        uint32_t maxGapUs = 0; ///< Largest gap at the future PicoSonic polling point.
#endif
#if AUDIO_T0_LEVEL >= 3
        uint32_t calls = 0; ///< Number of timed sync() calls, including early returns.
        uint32_t sumUs = 0; ///< Sum of timed calls within this run.
        uint32_t minUs = UINT32_MAX; ///< Shortest timed call.
        uint32_t maxPublishUs = 0; ///< Longest timed call publishing a window.
        uint32_t maxOtherUs = 0; ///< Longest timed call without a publication.
#endif
#if AUDIO_T0_LEVEL >= 4
        uint32_t bins[OPEN_BIN + 1] = {}; ///< Half-open duration bins followed by the open tail.
#endif
    };

    makerslln::picosound::PicoSoundProcessor processor(A0); ///< Processor under test.
    Result current; ///< Single accumulator shared by all repetitions.
    Result results[RUNS]; ///< Completed repetitions awaiting serial output.
    uint8_t run = 0; ///< Number of completed repetitions.
    uint8_t remaining = CHECK_PERIOD; ///< Calls remaining before the next deadline check.
    uint32_t startUs = 0; ///< Clock origin set after begin() returns.
#if AUDIO_T0_LEVEL >= 2
    uint32_t previousPollUs = 0; ///< Timestamp of the preceding return from sync().
    bool hasPreviousPoll = false; ///< Excludes initialization from the first gap.
#endif

    /** @brief Resets the DSP and counters before the first call of each repetition. */
    void startRun()
    {
        current = {};
#if AUDIO_T0_LEVEL >= 2
        hasPreviousPoll = false;
#endif
        if (const char* error = processor.begin())
        {
            run = RUNS;
            Serial.begin(115200);
            Serial.println(error);
            return;
        }
        startUs = micros();
    }

    /** @brief Prints all results after acquisition, with durations in microseconds. */
    void report()
    {
        Serial.begin(115200);
        Serial.print(F("T0."));
        Serial.println(LEVEL);
        for (uint8_t i = 0; i < RUNS; ++i)
        {
            const Result& result = results[i];
            Serial.print(F("Run: "));
            Serial.println(i + 1);
            Serial.print(F("Elapsed us: "));
            Serial.println(result.elapsedUs);
            Serial.print(F("Windows: "));
            Serial.println(result.windows);
#if AUDIO_T0_LEVEL >= 2
            Serial.print(F("Max gap us: "));
            Serial.println(result.maxGapUs);
#endif
#if AUDIO_T0_LEVEL >= 3
            Serial.print(F("Calls: "));
            Serial.println(result.calls);
            Serial.print(F("Sync min/mean/max us: "));
            Serial.print(result.minUs);
            Serial.print('/');
            Serial.print(static_cast<float>(result.sumUs) / result.calls, 2);
            Serial.print('/');
            Serial.println(max(result.maxPublishUs, result.maxOtherUs));
            Serial.print(F("Published/other max us: "));
            if (result.windows)
                Serial.print(result.maxPublishUs);
            else
                Serial.print(F("n/a"));
            Serial.print('/');
            Serial.println(result.maxOtherUs);
#endif
#if AUDIO_T0_LEVEL >= 4
            Serial.print(F("Bins (20 us, last >=300):"));
            for (uint8_t j = 0; j <= OPEN_BIN; ++j)
            {
                Serial.print(' ');
                Serial.print(result.bins[j]);
            }
            Serial.println();
#endif
        }
        Serial.println(F("Done"));
    }
}

/** @brief Discards the first conversion to isolate steady-state ADC operation. */
void setup()
{
    analogRead(A0);
    startRun();
}

/** @brief Runs a single audio step with only the selected measurement code compiled in. */
void loop()
{
    if (run == RUNS)
        return;

#if AUDIO_T0_LEVEL >= 3
    const uint32_t beforeUs = micros();
#endif
    const auto levels = processor.sync();
    // Keep every result field live under AVR link-time optimization, without I/O.
    asm volatile("" : : "r"(levels.raw), "r"(levels.low), "r"(levels.mid),
                 "r"(levels.high), "r"(levels.updated));
#if AUDIO_T0_LEVEL >= 2
    const uint32_t pollUs = micros();
    const uint32_t gapUs = pollUs - previousPollUs;
    if (hasPreviousPoll && gapUs > current.maxGapUs)
        current.maxGapUs = gapUs;
    previousPollUs = pollUs;
    hasPreviousPoll = true;
#endif
    if (levels.updated)
        ++current.windows;

#if AUDIO_T0_LEVEL >= 3
    const uint32_t durationUs = pollUs - beforeUs;
    ++current.calls;
    current.sumUs += durationUs;
    if (durationUs < current.minUs)
        current.minUs = durationUs;
    uint32_t& peak = levels.updated ? current.maxPublishUs : current.maxOtherUs;
    if (durationUs > peak)
        peak = durationUs;
#endif
#if AUDIO_T0_LEVEL >= 4
    uint8_t bin = 0;
    if (durationUs >= BIN_US)
        bin = durationUs >= OPEN_BIN * BIN_US ? OPEN_BIN : static_cast<uint16_t>(durationUs) / BIN_US;
    ++current.bins[bin];
#endif

    if (--remaining != 0)
        return;
    remaining = CHECK_PERIOD;
    const uint32_t elapsedUs = micros() - startUs;
    if (elapsedUs < RUN_US)
        return;

    current.elapsedUs = elapsedUs;
    results[run++] = current;
    if (run < RUNS)
        startRun();
    else
        report();
}
