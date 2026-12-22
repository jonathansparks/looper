#include "Track.h"

namespace looper {

namespace {
Tick posMod(Tick a, Tick m) {
  const Tick r = a % m;
  return r < 0 ? r + m : r;
}
// Sort order: by tick, note-offs before note-ons at the same tick.
bool before(const NoteEvent& a, const NoteEvent& b) {
  if (a.tick != b.tick) return a.tick < b.tick;
  return !a.on && b.on;
}
}  // namespace

Track::Track() { clear(); }

void Track::clear() {
  count_ = 0;
  length_ = 0;
  anchor_ = 0;
  openCount_ = 0;
  for (auto& o : openOn_) o = -1;
  for (auto& s : sounding_) s = 0;
}

void Track::beginRecording(uint8_t channel) {
  clear();
  channel_ = channel;
}

void Track::append(int32_t tick, uint8_t note, uint8_t velocity, bool on) {
  events_[count_++] = NoteEvent{tick, note, velocity, on};
}

bool Track::recordOn(int32_t relTick, uint8_t note, uint8_t velocity) {
  note &= 0x7F;
  if (openOn_[note] >= 0) recordOff(relTick, note);  // retrigger
  // Need room for this on, its off, and the offs of all other open notes.
  if (count_ + openCount_ + 2 > kMaxEventsPerTrack) return false;
  openOn_[note] = int16_t(count_);
  append(relTick, note, velocity, true);
  ++openCount_;
  return true;
}

void Track::recordOff(int32_t relTick, uint8_t note) {
  note &= 0x7F;
  if (openOn_[note] < 0) return;
  append(relTick, note, 0, false);  // space was reserved
  openOn_[note] = -1;
  --openCount_;
}

void Track::finishRecording(Tick length, Tick startOffset, Tick anchor) {
  if (length <= 0) return;
  length_ = length;
  anchor_ = anchor;

  for (int i = 0; i < count_; ++i)
    events_[i].tick = int32_t(posMod(events_[i].tick - startOffset, length));

  // Notes still held at close end at the loop end (or wrap to 0 if the
  // note itself starts on the last tick).
  for (int n = 0; n < 128; ++n) {
    if (openOn_[n] < 0) continue;
    const int32_t onPos = events_[openOn_[n]].tick;
    const int32_t offPos = onPos < length - 1 ? int32_t(length - 1) : 0;
    append(offPos, uint8_t(n), 0, false);
    openOn_[n] = -1;
  }
  openCount_ = 0;

  // Insertion sort: small n, stable, no allocation.
  for (int i = 1; i < count_; ++i) {
    const NoteEvent e = events_[i];
    int j = i - 1;
    while (j >= 0 && before(e, events_[j])) {
      events_[j + 1] = events_[j];
      --j;
    }
    events_[j + 1] = e;
  }
}

Tick Track::positionAt(Tick t) const {
  return length_ > 0 ? posMod(t - anchor_, length_) : 0;
}

void Track::playTick(Tick t, MidiSink& sink) {
  if (length_ <= 0 || count_ == 0) return;
  const int32_t p = int32_t(positionAt(t));
  // Binary search for the first event at position p.
  int lo = 0, hi = count_;
  while (lo < hi) {
    const int mid = (lo + hi) / 2;
    if (events_[mid].tick < p) lo = mid + 1; else hi = mid;
  }
  for (int i = lo; i < count_ && events_[i].tick == p; ++i) {
    const NoteEvent& e = events_[i];
    if (e.on) {
      if (isSounding(e.note)) sink.noteOff(channel_, e.note);
      sink.noteOn(channel_, e.note, e.velocity);
      setSounding(e.note, true);
    } else if (isSounding(e.note)) {
      sink.noteOff(channel_, e.note);
      setSounding(e.note, false);
    }
  }
}

void Track::silence(MidiSink& sink) {
  for (int n = 0; n < 128; ++n) {
    if (isSounding(uint8_t(n))) {
      sink.noteOff(channel_, uint8_t(n));
      setSounding(uint8_t(n), false);
    }
  }
}

bool Track::anySounding() const {
  return (sounding_[0] | sounding_[1] | sounding_[2] | sounding_[3]) != 0;
}

bool Track::isSounding(uint8_t note) const {
  note &= 0x7F;
  return (sounding_[note >> 5] >> (note & 31)) & 1u;
}

void Track::setSounding(uint8_t note, bool on) {
  note &= 0x7F;
  const uint32_t bit = 1u << (note & 31);
  if (on) sounding_[note >> 5] |= bit; else sounding_[note >> 5] &= ~bit;
}

}  // namespace looper
