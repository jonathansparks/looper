#include "LedView.h"

namespace looper {

namespace {
Rgb scaled(const Rgb& c, uint8_t level) {
  return Rgb{uint8_t(c.r * level / 255), uint8_t(c.g * level / 255), uint8_t(c.b * level / 255),
             uint8_t(c.w * level / 255)};
}
}  // namespace

LedFrame computeLeds(const Looper& lp, const LedStyle& style) {
  LedFrame f;  // all dark
  const int selected = lp.selectedSound();
  f.soundTower[selected] = style.soundColors[selected];

  const bool flash = lp.wheelFlash(uint32_t(style.flashMs) * 1000);
  for (int i = 0; i < kNumPads; ++i) {
    if (flash) {
      f.octagon[i] = Rgb{0, 0, 0, 255};  // white LED only
      continue;
    }
    const int sound = lp.padSound(i);
    if (sound >= 0) f.octagon[i] = style.soundColors[sound];
  }

  for (int i = 0; i < kNumTracks; ++i) {
    if (lp.trackFlash(i))
      f.loopTower[i] = style.soundColors[i];
    else if (lp.loopPlaying(i))
      f.loopTower[i] = scaled(style.soundColors[i], style.loopIdleLevel);
  }
  return f;
}

}  // namespace looper
