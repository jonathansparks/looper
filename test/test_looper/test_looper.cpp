// Looper state machine, driven with simulated micros() time.
#include <unity.h>

#include <memory>

#include "../support/FakeMidiSink.h"
#include "Looper.h"

using namespace looper;

// 120 BPM 4/4 at 96 PPQN.
static const Tick BEAT = 96;
static const Tick BAR = 384;
static const Tick R0 = BAR;  // first record start after the default 1-bar count-in

// Pad notes (default SongSettings): pad0=60, pad1=62, pad2=64, pad3=65.

struct Rig {
  FakeMidiSink sink;
  Looper lp;
  uint32_t origin;  // micros() at the first record press (tick 0)
  uint32_t tempo;

  explicit Rig(const SongSettings& s = SongSettings{}, uint32_t originUs = 1000)
      : lp(sink, s), origin(originUs), tempo(s.tempoCentiBpm) {
    sink.clockSource = [this] { return lp.currentTick(); };
  }
  uint32_t us(Tick t) const { return origin + uint32_t(Clock::ticksToUs(t, tempo)); }
  void go(Tick t) { lp.update(us(t)); }
  void record(Tick t) { lp.pressRecord(us(t)); }
  void wheel(Tick t) { lp.wheelTrip(us(t)); }
  void down(Tick t, int pad) { lp.padDown(us(t), pad); }
  void up(Tick t, int pad) { lp.padUp(us(t), pad); }
  void sound(Tick t) { lp.pressSound(us(t)); }
  void toggle(Tick t, int i) { lp.toggleLoop(us(t), i); }
};

// A 1-bar first loop in slot 0 (anchor R0): note 60 from pos 0 to 50.
static std::unique_ptr<Rig> firstLoop(const SongSettings& s = SongSettings{}, uint32_t origin = 1000) {
  std::unique_ptr<Rig> r(new Rig(s, origin));
  r->record(0);
  r->down(R0, 0);
  r->up(R0 + 50, 0);
  r->wheel(R0 + BAR);
  return r;
}

void setUp() {}
void tearDown() {}

// ------------------------------------------------------ count-in / click --

static void test_count_in_then_record_on_downbeat() {
  Rig r;
  r.record(0);
  TEST_ASSERT_EQUAL(TransportState::CountIn, r.lp.transportState());
  TEST_ASSERT_EQUAL(TrackState::Armed, r.lp.trackState(0));
  r.go(R0 - 1);
  auto clicks = r.sink.ons(10);
  TEST_ASSERT_EQUAL_size_t(4, clicks.size());
  TEST_ASSERT_EQUAL_UINT8(76, clicks[0].note);
  for (int i = 0; i < 4; ++i) TEST_ASSERT_EQUAL_INT64(i * BEAT, clicks[i].tick);
  TEST_ASSERT_EQUAL_INT64(1, r.lp.ticksUntilRestart());

  r.go(R0);
  TEST_ASSERT_EQUAL(TransportState::RecordingFirst, r.lp.transportState());
  TEST_ASSERT_EQUAL(TrackState::Recording, r.lp.trackState(0));
  TEST_ASSERT_EQUAL_size_t(5, r.sink.ons(10).size());  // click continues while recording
}

static void test_count_in_three_four() {
  SongSettings s;
  s.beatsPerBar = 3;
  Rig r(s);
  r.record(0);
  r.go(288 - 1);
  TEST_ASSERT_EQUAL_size_t(3, r.sink.ons(10).size());
  TEST_ASSERT_EQUAL(TransportState::CountIn, r.lp.transportState());
  r.go(288);
  TEST_ASSERT_EQUAL(TransportState::RecordingFirst, r.lp.transportState());
}

static void test_no_count_in_records_immediately() {
  SongSettings s;
  s.metronome.countInBars = 0;
  Rig r(s);
  r.record(0);
  TEST_ASSERT_EQUAL(TransportState::RecordingFirst, r.lp.transportState());
  TEST_ASSERT_EQUAL(TrackState::Recording, r.lp.trackState(0));
}

