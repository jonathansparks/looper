#pragma once
// A short scripted performance ("t" over USB serial). It presses simulated
// switches, so it exercises everything after the physical buttons.
// No Arduino code here: the PC can run the same script for comparison.

#include <stdint.h>

#include "Controls.h"

struct SelfTestStep {
  uint32_t ms;
  uint32_t mask;  // switches closed from this time on
};

constexpr uint32_t bitOf(int control) { return 1u << control; }

// 120 BPM, so one bar is 2 s. Starts from a new song.
constexpr SelfTestStep kSelfTest[] = {
    {100, bitOf(looper::kRecordBit)}, {200, 0},  // count-in; recording from 2100
    {2200, bitOf(0)}, {2400, 0},
    {2700, bitOf(2)}, {2900, 0},
    {3200, bitOf(4)}, {3400, 0},
    {3950, bitOf(looper::kWheelBit)}, {4000, 0},  // a little early: closes at 4100
    {4300, bitOf(looper::kSoundBit)}, {4400, 0},
    {4600, bitOf(looper::kRecordBit)}, {4700, 0},  // second loop from 6100
    {6300, 0xFF}, {6600, 0},                       // all 8 pads at once
    {8200, bitOf(looper::kWheelBit)}, {8250, 0},   // a little late: closes now
    {8500, bitOf(looper::kLoopBit)}, {8600, 0},    // loop 1 off at 10100
    {12000, 0},                                    // end
};
constexpr int kSelfTestSteps = sizeof(kSelfTest) / sizeof(kSelfTest[0]);
