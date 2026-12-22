// Teensy 4.1 firmware entry point.
//
// Milestone 1 stub: no hardware code yet. It only runs the looper core's
// clock, proving the hardware-independent core cross-compiles for the
// Teensy. Buttons, LEDs, USB MIDI and SD adapters arrive in milestones 3-5.
#include <Arduino.h>

#include "Looper.h"

namespace {
looper::NullMidiSink midiOut;  // replaced by a usbMIDI adapter in milestone 3
looper::Looper core(midiOut);
}  // namespace

void setup() {}

void loop() { core.update(micros()); }