static void test_click_continues_after_first_loop_by_default() {
  auto r = firstLoop();
  r->sink.clear();
  r->go(R0 + 3 * BAR);
  auto clicks = r->sink.ons(10);
  TEST_ASSERT_EQUAL_size_t(8, clicks.size());  // 2 bars of beats after R0+BAR
  for (auto& c : clicks) TEST_ASSERT_EQUAL_INT64(0, c.tick % BEAT);
}

static void test_click_stops_after_first_loop_when_disabled() {
  SongSettings s;
  s.metronome.clickAfterFirstLoop = false;
  auto r = firstLoop(s);
  r->sink.clear();
  r->go(R0 + 3 * BAR);
  TEST_ASSERT_EQUAL_size_t(0, r->sink.ons(10).size());
}

// ---------------------------------------------------------- first loop --

static void test_first_loop_rounded_down_wraps_late_note() {
  Rig r;
  r.record(0);
  r.down(R0 + 10, 0);
  r.up(R0 + 50, 0);
  r.down(R0 + 2 * BAR + 5, 1);  // after the (eventual) loop end
  r.up(R0 + 2 * BAR + 20, 1);
  r.wheel(R0 + 2 * BAR + 30);   // nearest bar: 2 -> rounded down, closes now

  TEST_ASSERT_EQUAL_INT64(2 * BAR, r.lp.masterLengthTicks());
  TEST_ASSERT_EQUAL(TransportState::Running, r.lp.transportState());
  TEST_ASSERT_EQUAL(TrackState::Playing, r.lp.trackState(0));
  const Track& t = r.lp.track(0);
  TEST_ASSERT_EQUAL_INT(4, t.eventCount());
  TEST_ASSERT_EQUAL_INT32(5, t.event(0).tick);   // late note wrapped to the start
  TEST_ASSERT_EQUAL_UINT8(62, t.event(0).note);
  TEST_ASSERT_EQUAL_INT32(10, t.event(1).tick);

  r.sink.clear();
  r.go(R0 + 4 * BAR + 60);
  auto ons = r.sink.ons(1);
  TEST_ASSERT_EQUAL_size_t(2, ons.size());
  TEST_ASSERT_EQUAL_INT64(R0 + 4 * BAR + 5, ons[0].tick);
  TEST_ASSERT_EQUAL_UINT8(62, ons[0].note);
  TEST_ASSERT_EQUAL_INT64(R0 + 4 * BAR + 10, ons[1].tick);
}

static void test_first_loop_rounded_up_stays_open_to_loop_end() {
  Rig r;
  r.record(0);
  r.down(R0, 0);
  r.up(R0 + 40, 0);
  r.wheel(R0 + 2 * BAR - 50);  // early: rounds up to 2 bars
  TEST_ASSERT_EQUAL(TrackState::Recording, r.lp.trackState(0));
  TEST_ASSERT_EQUAL(TransportState::RecordingFirst, r.lp.transportState());
  TEST_ASSERT_EQUAL_INT64(2 * BAR, r.lp.masterLengthTicks());
  TEST_ASSERT_EQUAL_INT64(50, r.lp.ticksUntilRestart());

  // Played between the wheel and the loop end: recorded in place.
  r.down(R0 + 2 * BAR - 30, 1);
  r.up(R0 + 2 * BAR - 10, 1);

  r.sink.clear();
  r.go(R0 + 2 * BAR);
  TEST_ASSERT_EQUAL(TrackState::Playing, r.lp.trackState(0));
  TEST_ASSERT_EQUAL(TransportState::Running, r.lp.transportState());
  auto ons = r.sink.ons(1);
  TEST_ASSERT_EQUAL_size_t(1, ons.size());  // plays from the top at the close
  TEST_ASSERT_EQUAL_INT64(R0 + 2 * BAR, ons[0].tick);
  TEST_ASSERT_EQUAL_UINT8(60, ons[0].note);

  r.sink.clear();
  r.go(R0 + 4 * BAR);
  auto late = r.sink.ons(1, 62);
  TEST_ASSERT_EQUAL_size_t(1, late.size());
  TEST_ASSERT_EQUAL_INT64(R0 + 4 * BAR - 30, late[0].tick);
}

