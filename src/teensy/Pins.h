#pragma once
// Every Teensy 4.1 pin the instrument uses. All inputs are 3.3 V only.

#include <stdint.h>

namespace pins {

// On the stationary base, wired directly: switch between the pin and ground.
constexpr uint8_t kRecord = 2;
constexpr uint8_t kWheel  = 3;  // limit switch

// 74HC165 shift registers: shared clock and latch, one data line per module.
constexpr uint8_t kShiftClock = 4;
constexpr uint8_t kShiftLatch = 5;
constexpr uint8_t kShiftWheel = 6;       // octagon pads
constexpr uint8_t kShiftLoopTower = 7;
constexpr uint8_t kShiftSoundTower = 9;

// Reserved: NeoPixel data 8 (wheel), 14 (loop tower), 17 (sound tower);
// DIN MIDI 0 and 1.

// Breadboard build only: one pin per button, switch to ground.
constexpr uint8_t kDirectPads[8]  = {33, 34, 35, 36, 37, 38, 39, 40};
constexpr uint8_t kDirectSound    = 41;
constexpr uint8_t kDirectLoops[8] = {24, 25, 26, 27, 28, 29, 30, 31};

}  // namespace pins
