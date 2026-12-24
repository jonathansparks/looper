#pragma once
// MidiSink over Teensy USB MIDI. Call flush() once per loop: it sends the
// batch right away instead of waiting for the USB buffer to fill.

#include <Arduino.h>

#include "MidiSink.h"
#include "Sounds.h"

class UsbMidiOut : public looper::MidiSink {
 public:
  void noteOn(uint8_t channel, uint8_t note, uint8_t velocity) override {
    usbMIDI.sendNoteOn(note, velocity, channel);
    pending_ = true;
  }
  void noteOff(uint8_t channel, uint8_t note) override {
    usbMIDI.sendNoteOff(note, 0, channel);
    pending_ = true;
  }
  void selectSound(int i) {
    usbMIDI.sendProgramChange(looper::kSounds[i].program, uint8_t(looper::kFirstTrackChannel + i));
    pending_ = true;
  }
  void selectAllSounds() {
    for (int i = 0; i < looper::kNumTracks; ++i) selectSound(i);
  }
  bool flush() {
    if (!pending_) return false;
    usbMIDI.send_now();
    pending_ = false;
    return true;
  }

 private:
  bool pending_ = false;
};