static void test_held_note_across_record_close() {
  Rig r;
  r.record(0);
  r.down(R0 + 10, 0);  // still held at the wheel
  r.wheel(R0 + BAR);
  const Track& t = r.lp.track(0);
  TEST_ASSERT_EQUAL_INT(2, t.eventCount());
  TEST_ASSERT_EQUAL_INT32(10, t.event(0).tick);
  TEST_ASSERT_EQUAL_INT32(BAR - 1, t.event(1).tick);
  TEST_ASSERT_FALSE(t.event(1).on);

  r.sink.clear();
  r.up(R0 + BAR + 50, 0);  // live release still goes out, nothing recorded
  TEST_ASSERT_EQUAL_size_t(1, r.sink.offs(1, 60).size());
  TEST_ASSERT_EQUAL_INT(2, t.eventCount());
}

static void test_auto_close_at_max_length() {
  SongSettings s;
  s.length.firstLoopMaxBars = 2;
  Rig r(s);
  r.record(0);
  r.down(R0, 0);
  r.up(R0 + 10, 0);
  r.go(R0 + 2 * BAR);  // no wheel
  TEST_ASSERT_EQUAL(TrackState::Playing, r.lp.trackState(0));
  TEST_ASSERT_EQUAL_INT64(2 * BAR, r.lp.masterLengthTicks());

  // Later loop: closes itself at 4x master.
  r.sound(R0 + 2 * BAR + 1);
  r.record(R0 + 2 * BAR + 2);  // starts at R0 + 4 bars
  r.go(R0 + 4 * BAR + 8 * BAR);
  TEST_ASSERT_EQUAL(TrackState::Playing, r.lp.trackState(1));
  TEST_ASSERT_EQUAL_INT64(8 * BAR, r.lp.track(1).length());
}

// ---------------------------------------------------------- later loops --

static void test_second_loop_double_length_plays_in_phase() {
  auto r = firstLoop();
  r->sound(R0 + BAR + 50);
  r->record(R0 + BAR + 100);  // mid-cycle: waits for the restart
  TEST_ASSERT_EQUAL(TrackState::Armed, r->lp.trackState(1));
  r->go(R0 + 2 * BAR - 1);
  TEST_ASSERT_EQUAL(TrackState::Armed, r->lp.trackState(1));
  r->go(R0 + 2 * BAR);
  TEST_ASSERT_EQUAL(TrackState::Recording, r->lp.trackState(1));

  r->down(R0 + 2 * BAR + 10, 2);
  r->up(R0 + 2 * BAR + 20, 2);
  TEST_ASSERT_EQUAL_size_t(1, r->sink.ons(2, 64).size());  // live on channel 2

  r->wheel(R0 + 4 * BAR + 20);  // ~2x master, slightly late
  TEST_ASSERT_EQUAL(TrackState::Playing, r->lp.trackState(1));
  TEST_ASSERT_EQUAL_INT64(2 * BAR, r->lp.track(1).length());
  TEST_ASSERT_EQUAL_INT64(R0 + 2 * BAR, r->lp.track(1).anchor());
  TEST_ASSERT_EQUAL_INT64(BAR, r->lp.masterLengthTicks());  // master unchanged

  r->sink.clear();
  r->go(R0 + 6 * BAR + 30);
  auto ons2 = r->sink.ons(2, 64);
  TEST_ASSERT_EQUAL_size_t(1, ons2.size());
  TEST_ASSERT_EQUAL_INT64(R0 + 6 * BAR + 10, ons2[0].tick);
  auto ons1 = r->sink.ons(1, 60);
  TEST_ASSERT_EQUAL_size_t(2, ons1.size());
  TEST_ASSERT_EQUAL_INT64(R0 + 5 * BAR, ons1[0].tick);
}

