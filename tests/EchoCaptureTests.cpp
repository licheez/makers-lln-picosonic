/**
 * @file EchoCaptureTests.cpp
 * @brief Tests cooperative echo capture with an independent clock and ECHO signal.
 */

#include <gtest/gtest.h>

#include "detail/EchoCapture.h"
#include "support/Arduino.h"
#include "support/FakeArduino.h"

namespace
{
    namespace fakeArduino = makerslln::picosonic::fakeArduino;
    using fakeArduino::Operation;
    using makerslln::picosonic::detail::CaptureStatus;
    using makerslln::picosonic::detail::EchoCapture;

    constexpr uint8_t TRIGGER_PIN = 4; ///< TRIG output used by the capture POC.
    constexpr uint8_t ECHO_PIN = 2; ///< ECHO input driven by the test.

    /** @brief Drives one capture engine on a simulated Nano. */
    class EchoCaptureTests : public ::testing::Test
    {
    protected:
        EchoCapture capture{TRIGGER_PIN, ECHO_PIN}; ///< Engine under test.
        uint16_t intervalMs = 100; ///< Interval supplied on the next poll.
        uint32_t originUs = 0; ///< Clock origin for scenarios spanning rollover.

        /** @brief Clears the simulated board before each scenario. */
        void SetUp() override
        {
            fakeArduino::reset();
        }

        /** @brief Samples the specified ECHO level at an offset from the clock origin. */
        void expectPollAt(uint32_t timeUs, bool echoHigh,
                          CaptureStatus status = CaptureStatus::None, uint16_t widthUs = 0)
        {
            SCOPED_TRACE(::testing::Message() << "Time offset (us): " << timeUs);
            fakeArduino::setTimeUs(originUs + timeUs);
            fakeArduino::setInputLevel(ECHO_PIN, echoHigh);
            const auto result = capture.poll(intervalMs);
            EXPECT_EQ(status, result.status);
            EXPECT_EQ(widthUs, result.widthUs);
        }

        /** @brief Checks both edges of a trigger with ECHO initially low. */
        void expectTriggerAt(uint32_t timeUs)
        {
            expectPollAt(timeUs, false);
            EXPECT_TRUE(fakeArduino::outputLevel(TRIGGER_PIN));
            expectPollAt(timeUs + 16, false);
            EXPECT_FALSE(fakeArduino::outputLevel(TRIGGER_PIN));
        }

        /** @brief Checks a complete attempt with a simulated 1160 us pulse. */
        void expectCaptureAt(uint32_t timeUs)
        {
            expectTriggerAt(timeUs);
            expectPollAt(timeUs + 200, true);
            expectPollAt(timeUs + 1360, false, CaptureStatus::Captured, 1160);
            expectPollAt(timeUs + 1361, false);
        }
    };
}

TEST_F(EchoCaptureTests, ConstructionAndPollingBeforeResetLeaveHardwareUntouched)
{
    EchoCapture engine(TRIGGER_PIN, ECHO_PIN);
    EXPECT_FALSE(engine.isInitialized());
    const auto result = engine.poll(100);
    EXPECT_EQ(CaptureStatus::None, result.status);
    EXPECT_EQ(0u, result.widthUs);
    EXPECT_EQ(0u, fakeArduino::callCount());
}

TEST_F(EchoCaptureTests, ValidatesTriggerThenEchoThenDistinctPinsWithoutHardwareAccess)
{
    EXPECT_STREQ("Invalid trigger pin.", EchoCapture(20, 20).validatePins());
    EXPECT_STREQ("Invalid echo pin.", EchoCapture(4, 20).validatePins());
    EXPECT_STREQ("Trigger and echo pins must be different.", EchoCapture(4, 4).validatePins());
    EXPECT_EQ(nullptr, EchoCapture(0, 19).validatePins());
    EXPECT_EQ(0u, fakeArduino::callCount());
}

TEST_F(EchoCaptureTests, ResetConfiguresPinsAndWaitsOneFullInterval)
{
    ::pinMode(ECHO_PIN, OUTPUT);
    ::digitalWrite(ECHO_PIN, HIGH);
    capture.reset();
    EXPECT_TRUE(capture.isInitialized());
    EXPECT_EQ(OUTPUT, fakeArduino::getPinMode(TRIGGER_PIN));
    EXPECT_EQ(INPUT, fakeArduino::getPinMode(ECHO_PIN));
    EXPECT_FALSE(fakeArduino::outputLevel(ECHO_PIN));
    expectPollAt(99999, true);
    EXPECT_FALSE(fakeArduino::outputLevel(TRIGGER_PIN));
    EXPECT_EQ(0u, fakeArduino::callCount(Operation::DigitalRead));
    expectTriggerAt(100000);
}

TEST_F(EchoCaptureTests, ResetCancelsAnActiveTriggerAndRestartsTheWait)
{
    capture.reset();
    expectPollAt(100000, false);
    ASSERT_TRUE(fakeArduino::outputLevel(TRIGGER_PIN));
    fakeArduino::advanceTimeUs(8);
    capture.reset();
    EXPECT_FALSE(fakeArduino::outputLevel(TRIGGER_PIN));
    expectPollAt(200007, false);
    EXPECT_FALSE(fakeArduino::outputLevel(TRIGGER_PIN));
    expectCaptureAt(200008);
}

