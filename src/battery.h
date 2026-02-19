#pragma once

#include <Arduino.h>

void batteryInit();
uint16_t batteryReadMillivolts();
uint8_t batteryReadPercent();
