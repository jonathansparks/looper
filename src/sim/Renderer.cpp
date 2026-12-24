#include "Renderer.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>

#include "Sounds.h"

using namespace looper;

namespace {

constexpr Rgb kText{225, 225, 230}, kFaint{125, 125, 135}, kDarkLed{38, 38, 44};
constexpr Rgb kRed{255, 60, 60}, kAmber{255, 180, 0}, kOrange{255, 120, 30}, kGreen{70, 210, 110},
    kBlue{90, 170, 255};

struct Label {
  const char* text;
  Rgb color;
};

Label labelFor(TrackState st, bool closing) {
  switch (st) {
    case TrackState::Armed:      return {"ARMED", kAmber};
    case TrackState::Recording:  return closing ? Label{"CLOSING", kOrange} : Label{"RECORDING", kRed};
    case TrackState::Playing:    return {"playing", kGreen};
    case TrackState::Stopped:    return {"stopped", kFaint};
    case TrackState::PendingOn:  return {"PENDING ON", kBlue};
    case TrackState::PendingOff: return {"PENDING OFF", kBlue};
    default:                     return {"empty", Rgb{75, 75, 82}};
  }
}

const char* transportName(TransportState t) {
  switch (t) {
    case TransportState::CountIn:        return "count-in";
    case TransportState::RecordingFirst: return "recording first loop";
    case TransportState::Running:        return "running";
    default:                             return "idle";
  }
}

void setColor(SDL_Renderer* r, const Rgb& c) { SDL_SetRenderDrawColor(r, c.r, c.g, c.b, 255); }

// SDL's built-in 8x8 font, scaled.
void text(SDL_Renderer* r, float x, float y, float scale, const Rgb& c, const char* fmt, ...) {
  char buf[160];
  va_list args;
  va_start(args, fmt);
  std::vsnprintf(buf, sizeof buf, fmt, args);
  va_end(args);
  setColor(r, c);
  SDL_SetRenderScale(r, scale, scale);
  SDL_RenderDebugText(r, x / scale, y / scale, buf);
  SDL_SetRenderScale(r, 1, 1);
}

bool isDark(const Rgb& c) { return c == Rgb{}; }

// An unlit LED is drawn dark gray so the segment stays visible.
// The white LED is added to the colors, since a screen has no fourth channel.
Rgb shown(const Rgb& led) {
  if (isDark(led)) return kDarkLed;
  const auto add = [&](uint8_t c) { return uint8_t(c + led.w > 255 ? 255 : c + led.w); };
  return Rgb{add(led.r), add(led.g), add(led.b)};
}

void box(SDL_Renderer* r, float x, float y, float w, float h, const Rgb& c) {
  const SDL_FRect rect{x, y, w, h};
  setColor(r, c);
  SDL_RenderFillRect(r, &rect);
}

void drawSoundTower(SDL_Renderer* r, const Snapshot& s) {
  text(r, 30, 14, 1.5f, kFaint, "SOUND [Tab]");
  for (int i = 0; i < kNumTracks; ++i) {
    const float y = 40 + i * 78.0f;
    const Rgb& led = s.leds.soundTower[i];
    box(r, 30, y, 118, 72, shown(led));
    text(r, 34, y + 32, 1, isDark(led) ? kFaint : Rgb{0, 0, 0}, "%d %s", i + 1, kSounds[i].name);
  }
}

void drawOctagon(SDL_Renderer* r, const Snapshot& s) {
  static const char* kKeys = "ASDFGHJK";
  constexpr float cx = 335, cy = 300, outer = 165, inner = 72, step = 3.14159265f / 4;
  for (int i = 0; i < kNumPads; ++i) {
    // Pad 1 at the top, then clockwise; a small angle gap between segments.
    const float mid = -3.14159265f / 2 + i * step;
    const float a = mid - step / 2 + 0.03f, b = mid + step / 2 - 0.03f;
    const Rgb c = shown(s.leds.octagon[i]);
    const SDL_FColor fc{c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, 1};
    const SDL_Vertex v[4] = {
        {{cx + inner * std::cos(a), cy + inner * std::sin(a)}, fc, {0, 0}},
        {{cx + outer * std::cos(a), cy + outer * std::sin(a)}, fc, {0, 0}},
        {{cx + outer * std::cos(b), cy + outer * std::sin(b)}, fc, {0, 0}},
        {{cx + inner * std::cos(b), cy + inner * std::sin(b)}, fc, {0, 0}},
    };
    const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(r, nullptr, v, 4, idx, 6);
    const float lr = (inner + outer) / 2 - 4;
    text(r, cx + lr * std::cos(mid) - 8, cy + lr * std::sin(mid) - 8, 2,
         isDark(s.leds.octagon[i]) ? kFaint : Rgb{0, 0, 0}, "%c", kKeys[i]);
  }
  text(r, cx - 44, cy - 22, 1, kFaint, "Space: rec");
  text(r, cx - 48, cy + 10, 1, kFaint, "Enter: wheel");
}

// The big states, with the bar that shows when they take effect.
void drawHeadline(SDL_Renderer* r, const Snapshot& s) {
  constexpr float x = 530;
  int recSlot = -1;
  std::string on, off;
  for (int i = 0; i < kNumTracks; ++i) {
    const TrackState st = s.track[i];
    if (st == TrackState::Armed || st == TrackState::Recording) recSlot = i;
    if (st == TrackState::PendingOn) on += " " + std::to_string(i + 1);
    if (st == TrackState::PendingOff) off += " " + std::to_string(i + 1);
  }
  if (recSlot >= 0) {
    const Label l = labelFor(s.track[recSlot], s.closing);
    box(r, x, 26, 620, 48, l.color);
    text(r, x + 12, 34, 4, Rgb{0, 0, 0}, "%s slot %d", l.text, recSlot + 1);
  } else if (s.transport == TransportState::Running) {
    text(r, x + 12, 34, 4, kGreen, "PLAYING");
  } else {
    text(r, x + 12, 34, 4, kFaint, "READY");
  }
  if (!on.empty()) text(r, x, 84, 3, kBlue, "PENDING ON%s", on.c_str());
  if (!off.empty()) text(r, x, 114, 3, kBlue, "PENDING OFF%s", off.c_str());

  const Tick bar = ticksPerBar(s.settings);
  const bool countIn = s.transport == TransportState::CountIn;
  const Tick total = countIn ? bar * s.settings.metronome.countInBars : s.master;
  box(r, x, 146, 620, 30, kDarkLed);
  if (total > 0) {
    const float done = 1.0f - float(s.untilRestart) / float(total);
    const bool waiting = recSlot >= 0 || !on.empty() || !off.empty();
    box(r, x, 146, 620 * done, 30, waiting ? kAmber : kGreen);
    text(r, x, 184, 2, kText, "%lld ticks until %s", (long long)s.untilRestart,
         countIn ? "recording" : "restart");
  } else {
    text(r, x, 184, 2, kFaint, "- ticks until restart");
  }
}

void drawLoopTower(SDL_Renderer* r, const Snapshot& s) {
  text(r, 530, 218, 1.5f, kFaint, "LOOPS [1-8]");
  const Tick bar = ticksPerBar(s.settings);
  for (int i = 0; i < kNumTracks; ++i) {
    const float y = 240 + i * 45.0f;
    box(r, 530, y, 110, 40, shown(s.leds.loopTower[i]));
    const Label l = labelFor(s.track[i], s.closing);
    text(r, 655, y + 12, 2, l.color, "%d %s", i + 1, l.text);
    if (s.length[i] > 0)
      text(r, 885, y + 12, 2, kFaint, "%.4g bar%s", double(s.length[i]) / double(bar),
           s.length[i] == bar ? "" : "s");
  }
}

void drawDetails(SDL_Renderer* r, const Snapshot& s, const std::string& port, bool dimGlow) {
  const Tick beat = ticksPerBeat(s.settings), bar = ticksPerBar(s.settings);
  text(r, 530, 612, 2, kText, "Transport %s", transportName(s.transport));
  text(r, 530, 638, 2, kText, "Playhead  %lld.%lld.%02lld  (%lld ticks)",
       (long long)(s.playhead / bar + 1), (long long)(s.playhead % bar / beat + 1),
       (long long)(s.playhead % beat), (long long)s.playhead);
  if (s.master > 0)
    text(r, 530, 664, 2, kText, "Cycle     %lld bar(s), %lld ticks", (long long)(s.master / bar),
         (long long)s.master);
  else
    text(r, 530, 664, 2, kFaint, "Cycle     not set yet");

  text(r, 175, 520, 1.5f, kText, "Sound: %s", kSounds[s.selected].name);
  text(r, 175, 542, 1.5f, kText, "%.2f BPM  %d/%d", s.settings.tempoCentiBpm / 100.0,
       s.settings.beatsPerBar, s.settings.beatUnit);
  text(r, 175, 570, 1, port.empty() ? kRed : kFaint, "MIDI: %s",
       port.empty() ? "NO PORT, running silently" : port.c_str());
  text(r, 175, 590, 1, kFaint, "F2 dim glow (%s)  F5 new song", dimGlow ? "on" : "off");
  text(r, 175, 606, 1, kFaint, "F12 save picture  Esc quit");
}

}  // namespace

void drawFrame(SDL_Renderer* r, const Snapshot& s, const std::string& midiPort, bool dimGlow) {
  setColor(r, Rgb{16, 16, 20});
  SDL_RenderClear(r);
  drawSoundTower(r, s);
  drawOctagon(r, s);
  drawHeadline(r, s);
  drawLoopTower(r, s);
  drawDetails(r, s, midiPort, dimGlow);
}
