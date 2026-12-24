// LED rules (CLAUDE.md): what each segment shows in every looper state.
#include <unity.h>

#include "../support/FakeMidiSink.h"
#include "LedView.h"

using namespace looper;

static const Tick BAR = 384;  // 4/4 at 96 PPQN
static const Tick R0 = BAR;   // first record start after the 1-bar count-in
static const Rgb DARK{};
static const LedStyle STYLE{};

struct Rig {
  FakeMidiSink sink;
  Looper lp{sink};
  static uint32_t us(Tick t) { return uint32_t(Clock::ticksToUs(t, 12000)); }
  void go(Tick t) { lp.update(us(t)); }
  void record(Tick t) { lp.pressRecord(us(t)); }
  void wheel(Tick t) { lp.wheelTrip(us(t)); }
  void down(Tick t, int pad) { lp.padDown(us(t), pad); }
  void up(Tick t, int pad) { lp.padUp(us(t), pad); }
  void sound(Tick t) { lp.pressSound(us(t)); }
  void toggle(Tick t, int i) { lp.toggleLoop(us(t), i); }
  LedFrame leds(const LedStyle& s = STYLE) const { return computeLeds(lp, s); }

  // 1-bar loop in slot 0: a note sounds from position 0 to 50.
  void firstLoop() {
    record(0);
    down(R0, 0);
    up(R0 + 50, 0);
    wheel(R0 + BAR);
  }
};

// Every check also asserts the rule that holds in all states: exactly one
// sound tower segment lit, the selected one, at full color.
static void checkSoundTower(const Rig& r) {
  const LedFrame f = r.leds();
  for (int i = 0; i < kNumTracks; ++i)
    TEST_ASSERT_TRUE(f.soundTower[i] ==
                     (i == r.lp.selectedSound() ? STYLE.soundColors[i] : DARK));
}
static void checkLoop(const Rig& r, int track, bool lit) {
  checkSoundTower(r);
  TEST_ASSERT_TRUE(r.leds().loopTower[track] == (lit ? STYLE.soundColors[track] : DARK));
}
static void checkPad(const Rig& r, int pad, int sound) {
  checkSoundTower(r);
  TEST_ASSERT_TRUE(r.leds().octagon[pad] == (sound >= 0 ? STYLE.soundColors[sound] : DARK));
}

void setUp() {}
void tearDown() {}

static void test_palette_is_distinct_and_lit() {
  for (int i = 0; i < kNumTracks; ++i) {
    TEST_ASSERT_FALSE(STYLE.soundColors[i] == DARK);
    for (int j = 0; j < i; ++j) TEST_ASSERT_FALSE(STYLE.soundColors[i] == STYLE.soundColors[j]);
  }
}

static void test_sound_tower_cycles() {
  Rig r;
  for (int i = 0; i <= kNumTracks; ++i) {
    TEST_ASSERT_EQUAL_INT(i % kNumTracks, r.lp.selectedSound());
    checkSoundTower(r);
    r.sound(0);
  }
}

static void test_sound_tower_solid_through_count_in_and_recording() {
  Rig r;
  r.record(0);
  for (Tick t = 0; t < R0 + BAR; t += 12) {  // covers both halves of every beat
    r.go(t);
    checkSoundTower(r);
  }
  TEST_ASSERT_EQUAL(TransportState::RecordingFirst, r.lp.transportState());
}

static void test_octagon_follows_the_held_pad() {
  Rig r;
  checkPad(r, 0, -1);
  r.down(0, 0);
  checkPad(r, 0, 0);
  checkPad(r, 1, -1);
  r.sound(0);         // held note keeps its color
  checkPad(r, 0, 0);
  r.down(0, 1);       // new note uses the new sound
  checkPad(r, 1, 1);
  r.up(0, 0);
  checkPad(r, 0, -1);
  checkPad(r, 1, 1);
}

static void test_octagon_shows_slot_color_under_channel_lock() {
  Rig r;
  r.firstLoop();  // the white flash lasts 48 ticks after this
  r.sound(R0 + BAR + 110);   // select sound 1
  r.record(R0 + BAR + 120);  // arm slot 1
  r.sound(R0 + BAR + 130);   // select sound 2: pads stay locked to slot 1
  r.down(R0 + BAR + 140, 3);
  TEST_ASSERT_EQUAL_INT(2, r.lp.selectedSound());
  checkPad(r, 3, 1);
}

static void test_loop_tower_dark_until_playback() {
  Rig r;
  checkLoop(r, 0, false);  // Empty
  r.record(0);
  r.go(10);
  TEST_ASSERT_EQUAL(TrackState::Armed, r.lp.trackState(0));
  checkLoop(r, 0, false);
  r.down(R0 + 5, 0);  // live playing lights the octagon only
  TEST_ASSERT_EQUAL(TrackState::Recording, r.lp.trackState(0));
  checkLoop(r, 0, false);
  checkPad(r, 0, 0);
  r.wheel(R0 + BAR - 50);
  TEST_ASSERT_TRUE(r.lp.recordingClosing());
  checkLoop(r, 0, false);
}

static void test_loop_tower_flashes_on_notes() {
  Rig r;
  r.firstLoop();
  r.go(R0 + 2 * BAR + 5);
  checkLoop(r, 0, true);
  checkLoop(r, 1, false);
  r.go(R0 + 2 * BAR + 60);
  checkLoop(r, 0, false);
  r.go(R0 + 3 * BAR + 5);
  checkLoop(r, 0, true);
}

