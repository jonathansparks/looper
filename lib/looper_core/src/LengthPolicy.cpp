#include "LengthPolicy.h"

namespace looper {

namespace {

// First loop: nearest whole bar to the elapsed time (ties round up),
// clamped to 1..firstLoopMaxBars.
Tick firstLoopLength(Tick elapsed, const SongSettings& s) {
  const Tick bar = ticksPerBar(s);
  Tick bars = (elapsed + bar / 2) / bar;
  if (bars < 1) bars = 1;
  if (bars > s.length.firstLoopMaxBars) bars = s.length.firstLoopMaxBars;
  return bars * bar;
}

// Later loops: nearest allowed multiple of the master (ties go to the longer).
Tick laterLoopLength(Tick elapsed, Tick master, const SongSettings& s) {
  Tick best = 0, bestDist = 0;
  for (int i = 0; i < s.length.numAllowed; ++i) {
    const Tick cand = master * s.length.allowedHalfMultiples[i] / 2;
    const Tick dist = cand > elapsed ? cand - elapsed : elapsed - cand;
    if (best == 0 || dist < bestDist || (dist == bestDist && cand > best)) {
      best = cand;
      bestDist = dist;
    }
  }
  return best;
}

}  // namespace

LengthResult computeLoopLength(const LengthInput& in) {
  const SongSettings& s = *in.settings;
  Tick elapsed = in.wheelTick - in.recordStartTick;
  if (elapsed < 0) elapsed = 0;
  const Tick len = in.masterLengthTicks <= 0
                       ? firstLoopLength(elapsed, s)
                       : laterLoopLength(elapsed, in.masterLengthTicks, s);
  return LengthResult{len, 0};
}

Tick maxLoopLength(Tick masterLengthTicks, const SongSettings& s) {
  if (masterLengthTicks <= 0) return ticksPerBar(s) * s.length.firstLoopMaxBars;
  Tick best = 0;
  for (int i = 0; i < s.length.numAllowed; ++i) {
    const Tick cand = masterLengthTicks * s.length.allowedHalfMultiples[i] / 2;
    if (cand > best) best = cand;
  }
  return best;
}

}  // namespace looper
