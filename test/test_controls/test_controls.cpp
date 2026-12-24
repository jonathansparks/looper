// Debounce (Button) and switch-to-looper mapping (Controls).
#include <unity.h>

#include "../support/FakeMidiSink.h"
#include "Controls.h"

using namespace looper;

static const uint32_t SCAN = 250;  // us between scans, as on the Teensy

struct ButtonRig {
  Button b;
  uint32_t now;
  int presses = 0, releases = 0;
  explicit ButtonRig(uint32_t releaseUs = 5000, uint32_t start = 0) : b(releaseUs), now(start) {}
  void scan(bool closed, int n = 1) {
    for (int i = 0; i < n; ++i, now += SCAN) {
      const Button::Edge e = b.update(closed, now);
      presses += e == Button::Edge::Press;
      releases += e == Button::Edge::Release;
    }
  }
  void check(int p, int r) {
    TEST_ASSERT_EQUAL_INT(p, presses);
    TEST_ASSERT_EQUAL_INT(r, releases);
  }
};

void setUp() {}
void tearDown() {}

static void test_press_on_second_scan_release_after_hold_time() {
  ButtonRig r;
  r.scan(false, 10);
  r.scan(true);
  r.check(0, 0);
  r.scan(true);
  r.check(1, 0);
  r.scan(true, 400);  // held: nothing more
  r.scan(false, 20);  // open for 4.75 ms at the last scan
  r.check(1, 0);
  r.scan(false);      // 5 ms
  r.check(1, 1);
}

static void test_bounce_gives_one_press_and_one_release() {
  ButtonRig r;
  r.scan(false, 10);
  for (int i = 0; i < 5; ++i) { r.scan(true, 2); r.scan(false, 3); }  // closing
  r.scan(true, 100);
  for (int i = 0; i < 5; ++i) { r.scan(false, 3); r.scan(true, 2); }  // opening
  r.scan(false, 100);
  r.check(1, 1);
}

static void test_single_scan_glitch_ignored() {
  ButtonRig r;
  r.scan(false, 10);
  for (int i = 0; i < 20; ++i) { r.scan(true); r.scan(false, 3); }
  r.check(0, 0);
}

static void test_quick_repeats_all_register() {
  ButtonRig r;
  r.scan(false, 10);
  for (int i = 0; i < 12; ++i) { r.scan(true, 100); r.scan(false, 100); }  // 20 per second
  r.check(12, 12);
}

static void test_held_at_power_up_ignored_until_released() {
  ButtonRig r;
  r.scan(true, 1000);
  r.scan(false, 100);
  r.check(0, 0);
  r.scan(true, 10);
  r.check(1, 0);
}

static void test_across_micros_rollover() {
  ButtonRig r(5000, 0xFFFFFFFFu - 6000u);
  r.scan(false, 4);
  r.scan(true, 18);   // released about 0.5 ms before the wrap
  r.scan(false, 10);
  r.check(1, 0);
  r.scan(false, 20);
  r.check(1, 1);
}

// ---------------------------------------------------------------- Controls --

struct Rig {
  FakeMidiSink sink;
  Looper lp{sink};
  Controls ctl{lp};
  uint32_t now = 0, mask = 0;
  Rig() { run(10); }
  void run(uint32_t ms) {
    for (const uint32_t end = now + ms * 1000; now < end; now += SCAN) {
      ctl.update(mask, now);
      lp.update(now);
    }
  }
  void set(int bit, bool closed) {
    if (closed) mask |= 1u << bit; else mask &= ~(1u << bit);
  }
  void tap(int bit) { set(bit, true); run(20); set(bit, false); run(20); }
};

static void test_eight_pads_at_once() {
  Rig r;
  r.mask = 0xFF;
  r.run(1);
  TEST_ASSERT_EQUAL_size_t(8, r.sink.ons(1).size());
  for (int i = 0; i < kNumPads; ++i) TEST_ASSERT_TRUE(r.lp.padActive(i));
  r.mask = 0;
  r.run(10);
  TEST_ASSERT_EQUAL_size_t(8, r.sink.offs(1).size());
}

