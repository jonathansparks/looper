#pragma once
// Debounce for one switch, without delaying the press.
//
//  - Press: reported as soon as two scans in a row read closed.
//  - Release: reported once the contact has read open for releaseUs.
//    Bounces on either edge fall inside that time, so they cannot
//    produce a second press.
//  - A switch already closed at the first scan is ignored until released.

#include <stdint.h>

namespace looper {

class Button {
 public:
  enum class Edge : uint8_t { None, Press, Release };

  explicit Button(uint32_t releaseUs = 5000) : releaseUs_(releaseUs) {}
  bool down() const { return down_; }

  // Call once per scan with the raw contact state.
  Edge update(bool closed, uint32_t nowUs) {
    if (first_) {
      first_ = false;
      ignored_ = closed;
    }
    if (closed) {
      const bool twice = wasClosed_;
      wasClosed_ = true;
      if (down_ || ignored_ || !twice) return Edge::None;
      down_ = true;
      return Edge::Press;
    }
    if (wasClosed_) openSinceUs_ = nowUs;
    wasClosed_ = false;
    if ((down_ || ignored_) && nowUs - openSinceUs_ >= releaseUs_) {
      const bool report = down_;
      down_ = ignored_ = false;
      return report ? Edge::Release : Edge::None;
    }
    return Edge::None;
  }

 private:
  uint32_t releaseUs_;
  uint32_t openSinceUs_ = 0;
  bool     first_       = true;
  bool     wasClosed_   = false;
  bool     ignored_     = false;
  bool     down_        = false;
};

}  // namespace looper
