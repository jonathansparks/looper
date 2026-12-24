#pragma once
// The looper core: transport, quantized record/launch, 8 loop tracks,
// metronome, and the state the LEDs / UI display.
//
// Hardware-independent. Every input takes nowUs (Teensy micros()); the
// core first advances its clock to nowUs, emitting any due events in tick
// order, then applies the input at the current tick.
//
// Rules (see CLAUDE.md for the musical description):
//  - First loop: record press starts the transport + count-in; recording
//    starts on the downbeat after it. The wheel sets the length
//    retroactively via computeLoopLength() (nearest bar).
//  - Later loops: record arms the selected sound's slot; recording starts
//    at the next master-cycle restart. Wheel -> nearest allowed multiple.
//  - The wheel is never delayed. Rounded down: close now, late notes wrap
//    to the start. Rounded up: recording stays open to the rounded end.
//  - Loop on/off quantize to the next master restart; a re-enabled loop
//    resumes at its own phase.
//  - Notes within preRollTicks before a record start land on tick 0.
//  - While a slot is armed/recording, pads play and record on its channel.

#include "Clock.h"
#include "LengthPolicy.h"
#include "Metronome.h"
#include "MidiSink.h"
#include "SongSettings.h"
#include "Track.h"

namespace looper {

enum class TrackState : uint8_t {
  Empty,
  Armed,       // waiting for its record start (or the count-in)
  Recording,   // includes the "rounded up, still open" phase
  Playing,
  Stopped,
  PendingOn,   // will start at the next master restart
  PendingOff,  // will stop at the next master restart
};

enum class TransportState : uint8_t {
  Idle,            // no song running; pads still play live
  CountIn,         // first loop count-in
  RecordingFirst,  // recording the first loop (sets the master cycle)
  Running,         // master cycle exists
};

class Looper {
 public:
  explicit Looper(MidiSink& sink, const SongSettings& settings = SongSettings{});

  // --- Inputs ---
  void update(uint32_t nowUs);
  void pressSound(uint32_t nowUs);
  void padDown(uint32_t nowUs, int pad, uint8_t velocity = 100);
  void padUp(uint32_t nowUs, int pad);
  void pressRecord(uint32_t nowUs);
  void wheelTrip(uint32_t nowUs);
  void toggleLoop(uint32_t nowUs, int track);

  // Applies settings only while the song has no loops (else Busy).
  SettingsError loadSongSettings(const SongSettings& s);
  // Stops everything, clears all loops, applies the new settings.
  SettingsError newSong(uint32_t nowUs, const SongSettings& s);

  // --- State for LEDs / UI ---
  int selectedSound() const { return selected_; }
  TrackState trackState(int track) const;
  TransportState transportState() const { return transport_; }
  bool padActive(int pad) const;
  int padSound(int pad) const;       // sound (0-7) a held pad is playing, -1 if not held
  bool loopPlaying(int track) const; // loop is audible: also while re-armed or pending off
  // True for durationUs after a wheel trip that set a loop (the white flash).
  bool wheelFlash(uint32_t durationUs) const;
  bool recordingClosing() const { return rec_.phase == RecPhase::Closing; }  // wheel rounded up
  bool trackFlash(int track) const;  // a loop note is sounding right now
  bool blinkPhase() const;           // beat-locked blink, for screens only (never LEDs)
  Tick masterLengthTicks() const { return master_; }
  // Position in the master cycle (0..master-1). Before a master exists:
  // ticks since the first record start (0 during count-in / idle).
  Tick playheadInMaster() const;
  // Ticks to the next master restart; during count-in, to the record start.
  Tick ticksUntilRestart() const;
  Tick currentTick() const { return processed_; }
  uint8_t padChannel() const;  // channel the pads play on right now
  const Track& track(int i) const { return tracks_[i]; }
  const SongSettings& settings() const { return settings_; }

 private:
  static constexpr Tick kNoTick = INT64_MIN;
  enum class RecPhase : uint8_t { None, Armed, Recording, Closing };
  struct Recording {
    RecPhase phase   = RecPhase::None;
    int      slot    = -1;
    Tick     start   = 0;  // absolute tick recording starts
    Tick     length  = 0;  // decided at the wheel
    Tick     offset  = 0;
    Tick     closeAt = 0;  // when phase == Closing
  };
  struct Pad {
    bool    down     = false;
    uint8_t channel  = 0;
    uint8_t note     = 0;
    uint8_t velocity = 0;
    Tick    downTick = kNoTick;
    Tick    upTick   = kNoTick;
    bool    recOpen  = false;  // its note-on is in the current recording
  };

  void advance(uint32_t nowUs);
  void processTick(Tick t);
  void startRecording(Tick t);
  void applyWheel(Tick t);
  void closeRecording(Tick t);
  bool recordingActive() const {
    return rec_.phase == RecPhase::Recording || rec_.phase == RecPhase::Closing;
  }
  bool isRestart(Tick t) const;
  Tick nextRestartAfter(Tick t) const;
  bool clickActive() const;
  void stopTransport();
  static uint8_t channelFor(int slot) { return uint8_t(kFirstTrackChannel + slot); }

  MidiSink&      sink_;
  SongSettings   settings_;
  Clock          clock_;
  Metronome      metronome_;
  Track          tracks_[kNumTracks];
  TrackState     state_[kNumTracks];
  TransportState transport_ = TransportState::Idle;
  Recording      rec_;
  Pad            pads_[kNumPads];
  Tick           processed_    = -1;  // last tick processed
  Tick           master_       = 0;
  Tick           masterAnchor_ = 0;
  int            selected_     = 0;
  bool           wheelSet_     = false;  // the wheel has set a loop in this song...
  uint64_t       wheelSetUs_   = 0;      // ...at this clock time
};

}  // namespace looper