static void test_each_pad_plays_its_note() {
  Rig r;
  for (int i = 0; i < kNumPads; ++i) {
    r.sink.clear();
    r.tap(kPadBit + i);
    TEST_ASSERT_EQUAL_size_t(1, r.sink.ons().size());
    TEST_ASSERT_EQUAL_UINT8(SongSettings{}.padNotes[i], r.sink.ons()[0].note);
  }
}

static void test_sound_record_wheel_and_toggles() {
  Rig r;
  r.tap(kSoundBit);
  TEST_ASSERT_EQUAL_INT(1, r.lp.selectedSound());
  r.tap(kRecordBit);
  TEST_ASSERT_EQUAL(TransportState::CountIn, r.lp.transportState());
  r.run(4000);
  TEST_ASSERT_EQUAL(TrackState::Recording, r.lp.trackState(1));
  r.tap(kWheelBit);
  r.run(100);
  TEST_ASSERT_EQUAL(TransportState::Running, r.lp.transportState());
  TEST_ASSERT_EQUAL(TrackState::Playing, r.lp.trackState(1));
  r.tap(kLoopBit + 0);  // empty slot: nothing
  TEST_ASSERT_EQUAL(TrackState::Empty, r.lp.trackState(0));
  r.tap(kLoopBit + 1);
  TEST_ASSERT_EQUAL(TrackState::PendingOff, r.lp.trackState(1));
}

static void test_all_loop_toggles_reach_their_own_slot() {
  Rig r;
  for (int slot = 0; slot < kNumTracks; ++slot) {  // fill all 8 slots
    r.tap(kRecordBit);
    while (r.lp.trackState(slot) != TrackState::Recording) r.run(10);
    r.run(1900);
    r.tap(kWheelBit);
    while (r.lp.trackState(slot) != TrackState::Playing) r.run(10);
    r.tap(kSoundBit);
  }
  for (int slot = 0; slot < kNumTracks; ++slot) {
    r.tap(kLoopBit + slot);
    TEST_ASSERT_NOT_EQUAL(TrackState::Playing, r.lp.trackState(slot));
    for (int other = slot + 1; other < kNumTracks; ++other)
      TEST_ASSERT_EQUAL(TrackState::Playing, r.lp.trackState(other));
  }
}

static void test_wheel_bounce_acts_once() {
  Rig r;
  int acted = 0;
  auto scan = [&](bool closed, uint32_t ms) {
    for (uint32_t i = 0; i < ms * 1000 / SCAN; ++i, r.now += SCAN)
      acted += r.ctl.update(closed ? 1u << kWheelBit : 0, r.now);
  };
  for (int i = 0; i < 6; ++i) { scan(true, 3); scan(false, 20); }  // over 100 ms of chatter
  TEST_ASSERT_EQUAL_INT(1, acted);  // one press, still not released
  scan(false, 60);
  TEST_ASSERT_EQUAL_INT(2, acted);  // one release
  scan(true, 3);
  TEST_ASSERT_EQUAL_INT(3, acted);  // ready for the next turn
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_press_on_second_scan_release_after_hold_time);
  RUN_TEST(test_bounce_gives_one_press_and_one_release);
  RUN_TEST(test_single_scan_glitch_ignored);
  RUN_TEST(test_quick_repeats_all_register);
  RUN_TEST(test_held_at_power_up_ignored_until_released);
  RUN_TEST(test_across_micros_rollover);
  RUN_TEST(test_eight_pads_at_once);
  RUN_TEST(test_each_pad_plays_its_note);
  RUN_TEST(test_sound_record_wheel_and_toggles);
  RUN_TEST(test_all_loop_toggles_reach_their_own_slot);
  RUN_TEST(test_wheel_bounce_acts_once);
  return UNITY_END();
}
