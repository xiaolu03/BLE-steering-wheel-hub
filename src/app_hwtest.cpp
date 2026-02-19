#include <Arduino.h>
#include <MiniShell.h>

#include "battery.h"
#include "encoder.h"
#include "gpio_inputs.h"
#include "pin_map.h"
#include "shift165.h"

#ifndef ENABLE_SHIFT_SLAVE
#define ENABLE_SHIFT_SLAVE 1
#endif

namespace {

MiniShell g_shell(&Serial, 96);
uint32_t g_lastDirectMask = 0;
uint32_t g_lastBatteryPrintMs = 0;
bool g_leftCwPrev = false;
bool g_leftCcwPrev = false;
constexpr bool kEnableShiftSlave = (ENABLE_SHIFT_SLAVE != 0);

void printBits16(const uint16_t value) {
  for (int8_t bit = 15; bit >= 0; --bit) {
    Serial.print((value >> bit) & 0x1U);
  }
}

void printBattery() {
  const uint16_t mv = batteryReadMillivolts();
  const uint8_t pct = batteryReadPercent();
  Serial.print("[BAT] ");
  Serial.print(mv);
  Serial.print(" mV, ");
  Serial.print(static_cast<uint32_t>(pct));
  Serial.println("%");
}

void printDirectMask(const uint32_t mask) {
  Serial.print("[PINS] direct_mask=0x");
  Serial.println(mask, HEX);
  for (size_t i = 0; i < HubPins::kDirectButtonCount; ++i) {
    const bool pressed = ((mask >> i) & 0x1U) != 0;
    Serial.print("  ");
    Serial.print(HubPins::kDirectButtonNames[i]);
    Serial.print(": ");
    Serial.println(pressed ? "PRESSED" : "released");
  }
}

void printShift() {
  if (!kEnableShiftSlave) {
    Serial.println("[SHIFT] disabled (ENABLE_SHIFT_SLAVE=0)");
    return;
  }

  const uint16_t raw = shift165ReadRaw16();
  const uint16_t pressed = static_cast<uint16_t>(~raw);
  ShiftSignals signals;
  shift165DecodeSignals(pressed, signals);

  Serial.print("[SHIFT] raw=0x");
  if (raw < 0x1000) Serial.print("0");
  if (raw < 0x100) Serial.print("0");
  if (raw < 0x10) Serial.print("0");
  Serial.print(raw, HEX);
  Serial.print(" pressed=0x");
  if (pressed < 0x1000) Serial.print("0");
  if (pressed < 0x100) Serial.print("0");
  if (pressed < 0x10) Serial.print("0");
  Serial.println(pressed, HEX);

  Serial.print("[SHIFT] raw_bits=");
  printBits16(raw);
  Serial.println();
  Serial.print("[SHIFT] pressed_bits=");
  printBits16(pressed);
  Serial.println();

  Serial.print("[SHIFT] up=");
  Serial.print(signals.up ? 1 : 0);
  Serial.print(" down=");
  Serial.print(signals.down ? 1 : 0);
  Serial.print(" left=");
  Serial.print(signals.left ? 1 : 0);
  Serial.print(" right=");
  Serial.print(signals.right ? 1 : 0);
  Serial.print(" press=");
  Serial.print(signals.press ? 1 : 0);
  Serial.print(" encA=");
  Serial.print(signals.encA ? 1 : 0);
  Serial.print(" encB=");
  Serial.print(signals.encB ? 1 : 0);
  Serial.print(" paddle=");
  Serial.print(signals.paddle ? 1 : 0);
  Serial.print(" btn1=");
  Serial.print(signals.btn1 ? 1 : 0);
  Serial.print(" btn2=");
  Serial.print(signals.btn2 ? 1 : 0);
  Serial.print(" btn3=");
  Serial.print(signals.btn3 ? 1 : 0);
  Serial.print(" btn4=");
  Serial.print(signals.btn4 ? 1 : 0);
  Serial.print(" btn5=");
  Serial.print(signals.btn5 ? 1 : 0);
  Serial.print(" btn6=");
  Serial.println(signals.btn6 ? 1 : 0);
}

int cmdBeep(int argc, char* argv[]) {
  if (argc < 3) {
    Serial.println("usage: beep <freq_hz> <duration_ms>");
    return -1;
  }

  const uint32_t freq = strtoul(argv[1], nullptr, 10);
  const uint32_t duration = strtoul(argv[2], nullptr, 10);
  tone(HubPins::kBuzzer, static_cast<unsigned int>(freq), static_cast<unsigned long>(duration));
  return 0;
}

int cmdBat(int argc, char* argv[]) {
  (void)argc;
  (void)argv;
  printBattery();
  return 0;
}

int cmdPins(int argc, char* argv[]) {
  (void)argc;
  (void)argv;
  printDirectMask(directButtonsReadStableMask());
  return 0;
}

int cmdShift(int argc, char* argv[]) {
  (void)argc;
  (void)argv;
  printShift();
  return 0;
}

const cmd_t kCommands[] = {
    {"beep", cmdBeep, "beep <freq_hz> <duration_ms>"},
    {"bat", cmdBat, "read battery voltage and percent"},
    {"pins", cmdPins, "print stable direct GPIO button state"},
    {"shift", cmdShift, "read one frame from cascaded 74HC165"},
    {nullptr, nullptr, nullptr}
};

void printBanner() {
  Serial.println();
  Serial.println("=== OpenFFB Hub HW Test ===");
  Serial.println("Build: hwtest");
  Serial.println("NFCT P0.09/P0.10 configured as GPIO via CONFIG_NFCT_PINS_AS_GPIOS.");
  Serial.println("If this is first boot after flashing, one automatic reset is expected.");
  Serial.println("Commands: beep, bat, pins, shift");
  Serial.println("Prompt: hw>");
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
  }

  g_lastDirectMask = directButtonsReadStableMask();
  g_lastBatteryPrintMs = millis();

  printBanner();
  printBattery();
  printDirectMask(g_lastDirectMask);

  tone(HubPins::kBuzzer, 2000, 80);
  delay(100);
  tone(HubPins::kBuzzer, 2600, 80);

  Serial.print("hw> ");
}

void loop() {
  g_shell.process("hw> ", kCommands);

  const uint32_t now = millis();

  const uint32_t directMask = directButtonsReadStableMask();
  if (directMask != g_lastDirectMask) {
    const uint32_t changed = directMask ^ g_lastDirectMask;
    for (size_t i = 0; i < HubPins::kDirectButtonCount; ++i) {
      if (((changed >> i) & 0x1U) == 0) {
        continue;
      }
      Serial.print("[EDGE] ");
      Serial.print(HubPins::kDirectButtonNames[i]);
      Serial.print(" -> ");
      Serial.println(((directMask >> i) & 0x1U) != 0 ? "PRESSED" : "released");
    }
    g_lastDirectMask = directMask;
  }

  encoderLeftUpdate(digitalRead(HubPins::kEncLeftA) == LOW, digitalRead(HubPins::kEncLeftB) == LOW);
  const bool leftCw = consumeLeftPulseCw();
  const bool leftCcw = consumeLeftPulseCcw();

  if (leftCw && !g_leftCwPrev) {
    Serial.println("[ENC] LEFT_CW step");
  }
  if (leftCcw && !g_leftCcwPrev) {
    Serial.println("[ENC] LEFT_CCW step");
  }

  g_leftCwPrev = leftCw;
  g_leftCcwPrev = leftCcw;

  if (static_cast<uint32_t>(now - g_lastBatteryPrintMs) >= 1000) {
    g_lastBatteryPrintMs = now;
    printBattery();
  }
}