TEST_F(EchoCaptureTests, HoldsTriggerUntilTheFirstPollAtOrAfterSixteenMicroseconds)
{
    capture.reset();
    expectPollAt(100000, false);
    expectPollAt(100015, false);
    EXPECT_TRUE(fakeArduino::outputLevel(TRIGGER_PIN));
    expectPollAt(100017, false);
    EXPECT_FALSE(fakeArduino::outputLevel(TRIGGER_PIN));
}

TEST_F(EchoCaptureTests, ReportsEachIdenticalPulseOnceAndSchedulesFromTriggerStart)
{
    capture.reset();
    expectCaptureAt(100000);
    expectPollAt(199999, false);
    EXPECT_FALSE(fakeArduino::outputLevel(TRIGGER_PIN));
    expectCaptureAt(200000);
}

TEST_F(EchoCaptureTests, AcceptsAFallOneMicrosecondBeforeTheGlobalDeadline)
{
    capture.reset();
    expectTriggerAt(100000);
    expectPollAt(100200, true);
    expectPollAt(129998, true);
    expectPollAt(129999, false, CaptureStatus::Captured, 29799);
}

TEST_F(EchoCaptureTests, RejectsARiseAtTheDeadlineAndRecovers)
{
    capture.reset();
    expectTriggerAt(100000);
    expectPollAt(129999, false);
    expectPollAt(130000, true, CaptureStatus::RiseTimeout);
    expectPollAt(130001, false);
    expectCaptureAt(200000);
}

TEST_F(EchoCaptureTests, RejectsAFallAtTheOriginalDeadlineAndRecovers)
{
    capture.reset();
    expectTriggerAt(100000);
    expectPollAt(129999, true);
    expectPollAt(130000, false, CaptureStatus::FallTimeout);
    expectPollAt(130001, false);
    expectCaptureAt(200000);
}

TEST_F(EchoCaptureTests, RecoversFromMissingEdgesAcrossClockRollover)
{
    originUs = UINT32_MAX - 110000;
    fakeArduino::setTimeUs(originUs);
    capture.reset();
    expectTriggerAt(100000);
    expectPollAt(129999, false);
    expectPollAt(130000, false, CaptureStatus::RiseTimeout);
    expectCaptureAt(200000);
    expectTriggerAt(300000);
    expectPollAt(300200, true);
    expectPollAt(330000, true, CaptureStatus::FallTimeout);
    expectCaptureAt(400000);
}

TEST_F(EchoCaptureTests, ClearsTriggerWhenPollingResumesAfterTheDeadline)
{
    capture.reset();
    expectPollAt(100000, false);
    ASSERT_TRUE(fakeArduino::outputLevel(TRIGGER_PIN));
    expectPollAt(130001, false, CaptureStatus::RiseTimeout);
    EXPECT_FALSE(fakeArduino::outputLevel(TRIGGER_PIN));
    expectCaptureAt(200000);
}

TEST_F(EchoCaptureTests, SkipsTenBusyAttemptsWithoutTriggeringAndRecoversImmediately)
{
    capture.reset();
    expectCaptureAt(100000);
    const size_t writes = fakeArduino::callCount(Operation::DigitalWrite);
    for (uint32_t dueUs = 200000; dueUs <= 1100000; dueUs += 100000)
    {
        expectPollAt(dueUs, true, CaptureStatus::Busy);
        expectPollAt(dueUs + 1, true);
    }
    expectPollAt(1199999, false);
    EXPECT_EQ(writes, fakeArduino::callCount(Operation::DigitalWrite));
    expectCaptureAt(1200000);
}

TEST_F(EchoCaptureTests, SkipsMissedAttemptsWithoutCatchingUp)
{
    capture.reset();
    expectCaptureAt(375000);
    expectPollAt(474999, false);
    EXPECT_FALSE(fakeArduino::outputLevel(TRIGGER_PIN));
    expectCaptureAt(475000);
}

TEST_F(EchoCaptureTests, ChangingIntervalPreservesTimingOriginAndActivePulse)
{
    capture.reset();
    expectPollAt(60000, false);
    intervalMs = 61;
    expectTriggerAt(61000);
    expectPollAt(61200, true);
    intervalMs = UINT16_MAX;
    expectPollAt(62360, false, CaptureStatus::Captured, 1160);
    const uint32_t nextUs = 61000UL + 65535UL * 1000UL;
    expectPollAt(nextUs - 1, false);
    EXPECT_FALSE(fakeArduino::outputLevel(TRIGGER_PIN));
    expectTriggerAt(nextUs);
}

TEST_F(EchoCaptureTests, HandlesClockRolloverDuringInitialWaitTriggerAndEcho)
{
    for (const uint32_t wrapUs : {50000u, 100008u, 100500u})
    {
        SCOPED_TRACE(wrapUs);
        originUs = UINT32_MAX - wrapUs + 1;
        fakeArduino::setTimeUs(originUs);
        capture.reset();
        expectPollAt(99999, false);
        EXPECT_FALSE(fakeArduino::outputLevel(TRIGGER_PIN));
        expectCaptureAt(100000);
    }
}
