#pragma once
// Compile-time limits only.
//
// Musical settings (tempo, time signature, metronome, loop-length policy)
// are per-song runtime values in SongSettings, so they can change between
// songs without reflashing.

#include <stdint.h>

namespace looper {

using Tick = int64_t;  // musical time, kPPQN ticks per quarter note

constexpr int     kNumTracks          = 8;
constexpr int     kNumPads            = 8;    // octagon segments
constexpr int32_t kPPQN               = 96;   // ticks per quarter note
constexpr int     kMaxEventsPerTrack  = 512;  // note-ons + note-offs
constexpr int     kMaxLengthMultiples = 8;    // size of the allowed-multiples table
constexpr uint8_t kFirstTrackChannel  = 1;    // track i plays on MIDI channel i + 1

}  // namespace looper
