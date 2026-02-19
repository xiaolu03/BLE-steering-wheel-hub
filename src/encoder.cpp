#include "encoder.h"

#include "pin_map.h"

namespace {

struct EncoderState {
  uint8_t prevState;
  int8_t accumulator;
  uint8_t pendingCw;
  uint8_t pendingCcw;
};

EncoderState g_left = {0, 0, 0, 0};
EncoderState g_right = {0, 0, 0, 0};

constexpr int8_t kTransitionTable[16] = {
    0, -1,  1,  0,
    1,  0,  0, -1,
   -1,  0,  0,  1,
    0,  1, -1,  0
};

uint8_t buildState(const bool a, const bool b) {
  return static_cast<uint8_t>((a ? 0x02 : 0x00) | (b ? 0x01 : 0x00));
}

void updateEncoder(EncoderState& encoder, const bool a, const bool b) {
  const uint8_t current = buildState(a, b);
  const uint8_t index = static_cast<uint8_t>((encoder.prevState << 2) | current);
  const int8_t delta = kTransitionTable[index];
  encoder.prevState = current;

  if (delta == 0) {
    return;
  }

  encoder.accumulator = static_cast<int8_t>(encoder.accumulator + delta);

  if (encoder.accumulator >= 4) {
    encoder.accumulator = 0;
    if (encoder.pendingCw < 255) {
      ++encoder.pendingCw;
    }
  } else if (encoder.accumulator <= -4) {
    encoder.accumulator = 0;
    if (encoder.pendingCcw < 255) {
      ++encoder.pendingCcw;
    }
  }
}

bool consumePending(uint8_t& pendingCount) {
  if (pendingCount == 0) {
    return false;
  }

  --pendingCount;
  return true;
}

}  // namespace

void encoderLeftInit() {
  pinMode(HubPins::kEncLeftA, INPUT_PULLUP);
  pinMode(HubPins::kEncLeftB, INPUT_PULLUP);
  g_left.prevState = buildState(digitalRead(HubPins::kEncLeftB) == LOW, digitalRead(HubPins::kEncLeftA) == LOW);
  g_left.accumulator = 0;
  g_left.pendingCw = 0;
  g_left.pendingCcw = 0;
}

void encoderRightInitFromShift() {
  g_right.prevState = 0;
  g_right.accumulator = 0;
  g_right.pendingCw = 0;
  g_right.pendingCcw = 0;
}

void encoderRightSyncState(const bool a, const bool b) {
  g_right.prevState = buildState(a, b);
  g_right.accumulator = 0;
  g_right.pendingCw = 0;
  g_right.pendingCcw = 0;
}

void encoderLeftUpdate(const bool a, const bool b) {
  updateEncoder(g_left, a, b);
}

void encoderRightUpdate(const bool a, const bool b) {
  updateEncoder(g_right, a, b);
}

bool consumeLeftPulseCw() {
  return consumePending(g_left.pendingCw);
}

bool consumeLeftPulseCcw() {
  return consumePending(g_left.pendingCcw);
}

bool consumeRightPulseCw() {
  return consumePending(g_right.pendingCw);
}

bool consumeRightPulseCcw() {
  return consumePending(g_right.pendingCcw);
}
