#include "Metronome.h"

namespace looper {

void Metronome::tick(Tick t, bool active, const SongSettings& s, MidiSink& sink) {
  if (offAt_ >= 0 && t >= offAt_) silence(sink);
  if (!active || !s.metronome.enabled) return;
  if (t % ticksPerBeat(s) != 0) return;

  silence(sink);
  const auto& m = s.metronome;
  const bool accent = (t % ticksPerBar(s)) == 0;
  channel_ = m.channel;
  note_ = accent ? m.accentNote : m.beatNote;
  sink.noteOn(channel_, note_, accent ? m.accentVelocity : m.beatVelocity);
  offAt_ = t + m.clickLengthTicks;
}

void Metronome::silence(MidiSink& sink) {
  if (offAt_ < 0) return;
  sink.noteOff(channel_, note_);
  offAt_ = -1;
}

}  // namespace looper