static void test_half_length_loop() {
  Rig r;
  r.record(0);
  r.down(R0, 0);
  r.up(R0 + 10, 0);
  r.wheel(R0 + 2 * BAR);  // master = 2 bars
  r.sound(R0 + 2 * BAR + 1);
  r.record(R0 + 2 * BAR + 5);  // starts at R0 + 4 bars
  r.down(R0 + 4 * BAR + 3, 1);
  r.up(R0 + 4 * BAR + 8, 1);
  r.wheel(R0 + 5 * BAR + 10);  // ~1 bar = 0.5x master
  TEST_ASSERT_EQUAL_INT64(BAR, r.lp.track(1).length());

  r.sink.clear();
  r.go(R0 + 7 * BAR);
  auto ons = r.sink.ons(2, 62);
  TEST_ASSERT_EQUAL_size_t(1, ons.size());
  TEST_ASSERT_EQUAL_INT64(R0 + 6 * BAR + 3, ons[0].tick);
}

static void test_replace_existing_slot() {
  auto r = firstLoop();
  r->record(R0 + BAR + 100);  // sound 0 still selected -> slot 0
  TEST_ASSERT_EQUAL(TrackState::Armed, r->lp.trackState(0));
  r->go(R0 + 2 * BAR);
  TEST_ASSERT_EQUAL(TrackState::Recording, r->lp.trackState(0));
  r->down(R0 + 2 * BAR + 30, 3);
  r->up(R0 + 2 * BAR + 60, 3);
  r->wheel(R0 + 3 * BAR);
  const Track& t = r->lp.track(0);
  TEST_ASSERT_EQUAL_INT(2, t.eventCount());
  TEST_ASSERT_EQUAL_UINT8(65, t.event(0).note);

  r->sink.clear();
  r->go(R0 + 5 * BAR);
  TEST_ASSERT_EQUAL_size_t(0, r->sink.ons(1, 60).size());  // old loop is gone
  TEST_ASSERT_EQUAL_size_t(2, r->sink.ons(1, 65).size());
}

static void test_cancel_arm() {
  auto r = firstLoop();
  r->sound(R0 + BAR + 10);
  r->record(R0 + BAR + 20);
  TEST_ASSERT_EQUAL(TrackState::Armed, r->lp.trackState(1));
  r->record(R0 + BAR + 30);
  TEST_ASSERT_EQUAL(TrackState::Empty, r->lp.trackState(1));
  r->go(R0 + 3 * BAR);
  TEST_ASSERT_EQUAL(TrackState::Empty, r->lp.trackState(1));
}

static void test_cancel_count_in() {
  Rig r;
  r.record(0);
  r.record(100);  // during the second click
  TEST_ASSERT_EQUAL(TransportState::Idle, r.lp.transportState());
  TEST_ASSERT_EQUAL(TrackState::Empty, r.lp.trackState(0));
  TEST_ASSERT_EQUAL_INT64(0, r.lp.masterLengthTicks());
  TEST_ASSERT_EQUAL_size_t(r.sink.ons(10).size(), r.sink.offs(10).size());  // no stuck click
}

// -------------------------------------------------------------- toggles --

