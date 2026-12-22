#pragma once
// Per-song runtime settings. Edited on the Pi touchscreen and sent to the
// Teensy over serial (later milestones); saved with the song (milestone 5).
// Member defaults below are the defaults for a new song.

#include "Config.h"

namespace looper {

struct SongSettings {
  uint32_t tempoCentiBpm = 12000;  // 120.00 BPM; integer keeps timing math exact
  uint8_t  beatsPerBar   = 4;
  uint8_t  beatUnit      = 4;      // 2, 4, 8 or 16

  // MIDI note for each octagon pad (same mapping for every sound for now).
  uint8_t padNotes[kNumPads] = {60, 62, 64, 65, 67, 69, 71, 72};

  struct Metronome {
    bool     enabled          = true;
    uint8_t  countInBars      = 1;   // bars of click before the first recording; 0 = none
    uint8_t  channel          = 10;  // MIDI channel 9-16 (1-8 belong to the loops)
    uint8_t  accentNote       = 76;  // GM hi wood block, beat 1
    uint8_t  beatNote         = 77;  // GM low wood block, other beats
    uint8_t  accentVelocity   = 110;
    uint8_t  beatVelocity     = 80;
    uint16_t clickLengthTicks = 12;
    bool     clickDuringFirstRecording = true;
    bool     clickAfterFirstLoop       = true;
  } metronome;

  struct Length {
    uint8_t  firstLoopMaxBars = 16;
    uint16_t preRollTicks     = kPPQN / 8;  // 1/32 note: early notes snap to tick 0
    // Allowed lengths of later loops, as multiples of the master cycle,
    // stored in halves: {1,2,4,6,8} = {0.5x, 1x, 2x, 3x, 4x}.
    uint8_t  allowedHalfMultiples[kMaxLengthMultiples] = {1, 2, 4, 6, 8};
    uint8_t  numAllowed       = 5;
    // STUB: stored and validated, not implemented yet.
    bool     resyncAllOnWheel = false;
  } length;
};

enum class SettingsError : uint8_t {
  Ok,
  BadTempo,
  BadTimeSignature,
  BadPadNote,
  BadMetronome,
  BadLengthPolicy,
  Busy,  // settings can only change while the song has no loops
};

SettingsError validate(const SongSettings& s);

inline SongSettings defaultSongSettings() { return SongSettings{}; }

inline Tick ticksPerBeat(const SongSettings& s) { return Tick(kPPQN) * 4 / s.beatUnit; }
inline Tick ticksPerBar(const SongSettings& s) { return ticksPerBeat(s) * s.beatsPerBar; }

}  // namespace looper
