#pragma once
// Final inputs: one 74HC165 per module, read in parallel in about 20 us.
//
// Buttons 1-8 go to chip inputs A-H (closed = low). The chip sends H first.
// The sound tower's single button is on input A. The data lines have
// pull-ups, so an unplugged module reads as "nothing pressed".

#include <Arduino.h>

#include "Controls.h"
#include "Pins.h"

class ShiftButtons {
 public:
  void begin() {
    pinMode(pins::kShiftClock, OUTPUT);
    pinMode(pins::kShiftLatch, OUTPUT);
    digitalWriteFast(pins::kShiftClock, LOW);
    digitalWriteFast(pins::kShiftLatch, HIGH);
    pinMode(pins::kShiftWheel, INPUT_PULLUP);
    pinMode(pins::kShiftLoopTower, INPUT_PULLUP);
    pinMode(pins::kShiftSoundTower, INPUT_PULLUP);
  }

  // One bit per button, 1 = closed (see looper::ControlBit).
  uint32_t read() {
    digitalWriteFast(pins::kShiftLatch, LOW);  // copy the buttons into the chips
    delayMicroseconds(1);
    digitalWriteFast(pins::kShiftLatch, HIGH);
    delayMicroseconds(1);
    uint32_t mask = 0;
    for (int i = 7; i >= 0; --i) {
      if (!digitalReadFast(pins::kShiftWheel)) mask |= 1u << (looper::kPadBit + i);
      if (!digitalReadFast(pins::kShiftLoopTower)) mask |= 1u << (looper::kLoopBit + i);
      if (i == 0 && !digitalReadFast(pins::kShiftSoundTower)) mask |= 1u << looper::kSoundBit;
      digitalWriteFast(pins::kShiftClock, HIGH);
      delayMicroseconds(1);
      digitalWriteFast(pins::kShiftClock, LOW);
      delayMicroseconds(1);
    }
    return mask;
  }
};
