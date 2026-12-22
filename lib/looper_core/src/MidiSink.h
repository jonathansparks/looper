#pragma once
// Where the core sends MIDI. The Teensy adapter will forward to usbMIDI;
// tests use a fake that records events. Channels are 1-16.

#include <stdint.h>

namespace looper {

class MidiSink {
 public:
  virtual ~MidiSink() = default;
  virtual void noteOn(uint8_t channel, uint8_t note, uint8_t velocity) = 0;
  virtual void noteOff(uint8_t channel, uint8_t note) = 0;
};

class NullMidiSink : public MidiSink {
 public:
  void noteOn(uint8_t, uint8_t, uint8_t) override {}
  void noteOff(uint8_t, uint8_t) override {}
};

}  // namespace looper
