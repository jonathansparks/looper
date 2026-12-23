// Windows desktop simulator entry point (milestone 2).
//
// So far: MIDI output only. --scale plays a test scale on all 8 sounds.
// The window and keys arrive in the next commit.
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "SongSettings.h"
#include "Sounds.h"
#include "WinMidiOut.h"

namespace {

void listPorts() {
  std::printf("MIDI output ports:\n");
  for (const auto& n : WinMidiOut::portNames()) std::printf("  %s\n", n.c_str());
}

void playScale(WinMidiOut& midi) {
  const looper::SongSettings s;
  for (uint8_t ch = 1; ch <= looper::kNumTracks; ++ch) {
    std::printf("channel %d: %s\n", ch, kSounds[ch - 1].name);
    midi.noteOn(s.metronome.channel, s.metronome.accentNote, s.metronome.accentVelocity);
    for (uint8_t note : s.padNotes) {
      midi.noteOn(ch, note, 100);
      Sleep(120);
      midi.noteOff(ch, note);
    }
    midi.noteOff(s.metronome.channel, s.metronome.accentNote);
  }
}

}  // namespace

int main(int argc, char** argv) {
  std::string port = "LoopBe";
  bool scale = false;
  for (int i = 1; i < argc; ++i) {
    if (!std::strcmp(argv[i], "--list-ports")) {
      listPorts();
      return 0;
    } else if (!std::strcmp(argv[i], "--port") && i + 1 < argc) {
      port = argv[++i];
    } else if (!std::strcmp(argv[i], "--scale")) {
      scale = true;
    } else {
      std::printf("usage: program [--list-ports] [--port <part of name>] [--scale]\n");
      return 1;
    }
  }

  WinMidiOut midi;
  if (!midi.open(port)) {
    std::printf("No MIDI port matching \"%s\".\n", port.c_str());
    listPorts();
    return 1;
  }
  std::printf("MIDI out: %s\n", midi.portName().c_str());
  for (uint8_t ch = 1; ch <= looper::kNumTracks; ++ch) midi.programChange(ch, kSounds[ch - 1].program);
  if (scale) playScale(midi);
  return 0;
}
