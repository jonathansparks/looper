#pragma once
// Human-readable status over USB serial. Lines are dropped, never waited
// for, when the computer is not reading.

#include <Arduino.h>
#include <stdarg.h>

#include "Looper.h"
#include "Sounds.h"

class Status {
 public:
  // Measured by the main loop, in microseconds.
  uint32_t maxLoopUs = 0;
  uint32_t lastPressUs = 0;  // first closed scan -> MIDI handed to USB
  uint32_t maxPressUs = 0;

  // Prints one line when anything changed; checked 20 times a second.
  void update(const looper::Looper& lp, uint32_t nowMs) {
    if (nowMs - lastMs_ < 50) return;
    lastMs_ = nowMs;
    uint32_t now = uint32_t(lp.transportState()) | uint32_t(lp.selectedSound()) << 2;
    for (int i = 0; i < looper::kNumTracks; ++i) now |= uint32_t(lp.trackState(i)) << (5 + 3 * i);
    if (now == shown_) return;
    if (print(lp)) shown_ = now;
  }

  bool print(const looper::Looper& lp) {
    static const char* const kTransport[] = {"idle", "count-in", "recording first loop", "running"};
    static const char kTrack[] = {'.', 'A', 'R', 'P', 'S', '+', '-'};
    char tracks[looper::kNumTracks + 1] = {};
    for (int i = 0; i < looper::kNumTracks; ++i) tracks[i] = kTrack[int(lp.trackState(i))];
    return line("%s | sound %d %s | loops %s", kTransport[int(lp.transportState())],
                lp.selectedSound() + 1, looper::kSounds[lp.selectedSound()].name, tracks);
  }

  bool printTiming() {
    return line("press to MIDI: last %lu us, worst %lu us | slowest loop %lu us",
                (unsigned long)lastPressUs, (unsigned long)maxPressUs, (unsigned long)maxLoopUs);
  }

  bool line(const char* fmt, ...) {
    char buf[128];
    va_list args;
    va_start(args, fmt);
    const int n = vsnprintf(buf, sizeof buf - 1, fmt, args);
    va_end(args);
    if (!Serial || Serial.availableForWrite() < int(sizeof buf)) return false;
    Serial.println(buf);
    return n > 0;
  }

 private:
  uint32_t lastMs_ = 0;
  uint32_t shown_  = 0xFFFFFFFF;
};
