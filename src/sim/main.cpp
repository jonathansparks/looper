// Windows desktop simulator entry point (milestone 2).
//
// Stub: proves the core builds as a desktop program. MIDI out, the window
// and the keys arrive in the next commits.
#include <cstdio>

#include "Looper.h"

int main() {
  looper::NullMidiSink midiOut;
  looper::Looper core(midiOut);
  core.pressRecord(0);
  core.update(1000000);  // 1 simulated second at 120 BPM = 2 beats
  std::printf("looper core OK: tick %lld after 1 s\n", (long long)core.currentTick());
  return 0;
}
