#pragma once
// Converts wall time (microseconds, as Teensy micros() returns) into ticks.
//
// The clock never reads time itself: callers pass nowUs. It accumulates
// elapsed time in 64 bits using unsigned 32-bit differences, so the
// micros() rollover every ~71.6 minutes is invisible. Ticks are always
// recomputed from the total since start, so there is no drift.
//
// Requirement: advance() must be called at least every ~35 minutes. A
// difference over 2^31 us is treated as a slightly stale timestamp
// (time going backwards) and ignored, rather than a huge jump forward.

#include "Config.h"

namespace looper {

class Clock {
 public:
  void start(uint32_t nowUs, uint32_t tempoCentiBpm);
  void stop() { running_ = false; }
  bool running() const { return running_; }

  // Feeds the current time; returns ticks since start.
  Tick advance(uint32_t nowUs);
  Tick ticks() const { return usToTicks(totalUs_, tempoCentiBpm_); }
  uint64_t elapsedUs() const { return totalUs_; }
  uint32_t tempoCentiBpm() const { return tempoCentiBpm_; }

  // floor(us * PPQN * bpm / 60e6), exact, without 64-bit overflow.
  static Tick usToTicks(uint64_t us, uint32_t tempoCentiBpm);
  // Smallest us whose usToTicks() >= ticks.
  static uint64_t ticksToUs(Tick ticks, uint32_t tempoCentiBpm);

 private:
  bool     running_       = false;
  uint32_t lastUs_        = 0;
  uint64_t totalUs_       = 0;
  uint32_t tempoCentiBpm_ = 12000;
};

}  // namespace looper
