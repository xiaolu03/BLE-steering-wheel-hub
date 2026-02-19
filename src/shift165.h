#pragma once

#include <Arduino.h>

enum ShiftSignalId : uint8_t {
  kShiftSigUp = 0,
  kShiftSigDown,
  kShiftSigLeft,
  kShiftSigRight,
  kShiftSigPress,
  kShiftSigEncA,
  kShiftSigEncB,
  kShiftSigPaddle,
  kShiftSigBtn1,
  kShiftSigBtn2,
  kShiftSigBtn3,
  kShiftSigBtn4,
  kShiftSigBtn5,
  kShiftSigBtn6,
  kShiftSigCount
};

struct ShiftSignals {
  bool up;
  bool down;
  bool left;
  bool right;
  bool press;
  bool encA;
  bool encB;
  bool paddle;
  bool btn1;
  bool btn2;
  bool btn3;
  bool btn4;
  bool btn5;
  bool btn6;
};

void shift165Init();
uint16_t shift165ReadRaw16();
uint16_t shift165ReadPressed16();
void shift165DecodeSignals(uint16_t pressed16, ShiftSignals& outSignals);
void shift165SetLatchLevel(bool highLevel);
bool shift165ReadLatchLevel();
void shift165ResetDefaultMap();
bool shift165SetSignalBitIndex(ShiftSignalId signal, uint8_t bitIndex);
uint8_t shift165GetSignalBitIndex(ShiftSignalId signal);
const char* shift165SignalName(ShiftSignalId signal);
bool shift165ParseSignalName(const char* text, ShiftSignalId& outSignal);