static void test_toggle_quantized_and_resumes_in_own_phase() {
  auto r = firstLoop();
  // Loop 1: 2 bars (anchor R0+2BAR), note 64 in its second bar.
  r->sound(R0 + BAR + 5);
  r->record(R0 + BAR + 10);
  r->down(R0 + 3 * BAR + 10, 2);
  r->up(R0 + 3 * BAR + 20, 2);
  r->wheel(R0 + 4 * BAR);
  TEST_ASSERT_EQUAL_INT64(2 * BAR, r->lp.track(1).length());

  r->toggle(R0 + 4 * BAR + 50, 1);
  TEST_ASSERT_EQUAL(TrackState::PendingOff, r->lp.trackState(1));
  r->go(R0 + 5 * BAR - 1);
  TEST_ASSERT_EQUAL(TrackState::PendingOff, r->lp.trackState(1));
  r->sink.clear();
  r->go(R0 + 5 * BAR + 100);
  TEST_ASSERT_EQUAL(TrackState::Stopped, r->lp.trackState(1));
  TEST_ASSERT_EQUAL_size_t(0, r->sink.ons(2).size());

  // Toggling twice cancels.
  r->toggle(R0 + 5 * BAR + 150, 1);
  r->toggle(R0 + 5 * BAR + 160, 1);
  TEST_ASSERT_EQUAL(TrackState::Stopped, r->lp.trackState(1));

  // Re-enable: restart at R0+7BAR is position BAR of loop 1 (mid-loop).
  r->toggle(R0 + 6 * BAR + 200, 1);
  TEST_ASSERT_EQUAL(TrackState::PendingOn, r->lp.trackState(1));
  r->go(R0 + 7 * BAR - 1);
  TEST_ASSERT_EQUAL(TrackState::PendingOn, r->lp.trackState(1));
  r->sink.clear();
  r->go(R0 + 7 * BAR + 50);
  TEST_ASSERT_EQUAL(TrackState::Playing, r->lp.trackState(1));
  auto ons = r->sink.ons(2, 64);
  TEST_ASSERT_EQUAL_size_t(1, ons.size());
  TEST_ASSERT_EQUAL_INT64(R0 + 7 * BAR + 10, ons[0].tick);
}

static void test_toggle_off_silences_sounding_note() {
  Rig r;
  r.record(0);
  r.down(R0 + BAR - 10, 0);  // spans the loop wrap
  r.up(R0 + BAR + 20, 0);
  r.wheel(R0 + BAR + 30);     // 1 bar, rounded down: on@374, off@20
  r.go(R0 + 2 * BAR - 5);     // note sounding from playback
  TEST_ASSERT_TRUE(r.lp.trackFlash(0));
  r.toggle(R0 + 2 * BAR - 5, 0);
  r.sink.clear();
  r.go(R0 + 2 * BAR);
  TEST_ASSERT_EQUAL(TrackState::Stopped, r.lp.trackState(0));
  auto offs = r.sink.offs(1, 60);
  TEST_ASSERT_EQUAL_size_t(1, offs.size());
  TEST_ASSERT_EQUAL_INT64(R0 + 2 * BAR, offs[0].tick);
  TEST_ASSERT_FALSE(r.lp.trackFlash(0));
  r.sink.clear();
  r.go(R0 + 4 * BAR);
  TEST_ASSERT_EQUAL_size_t(0, r.sink.events.size() - r.sink.ons(10).size() - r.sink.offs(10).size());
}

static void test_toggle_ignored_before_first_loop() {
  Rig r;
  r.toggle(0, 0);
  TEST_ASSERT_EQUAL(TrackState::Empty, r.lp.trackState(0));
}

// --------------------------------------------------------------- display --

static void test_playhead_and_ticks_until_restart() {
  Rig r;
  r.record(0);
  r.go(100);
  TEST_ASSERT_EQUAL_INT64(0, r.lp.playheadInMaster());
  TEST_ASSERT_EQUAL_INT64(R0 - 100, r.lp.ticksUntilRestart());
  r.go(R0 + 50);
  TEST_ASSERT_EQUAL_INT64(50, r.lp.playheadInMaster());
  TEST_ASSERT_EQUAL_INT64(0, r.lp.ticksUntilRestart());
  r.wheel(R0 + BAR);
  TEST_ASSERT_EQUAL_INT64(0, r.lp.playheadInMaster());
  TEST_ASSERT_EQUAL_INT64(BAR, r.lp.ticksUntilRestart());
  r.go(R0 + BAR + 100);
  TEST_ASSERT_EQUAL_INT64(100, r.lp.playheadInMaster());
  TEST_ASSERT_EQUAL_INT64(BAR - 100, r.lp.ticksUntilRestart());
  r.go(R0 + 3 * BAR + BAR - 1);
  TEST_ASSERT_EQUAL_INT64(BAR - 1, r.lp.playheadInMaster());
  TEST_ASSERT_EQUAL_INT64(1, r.lp.ticksUntilRestart());
}

