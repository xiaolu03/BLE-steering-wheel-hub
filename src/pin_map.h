#pragma once

#include <Arduino.h>

namespace HubPins {

constexpr uint8_t kBatteryAdc = 31;     // P0.31
constexpr uint8_t kBuzzer = 20;         // P0.20
constexpr uint8_t kI2cSda = 9;          // P0.09 (NFCT pin)
constexpr uint8_t kI2cScl = 10;         // P0.10 (NFCT pin)
constexpr uint8_t kLedData = 43;        // P1.11

constexpr uint8_t kButtonFront1 = 22;   // P0.22
constexpr uint8_t kButtonFront2 = 24;   // P0.24
constexpr uint8_t kButtonFront3 = 32;   // P1.00
constexpr uint8_t kButtonFront4 = 11;   // P0.11
constexpr uint8_t kButtonFront5 = 36;   // P1.04
constexpr uint8_t kButtonFront6 = 38;   // P1.06
constexpr uint8_t kPaddleLeft = 29;     // P0.29

constexpr uint8_t kEncLeftBtn = 2;      // P0.02
constexpr uint8_t kEncLeftA = 47;       // P1.15
constexpr uint8_t kEncLeftB = 45;       // P1.13

constexpr uint8_t kShiftSck = 6;        // P0.06
constexpr uint8_t kShiftMiso = 17;      // P0.17 (DATA/Q7 from 74HC165)
constexpr uint8_t kShiftPl = 8;         // P0.08 (PL# / latch-load)
constexpr uint8_t kShiftDummyMosi = 7;  // P0.07 (no-connect placeholder)

constexpr size_t kDirectButtonCount = 8;
constexpr uint8_t kDirectButtonPins[kDirectButtonCount] = {
    kButtonFront1,
    kButtonFront2,
    kButtonFront3,
    kButtonFront4,
    kButtonFront5,
    kButtonFront6,
    kPaddleLeft,
    kEncLeftBtn
};

constexpr const char* kDirectButtonNames[kDirectButtonCount] = {
    "P0.22",
    "P0.24",
    "P1.00",
    "P0.11",
    "P1.04",
    "P1.06",
    "P0.29_LEFT_PADDLE",
    "P0.02_EC11_BTN"
};

constexpr size_t kWakePinCount = kDirectButtonCount;
constexpr uint8_t kWakePins[kWakePinCount] = {
    kButtonFront1,
    kButtonFront2,
    kButtonFront3,
    kButtonFront4,
    kButtonFront5,
    kButtonFront6,
    kPaddleLeft,
    kEncLeftBtn
};

}  // namespace HubPins
