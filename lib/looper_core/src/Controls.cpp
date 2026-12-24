#include "Controls.h"

namespace looper {

Controls::Controls(Looper& looper) : looper_(looper) {
  for (auto& b : buttons_) b = Button(kButtonReleaseUs);
  buttons_[kWheelBit] = Button(kWheelReleaseUs);
}

bool Controls::update(uint32_t closedMask, uint32_t nowUs) {
  bool acted = false;
  for (int bit = 0; bit < kNumControls; ++bit) {
    switch (buttons_[bit].update((closedMask >> bit) & 1u, nowUs)) {
      case Button::Edge::Press:   press(bit, nowUs);   acted = true; break;
      case Button::Edge::Release: release(bit, nowUs); acted = true; break;
      case Button::Edge::None:    break;
    }
  }
  return acted;
}

void Controls::press(int bit, uint32_t nowUs) {
  if (bit < kLoopBit)         looper_.padDown(nowUs, bit - kPadBit);
  else if (bit < kSoundBit)   looper_.toggleLoop(nowUs, bit - kLoopBit);
  else if (bit == kSoundBit)  looper_.pressSound(nowUs);
  else if (bit == kRecordBit) looper_.pressRecord(nowUs);
  else if (bit == kWheelBit)  looper_.wheelTrip(nowUs);
}

void Controls::release(int bit, uint32_t nowUs) {
  if (bit < kLoopBit) looper_.padUp(nowUs, bit - kPadBit);
}

}  // namespace looper