static void test_blink_and_flash() {
  auto r = firstLoop();
  r->go(R0 + 2 * BAR + 5);  // loop note 60 sounding (pos 0..50)
  TEST_ASSERT_TRUE(r->lp.trackFlash(0));
  TEST_ASSERT_TRUE(r->lp.blinkPhase());
  r->go(R0 + 2 * BAR + 60);
  TEST_ASSERT_FALSE(r->lp.trackFlash(0));
  TEST_ASSERT_FALSE(r->lp.blinkPhase());  // second half of the beat
  Rig idle;
  TEST_ASSERT_FALSE(idle.lp.blinkPhase());
}

static void test_recording_closing_only_when_rounded_up() {
  Rig up;
  up.record(0);
  up.go(R0 + 10);
  TEST_ASSERT_FALSE(up.lp.recordingClosing());
  up.wheel(R0 + BAR - 50);  // early wheel: stays open to the bar line
  TEST_ASSERT_TRUE(up.lp.recordingClosing());
  up.go(R0 + BAR - 1);
  TEST_ASSERT_TRUE(up.lp.recordingClosing());
  up.go(R0 + BAR);
  TEST_ASSERT_FALSE(up.lp.recordingClosing());

  Rig down;
  down.record(0);
  down.wheel(R0 + BAR + 50);  // late wheel: closes immediately
  TEST_ASSERT_FALSE(down.lp.recordingClosing());
}

static void test_loop_playing() {
  auto r = firstLoop();
  TEST_ASSERT_TRUE(r->lp.loopPlaying(0));
  TEST_ASSERT_FALSE(r->lp.loopPlaying(1));
  r->toggle(R0 + BAR + 10, 0);
  TEST_ASSERT_TRUE(r->lp.loopPlaying(0));  // pending off: still audible
  r->go(R0 + 2 * BAR);
  TEST_ASSERT_FALSE(r->lp.loopPlaying(0));
}

// ---------------------------------------------------------- pads / sound --

static void test_pad_sound() {
  Rig r;
  TEST_ASSERT_EQUAL_INT(-1, r.lp.padSound(0));
  r.down(0, 0);
  r.sound(0);  // changing sound does not change the held pad
  TEST_ASSERT_EQUAL_INT(0, r.lp.padSound(0));
  r.down(0, 1);
  TEST_ASSERT_EQUAL_INT(1, r.lp.padSound(1));
  r.up(0, 0);
  TEST_ASSERT_EQUAL_INT(-1, r.lp.padSound(0));
  TEST_ASSERT_EQUAL_INT(-1, r.lp.padSound(-1));
  TEST_ASSERT_EQUAL_INT(-1, r.lp.padSound(kNumPads));
}

static void test_live_pads_in_idle() {
  Rig r;
  r.lp.padDown(5, 2, 77);
  TEST_ASSERT_TRUE(r.lp.padActive(2));
  auto ons = r.sink.ons(1, 64);
  TEST_ASSERT_EQUAL_size_t(1, ons.size());
  TEST_ASSERT_EQUAL_UINT8(77, ons[0].vel);
  r.lp.padUp(6, 2);
  TEST_ASSERT_FALSE(r.lp.padActive(2));
  TEST_ASSERT_EQUAL_size_t(1, r.sink.offs(1, 64).size());
}

static void test_sound_selects_channel_1_to_8() {
  Rig r;
  for (int k = 0; k < 9; ++k) {
    TEST_ASSERT_EQUAL_INT(k % 8, r.lp.selectedSound());
    r.lp.padDown(0, 0);
    r.lp.padUp(0, 0);
    TEST_ASSERT_EQUAL_UINT8(uint8_t(k % 8 + 1), r.sink.events.back().ch);
    r.lp.pressSound(0);
  }
}

