#pragma once
// Test double: records every MIDI event with the tick it happened at.
// Set `tick` by hand, or point `clockSource` at something with
// currentTick() (e.g. a Looper) to stamp events automatically.

#include <functional>
#include <vector>

#include "Config.h"
#include "MidiSink.h"

struct MidiEv {
  looper::Tick tick;
  uint8_t ch, note, vel;
  bool on;
};

class FakeMidiSink : public looper::MidiSink {
 public:
  std::vector<MidiEv> events;
  looper::Tick tick = 0;
  std::function<looper::Tick()> clockSource;

  void noteOn(uint8_t ch, uint8_t note, uint8_t vel) override {
    events.push_back({now(), ch, note, vel, true});
  }
  void noteOff(uint8_t ch, uint8_t note) override {
    events.push_back({now(), ch, note, 0, false});
  }

  void clear() { events.clear(); }

  std::vector<MidiEv> ons(int ch = -1, int note = -1) const { return filter(true, ch, note); }
  std::vector<MidiEv> offs(int ch = -1, int note = -1) const { return filter(false, ch, note); }

 private:
  looper::Tick now() const { return clockSource ? clockSource() : tick; }
  std::vector<MidiEv> filter(bool on, int ch, int note) const {
    std::vector<MidiEv> out;
    for (const auto& e : events)
      if (e.on == on && (ch < 0 || e.ch == ch) && (note < 0 || e.note == note)) out.push_back(e);
    return out;
  }
};
