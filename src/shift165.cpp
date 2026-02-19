#include "shift165.h"

#include <SPI.h>
#include <string.h>
#include <strings.h>

#include "pin_map.h"

namespace {

constexpr uint32_t kShiftSpiHz = 250000;
// 74HC165 shifts on CP rising edge, so CPHA=0 is required to sample D7 first.
const SPISettings kShiftSpiSettings(kShiftSpiHz, MSBFIRST, SPI_MODE0);

constexpr uint8_t kDefaultSignalBitIndex[kShiftSigCount] = {
    12,  // up     (actual A wired to schematic PUSH)
    9,   // down   (actual C wired to schematic C)
    13,  // left   (actual B wired to schematic ENC_B)
    14,  // right  (actual D wired to schematic ENC_A)
    10,  // press  (actual Push wired to schematic A)
    11,  // encA   (actual ENC_A wired to schematic B)
    8,   // encB   (actual ENC_B wired to schematic D)
    15,  // paddle (U1 bit7)
    0,   // btn1   (U2 bit0)
    1,   // btn2   (U2 bit1)
    5,   // btn3   (U2 bit5 in current wiring)
    4,   // btn4   (U2 bit4 in current wiring)
    2,   // btn5   (U2 bit2 in current wiring)
    3    // btn6   (U2 bit3 in current wiring)
};

uint8_t g_signalBitIndex[kShiftSigCount] = {
    12, 9, 13, 14, 10, 11, 8, 15, 0, 1, 5, 4, 2, 3
};

const char* kSignalNames[kShiftSigCount] = {
    "up", "down", "left", "right", "press", "enca", "encb",
    "paddle", "btn1", "btn2", "btn3", "btn4", "btn5", "btn6"
};

bool testBit(const uint16_t value, const uint8_t bit) {
  return ((value >> bit) & 0x1U) != 0;
}

uint16_t readRaw16Once() {
  digitalWrite(HubPins::kShiftPl, LOW);
  delayMicroseconds(2);
  digitalWrite(HubPins::kShiftPl, HIGH);
  delayMicroseconds(2);

  SPI.beginTransaction(kShiftSpiSettings);
  const uint8_t highByte = SPI.transfer(0xFF);  // nearest register (U1)
  const uint8_t lowByte = SPI.transfer(0xFF);   // far register (U2)
  SPI.endTransaction();

  return static_cast<uint16_t>((static_cast<uint16_t>(highByte) << 8) | lowByte);
}

}  // namespace

void shift165Init() {
  pinMode(HubPins::kShiftPl, OUTPUT_H0H1);
  digitalWrite(HubPins::kShiftPl, HIGH);
  pinMode(HubPins::kShiftMiso, INPUT_PULLUP);

  SPI.setPins(HubPins::kShiftMiso, HubPins::kShiftSck, HubPins::kShiftDummyMosi);
  SPI.begin();
  digitalWrite(HubPins::kShiftPl, HIGH);
  shift165ResetDefaultMap();
}

uint16_t shift165ReadRaw16() {
  return readRaw16Once();
}

uint16_t shift165ReadPressed16() {
  return static_cast<uint16_t>(~shift165ReadRaw16());
}

void shift165DecodeSignals(const uint16_t pressed16, ShiftSignals& outSignals) {
  outSignals.up = testBit(pressed16, g_signalBitIndex[kShiftSigUp]);
  outSignals.down = testBit(pressed16, g_signalBitIndex[kShiftSigDown]);
  outSignals.left = testBit(pressed16, g_signalBitIndex[kShiftSigLeft]);
  outSignals.right = testBit(pressed16, g_signalBitIndex[kShiftSigRight]);
  outSignals.press = testBit(pressed16, g_signalBitIndex[kShiftSigPress]);
  outSignals.encA = testBit(pressed16, g_signalBitIndex[kShiftSigEncA]);
  outSignals.encB = testBit(pressed16, g_signalBitIndex[kShiftSigEncB]);
  outSignals.paddle = testBit(pressed16, g_signalBitIndex[kShiftSigPaddle]);
  outSignals.btn1 = testBit(pressed16, g_signalBitIndex[kShiftSigBtn1]);
  outSignals.btn2 = testBit(pressed16, g_signalBitIndex[kShiftSigBtn2]);
  outSignals.btn3 = testBit(pressed16, g_signalBitIndex[kShiftSigBtn3]);
  outSignals.btn4 = testBit(pressed16, g_signalBitIndex[kShiftSigBtn4]);
  outSignals.btn5 = testBit(pressed16, g_signalBitIndex[kShiftSigBtn5]);
  outSignals.btn6 = testBit(pressed16, g_signalBitIndex[kShiftSigBtn6]);
}

void shift165SetLatchLevel(const bool highLevel) {
  digitalWrite(HubPins::kShiftPl, highLevel ? HIGH : LOW);
}

bool shift165ReadLatchLevel() {
  return digitalRead(HubPins::kShiftPl) == HIGH;
}

void shift165ResetDefaultMap() {
  memcpy(g_signalBitIndex, kDefaultSignalBitIndex, sizeof(g_signalBitIndex));
}

bool shift165SetSignalBitIndex(const ShiftSignalId signal, const uint8_t bitIndex) {
  if (signal >= kShiftSigCount || bitIndex > 15) {
    return false;
  }
  g_signalBitIndex[signal] = bitIndex;
  return true;
}

uint8_t shift165GetSignalBitIndex(const ShiftSignalId signal) {
  if (signal >= kShiftSigCount) {
    return 0;
  }
  return g_signalBitIndex[signal];
}

const char* shift165SignalName(const ShiftSignalId signal) {
  if (signal >= kShiftSigCount) {
    return "";
  }
  return kSignalNames[signal];
}

bool shift165ParseSignalName(const char* text, ShiftSignalId& outSignal) {
  if (text == nullptr) {
    return false;
  }

  for (uint8_t i = 0; i < kShiftSigCount; ++i) {
    if (strcasecmp(text, kSignalNames[i]) == 0) {
      outSignal = static_cast<ShiftSignalId>(i);
      return true;
    }
  }

  if (strcasecmp(text, "a") == 0) {
    outSignal = kShiftSigEncA;
    return true;
  }
  if (strcasecmp(text, "b") == 0) {
    outSignal = kShiftSigEncB;
    return true;
  }
  if (strcasecmp(text, "p") == 0) {
    outSignal = kShiftSigPress;
    return true;
  }

  return false;
}
