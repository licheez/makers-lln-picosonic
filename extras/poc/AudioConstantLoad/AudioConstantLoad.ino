/**
 * @file AudioConstantLoad.ino
 * @brief Counts PicoSound publications under a fixed CPU load on a classic Nano.
 *
 * Connect the MAX4466 to A0. Use the regular PicoSound library and keep
 * microphone gain and ambient sound constant. Build once per requested load
 * with compiler.cpp.extra_flags=-DAUDIO_LOAD_US=5 (default 0, no delay).
 * The sweep uses 0, 5, 10, 15, 20, 25, 30, 40, 50, 75 and 100 us.
 *
 * The AVR compiler generates a fixed cycle count between calls, including
 * after early returns. Interrupts remain enabled and can extend wall time.
 * The T0.1 counters and deadline check are identical across all loads.
 * Read the three results at 115200 baud after about 30 seconds. Compare
 * windows against elapsedUs / 32000.0 to account for the last batch of calls.
 */

#include <PicoSound.h>

#ifndef AUDIO_LOAD_US
#define AUDIO_LOAD_US 0
#endif

namespace
{
    static_assert(F_CPU == 16000000UL, "This experiment targets a 16 MHz Nano.");
    static_assert(AUDIO_LOAD_US >= 0 && AUDIO_LOAD_US <= 100, "Expected 0 to 100 us.");
    constexpr uint8_t RUNS = 3; ///< Repetitions per firmware.
    constexpr uint32_t RUN_US = 10000000UL; ///< Minimum duration of each repetition.
    constexpr uint8_t CHECK_PERIOD = 64; ///< Calls between deadline checks.

    /** @brief Measurements for one repetition, as in T0.1. */
    struct Result
    {
        uint32_t elapsedUs = 0; ///< Actual measured duration in microseconds.
        uint16_t windows = 0; ///< Number of calls that returned updated levels.
    };

    makerslln::picosound::PicoSoundProcessor processor(A0); ///< Processor under test.
    Result current; ///< Single accumulator shared by all repetitions.
    Result results[RUNS]; ///< Completed repetitions awaiting serial output.
    uint8_t run = 0; ///< Number of completed repetitions.
    uint8_t remaining = CHECK_PERIOD; ///< Calls remaining before the next deadline check.
    uint32_t startUs = 0; ///< Clock origin set after begin() returns.

    /** @brief Resets the DSP and counters before each repetition. */
    void startRun()
    {
        current = {};
        if (const char* error = processor.begin())
        {
            run = RUNS;
            Serial.begin(115200);
            Serial.println(error);
            return;
        }
        startUs = micros();
    }

    /** @brief Reports the requested load and all results after acquisition. */
    void report()
    {
        Serial.begin(115200);
        Serial.print(F("Constant load us: "));
        Serial.println(AUDIO_LOAD_US);
        for (uint8_t i = 0; i < RUNS; ++i)
        {
            const Result& result = results[i];
            Serial.print(F("Run: "));
            Serial.println(i + 1);
            Serial.print(F("Elapsed us: "));
            Serial.println(result.elapsedUs);
            Serial.print(F("Windows: "));
            Serial.println(result.windows);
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

/** @brief Counts each publication and consumes the selected CPU time on every pass. */
void loop()
{
    if (run == RUNS)
        return;

    const auto levels = processor.sync();
    // Keep every result field live under AVR link-time optimization, without I/O.
    asm volatile("" : : "r"(levels.raw), "r"(levels.low), "r"(levels.mid),
                 "r"(levels.high), "r"(levels.updated));
    if (levels.updated)
        ++current.windows;

#if AUDIO_LOAD_US > 0
    __builtin_avr_delay_cycles(AUDIO_LOAD_US * (F_CPU / 1000000UL));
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
