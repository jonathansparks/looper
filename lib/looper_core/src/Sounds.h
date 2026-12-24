#pragma once
// Placeholder sounds, one per MIDI channel 1-8 (General MIDI, program 0-127).

#include "Config.h"

namespace looper {

struct Sound {
  const char* name;
  uint8_t     program;
};

constexpr Sound kSounds[kNumTracks] = {
    {"Piano", 0},  {"Vibraphone", 11}, {"Organ", 16},   {"Nylon guitar", 24},
    {"Bass", 33},  {"Strings", 48},    {"Trumpet", 56}, {"Synth lead", 80},
};

}  // namespace looper
