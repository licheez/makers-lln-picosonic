/**
 * @file PicoSonicTests.cpp
 * @brief Tests the public PicoSonic API with a simulated clock and echo signal.
 */

#include <gtest/gtest.h>

#include "PicoSonic.h"
#include "support/FakeArduino.h"

namespace
{
    namespace fakeArduino = makerslln::picosonic::fakeArduino;
    using makerslln::picosonic::MeasurementStatus;
    using makerslln::picosonic::PicoSonic;

    constexpr uint8_t TRIGGER_PIN = 4; ///< TRIG output on the simulated Nano.
    constexpr uint8_t ECHO_PIN = 2; ///< ECHO input driven by the test.

    /** @brief Exercises the sensor through its public interface. */
    class PicoSonicTests : public ::testing::Test
    {
    protected:
        PicoSonic sensor{TRIGGER_PIN, ECHO_PIN}; ///< Sensor under test.

        /** @brief Clears the simulated clock, pins and call history. */
        void SetUp() override
        {
            fakeArduino::reset();
        }

        /** @brief Checks all three measurement fields at a given time and ECHO level. */
        void expectSyncAt(uint32_t timeUs, bool echoHigh, MeasurementStatus status,
                          uint16_t distanceCm, bool updated = false)
        {
            SCOPED_TRACE(::testing::Message() << "Time (us): " << timeUs);
            fakeArduino::setTimeUs(timeUs);
            fakeArduino::setInputLevel(ECHO_PIN, echoHigh);
            const auto result = sensor.sync();
            EXPECT_EQ(updated, result.updated);
            EXPECT_EQ(status, result.status);
            EXPECT_EQ(distanceCm, result.distanceCm);
        }

        /** @brief Starts an attempt and raises ECHO 200 us later, preserving the last result. */
        void startEchoAt(uint32_t timeUs, MeasurementStatus status = MeasurementStatus::Pending,
                         uint16_t distanceCm = 0)
        {
            expectSyncAt(timeUs, false, status, distanceCm);
            expectSyncAt(timeUs + 16, false, status, distanceCm);
            expectSyncAt(timeUs + 200, true, status, distanceCm);
        }

        /** @brief Checks the first publication for a pulse of the specified width. */
        void expectConversion(uint16_t widthUs, MeasurementStatus status, uint16_t distanceCm)
        {
            SCOPED_TRACE(::testing::Message() << "Pulse width (us): " << widthUs);
            fakeArduino::setTimeUs(0);
            ASSERT_EQ(nullptr, sensor.begin());
            startEchoAt(100000);
            expectSyncAt(100200UL + widthUs, false, status, distanceCm, true);
        }
    };
}

TEST_F(PicoSonicTests, ConstructionAndSyncBeforeBeginLeaveHardwareUntouched)
{
    PicoSonic uninitialized(TRIGGER_PIN, ECHO_PIN);
    EXPECT_EQ(100u, uninitialized.getInterval());
    const auto result = uninitialized.sync();
    EXPECT_FALSE(result.updated);
    EXPECT_EQ(MeasurementStatus::Pending, result.status);
    EXPECT_EQ(0u, result.distanceCm);
    EXPECT_EQ(0u, fakeArduino::callCount());
}

TEST_F(PicoSonicTests, BeginReportsPinErrorsBeforeConfiguringHardware)
{
    EXPECT_STREQ("Invalid trigger pin.", PicoSonic(20, 2).begin());
    EXPECT_STREQ("Invalid echo pin.", PicoSonic(4, 20).begin());
    EXPECT_STREQ("Trigger and echo pins must be different.", PicoSonic(4, 4).begin());
    EXPECT_EQ(0u, fakeArduino::callCount());
}

TEST_F(PicoSonicTests, InvalidIntervalsLeaveAnUninitializedSensorPending)
{
    EXPECT_STREQ("Measurement interval must be at least 61 ms.", sensor.begin(60));
    EXPECT_STREQ("Measurement interval must be at least 61 ms.", sensor.setInterval(0));
    EXPECT_EQ(100u, sensor.getInterval());
    expectSyncAt(100000, true, MeasurementStatus::Pending, 0);
    EXPECT_EQ(0u, fakeArduino::callCount());
}

TEST_F(PicoSonicTests, BeginAppliesItsOwnIntervalAfterPreconfiguration)
{
    ASSERT_EQ(nullptr, sensor.setInterval(61));
    EXPECT_EQ(61u, sensor.getInterval());
    expectSyncAt(61000, false, MeasurementStatus::Pending, 0);
    EXPECT_EQ(0u, fakeArduino::callCount());

    ASSERT_EQ(nullptr, sensor.begin());
    EXPECT_EQ(100u, sensor.getInterval());
    expectSyncAt(160999, true, MeasurementStatus::Pending, 0);
    startEchoAt(161000);
    expectSyncAt(162360, false, MeasurementStatus::Valid, 20, true);
}

