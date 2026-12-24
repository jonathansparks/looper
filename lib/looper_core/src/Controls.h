#pragma once
// The physical controls: debounces every switch and calls the looper.
// The hardware layer only supplies one bit per switch (1 = closed), so
// direct pins, shift registers and tests all share this code.

#include "Button.h"
#include "Looper.h"

namespace looper {

enum ControlBit : uint8_t {
  kPadBit    = 0,   // 0-7:  octagon pads
  kLoopBit   = 8,   // 8-15: loop toggles
  kSoundBit  = 16,
  kRecordBit = 17,
  kWheelBit  = 18,  // limit switch
  kNumControls = 19,
};

class Controls {
 public:
  static constexpr uint32_t kButtonReleaseUs = 5000;
  static constexpr uint32_t kWheelReleaseUs  = 50000;  // slams harder, bounces longer

  explicit Controls(Looper& looper);

  // One scan. Returns true if any press or release was acted on.
  bool update(uint32_t closedMask, uint32_t nowUs);

 private:
  void press(int bit, uint32_t nowUs);
  void release(int bit, uint32_t nowUs);

  Looper& looper_;
  Button  buttons_[kNumControls];
};

}  // namespace looper