static void test_channel_locked_while_recording() {
  Rig r;
  r.record(0);
  r.go(R0);
  r.sound(R0 + 10);  // the sound tower moves on...
  TEST_ASSERT_EQUAL_INT(1, r.lp.selectedSound());
  TEST_ASSERT_EQUAL_UINT8(1, r.lp.padChannel());
  r.down(R0 + 20, 0);  // ...but pads stay on the recording slot's channel
  r.up(R0 + 30, 0);
  TEST_ASSERT_EQUAL_size_t(1, r.sink.ons(1, 60).size());
  TEST_ASSERT_EQUAL_size_t(0, r.sink.ons(2).size());
  r.wheel(R0 + BAR);
  TEST_ASSERT_EQUAL_INT(2, r.lp.track(0).eventCount());
  TEST_ASSERT_EQUAL_INT(0, r.lp.track(1).eventCount());
  r.sink.clear();
  r.down(R0 + BAR + 10, 0);  // after close: the new sound
  TEST_ASSERT_EQUAL_size_t(1, r.sink.ons(2, 60).size());
}

static void test_channel_locked_while_armed() {
  auto r = firstLoop();
  r->sound(R0 + BAR + 5);
  r->record(R0 + BAR + 10);  // arms slot 1
  r->sound(R0 + BAR + 20);   // select sound 2
  TEST_ASSERT_EQUAL_UINT8(2, r->lp.padChannel());
}

// ------------------------------------------------------------- pre-roll --

static void test_preroll_note_lands_on_tick_zero() {
  Rig r;
  r.record(0);
  r.down(R0 - 6, 0);  // within 12 ticks of the downbeat, still held
  r.up(R0 + 20, 0);
  r.wheel(R0 + BAR);
  const Track& t = r.lp.track(0);
  TEST_ASSERT_EQUAL_INT(2, t.eventCount());
  TEST_ASSERT_EQUAL_INT32(0, t.event(0).tick);
  TEST_ASSERT_TRUE(t.event(0).on);
  TEST_ASSERT_EQUAL_INT32(20, t.event(1).tick);
}

static void test_preroll_too_early_not_recorded() {
  Rig r;
  r.record(0);
  r.down(R0 - 20, 0);
  r.up(R0 - 5, 0);
  r.wheel(R0 + BAR);
  TEST_ASSERT_EQUAL_INT(0, r.lp.track(0).eventCount());
}

static void test_preroll_released_before_start_keeps_duration() {
  Rig r;
  r.record(0);
  r.down(R0 - 10, 0);
  r.up(R0 - 4, 0);
  r.wheel(R0 + BAR);
  const Track& t = r.lp.track(0);
  TEST_ASSERT_EQUAL_INT(2, t.eventCount());
  TEST_ASSERT_EQUAL_INT32(0, t.event(0).tick);
  TEST_ASSERT_EQUAL_INT32(6, t.event(1).tick);
}

static void test_preroll_at_master_restart() {
  auto r = firstLoop();
  r->sound(R0 + BAR + 50);
  r->record(R0 + BAR + 100);  // starts at R0 + 2 bars
  r->down(R0 + 2 * BAR - 5, 1);
  TEST_ASSERT_EQUAL_size_t(1, r->sink.ons(2, 62).size());  // live on the armed slot's channel
  r->up(R0 + 2 * BAR + 30, 1);
  r->wheel(R0 + 3 * BAR);
  const Track& t = r->lp.track(1);
  TEST_ASSERT_EQUAL_UINT8(2, t.channel());
  TEST_ASSERT_EQUAL_INT(2, t.eventCount());
  TEST_ASSERT_EQUAL_INT32(0, t.event(0).tick);
  TEST_ASSERT_EQUAL_INT32(30, t.event(1).tick);
}

// ------------------------------------------------------------- settings --

