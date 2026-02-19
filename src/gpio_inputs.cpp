#include "gpio_inputs.h"

#include "pin_map.h"

namespace {

constexpr uint32_t kDebounceMs = 5;

struct DebounceSlot {
  bool raw;
  bool stable;
  uint32_t changedAt;
};

DebounceSlot g_directSlots[HubPins::kDirectButtonCount];
bool g_initialized = false;

bool readPressed(const uint8_t pin) {
  if (pin == HubPins::kPaddleLeft) {
    return digitalRead(pin) == HIGH;
  }
  return digitalRead(pin) == LOW;
}

void ensureInit() {
  if (g_initialized) {
    return;
  }

  for (size_t i = 0; i < HubPins::kDirectButtonCount; ++i) {
    pinMode(HubPins::kDirectButtonPins[i], INPUT_PULLUP);
    const bool pressed = readPressed(HubPins::kDirectButtonPins[i]);
    g_directSlots[i].raw = pressed;
    g_directSlots[i].stable = pressed;
    g_directSlots[i].changedAt = millis();
  }

  g_initialized = true;
}

}  // namespace

void directInputsInit() {
  ensureInit();
}

uint32_t directButtonsReadStableMask() {
  ensureInit();

  const uint32_t now = millis();
  uint32_t mask = 0;

  for (size_t i = 0; i < HubPins::kDirectButtonCount; ++i) {
    const bool rawPressed = readPressed(HubPins::kDirectButtonPins[i]);
    DebounceSlot& slot = g_directSlots[i];

    if (rawPressed != slot.raw) {
      slot.raw = rawPressed;
      slot.changedAt = now;
    }

    if (slot.stable != slot.raw && static_cast<uint32_t>(now - slot.changedAt) >= kDebounceMs) {
      slot.stable = slot.raw;
    }

    if (slot.stable) {
      mask |= (1UL << i);
    }
  }

  return mask;
}