TEST_F(PicoSonicTests, IntervalChangePreservesTheActiveEchoAndItsTimingOrigin)
{
    ASSERT_EQ(nullptr, sensor.begin(61));
    EXPECT_EQ(61u, sensor.getInterval());
    startEchoAt(61000);
    ASSERT_EQ(nullptr, sensor.setInterval(UINT16_MAX));
    EXPECT_EQ(UINT16_MAX, sensor.getInterval());
    expectSyncAt(62360, false, MeasurementStatus::Valid, 20, true);

    const uint32_t nextUs = 61000UL + 65535UL * 1000UL;
    expectSyncAt(nextUs - 1, true, MeasurementStatus::Valid, 20);
    expectSyncAt(nextUs, true, MeasurementStatus::Invalid, 0, true);
}

TEST_F(PicoSonicTests, FailedReconfigurationPreservesIntervalResultAndActiveEcho)
{
    ASSERT_EQ(nullptr, sensor.begin(75));
    startEchoAt(75000);
    expectSyncAt(76360, false, MeasurementStatus::Valid, 20, true);
    startEchoAt(150000, MeasurementStatus::Valid, 20);

    const size_t calls = fakeArduino::callCount();
    EXPECT_NE(nullptr, sensor.begin(0));
    EXPECT_NE(nullptr, sensor.setInterval(60));
    EXPECT_EQ(75u, sensor.getInterval());
    EXPECT_EQ(calls, fakeArduino::callCount());
    expectSyncAt(150300, true, MeasurementStatus::Valid, 20);
    expectSyncAt(150780, false, MeasurementStatus::Valid, 10, true);
}

TEST_F(PicoSonicTests, SuccessfulBeginCancelsCaptureAndClearsTheLastResult)
{
    ASSERT_EQ(nullptr, sensor.begin());
    startEchoAt(100000);
    expectSyncAt(101360, false, MeasurementStatus::Valid, 20, true);
    expectSyncAt(200000, false, MeasurementStatus::Valid, 20);
    ASSERT_TRUE(fakeArduino::outputLevel(TRIGGER_PIN));

    ASSERT_EQ(nullptr, sensor.begin(61));
    EXPECT_FALSE(fakeArduino::outputLevel(TRIGGER_PIN));
    expectSyncAt(260999, true, MeasurementStatus::Pending, 0);
    startEchoAt(261000);
    expectSyncAt(261780, false, MeasurementStatus::Valid, 10, true);
}

TEST_F(PicoSonicTests, RoundsToTheNearestCentimeterAndReservesZeroForInvalidResults)
{
    expectConversion(0, MeasurementStatus::Invalid, 0);
    expectConversion(28, MeasurementStatus::Invalid, 0);
    expectConversion(29, MeasurementStatus::Valid, 1);
    expectConversion(112, MeasurementStatus::Valid, 2);
    expectConversion(1130, MeasurementStatus::Valid, 19);
    expectConversion(1131, MeasurementStatus::Valid, 20);
    expectConversion(1188, MeasurementStatus::Valid, 20);
    expectConversion(1189, MeasurementStatus::Valid, 21);
    expectConversion(29799, MeasurementStatus::Valid, 514);
}

TEST_F(PicoSonicTests, PublishesIdenticalDistancesOncePerAttempt)
{
    ASSERT_EQ(nullptr, sensor.begin());
    startEchoAt(100000);
    expectSyncAt(101360, false, MeasurementStatus::Valid, 20, true);
    expectSyncAt(101361, false, MeasurementStatus::Valid, 20);
    startEchoAt(200000, MeasurementStatus::Valid, 20);
    expectSyncAt(201360, false, MeasurementStatus::Valid, 20, true);
    expectSyncAt(201361, false, MeasurementStatus::Valid, 20);
}

TEST_F(PicoSonicTests, BusyEchoReplacesAValidDistanceAndPublishesEachFailureOnce)
{
    ASSERT_EQ(nullptr, sensor.begin());
    startEchoAt(100000);
    expectSyncAt(101360, false, MeasurementStatus::Valid, 20, true);
    expectSyncAt(200000, true, MeasurementStatus::Invalid, 0, true);
    expectSyncAt(200001, true, MeasurementStatus::Invalid, 0);
    expectSyncAt(300000, true, MeasurementStatus::Invalid, 0, true);
    startEchoAt(400000, MeasurementStatus::Invalid, 0);
    expectSyncAt(401360, false, MeasurementStatus::Valid, 20, true);
}

TEST_F(PicoSonicTests, PublishesBothTimeoutsAndRecoversWithoutAnotherBegin)
{
    ASSERT_EQ(nullptr, sensor.begin());
    expectSyncAt(100000, false, MeasurementStatus::Pending, 0);
    expectSyncAt(100016, false, MeasurementStatus::Pending, 0);
    expectSyncAt(129999, false, MeasurementStatus::Pending, 0);
    expectSyncAt(130000, false, MeasurementStatus::Invalid, 0, true);
    startEchoAt(200000, MeasurementStatus::Invalid, 0);
    expectSyncAt(201360, false, MeasurementStatus::Valid, 20, true);
    startEchoAt(300000, MeasurementStatus::Valid, 20);
    expectSyncAt(329999, true, MeasurementStatus::Valid, 20);
    expectSyncAt(330000, true, MeasurementStatus::Invalid, 0, true);
    startEchoAt(400000, MeasurementStatus::Invalid, 0);
    expectSyncAt(400780, false, MeasurementStatus::Valid, 10, true);
}
