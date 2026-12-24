#include "Engine.h"

#include "Sounds.h"

#include <windows.h>
#include <mmsystem.h>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

using namespace looper;

namespace {
// Microseconds from the PC's high-resolution counter. The core gets the low
// 32 bits, which wrap every ~71.6 minutes exactly like the Teensy's micros().
uint64_t nowUs() {
  static const uint64_t freq = [] {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return uint64_t(f.QuadPart);
  }();
  LARGE_INTEGER c;
  QueryPerformanceCounter(&c);
  const uint64_t t = uint64_t(c.QuadPart);
  return t / freq * 1000000 + t % freq * 1000000 / freq;
}
}  // namespace

Engine::Engine(WinMidiOut& out, bool log) : out_(out), logging_(log), looper_(*this) { publish(); }

void Engine::start() {
  quit_ = false;
  thread_ = std::thread([this] { run(); });
}

void Engine::stop() {
  quit_ = true;
  if (thread_.joinable()) thread_.join();
}

void Engine::post(Input in) {
  std::lock_guard<std::mutex> lock(mutex_);
  inputs_.push_back(in);
}

Snapshot Engine::snapshot() {
  std::lock_guard<std::mutex> lock(mutex_);
  return snapshot_;
}

std::vector<MidiLogEntry> Engine::takeLog() {
  std::lock_guard<std::mutex> lock(mutex_);
  return std::move(log_);
}

void Engine::run() {
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
  timeBeginPeriod(1);
  // High-resolution timer: Windows 11 may ignore timeBeginPeriod() for
  // programs whose window is hidden or minimized.
  HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                        TIMER_ALL_ACCESS);
  std::vector<Input> pending;
  while (!quit_) {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      pending.swap(inputs_);
    }
    for (const Input& in : pending) apply(in, nowUs());
    pending.clear();

    scheduled_ = true;
    looper_.update(uint32_t(nowUs()));
    scheduled_ = false;
    publish();

    LARGE_INTEGER due;
    due.QuadPart = -10000;  // 1 ms from now, in 100 ns units
    if (timer && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE))
      WaitForSingleObject(timer, 100);
    else
      Sleep(1);
  }
  looper_.newSong(uint32_t(nowUs()), looper_.settings());  // note-offs for everything sounding
  if (timer) CloseHandle(timer);
  timeEndPeriod(1);
}

void Engine::apply(const Input& in, uint64_t now) {
  const uint32_t t = uint32_t(now);
  scheduled_ = true;
  looper_.update(t);  // events due before the key press
  scheduled_ = false;
  switch (in.type) {
    case Input::Sound: {
      looper_.pressSound(t);
      // Again on every selection, in case the synth was started late.
      const int i = looper_.selectedSound();
      out_.programChange(uint8_t(kFirstTrackChannel + i), kSounds[i].program);
      break;
    }
    case Input::PadDown: looper_.padDown(t, in.index); break;
    case Input::PadUp:   looper_.padUp(t, in.index); break;
    case Input::Wheel:   looper_.wheelTrip(t); break;
    case Input::Toggle:  looper_.toggleLoop(t, in.index); break;
    case Input::NewSong: looper_.newSong(t, looper_.settings()); break;
    case Input::Record:
      if (looper_.transportState() == TransportState::Idle) {
        startUs_ = now;
        scheduled_ = true;  // the first click is due right now
      }
      looper_.pressRecord(t);
      scheduled_ = false;
      break;
  }
}

void Engine::publish() {
  Snapshot s;
  LedStyle style;
  style.loopIdleLevel = loopIdleLevel;
  s.leds = computeLeds(looper_, style);
  s.transport = looper_.transportState();
  for (int i = 0; i < kNumTracks; ++i) {
    s.track[i] = looper_.trackState(i);
    s.length[i] = looper_.track(i).length();
  }
  s.closing = looper_.recordingClosing();
  s.selected = looper_.selectedSound();
  s.master = looper_.masterLengthTicks();
  s.playhead = looper_.playheadInMaster();
  s.untilRestart = looper_.ticksUntilRestart();
  s.settings = looper_.settings();
  std::lock_guard<std::mutex> lock(mutex_);
  snapshot_ = s;
}

void Engine::record(uint8_t channel, uint8_t note, uint8_t velocity, bool on) {
  if (!logging_) return;
  const Tick tick = looper_.currentTick();
  int32_t late = -1;
  if (scheduled_) {
    const uint64_t ideal = startUs_ + Clock::ticksToUs(tick, looper_.settings().tempoCentiBpm);
    const uint64_t now = nowUs();
    late = now > ideal ? int32_t(now - ideal) : 0;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  log_.push_back({tick, late, channel, note, velocity, on});
}

void Engine::noteOn(uint8_t channel, uint8_t note, uint8_t velocity) {
  out_.noteOn(channel, note, velocity);
  record(channel, note, velocity, true);
}

void Engine::noteOff(uint8_t channel, uint8_t note) {
  out_.noteOff(channel, note);
  record(channel, note, 0, false);
}
