#pragma once
// Breadboard inputs: every button has its own pin and closes to ground.
// Internal pull-ups make unwired pins read as "not pressed".

#include <Arduino.h>

#include "Controls.h"
#include "Pins.h"

class DirectButtons {
 public:
  void begin() {
    for (uint8_t p : pins::kDirectPads) pinMode(p, INPUT_PULLUP);
    for (uint8_t p : pins::kDirectLoops) pinMode(p, INPUT_PULLUP);
    pinMode(pins::kDirectSound, INPUT_PULLUP);
  }

  // One bit per button, 1 = closed (see looper::ControlBit).
  uint32_t read() {
    uint32_t mask = 0;
    for (int i = 0; i < 8; ++i) {
      if (!digitalRead(pins::kDirectPads[i])) mask |= 1u << (looper::kPadBit + i);
      if (!digitalRead(pins::kDirectLoops[i])) mask |= 1u << (looper::kLoopBit + i);
    }
    if (!digitalRead(pins::kDirectSound)) mask |= 1u << looper::kSoundBit;
    return mask;
  }
};
