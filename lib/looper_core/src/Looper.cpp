#include "Looper.h"

namespace looper {

Looper::Looper(MidiSink& sink, const SongSettings& settings)
    : sink_(sink), settings_(validate(settings) == SettingsError::Ok ? settings : SongSettings{}) {
  for (auto& s : state_) s = TrackState::Empty;
}

// ---------------------------------------------------------------- time ----

void Looper::advance(uint32_t nowUs) {
  if (transport_ == TransportState::Idle) return;
  const Tick target = clock_.advance(nowUs);
  while (processed_ < target) processTick(++processed_);
}

void Looper::update(uint32_t nowUs) { advance(nowUs); }

void Looper::processTick(Tick t) {
  // 1. Recording boundaries.
  if (rec_.phase == RecPhase::Armed && t == rec_.start) {
    startRecording(t);
  } else if (rec_.phase == RecPhase::Recording &&
             t - rec_.start >= maxLoopLength(master_, settings_)) {
    applyWheel(t);  // auto-close at the longest allowed length
  }
  if (rec_.phase == RecPhase::Closing && t == rec_.closeAt) closeRecording(t);

  // 2. Master restart: quantized loop on/off.
  if (isRestart(t)) {
    for (int i = 0; i < kNumTracks; ++i) {
      if (state_[i] == TrackState::PendingOff) {
        tracks_[i].silence(sink_);
        state_[i] = TrackState::Stopped;
      } else if (state_[i] == TrackState::PendingOn) {
        state_[i] = TrackState::Playing;
      }
    }
  }

  // 3. Click.
  metronome_.tick(t, clickActive(), settings_, sink_);

  // 4. Loop playback.
  for (int i = 0; i < kNumTracks; ++i)
    if (state_[i] == TrackState::Playing || state_[i] == TrackState::PendingOff)
      tracks_[i].playTick(t, sink_);
}

bool Looper::isRestart(Tick t) const {
  return master_ > 0 && t >= masterAnchor_ && (t - masterAnchor_) % master_ == 0;
}

Tick Looper::nextRestartAfter(Tick t) const {
  if (t < masterAnchor_) return masterAnchor_;
  return masterAnchor_ + ((t - masterAnchor_) / master_ + 1) * master_;
}

bool Looper::clickActive() const {
  const auto& m = settings_.metronome;
  switch (transport_) {
    case TransportState::CountIn:        return true;
    case TransportState::RecordingFirst: return m.clickDuringFirstRecording;
    case TransportState::Running:        return m.clickAfterFirstLoop;
    default:                             return false;
  }
}

// ----------------------------------------------------------- recording ----

void Looper::startRecording(Tick t) {
  const int slot = rec_.slot;
  Track& tr = tracks_[slot];
  tr.silence(sink_);  // replacing: the old loop stops now
  tr.beginRecording(channelFor(slot));
  state_[slot] = TrackState::Empty;
  rec_.phase = RecPhase::Recording;
  if (transport_ == TransportState::CountIn) transport_ = TransportState::RecordingFirst;

  // Pre-roll grace: notes struck just before the start land on tick 0.
  const Tick window = settings_.length.preRollTicks;
  for (auto& p : pads_) {
    if (p.downTick == kNoTick || p.downTick < t - window || p.downTick >= t) continue;
    if (p.down) {
      p.recOpen = tr.recordOn(0, p.note, p.velocity);
    } else if (p.upTick != kNoTick && p.upTick >= p.downTick && tr.recordOn(0, p.note, p.velocity)) {
      const Tick dur = p.upTick - p.downTick;
      tr.recordOff(int32_t(dur < 1 ? 1 : dur), p.note);
    }
  }
}

void Looper::applyWheel(Tick t) {
  const LengthResult r = computeLoopLength(LengthInput{rec_.start, t, master_, &settings_});
  // TODO(policy): settings_.length.resyncAllOnWheel is a stub, not implemented.
  rec_.length = r.lengthTicks;
  rec_.offset = r.startOffsetTicks;
  const Tick anchor = rec_.start + rec_.offset;
  const Tick end = anchor + rec_.length;
  if (end <= t) {
    closeRecording(t);  // rounded down (or exact): late notes wrap
  } else {
    rec_.phase = RecPhase::Closing;  // rounded up: keep recording to the end
    rec_.closeAt = end;
    if (transport_ == TransportState::RecordingFirst) {
      master_ = rec_.length;
      masterAnchor_ = anchor;
    }
  }
}

void Looper::closeRecording(Tick /*t*/) {
  const int slot = rec_.slot;
  const Tick anchor = rec_.start + rec_.offset;
  tracks_[slot].finishRecording(rec_.length, rec_.offset, anchor);
  for (auto& p : pads_) p.recOpen = false;  // held notes were closed at loop end
  state_[slot] = TrackState::Playing;
  if (transport_ == TransportState::RecordingFirst) {
    master_ = rec_.length;
    masterAnchor_ = anchor;
    transport_ = TransportState::Running;
  }
  rec_ = Recording{};
}

// -------------------------------------------------------------- inputs ----

void Looper::pressSound(uint32_t nowUs) {
  advance(nowUs);
  selected_ = (selected_ + 1) % kNumTracks;
}

uint8_t Looper::padChannel() const {
  return channelFor(rec_.phase != RecPhase::None ? rec_.slot : selected_);
}

void Looper::padDown(uint32_t nowUs, int pad, uint8_t velocity) {
  advance(nowUs);
  if (pad < 0 || pad >= kNumPads) return;
  Pad& p = pads_[pad];
  if (p.down) return;
  p.down = true;
  p.channel = padChannel();
  p.note = settings_.padNotes[pad];
  p.velocity = velocity;
  p.downTick = transport_ == TransportState::Idle ? kNoTick : processed_;
  p.upTick = kNoTick;
  p.recOpen = false;
  sink_.noteOn(p.channel, p.note, p.velocity);
  if (recordingActive())
    p.recOpen = tracks_[rec_.slot].recordOn(int32_t(processed_ - rec_.start), p.note, p.velocity);
}

void Looper::padUp(uint32_t nowUs, int pad) {
  advance(nowUs);
  if (pad < 0 || pad >= kNumPads) return;
  Pad& p = pads_[pad];
  if (!p.down) return;
  p.down = false;
  p.upTick = transport_ == TransportState::Idle ? kNoTick : processed_;
  sink_.noteOff(p.channel, p.note);
  if (p.recOpen && recordingActive())
    tracks_[rec_.slot].recordOff(int32_t(processed_ - rec_.start), p.note);
  p.recOpen = false;
}

void Looper::pressRecord(uint32_t nowUs) {
  advance(nowUs);
  switch (transport_) {
    case TransportState::Idle: {
      // First loop: start the transport now, count in, then record.
      clock_.start(nowUs, settings_.tempoCentiBpm);
      metronome_.reset();
      processed_ = -1;
      rec_ = Recording{};
      rec_.phase = RecPhase::Armed;
      rec_.slot = selected_;
      rec_.start = Tick(settings_.metronome.countInBars) * ticksPerBar(settings_);
      transport_ = TransportState::CountIn;
      advance(nowUs);  // process tick 0 (first click, or record start)
      break;
    }
    case TransportState::CountIn:
      stopTransport();  // cancel before anything was recorded
      break;
    case TransportState::RecordingFirst:
      break;  // the wheel ends recording
    case TransportState::Running:
      if (rec_.phase == RecPhase::Armed) {
        rec_ = Recording{};  // cancel the arm
      } else if (rec_.phase == RecPhase::None) {
        rec_.phase = RecPhase::Armed;
        rec_.slot = selected_;
        rec_.start = nextRestartAfter(processed_);
      }
      break;
  }
}

void Looper::wheelTrip(uint32_t nowUs) {
  advance(nowUs);
  if (rec_.phase != RecPhase::Recording) return;
  wheelSet_ = true;
  wheelSetUs_ = clock_.elapsedUs();
  applyWheel(processed_);
}

void Looper::toggleLoop(uint32_t nowUs, int i) {
  advance(nowUs);
  if (i < 0 || i >= kNumTracks || master_ <= 0) return;
  if (rec_.phase != RecPhase::None && rec_.slot == i) return;
  switch (state_[i]) {
    case TrackState::Playing:    state_[i] = TrackState::PendingOff; break;
    case TrackState::Stopped:    state_[i] = TrackState::PendingOn;  break;
    case TrackState::PendingOff: state_[i] = TrackState::Playing;    break;
    case TrackState::PendingOn:  state_[i] = TrackState::Stopped;    break;
    default: break;
  }
}

// ------------------------------------------------------------ settings ----

void Looper::stopTransport() {
  for (auto& tr : tracks_) tr.silence(sink_);
  metronome_.silence(sink_);
  clock_.stop();
  transport_ = TransportState::Idle;
  rec_ = Recording{};
  processed_ = -1;
  wheelSet_ = false;
  for (auto& p : pads_) {
    p.downTick = p.upTick = kNoTick;
    p.recOpen = false;
  }
}

SettingsError Looper::loadSongSettings(const SongSettings& s) {
  const SettingsError e = validate(s);
  if (e != SettingsError::Ok) return e;
  if (transport_ != TransportState::Idle) return SettingsError::Busy;
  for (const auto& tr : tracks_)
    if (tr.hasLoop()) return SettingsError::Busy;
  settings_ = s;
  return SettingsError::Ok;
}

SettingsError Looper::newSong(uint32_t nowUs, const SongSettings& s) {
  const SettingsError e = validate(s);
  if (e != SettingsError::Ok) return e;
  advance(nowUs);
  stopTransport();
  for (auto& p : pads_) {  // release live notes too
    if (p.down) sink_.noteOff(p.channel, p.note);
    p = Pad{};
  }
  for (int i = 0; i < kNumTracks; ++i) {
    tracks_[i].clear();
    state_[i] = TrackState::Empty;
  }
  master_ = 0;
  masterAnchor_ = 0;
  selected_ = 0;
  settings_ = s;
  return SettingsError::Ok;
}

// --------------------------------------------------------------- state ----

TrackState Looper::trackState(int i) const {
  if (i < 0 || i >= kNumTracks) return TrackState::Empty;
  if (rec_.slot == i) {
    if (rec_.phase == RecPhase::Armed) return TrackState::Armed;
    if (recordingActive()) return TrackState::Recording;
  }
  return state_[i];
}

bool Looper::padActive(int pad) const {
  return pad >= 0 && pad < kNumPads && pads_[pad].down;
}

int Looper::padSound(int pad) const {
  return padActive(pad) ? pads_[pad].channel - kFirstTrackChannel : -1;
}

bool Looper::loopPlaying(int i) const {
  return i >= 0 && i < kNumTracks &&
         (state_[i] == TrackState::Playing || state_[i] == TrackState::PendingOff);
}

bool Looper::trackFlash(int i) const {
  return i >= 0 && i < kNumTracks && tracks_[i].anySounding();
}

bool Looper::wheelFlash(uint32_t durationUs) const {
  return wheelSet_ && clock_.elapsedUs() - wheelSetUs_ < durationUs;
}

bool Looper::blinkPhase() const {
  if (transport_ == TransportState::Idle || processed_ < 0) return false;
  const Tick beat = ticksPerBeat(settings_);
  return (processed_ % beat) < beat / 2;
}

Tick Looper::playheadInMaster() const {
  if (master_ > 0) return processed_ >= masterAnchor_ ? (processed_ - masterAnchor_) % master_ : 0;
  if (recordingActive()) return processed_ - rec_.start;
  return 0;
}

Tick Looper::ticksUntilRestart() const {
  if (transport_ == TransportState::CountIn) return rec_.start - processed_;
  if (master_ > 0) return master_ - playheadInMaster();
  return 0;
}

}  // namespace looper