static void test_pending_off_flashes_until_it_stops() {
  Rig r;
  r.firstLoop();
  r.toggle(R0 + 2 * BAR + 2, 0);
  r.go(R0 + 2 * BAR + 5);
  TEST_ASSERT_EQUAL(TrackState::PendingOff, r.lp.trackState(0));
  checkLoop(r, 0, true);
  r.go(R0 + 3 * BAR + 5);  // a note would sound here
  TEST_ASSERT_EQUAL(TrackState::Stopped, r.lp.trackState(0));
  checkLoop(r, 0, false);
  r.toggle(R0 + 4 * BAR + 2, 0);
  r.go(R0 + 4 * BAR + 5);
  TEST_ASSERT_EQUAL(TrackState::PendingOn, r.lp.trackState(0));
  checkLoop(r, 0, false);
  r.go(R0 + 5 * BAR + 5);
  checkLoop(r, 0, true);
}

static void test_rearmed_slot_flashes_until_recording_starts() {
  Rig r;
  r.firstLoop();
  r.record(R0 + 2 * BAR + 2);
  r.go(R0 + 2 * BAR + 5);
  TEST_ASSERT_EQUAL(TrackState::Armed, r.lp.trackState(0));
  checkLoop(r, 0, true);  // the old loop is still audible
  r.go(R0 + 3 * BAR + 5);
  TEST_ASSERT_EQUAL(TrackState::Recording, r.lp.trackState(0));
  checkLoop(r, 0, false);
}

static const Rgb WHITE{0, 0, 0, 255};
static void checkFlash(const Rig& r, bool on) {
  checkSoundTower(r);  // the towers never flash
  for (int i = 0; i < kNumPads; ++i) TEST_ASSERT_EQUAL(on, r.leds().octagon[i] == WHITE);
  for (int i = 0; i < kNumTracks; ++i) TEST_ASSERT_FALSE(r.leds().loopTower[i] == WHITE);
}

// 250 ms at 120 BPM and 96 PPQN = 48 ticks.
static void test_white_flash_on_wheel() {
  Rig r;
  r.record(0);
  r.go(R0 + BAR + 20 - 1);
  checkFlash(r, false);
  r.wheel(R0 + BAR + 20);  // late wheel: loop closes now
  checkFlash(r, true);
  r.go(R0 + BAR + 20 + 47);
  checkFlash(r, true);
  r.go(R0 + BAR + 20 + 49);
  checkFlash(r, false);
}

static void test_white_flash_starts_at_an_early_wheel() {
  Rig r;
  r.record(0);
  r.wheel(R0 + BAR - 100);  // rounded up: recording is still open
  TEST_ASSERT_TRUE(r.lp.recordingClosing());
  checkFlash(r, true);
  r.wheel(R0 + BAR - 60);  // second trip does not extend the flash
  r.go(R0 + BAR - 100 + 49);
  checkFlash(r, false);
  r.go(R0 + BAR);  // the actual close does not flash again
  checkFlash(r, false);
}

static void test_no_flash_without_a_wheel_set_loop() {
  Rig idle;
  idle.wheel(10);
  checkFlash(idle, false);

  Rig r;
  r.firstLoop();
  r.go(R0 + 2 * BAR);
  r.wheel(R0 + 2 * BAR + 10);  // nothing recording
  checkFlash(r, false);

  Rig full;
  full.record(0);
  full.go(R0 + 16 * BAR + 1);  // closes by itself at the maximum length
  TEST_ASSERT_EQUAL(TrackState::Playing, full.lp.trackState(0));
  checkFlash(full, false);
}

static void test_new_song_ends_flash() {
  Rig r;
  r.firstLoop();
  checkFlash(r, true);
  r.lp.newSong(Rig::us(R0 + BAR + 5), SongSettings{});
  checkFlash(r, false);
}

static void test_dim_glow_only_for_playing_loops() {
  LedStyle glow;
  glow.loopIdleLevel = 51;  // 20%
  Rig r;
  r.firstLoop();
  r.go(R0 + 2 * BAR + 60);  // between notes
  TEST_ASSERT_TRUE(r.leds().loopTower[0] == DARK);  // default: off
  TEST_ASSERT_TRUE(r.leds(glow).loopTower[0] == (Rgb{51, 0, 0}));
  TEST_ASSERT_TRUE(r.leds(glow).loopTower[1] == DARK);
  r.go(R0 + 3 * BAR + 5);  // on a note: full color either way
  TEST_ASSERT_TRUE(r.leds(glow).loopTower[0] == STYLE.soundColors[0]);
  r.toggle(R0 + 3 * BAR + 60, 0);
  r.go(R0 + 4 * BAR + 60);  // stopped
  TEST_ASSERT_TRUE(r.leds(glow).loopTower[0] == DARK);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_palette_is_distinct_and_lit);
  RUN_TEST(test_sound_tower_cycles);
  RUN_TEST(test_sound_tower_solid_through_count_in_and_recording);
  RUN_TEST(test_octagon_follows_the_held_pad);
  RUN_TEST(test_octagon_shows_slot_color_under_channel_lock);
  RUN_TEST(test_loop_tower_dark_until_playback);
  RUN_TEST(test_loop_tower_flashes_on_notes);
  RUN_TEST(test_pending_off_flashes_until_it_stops);
  RUN_TEST(test_rearmed_slot_flashes_until_recording_starts);
  RUN_TEST(test_white_flash_on_wheel);
  RUN_TEST(test_white_flash_starts_at_an_early_wheel);
  RUN_TEST(test_no_flash_without_a_wheel_set_loop);
  RUN_TEST(test_new_song_ends_flash);
  RUN_TEST(test_dim_glow_only_for_playing_loops);
  return UNITY_END();
}
