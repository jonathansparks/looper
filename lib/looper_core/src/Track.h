#pragma once
// One loop: a fixed-size list of note events plus its own length and
// anchor (the absolute tick where its position 0 falls). Playback position
// at tick t is (t - anchor) mod length; nothing assumes the length divides
// the master cycle.
//
// While recording, event ticks are relative to the record start and may
// exceed the final length; finishRecording() wraps them into the loop,
// closes any still-open notes, and sorts.

#include "Config.h"
#include "MidiSink.h"

namespace looper {

struct NoteEvent {
  int32_t tick;  // position in loop (relative to record start while recording)
  uint8_t note;
  uint8_t velocity;
  bool    on;
};

class Track {
 public:
  Track();

  void clear();
  bool hasLoop() const { return length_ > 0; }
  uint8_t channel() const { return channel_; }
  Tick length() const { return length_; }
  Tick anchor() const { return anchor_; }
  int eventCount() const { return count_; }
  const NoteEvent& event(int i) const { return events_[i]; }

  // --- Recording ---
  void beginRecording(uint8_t channel);
  // False if the buffer is full (space for every open note's note-off is
  // always reserved, so recordOff never fails).
  bool recordOn(int32_t relTick, uint8_t note, uint8_t velocity);
  void recordOff(int32_t relTick, uint8_t note);
  int openNotes() const { return openCount_; }
  // Wraps events into [0, length), gives still-open notes a note-off at the
  // loop end, sorts. anchor = absolute tick of position 0.
  void finishRecording(Tick length, Tick startOffset, Tick anchor);

  // --- Playback ---
  Tick positionAt(Tick t) const;
  void playTick(Tick t, MidiSink& sink);  // emits events at t's position
  void silence(MidiSink& sink);           // note-off everything sounding
  bool anySounding() const;
  bool isSounding(uint8_t note) const;

 private:
  void append(int32_t tick, uint8_t note, uint8_t velocity, bool on);
  void setSounding(uint8_t note, bool on);

  NoteEvent events_[kMaxEventsPerTrack];
  int     count_     = 0;
  Tick    length_    = 0;
  Tick    anchor_    = 0;
  uint8_t channel_   = kFirstTrackChannel;
  int16_t openOn_[128];  // index of an unmatched note-on per note, or -1
  int     openCount_ = 0;
  uint32_t sounding_[4];  // 128-bit set of notes this track is sounding
};

}  // namespace looper
