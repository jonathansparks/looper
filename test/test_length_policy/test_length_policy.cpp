// LengthPolicy and SongSettings validation.
#include <unity.h>

#include "LengthPolicy.h"

using namespace looper;

static const Tick BAR = 384;  // 4/4 at 96 PPQN

void setUp() {}
void tearDown() {}

static LengthResult policy(Tick start, Tick wheel, Tick master, const SongSettings& s) {
  return computeLoopLength(LengthInput{start, wheel, master, &s});
}

static void test_first_loop_nearest_bar_rounds_down() {
  SongSettings s;
  // 2 bars + a bit -> 2 bars (wheel was late)
  TEST_ASSERT_EQUAL_INT64(2 * BAR, policy(1000, 1000 + 2 * BAR + 100, 0, s).lengthTicks);
}

static void test_first_loop_nearest_bar_rounds_up() {
  SongSettings s;
  // just under 2 bars -> 2 bars (wheel was early)
  TEST_ASSERT_EQUAL_INT64(2 * BAR, policy(1000, 1000 + 2 * BAR - 100, 0, s).lengthTicks);
  // exactly halfway rounds up
  TEST_ASSERT_EQUAL_INT64(3 * BAR, policy(0, 2 * BAR + BAR / 2, 0, s).lengthTicks);
}

static void test_first_loop_minimum_one_bar() {
  SongSettings s;
  TEST_ASSERT_EQUAL_INT64(BAR, policy(0, 10, 0, s).lengthTicks);
  TEST_ASSERT_EQUAL_INT64(BAR, policy(0, 0, 0, s).lengthTicks);
}

static void test_first_loop_max_clamp() {
  SongSettings s;
  s.length.firstLoopMaxBars = 4;
  TEST_ASSERT_EQUAL_INT64(4 * BAR, policy(0, 9 * BAR, 0, s).lengthTicks);
  TEST_ASSERT_EQUAL_INT64(4 * BAR, maxLoopLength(0, s));
}

static void test_first_loop_three_four_time() {
  SongSettings s;
  s.beatsPerBar = 3;  // bar = 288
  TEST_ASSERT_EQUAL_INT64(2 * 288, policy(0, 2 * 288 + 50, 0, s).lengthTicks);
}

static void test_later_loop_nearest_multiple() {
  SongSettings s;  // {0.5, 1, 2, 3, 4}
  const Tick M = 2 * BAR;
  TEST_ASSERT_EQUAL_INT64(M / 2, policy(0, M / 2 + 20, M, s).lengthTicks);
  TEST_ASSERT_EQUAL_INT64(M, policy(0, M - 30, M, s).lengthTicks);
  TEST_ASSERT_EQUAL_INT64(2 * M, policy(0, 2 * M + 30, M, s).lengthTicks);
  TEST_ASSERT_EQUAL_INT64(3 * M, policy(0, 3 * M - 200, M, s).lengthTicks);
  TEST_ASSERT_EQUAL_INT64(4 * M, policy(0, 10 * M, M, s).lengthTicks);  // beyond max
  TEST_ASSERT_EQUAL_INT64(M / 2, policy(0, 1, M, s).lengthTicks);       // tiny -> smallest
}

static void test_later_loop_tie_goes_to_longer() {
  SongSettings s;
  const Tick M = BAR;
  // halfway between 1x and 2x
  TEST_ASSERT_EQUAL_INT64(2 * M, policy(0, M + M / 2, M, s).lengthTicks);
  // halfway between 0.5x and 1x
  TEST_ASSERT_EQUAL_INT64(M, policy(0, M / 2 + M / 4, M, s).lengthTicks);
}

static void test_later_loop_custom_allowed_set() {
  SongSettings s;
  s.length.allowedHalfMultiples[0] = 2;  // 1x
  s.length.allowedHalfMultiples[1] = 8;  // 4x
  s.length.numAllowed = 2;
  const Tick M = BAR;
  TEST_ASSERT_EQUAL_INT64(M, policy(0, 2 * M, M, s).lengthTicks);
  TEST_ASSERT_EQUAL_INT64(4 * M, policy(0, 3 * M, M, s).lengthTicks);
  TEST_ASSERT_EQUAL_INT64(4 * M, maxLoopLength(M, s));
}

static void test_offset_is_always_zero_for_now() {
  SongSettings s;
  TEST_ASSERT_EQUAL_INT64(0, policy(500, 500 + BAR + 7, 0, s).startOffsetTicks);
  TEST_ASSERT_EQUAL_INT64(0, policy(500, 500 + 3 * BAR, BAR, s).startOffsetTicks);
}

static void test_settings_validation() {
  SongSettings s;
  TEST_ASSERT_EQUAL(SettingsError::Ok, validate(s));

  SongSettings t = s; t.tempoCentiBpm = 100;
  TEST_ASSERT_EQUAL(SettingsError::BadTempo, validate(t));
  t = s; t.beatUnit = 3;
  TEST_ASSERT_EQUAL(SettingsError::BadTimeSignature, validate(t));
  t = s; t.metronome.channel = 5;  // collides with loop channels
  TEST_ASSERT_EQUAL(SettingsError::BadMetronome, validate(t));
  t = s; t.length.numAllowed = 0;
  TEST_ASSERT_EQUAL(SettingsError::BadLengthPolicy, validate(t));
  t = s; t.length.resyncAllOnWheel = true;  // stub: accepted, not implemented
  TEST_ASSERT_EQUAL(SettingsError::Ok, validate(t));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_first_loop_nearest_bar_rounds_down);
  RUN_TEST(test_first_loop_nearest_bar_rounds_up);
  RUN_TEST(test_first_loop_minimum_one_bar);
  RUN_TEST(test_first_loop_max_clamp);
  RUN_TEST(test_first_loop_three_four_time);
  RUN_TEST(test_later_loop_nearest_multiple);
  RUN_TEST(test_later_loop_tie_goes_to_longer);
  RUN_TEST(test_later_loop_custom_allowed_set);
  RUN_TEST(test_offset_is_always_zero_for_now);
  RUN_TEST(test_settings_validation);
  return UNITY_END();
}
