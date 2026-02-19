#include "power_mgmt.h"

#include <Arduino.h>
#include <bluefruit.h>
#include <nrf_gpio.h>
#include <nrf_sdm.h>
#include <nrf_soc.h>

#include "pin_map.h"

namespace {

constexpr uint32_t kIdleTimeoutMs = 120000;
uint32_t g_lastActivityMs = 0;

bool timeoutElapsed(const uint32_t now, const uint32_t start, const uint32_t intervalMs) {
  return static_cast<uint32_t>(now - start) >= intervalMs;
}

bool isSoftDeviceEnabled() {
  uint8_t enabled = 0;
  (void)sd_softdevice_is_enabled(&enabled);
  return enabled != 0;
}

void disconnectAllIfNeeded() {
  uint16_t handles[BLE_MAX_CONNECTION];
  const uint8_t connectedCount = Bluefruit.getConnectedHandles(handles, BLE_MAX_CONNECTION);
  for (uint8_t i = 0; i < connectedCount; ++i) {
    Bluefruit.disconnect(handles[i]);
  }
}

}  // namespace

void powerRecordActivity() {
  g_lastActivityMs = millis();
}

void enterSystemOffWithWakePins() {
  extern const uint32_t g_ADigitalPinMap[];

  for (size_t i = 0; i < HubPins::kWakePinCount; ++i) {
    const uint32_t nrfPin = g_ADigitalPinMap[HubPins::kWakePins[i]];
    nrf_gpio_cfg_sense_input(nrfPin, NRF_GPIO_PIN_PULLUP, NRF_GPIO_PIN_SENSE_LOW);
  }

  if (isSoftDeviceEnabled()) {
    (void)sd_power_system_off();
  } else {
    NRF_POWER->SYSTEMOFF = 1;
    __DSB();
    while (true) {
      __WFE();
    }
  }
}

void powerTickAndSleepIfIdle() {
  const uint32_t now = millis();
  if (!timeoutElapsed(now, g_lastActivityMs, kIdleTimeoutMs)) {
    return;
  }

  disconnectAllIfNeeded();
  delay(20);
  Bluefruit.Advertising.stop();
  delay(20);
  enterSystemOffWithWakePins();
}
