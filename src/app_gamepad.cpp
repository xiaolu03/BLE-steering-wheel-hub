#include <Arduino.h>
#include <bluefruit.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "battery.h"
#include "encoder.h"
#include "gpio_inputs.h"
#include "pin_map.h"
#include "power_mgmt.h"
#include "shift165.h"

#ifndef ENABLE_SHIFT_SLAVE
#define ENABLE_SHIFT_SLAVE 1
#endif

#ifndef DEBUG_PULSE_MS
#define DEBUG_PULSE_MS 20
#endif

#ifndef HUB_VERBOSE_UART
#define HUB_VERBOSE_UART 0
#endif

namespace {

BLEDis g_bleDis;
BLEBas g_bleBas;
BLEHidGamepad g_bleGamepad;
BLEUart g_bleUart;
hid_gamepad_report_t g_report = {0, 0, 0, 0, 0, 0, GAMEPAD_HAT_CENTERED, 0};

constexpr uint32_t kScanIntervalMs = 1;
constexpr uint32_t kReportMinIntervalMs = 5;
constexpr uint32_t kBatteryUpdateIntervalMs = 30000;
constexpr uint32_t kDebounceMs = 5;
constexpr uint32_t kDefaultPulseMs = DEBUG_PULSE_MS;
constexpr uint32_t kDebugBatteryPushIntervalMs = 10000;
constexpr size_t kCmdBufferSize = 64;
constexpr bool kEnableShiftSlave = (ENABLE_SHIFT_SLAVE != 0);
constexpr bool kVerboseUartAuto = (HUB_VERBOSE_UART != 0);

enum RightStateIndex : uint8_t {
  kRUp = 0,
  kRDown,
  kRLeft,
  kRRight,
  kRPress,
  kRPaddle,
  kRBtn1,
  kRBtn2,
  kRBtn3,
  kRBtn4,
  kRBtn5,
  kRBtn6,
  kRStateCount
};

struct DebounceState {
  bool raw;
  bool stable;
  uint32_t changedAt;
};

DebounceState g_rightState[kRStateCount];

uint32_t g_lastScanAt = 0;
uint32_t g_lastReportAt = 0;
uint32_t g_lastBatteryAt = 0;
uint8_t g_lastBatteryPct = 255;
bool g_wasConnected = false;
bool g_reportDirty = true;
bool g_shiftScanEnabled = true;

uint32_t g_directMask = 0;
uint32_t g_lastButtons = 0;
uint32_t g_lastDebugBatteryPushAt = 0;

uint32_t g_leftPulseCwUntil = 0;
uint32_t g_leftPulseCcwUntil = 0;
uint32_t g_rightPulseCwUntil = 0;
uint32_t g_rightPulseCcwUntil = 0;
uint32_t g_pulseMs = kDefaultPulseMs;
uint32_t g_leftCwCount = 0;
uint32_t g_leftCcwCount = 0;
uint32_t g_rightCwCount = 0;
uint32_t g_rightCcwCount = 0;
bool g_lastRightEncA = false;
bool g_lastRightEncB = false;
char g_cmdBuffer[kCmdBufferSize];
size_t g_cmdLength = 0;

void initRightState(const ShiftSignals& signals, uint32_t now);

void uartPrintln(const char* message) {
  if (!Bluefruit.connected()) {
    return;
  }
  g_bleUart.println(message);
}

void uartPrintBattery() {
  char line[64];
  const uint16_t mv = batteryReadMillivolts();
  const uint8_t pct = batteryReadPercent();
  snprintf(line, sizeof(line), "BAT %umV %u%%", mv, pct);
  uartPrintln(line);
}

void uartPrintButtons() {
  char line[64];
  snprintf(line, sizeof(line), "KEYS 0x%08lX", static_cast<unsigned long>(g_lastButtons));
  uartPrintln(line);
}

void uartPrintShift() {
  if (!kEnableShiftSlave) {
    uartPrintln("SHIFT disabled (ENABLE_SHIFT_SLAVE=0)");
    return;
  }

  const uint16_t raw = shift165ReadRaw16();
  const uint16_t pressed = static_cast<uint16_t>(~raw);
  ShiftSignals sig = {};
  shift165DecodeSignals(pressed, sig);

  char line[160];
  snprintf(line, sizeof(line),
           "SHIFT raw=0x%04X pressed=0x%04X u%d d%d l%d r%d p%d a%d b%d pd%d b1%d b2%d b3%d b4%d b5%d b6%d",
           raw, pressed,
           sig.up ? 1 : 0, sig.down ? 1 : 0, sig.left ? 1 : 0, sig.right ? 1 : 0,
           sig.press ? 1 : 0, sig.encA ? 1 : 0, sig.encB ? 1 : 0, sig.paddle ? 1 : 0,
           sig.btn1 ? 1 : 0, sig.btn2 ? 1 : 0, sig.btn3 ? 1 : 0, sig.btn4 ? 1 : 0,
           sig.btn5 ? 1 : 0, sig.btn6 ? 1 : 0);
  uartPrintln(line);
}

void uartPrintShiftMap() {
  if (!kEnableShiftSlave) {
    uartPrintln("SHIFT disabled (ENABLE_SHIFT_SLAVE=0)");
    return;
  }

  char line[160];
  snprintf(
      line, sizeof(line),
      "MAP up=%u down=%u left=%u right=%u press=%u enca=%u encb=%u paddle=%u",
      static_cast<unsigned>(shift165GetSignalBitIndex(kShiftSigUp)),
      static_cast<unsigned>(shift165GetSignalBitIndex(kShiftSigDown)),
      static_cast<unsigned>(shift165GetSignalBitIndex(kShiftSigLeft)),
      static_cast<unsigned>(shift165GetSignalBitIndex(kShiftSigRight)),
      static_cast<unsigned>(shift165GetSignalBitIndex(kShiftSigPress)),
      static_cast<unsigned>(shift165GetSignalBitIndex(kShiftSigEncA)),
      static_cast<unsigned>(shift165GetSignalBitIndex(kShiftSigEncB)),
      static_cast<unsigned>(shift165GetSignalBitIndex(kShiftSigPaddle)));
  uartPrintln(line);

  snprintf(
      line, sizeof(line), "MAP btn1=%u btn2=%u btn3=%u btn4=%u btn5=%u btn6=%u",
      static_cast<unsigned>(shift165GetSignalBitIndex(kShiftSigBtn1)),
      static_cast<unsigned>(shift165GetSignalBitIndex(kShiftSigBtn2)),
      static_cast<unsigned>(shift165GetSignalBitIndex(kShiftSigBtn3)),
      static_cast<unsigned>(shift165GetSignalBitIndex(kShiftSigBtn4)),
      static_cast<unsigned>(shift165GetSignalBitIndex(kShiftSigBtn5)),
      static_cast<unsigned>(shift165GetSignalBitIndex(kShiftSigBtn6)));
  uartPrintln(line);
}

void uartPrintShiftBits() {
  if (!kEnableShiftSlave) {
    uartPrintln("SHIFT disabled (ENABLE_SHIFT_SLAVE=0)");
    return;
  }

  const uint16_t raw = shift165ReadRaw16();
  const uint16_t pressed = static_cast<uint16_t>(~raw);

  char bitsText[80];
  size_t offset = 0;
  for (uint8_t bit = 0; bit < 16; ++bit) {
    if (((pressed >> bit) & 0x1U) == 0) {
      continue;
    }
    const int written = snprintf(bitsText + offset, sizeof(bitsText) - offset, "%u,", static_cast<unsigned>(bit));
    if (written <= 0 || static_cast<size_t>(written) >= (sizeof(bitsText) - offset)) {
      break;
    }
    offset += static_cast<size_t>(written);
  }

  if (offset == 0) {
    strncpy(bitsText, "none", sizeof(bitsText));
    bitsText[sizeof(bitsText) - 1] = '\0';
  } else {
    bitsText[offset - 1] = '\0';
  }

  char line[160];
  snprintf(line, sizeof(line), "SHIFTBITS raw=0x%04X pressed=0x%04X bits=%s", raw, pressed, bitsText);
  uartPrintln(line);
}

void uartPrintEncoderStat() {
  char line[192];
  const bool leftA = digitalRead(HubPins::kEncLeftA) == LOW;
  const bool leftB = digitalRead(HubPins::kEncLeftB) == LOW;

  snprintf(line, sizeof(line),
           "ENC Lcw=%lu Lccw=%lu La=%u Lb=%u Rcw=%lu Rccw=%lu Ra=%u Rb=%u P=%lums",
           static_cast<unsigned long>(g_leftCwCount),
           static_cast<unsigned long>(g_leftCcwCount),
           leftA ? 1U : 0U,
           leftB ? 1U : 0U,
           static_cast<unsigned long>(g_rightCwCount),
           static_cast<unsigned long>(g_rightCcwCount),
           g_lastRightEncA ? 1U : 0U,
           g_lastRightEncB ? 1U : 0U,
           static_cast<unsigned long>(g_pulseMs));
  uartPrintln(line);
}

void handleUartCommand(char* commandLine) {
  char* context = nullptr;
  char* cmd = strtok_r(commandLine, " ", &context);
  if (cmd == nullptr) {
    return;
  }

  if (strcasecmp(cmd, "help") == 0) {
    uartPrintln("CMD help|bat|keys|shift|shiftbits|map|map set <sig> <bit>|map def|pl [0|1]|shiftscan [0|1]|encstat|encclr|pulse [ms]|beep <hz> <ms>");
    return;
  }

  if (strcasecmp(cmd, "bat") == 0) {
    uartPrintBattery();
    powerRecordActivity();
    return;
  }

  if (strcasecmp(cmd, "keys") == 0) {
    uartPrintButtons();
    powerRecordActivity();
    return;
  }

  if (strcasecmp(cmd, "shift") == 0) {
    uartPrintShift();
    powerRecordActivity();
    return;
  }

  if (strcasecmp(cmd, "shiftbits") == 0) {
    uartPrintShiftBits();
    powerRecordActivity();
    return;
  }

  if (strcasecmp(cmd, "encstat") == 0) {
    uartPrintEncoderStat();
    powerRecordActivity();
    return;
  }

  if (strcasecmp(cmd, "encclr") == 0) {
    g_leftCwCount = 0;
    g_leftCcwCount = 0;
    g_rightCwCount = 0;
    g_rightCcwCount = 0;
    uartPrintln("ENC counters cleared");
    return;
  }

  if (strcasecmp(cmd, "pulse") == 0) {
    char* pulseText = strtok_r(nullptr, " ", &context);
    if (pulseText != nullptr) {
      const unsigned long pulse = strtoul(pulseText, nullptr, 10);
      if (pulse < 5 || pulse > 300) {
        uartPrintln("ERR pulse range: 5..300");
        return;
      }
      g_pulseMs = static_cast<uint32_t>(pulse);
    }

    char line[48];
    snprintf(line, sizeof(line), "PULSE %lums", static_cast<unsigned long>(g_pulseMs));
    uartPrintln(line);
    return;
  }

  if (strcasecmp(cmd, "pl") == 0) {
    if (!kEnableShiftSlave) {
      uartPrintln("SHIFT disabled (ENABLE_SHIFT_SLAVE=0)");
      return;
    }

    char* levelText = strtok_r(nullptr, " ", &context);
    if (levelText != nullptr) {
      if (strcmp(levelText, "1") == 0 || strcasecmp(levelText, "high") == 0) {
        shift165SetLatchLevel(true);
      } else if (strcmp(levelText, "0") == 0 || strcasecmp(levelText, "low") == 0) {
        shift165SetLatchLevel(false);
      } else {
        uartPrintln("ERR pl usage: pl | pl 1 | pl 0");
        return;
      }
    }

    uartPrintln(shift165ReadLatchLevel() ? "PL=1" : "PL=0");
    return;
  }

  if (strcasecmp(cmd, "shiftscan") == 0) {
    if (!kEnableShiftSlave) {
      uartPrintln("SHIFT disabled (ENABLE_SHIFT_SLAVE=0)");
      return;
    }

    char* enableText = strtok_r(nullptr, " ", &context);
    if (enableText == nullptr) {
      uartPrintln(g_shiftScanEnabled ? "SHIFTSCAN=1" : "SHIFTSCAN=0");
      return;
    }

    if (strcmp(enableText, "1") == 0 || strcasecmp(enableText, "on") == 0) {
      g_shiftScanEnabled = true;
      ShiftSignals shiftSignals = {};
      shift165DecodeSignals(shift165ReadPressed16(), shiftSignals);
      initRightState(shiftSignals, millis());
      encoderRightSyncState(shiftSignals.encA, shiftSignals.encB);
      g_lastRightEncA = shiftSignals.encA;
      g_lastRightEncB = shiftSignals.encB;
      uartPrintln("SHIFTSCAN=1");
      return;
    }

    if (strcmp(enableText, "0") == 0 || strcasecmp(enableText, "off") == 0) {
      g_shiftScanEnabled = false;
      shift165SetLatchLevel(true);
      for (uint8_t index = 0; index < kRStateCount; ++index) {
        g_rightState[index].raw = false;
        g_rightState[index].stable = false;
      }
      g_rightPulseCwUntil = 0;
      g_rightPulseCcwUntil = 0;
      g_reportDirty = true;
      uartPrintln("SHIFTSCAN=0");
      return;
    }

    uartPrintln("ERR shiftscan usage: shiftscan | shiftscan 1 | shiftscan 0");
    return;
  }

  if (strcasecmp(cmd, "map") == 0) {
    if (!kEnableShiftSlave) {
      uartPrintln("SHIFT disabled (ENABLE_SHIFT_SLAVE=0)");
      return;
    }

    char* sub = strtok_r(nullptr, " ", &context);
    if (sub == nullptr) {
      uartPrintShiftMap();
      powerRecordActivity();
      return;
    }

    if (strcasecmp(sub, "def") == 0) {
      shift165ResetDefaultMap();
      uartPrintln("OK map reset to defaults");
      uartPrintShiftMap();
      powerRecordActivity();
      return;
    }

    if (strcasecmp(sub, "set") == 0) {
      char* sigText = strtok_r(nullptr, " ", &context);
      char* bitText = strtok_r(nullptr, " ", &context);
      if (sigText == nullptr || bitText == nullptr) {
        uartPrintln("ERR map usage: map set <sig> <bit0..15>");
        return;
      }

      ShiftSignalId signal = kShiftSigUp;
      if (!shift165ParseSignalName(sigText, signal)) {
        uartPrintln("ERR sig: up/down/left/right/press/enca/encb/paddle/btn1..btn6");
        return;
      }

      const unsigned long bitValue = strtoul(bitText, nullptr, 10);
      if (!shift165SetSignalBitIndex(signal, static_cast<uint8_t>(bitValue))) {
        uartPrintln("ERR bit out of range (0..15)");
        return;
      }

      char line[64];
      snprintf(line, sizeof(line), "OK map %s=%lu", shift165SignalName(signal), bitValue);
      uartPrintln(line);
      uartPrintShiftMap();
      powerRecordActivity();
      return;
    }

    uartPrintln("ERR map usage: map | map def | map set <sig> <bit>");
    return;
  }

  if (strcasecmp(cmd, "beep") == 0) {
    char* freqText = strtok_r(nullptr, " ", &context);
    char* durText = strtok_r(nullptr, " ", &context);
    if (freqText == nullptr || durText == nullptr) {
      uartPrintln("ERR beep usage: beep <hz> <ms>");
      return;
    }

    const unsigned long freq = strtoul(freqText, nullptr, 10);
    const unsigned long dur = strtoul(durText, nullptr, 10);
    tone(HubPins::kBuzzer, static_cast<unsigned int>(freq), static_cast<unsigned long>(dur));

    char line[64];
    snprintf(line, sizeof(line), "BEEP %luhz %lums", freq, dur);
    uartPrintln(line);
    powerRecordActivity();
    return;
  }

  uartPrintln("ERR unknown cmd");
}

void processBleUartRx() {
  while (g_bleUart.available() > 0) {
    const int byteValue = g_bleUart.read();
    if (byteValue < 0) {
      break;
    }

    const char ch = static_cast<char>(byteValue);

    if (ch == '\r') {
      continue;
    }

    if (ch == '\n') {
      g_cmdBuffer[g_cmdLength] = '\0';
      handleUartCommand(g_cmdBuffer);
      g_cmdLength = 0;
      continue;
    }

    if (g_cmdLength < (kCmdBufferSize - 1)) {
      g_cmdBuffer[g_cmdLength++] = ch;
    } else {
      g_cmdLength = 0;
      uartPrintln("ERR cmd too long");
    }
  }
}

bool pulseActiveUntil(const uint32_t untilMs, const uint32_t nowMs) {
  return static_cast<int32_t>(untilMs - nowMs) > 0;
}

bool debounceUpdate(DebounceState& state, const bool raw, const uint32_t now) {
  if (raw != state.raw) {
    state.raw = raw;
    state.changedAt = now;
  }

  if (state.stable != state.raw && static_cast<uint32_t>(now - state.changedAt) >= kDebounceMs) {
    state.stable = state.raw;
    return true;
  }

  return false;
}

void applyRightRaw(const bool raw[kRStateCount], const uint32_t now, bool& changedOut) {
  for (uint8_t i = 0; i < kRStateCount; ++i) {
    if (debounceUpdate(g_rightState[i], raw[i], now)) {
      changedOut = true;
    }
  }
}

void buildRightRawNormalized(const ShiftSignals& signals, bool raw[kRStateCount]) {
  // Current 7-way wiring reports DOWN and PUSH on the same physical pattern.
  // Keep DOWN, drop PUSH, and derive DOWN from "action line only" condition.
  const bool downDerived = signals.press && !signals.up && !signals.left && !signals.right;

  raw[kRUp] = signals.up;
  raw[kRDown] = downDerived;
  raw[kRLeft] = signals.left;
  raw[kRRight] = signals.right;
  raw[kRPress] = false;
  raw[kRPaddle] = !signals.paddle;
  raw[kRBtn1] = signals.btn1;
  raw[kRBtn2] = signals.btn2;
  raw[kRBtn3] = signals.btn3;
  raw[kRBtn4] = signals.btn4;
  raw[kRBtn5] = signals.btn5;
  raw[kRBtn6] = signals.btn6;
}

uint32_t composeButtons(const uint32_t now) {
  uint32_t mask = 0;

  // bit0..bit7: direct state keys on left master board.
  mask |= (g_directMask & 0xFFUL);

  // bit8..bit9: left encoder pulse buttons.
  if (pulseActiveUntil(g_leftPulseCwUntil, now)) {
    mask |= (1UL << 8);
  }
  if (pulseActiveUntil(g_leftPulseCcwUntil, now)) {
    mask |= (1UL << 9);
  }

  if (!kEnableShiftSlave) {
    return mask;
  }

  // bit10..bit21: right state keys from 74HC165.
  if (g_rightState[kRUp].stable) mask |= (1UL << 10);
  if (g_rightState[kRDown].stable) mask |= (1UL << 11);
  if (g_rightState[kRLeft].stable) mask |= (1UL << 12);
  if (g_rightState[kRRight].stable) mask |= (1UL << 13);
  if (g_rightState[kRPress].stable) mask |= (1UL << 14);
  if (g_rightState[kRPaddle].stable) mask |= (1UL << 15);
  if (g_rightState[kRBtn1].stable) mask |= (1UL << 16);
  if (g_rightState[kRBtn2].stable) mask |= (1UL << 17);
  if (g_rightState[kRBtn3].stable) mask |= (1UL << 18);
  if (g_rightState[kRBtn4].stable) mask |= (1UL << 19);
  if (g_rightState[kRBtn5].stable) mask |= (1UL << 20);
  if (g_rightState[kRBtn6].stable) mask |= (1UL << 21);

  // bit22..bit23: right 7-way encoder pulse buttons.
  if (pulseActiveUntil(g_rightPulseCwUntil, now)) {
    mask |= (1UL << 22);
  }
  if (pulseActiveUntil(g_rightPulseCcwUntil, now)) {
    mask |= (1UL << 23);
  }

  return mask;
}

bool sendReportIfConnected(const uint32_t buttons, const uint32_t now) {
  if (!Bluefruit.connected()) {
    return false;
  }
  if (static_cast<uint32_t>(now - g_lastReportAt) < kReportMinIntervalMs) {
    return false;
  }

  g_report.x = 0;
  g_report.y = 0;
  g_report.z = 0;
  g_report.rz = 0;
  g_report.rx = 0;
  g_report.ry = 0;
  g_report.hat = GAMEPAD_HAT_CENTERED;
  g_report.buttons = buttons;

  g_bleGamepad.report(&g_report);
  g_lastReportAt = now;
  g_reportDirty = false;
  return true;
}

void startAdvertising() {
  Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
  Bluefruit.Advertising.addTxPower();
  Bluefruit.Advertising.addAppearance(BLE_APPEARANCE_HID_GAMEPAD);
  Bluefruit.Advertising.addService(g_bleGamepad);
  Bluefruit.Advertising.addService(g_bleBas);
  Bluefruit.Advertising.addService(g_bleUart);
  Bluefruit.Advertising.addName();

  Bluefruit.Advertising.restartOnDisconnect(true);
  Bluefruit.Advertising.setInterval(32, 244);
  Bluefruit.Advertising.setFastTimeout(30);
  Bluefruit.Advertising.start(0);
}

void initBle() {
  Bluefruit.begin();
  Bluefruit.setTxPower(4);
  Bluefruit.setName("OpenFFB Hub");

  g_bleDis.setManufacturer("OpenFFB");
  g_bleDis.setModel("Wireless Hub");
  g_bleDis.begin();

  g_bleBas.begin();
  g_bleBas.write(g_lastBatteryPct);

  g_bleGamepad.begin();
  g_bleUart.begin();

  startAdvertising();
}

void initRightState(const ShiftSignals& signals, const uint32_t now) {
  bool raw[kRStateCount] = {};
  buildRightRawNormalized(signals, raw);

  for (uint8_t i = 0; i < kRStateCount; ++i) {
    g_rightState[i].raw = raw[i];
    g_rightState[i].stable = raw[i];
    g_rightState[i].changedAt = now;
  }
}

void initRightStateDisabled(const uint32_t now) {
  for (uint8_t i = 0; i < kRStateCount; ++i) {
    g_rightState[i].raw = false;
    g_rightState[i].stable = false;
    g_rightState[i].changedAt = now;
  }
}

void updateBatteryService(const uint32_t now) {
  if (static_cast<uint32_t>(now - g_lastBatteryAt) < kBatteryUpdateIntervalMs) {
    return;
  }

  g_lastBatteryAt = now;
  const uint8_t pct = batteryReadPercent();
  if (pct == g_lastBatteryPct) {
    return;
  }

  g_lastBatteryPct = pct;
  g_bleBas.write(pct);
  if (Bluefruit.connected()) {
    g_bleBas.notify(pct);
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);

  batteryInit();
  directInputsInit();
  encoderLeftInit();

  if (kEnableShiftSlave) {
    shift165Init();
    encoderRightInitFromShift();
    g_shiftScanEnabled = true;
  }

  g_directMask = directButtonsReadStableMask();
  g_lastBatteryPct = batteryReadPercent();
  g_lastBatteryAt = millis();

  if (kEnableShiftSlave) {
    ShiftSignals initialShift = {};
    shift165DecodeSignals(shift165ReadPressed16(), initialShift);
    initRightState(initialShift, millis());
    encoderRightSyncState(initialShift.encA, initialShift.encB);
    g_lastRightEncA = initialShift.encA;
    g_lastRightEncB = initialShift.encB;
  } else {
    initRightStateDisabled(millis());
  }

  initBle();

  g_lastButtons = composeButtons(millis());
  g_reportDirty = true;
  g_lastDebugBatteryPushAt = millis();
  powerRecordActivity();
}

void loop() {
  powerTickAndSleepIfIdle();

  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - g_lastScanAt) < kScanIntervalMs) {
    return;
  }
  g_lastScanAt = now;

  bool activity = false;

  const uint32_t directMask = directButtonsReadStableMask();
  if (directMask != g_directMask) {
    g_directMask = directMask;
    activity = true;
  }

  encoderLeftUpdate(digitalRead(HubPins::kEncLeftB) == LOW, digitalRead(HubPins::kEncLeftA) == LOW);

  if (kEnableShiftSlave && g_shiftScanEnabled) {
    ShiftSignals shiftSignals = {};
    shift165DecodeSignals(shift165ReadPressed16(), shiftSignals);
    g_lastRightEncA = shiftSignals.encA;
    g_lastRightEncB = shiftSignals.encB;
    encoderRightUpdate(shiftSignals.encA, shiftSignals.encB);

    bool rightRaw[kRStateCount] = {};
    buildRightRawNormalized(shiftSignals, rightRaw);
    applyRightRaw(rightRaw, now, activity);
  }

  if (consumeLeftPulseCw()) {
    g_leftPulseCwUntil = now + g_pulseMs;
    ++g_leftCwCount;
    activity = true;
  }
  if (consumeLeftPulseCcw()) {
    g_leftPulseCcwUntil = now + g_pulseMs;
    ++g_leftCcwCount;
    activity = true;
  }
  if (kEnableShiftSlave && g_shiftScanEnabled) {
    if (consumeRightPulseCw()) {
      g_rightPulseCwUntil = now + g_pulseMs;
      ++g_rightCwCount;
      activity = true;
    }
    if (consumeRightPulseCcw()) {
      g_rightPulseCcwUntil = now + g_pulseMs;
      ++g_rightCcwCount;
      activity = true;
    }
  }

  if (activity) {
    powerRecordActivity();
  }

  const uint32_t buttons = composeButtons(now);
  const bool buttonsChanged = buttons != g_lastButtons;
  if (buttonsChanged) {
    g_lastButtons = buttons;
    g_reportDirty = true;
    if (kVerboseUartAuto) {
      uartPrintButtons();
    }
  }

  const bool connected = Bluefruit.connected();
  if (connected && !g_wasConnected) {
    g_reportDirty = true;
    if (kVerboseUartAuto) {
      uartPrintln("DBG connected");
      uartPrintln("CMD help|bat|keys|shift|shiftbits|map|map set <sig> <bit>|map def|pl [0|1]|shiftscan [0|1]|encstat|encclr|pulse [ms]|beep <hz> <ms>");
      uartPrintBattery();
    }
  }
  if (!connected && g_wasConnected) {
  }
  g_wasConnected = connected;

  if (connected && g_reportDirty) {
    sendReportIfConnected(g_lastButtons, now);
  }

  if (connected) {
    processBleUartRx();
    if (kVerboseUartAuto && static_cast<uint32_t>(now - g_lastDebugBatteryPushAt) >= kDebugBatteryPushIntervalMs) {
      g_lastDebugBatteryPushAt = now;
      uartPrintBattery();
    }
  }

  updateBatteryService(now);
}
