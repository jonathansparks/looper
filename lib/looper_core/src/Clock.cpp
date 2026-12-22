#include "Clock.h"

namespace looper {

namespace {
// Microseconds per minute x 100 (tempo is in centi-BPM).
constexpr uint64_t kUsPerMinuteCenti = 60ULL * 1000000ULL * 100ULL;
}  // namespace

void Clock::start(uint32_t nowUs, uint32_t tempoCentiBpm) {
  running_ = true;
  lastUs_ = nowUs;
  totalUs_ = 0;
  tempoCentiBpm_ = tempoCentiBpm;
}

Tick Clock::advance(uint32_t nowUs) {
  if (!running_) return 0;
  const uint32_t delta = nowUs - lastUs_;  // unsigned: correct across rollover
  if (delta < 0x80000000UL) {
    totalUs_ += delta;
    lastUs_ = nowUs;
  }
  return ticks();
}

Tick Clock::usToTicks(uint64_t us, uint32_t tempoCentiBpm) {
  const uint64_t n = uint64_t(kPPQN) * tempoCentiBpm;  // ticks per minute x 100
  const uint64_t d = kUsPerMinuteCenti;
  // Split us = q*d + r so neither product overflows.
  const uint64_t q = us / d, r = us % d;
  return Tick(q * n + (r * n) / d);
}

uint64_t Clock::ticksToUs(Tick ticks, uint32_t tempoCentiBpm) {
  if (ticks <= 0) return 0;
  const uint64_t n = uint64_t(kPPQN) * tempoCentiBpm;
  const uint64_t d = kUsPerMinuteCenti;
  const uint64_t t = uint64_t(ticks);
  const uint64_t q = t / n, r = t % n;
  return q * d + (r * d + n - 1) / n;  // ceil(t * d / n)
}

}  // namespace looper