static void test_settings_busy_mid_song_and_new_song_tempo() {
  auto r = firstLoop();
  SongSettings slow;
  slow.tempoCentiBpm = 6000;  // 60 BPM: one beat per second
  TEST_ASSERT_EQUAL(SettingsError::Busy, r->lp.loadSongSettings(slow));

  SongSettings bad;
  bad.metronome.channel = 3;
  TEST_ASSERT_EQUAL(SettingsError::BadMetronome, r->lp.newSong(r->us(R0 + BAR + 10), bad));
  TEST_ASSERT_EQUAL(TrackState::Playing, r->lp.trackState(0));  // untouched

  TEST_ASSERT_EQUAL(SettingsError::Ok, r->lp.newSong(r->us(R0 + BAR + 20), slow));
  TEST_ASSERT_EQUAL(TransportState::Idle, r->lp.transportState());
  TEST_ASSERT_EQUAL(TrackState::Empty, r->lp.trackState(0));
  TEST_ASSERT_EQUAL_INT64(0, r->lp.masterLengthTicks());
  TEST_ASSERT_EQUAL_UINT32(6000, r->lp.settings().tempoCentiBpm);

  const uint32_t t0 = 50000000;
  r->lp.pressRecord(t0);
  r->lp.update(t0 + 1000000);  // one second later
  TEST_ASSERT_EQUAL_INT64(96, r->lp.currentTick());

  // Idle and empty: loadSongSettings is accepted.
  Rig fresh;
  TEST_ASSERT_EQUAL(SettingsError::Ok, fresh.lp.loadSongSettings(slow));
}

// ------------------------------------------------------------- rollover --

static void test_looper_across_micros_rollover() {
  // Tick 0 is 5 s before the 32-bit wrap; the loop is playing when it wraps.
  auto r = firstLoop(SongSettings{}, 0xFFFFFFFFUL - 5000000UL);
  const uint32_t start = r->us(R0 + BAR);  // ~4 s after origin
  r->sink.clear();
  for (uint32_t i = 1; i <= 10000; ++i) r->lp.update(start + i * 1000u);  // 10 s, 1 ms steps

  auto ons = r->sink.ons(1, 60);
  TEST_ASSERT_EQUAL_size_t(5, ons.size());
  for (size_t k = 0; k < ons.size(); ++k)
    TEST_ASSERT_EQUAL_INT64(R0 + Tick(k + 2) * BAR, ons[k].tick);
  const uint32_t elapsed = (start + 10000000u) - r->origin;
  TEST_ASSERT_EQUAL_INT64(Clock::usToTicks(elapsed, 12000), r->lp.currentTick());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_count_in_then_record_on_downbeat);
  RUN_TEST(test_count_in_three_four);
  RUN_TEST(test_no_count_in_records_immediately);
  RUN_TEST(test_click_continues_after_first_loop_by_default);
  RUN_TEST(test_click_stops_after_first_loop_when_disabled);
  RUN_TEST(test_first_loop_rounded_down_wraps_late_note);
  RUN_TEST(test_first_loop_rounded_up_stays_open_to_loop_end);
  RUN_TEST(test_held_note_across_record_close);
  RUN_TEST(test_auto_close_at_max_length);
  RUN_TEST(test_second_loop_double_length_plays_in_phase);
  RUN_TEST(test_half_length_loop);
  RUN_TEST(test_replace_existing_slot);
  RUN_TEST(test_cancel_arm);
  RUN_TEST(test_cancel_count_in);
  RUN_TEST(test_toggle_quantized_and_resumes_in_own_phase);
  RUN_TEST(test_toggle_off_silences_sounding_note);
  RUN_TEST(test_toggle_ignored_before_first_loop);
  RUN_TEST(test_playhead_and_ticks_until_restart);
  RUN_TEST(test_blink_and_flash);
  RUN_TEST(test_recording_closing_only_when_rounded_up);
  RUN_TEST(test_loop_playing);
  RUN_TEST(test_pad_sound);
  RUN_TEST(test_live_pads_in_idle);
  RUN_TEST(test_sound_selects_channel_1_to_8);
  RUN_TEST(test_channel_locked_while_recording);
  RUN_TEST(test_channel_locked_while_armed);
  RUN_TEST(test_preroll_note_lands_on_tick_zero);
  RUN_TEST(test_preroll_too_early_not_recorded);
  RUN_TEST(test_preroll_released_before_start_keeps_duration);
  RUN_TEST(test_preroll_at_master_restart);
  RUN_TEST(test_settings_busy_mid_song_and_new_song_tempo);
  RUN_TEST(test_looper_across_micros_rollover);
  return UNITY_END();
}
