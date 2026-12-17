/**
 * @file ArduinoAdapterTests.cpp
 * @brief Tests PicoSonic's Arduino adapter against the simulated Nano core.
 */

#include <gtest/gtest.h>

#include "infrastructure/ArduinoAdapter.h"
#include "support/Arduino.h"
#include "support/FakeArduino.h"

namespace
{
    namespace arduino = makerslln::picosonic::infrastructure::arduino;
    namespace fakeArduino = makerslln::picosonic::fakeArduino;
    using fakeArduino::Operation;

    constexpr uint8_t TRIGGER_PIN = 4; ///< Digital output used by the capture POC.
    constexpr uint8_t ECHO_PIN = 2; ///< Digital input used by the capture POC.

    /** @brief Provides an independent simulated board for each adapter test. */
    class ArduinoAdapterTests : public ::testing::Test
    {
    protected:
        /** @brief Resets the clock, pins and call history before each test. */
        void SetUp() override
        {
            fakeArduino::reset();
        }
    };
}

TEST_F(ArduinoAdapterTests, ValidatesNanoDigitalPinsWithoutHardwareAccess)
{
    // D0 through D13 and A0 through A5 support digital I/O. A6 and A7 do not.
    for (uint16_t pin = 0; pin <= UINT8_MAX; ++pin)
    {
        EXPECT_EQ(pin < 20, arduino::isDigitalPin(static_cast<uint8_t>(pin)))
            << "Pin " << pin;
    }
    EXPECT_EQ(0u, fakeArduino::callCount());
}

TEST_F(ArduinoAdapterTests, ClearsTriggerLatchBeforeEnablingOutput)
{
    ::digitalWrite(TRIGGER_PIN, HIGH);
    const size_t start = fakeArduino::callCount();

    arduino::configureOutputLow(TRIGGER_PIN);

    ASSERT_EQ(start + 2, fakeArduino::callCount());
    const auto write = fakeArduino::callAt(start);
    EXPECT_EQ(Operation::DigitalWrite, write.operation);
    EXPECT_EQ(TRIGGER_PIN, write.pin);
    EXPECT_EQ(LOW, write.value);

    const auto mode = fakeArduino::callAt(start + 1);
    EXPECT_EQ(Operation::PinMode, mode.operation);
    EXPECT_EQ(TRIGGER_PIN, mode.pin);
    EXPECT_EQ(OUTPUT, mode.value);
    EXPECT_FALSE(fakeArduino::outputLevel(TRIGGER_PIN));
    EXPECT_EQ(OUTPUT, fakeArduino::getPinMode(TRIGGER_PIN));
}

TEST_F(ArduinoAdapterTests, ConfiguresEchoAsInputWithoutPullUp)
{
    ::pinMode(ECHO_PIN, OUTPUT);
    ::digitalWrite(ECHO_PIN, HIGH);

    arduino::configureInput(ECHO_PIN);

    EXPECT_EQ(INPUT, fakeArduino::getPinMode(ECHO_PIN));
    EXPECT_FALSE(fakeArduino::outputLevel(ECHO_PIN));
}

TEST_F(ArduinoAdapterTests, WritesBothLevelsToTheRequestedOutput)
{
    constexpr uint8_t pin = 7;
    ::pinMode(pin, OUTPUT);

    arduino::writeDigital(pin, true);
    EXPECT_TRUE(fakeArduino::outputLevel(pin));

    arduino::writeDigital(pin, false);
    EXPECT_FALSE(fakeArduino::outputLevel(pin));
    EXPECT_EQ(2u, fakeArduino::callCount(Operation::DigitalWrite));
}

TEST_F(ArduinoAdapterTests, SamplesTheRequestedInputOncePerRead)
{
    constexpr uint8_t pin = 8;
    fakeArduino::setInputLevel(pin, true);
    EXPECT_TRUE(arduino::readDigital(pin));
    EXPECT_EQ(1u, fakeArduino::callCount(Operation::DigitalRead));

    fakeArduino::setInputLevel(pin, false);
    EXPECT_FALSE(arduino::readDigital(pin));
    EXPECT_EQ(2u, fakeArduino::callCount(Operation::DigitalRead));
}

TEST_F(ArduinoAdapterTests, ReadsTheClockWithoutAdvancingIt)
{
    fakeArduino::setTimeUs(123456UL);

    EXPECT_EQ(123456UL, arduino::micros());
    EXPECT_EQ(123456UL, arduino::micros());
    EXPECT_EQ(2u, fakeArduino::callCount(Operation::Micros));
}

TEST_F(ArduinoAdapterTests, PreservesTheClockAcross32BitRollover)
{
    fakeArduino::setTimeUs(UINT32_MAX);
    EXPECT_EQ(UINT32_MAX, arduino::micros());

    fakeArduino::advanceTimeUs(1);
    EXPECT_EQ(0u, arduino::micros());

    fakeArduino::advanceTimeUs(4);
    EXPECT_EQ(4u, arduino::micros());
}
