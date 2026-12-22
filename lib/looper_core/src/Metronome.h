#pragma once
// Click generator: plain MIDI note on/off on the metronome channel.
// Audio routing (click to the performer only) happens downstream.
//
// tick() is called once per tick with ticks counted from the transport
// start, which is always on a downbeat. `active` says whether the looper
// wants clicks right now (count-in, first recording, after first loop).

#include "MidiSink.h"
#include "SongSettings.h"

namespace looper {

class Metronome {
 public:
  void reset() { offAt_ = -1; }
  void tick(Tick t, bool active, const SongSettings& s, MidiSink& sink);
  void silence(MidiSink& sink);
  bool sounding() const { return offAt_ >= 0; }

 private:
  Tick    offAt_   = -1;  // tick the current click ends, or -1
  uint8_t channel_ = 0;
  uint8_t note_    = 0;
};

}  // namespace looper
