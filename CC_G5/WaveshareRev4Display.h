#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <lgfx/v1/Light.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>

namespace waveshare_rev4 {

constexpr int sdaPin = 15;
constexpr int sclPin = 7;
constexpr uint8_t controllerAddress = 0x24;
constexpr uint8_t directionRegister = 0x02;
constexpr uint8_t outputRegister = 0x03;
constexpr uint8_t backlightRegister = 0x05;
constexpr uint8_t systemEnable = 1 << 5;
constexpr uint8_t lcdReset = 1 << 3;
constexpr uint8_t touchReset = 1 << 1;

inline bool writeRegister(uint8_t reg, uint8_t value)
{
    for (int attempt = 0; attempt < 5; ++attempt) {
        Wire.beginTransmission(controllerAddress);
        Wire.write(reg);
        Wire.write(value);
        if (Wire.endTransmission() == 0) {
            return true;
        }
        delay(10);
    }
    return false;
}

inline void recoverBus()
{
    pinMode(sdaPin, INPUT_PULLUP);
    pinMode(sclPin, INPUT_PULLUP);
    if (digitalRead(sdaPin) == HIGH) {
        return;
    }

    pinMode(sclPin, OUTPUT_OPEN_DRAIN);
    for (int pulse = 0; pulse < 9 && digitalRead(sdaPin) == LOW; ++pulse) {
        digitalWrite(sclPin, LOW);
        delayMicroseconds(10);
        digitalWrite(sclPin, HIGH);
        delayMicroseconds(10);
    }

    // Generate STOP by releasing SDA while SCL is high.
    digitalWrite(sclPin, LOW);
    pinMode(sdaPin, OUTPUT_OPEN_DRAIN);
    digitalWrite(sdaPin, LOW);
    delayMicroseconds(10);
    digitalWrite(sclPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(sdaPin, HIGH);
    pinMode(sdaPin, INPUT_PULLUP);
    pinMode(sclPin, INPUT_PULLUP);
}

inline bool initController(bool reset)
{
    static bool busStarted = false;
    if (!busStarted) {
        recoverBus();
        busStarted = Wire.begin(sdaPin, sclPin, 400000);
        if (!busStarted) {
            return false;
        }
        delay(20);
    }
    if (!reset) {
        return true;
    }

    if (!writeRegister(directionRegister, 0xFF) ||
        !writeRegister(outputRegister, systemEnable)) {
        return false;
    }
    delay(200);
    if (!writeRegister(outputRegister, systemEnable | lcdReset | touchReset)) {
        return false;
    }
    delay(200);
    return true;
}

} // namespace waveshare_rev4

class WaveshareRev4Panel : public lgfx::Panel_ST7701
{
protected:
    const uint8_t* getInitCommands(uint8_t list) const override
    {
        static constexpr uint8_t lineSettings[] = {
            0xFF, 5, 0x77, 0x01, 0x00, 0x00, 0x10, // Select Command2 bank 0.
            0xC0, 2, 0x3B, 0x00,                   // Set the panel line count.
            0xFF, 0xFF,
        };
        if (list == 0) {
            return lineSettings;
        }
        return lgfx::Panel_ST7701::getInitCommands(list - 1);
    }
};

class WaveshareRev4Backlight : public lgfx::ILight
{
public:
    bool init(uint8_t brightness) override
    {
        return waveshare_rev4::writeRegister(waveshare_rev4::backlightRegister, 255 - brightness);
    }

    void setBrightness(uint8_t brightness) override
    {
        init(brightness);
    }
};
