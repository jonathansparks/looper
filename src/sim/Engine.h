#pragma once
// Runs the looper core on its own thread, about once per millisecond.
//
// Why a thread: Windows blocks a window's main loop while it is dragged.
// Only the engine thread touches the Looper. Other threads post inputs and
// read a snapshot of the state.

#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

#include "LedView.h"
#include "Looper.h"
#include "WinMidiOut.h"

struct Input {
  enum Type { Sound, Record, Wheel, PadDown, PadUp, Toggle, NewSong } type;
  int index = 0;  // pad or track, where it applies
};

// Everything the window shows.
struct Snapshot {
  looper::LedFrame leds;
  looper::TransportState transport = looper::TransportState::Idle;
  looper::TrackState track[looper::kNumTracks] = {};
  looper::Tick length[looper::kNumTracks] = {};
  bool closing = false;
  int selected = 0;
  looper::Tick master = 0, playhead = 0, untilRestart = 0;
  looper::SongSettings settings;
};

struct MidiLogEntry {
  looper::Tick tick;
  int32_t lateUs;  // sent this long after the ideal time; -1 = played live
  uint8_t channel, note, velocity;
  bool on;
};

class Engine : private looper::MidiSink {
 public:
  Engine(WinMidiOut& out, bool log);
  ~Engine() override { stop(); }

  void start();
  void stop();  // silences everything, then ends the thread
  void post(Input in);
  Snapshot snapshot();
  std::vector<MidiLogEntry> takeLog();

  std::atomic<uint8_t> loopIdleLevel{0};  // F2 dim glow

 private:
  void run();
  void apply(const Input& in, uint64_t now);
  void publish();
  void record(uint8_t channel, uint8_t note, uint8_t velocity, bool on);
  void noteOn(uint8_t channel, uint8_t note, uint8_t velocity) override;
  void noteOff(uint8_t channel, uint8_t note) override;

  WinMidiOut&    out_;
  const bool     logging_;
  looper::Looper looper_;
  uint64_t       startUs_ = 0;       // when the transport started (tick 0)
  bool           scheduled_ = false; // events now come from the clock, not a key

  std::thread       thread_;
  std::atomic<bool> quit_{false};
  std::mutex        mutex_;  // guards the three below
  std::vector<Input>        inputs_;
  Snapshot                  snapshot_;
  std::vector<MidiLogEntry> log_;
};
