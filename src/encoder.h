#pragma once

#include <Arduino.h>

void encoderLeftInit();
void encoderRightInitFromShift();
void encoderRightSyncState(bool a, bool b);

void encoderLeftUpdate(bool a, bool b);
void encoderRightUpdate(bool a, bool b);

bool consumeLeftPulseCw();
bool consumeLeftPulseCcw();
bool consumeRightPulseCw();
bool consumeRightPulseCcw();
