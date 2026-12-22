#pragma once
// The ONE place a loop's length is decided.
//
// Called retroactively when the wheel trips (or a recording hits its max
// length). Each track keeps its own length and anchor, so future policies
// (beat-rounded lengths for phasing, rounded start offsets) only need to
// return different numbers here; nothing else assumes a loop length
// divides the master cycle.

#include "SongSettings.h"

namespace looper {

struct LengthInput {
  Tick recordStartTick;
  Tick wheelTick;
  Tick masterLengthTicks;  // 0 = no loops yet (this is the first loop)
  const SongSettings* settings;
};

struct LengthResult {
  Tick lengthTicks;
  Tick startOffsetTicks;  // loop anchor = recordStartTick + startOffsetTicks
};

LengthResult computeLoopLength(const LengthInput& in);

// Longest loop the current policy allows; recording closes itself here.
Tick maxLoopLength(Tick masterLengthTicks, const SongSettings& s);

}  // namespace looper
