#include "battery.h"

#include "pin_map.h"

namespace {

constexpr uint8_t kSamples = 8;
constexpr uint16_t kVMinMv = 3300;
constexpr uint16_t kVMaxMv = 4200;
constexpr uint32_t kAdcMax = 4095;
constexpr uint32_t kPinFullScaleMv = 3600;
constexpr uint32_t kDividerMultiplier = 2;

}  // namespace

void batteryInit() {
  analogReadResolution(12);
  analogSampleTime(40);
  analogOversampling(8);
}

uint16_t batteryReadMillivolts() {
  uint32_t sum = 0;
  for (uint8_t i = 0; i < kSamples; ++i) {
    sum += analogRead(HubPins::kBatteryAdc);
  }

  const uint32_t raw = sum / kSamples;
  const uint32_t pinMv = (raw * kPinFullScaleMv + (kAdcMax / 2)) / kAdcMax;
  const uint32_t batteryMv = pinMv * kDividerMultiplier;
  return static_cast<uint16_t>(batteryMv);
}

uint8_t batteryReadPercent() {
  const uint16_t mv = batteryReadMillivolts();
  if (mv <= kVMinMv) {
    return 0;
  }
  if (mv >= kVMaxMv) {
    return 100;
  }
  const uint32_t percent = (static_cast<uint32_t>(mv - kVMinMv) * 100U) / (kVMaxMv - kVMinMv);
  return static_cast<uint8_t>(percent);
}
