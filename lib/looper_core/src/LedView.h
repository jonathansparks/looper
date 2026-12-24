#pragma once
// Looper state -> LED segment colors. Pure function, no hardware: the
// simulator draws the result, the NeoPixel layer (milestone 4) sends it.
//
// Rules (see "LED rules" in CLAUDE.md):
//  - LEDs never show transport or record state; that is for the screen.
//  - Sound tower: only the selected sound, solid.
//  - Octagon: lit while the pad is held, in the color of the sound it plays.
//  - Loop tower: lit only while a loop note is sounding.
//  - White flash: all octagon segments, briefly, when the wheel sets a loop.

#include "Looper.h"

namespace looper {

// RGBW pixel color; w is the separate white LED.
struct Rgb {
  uint8_t r = 0, g = 0, b = 0, w = 0;
};
inline bool operator==(const Rgb& a, const Rgb& b) {
  return a.r == b.r && a.g == b.g && a.b == b.b && a.w == b.w;
}

struct LedStyle {
  // Placeholder palette, one color per sound.
  Rgb soundColors[kNumTracks] = {
      {255, 0, 0},   {255, 110, 0}, {255, 220, 0}, {0, 220, 0},
      {0, 220, 220}, {0, 70, 255},  {140, 0, 255}, {255, 60, 150},
  };
  uint16_t flashMs = 250;  // white flash when the wheel sets a loop
  // Experiment: brightness (0-255) of a playing loop between its notes.
  uint8_t loopIdleLevel = 0;
};

struct LedFrame {
  Rgb soundTower[kNumTracks];
  Rgb octagon[kNumPads];
  Rgb loopTower[kNumTracks];
};

LedFrame computeLeds(const Looper& looper, const LedStyle& style = LedStyle{});

}  // namespace looper
