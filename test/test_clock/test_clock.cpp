// Clock: microseconds -> ticks, exact math, no drift, micros() rollover.
#include <unity.h>

#include "Clock.h"

using namespace looper;

void setUp() {}
void tearDown() {}

static void test_conversion_120_bpm() {
  // 120 BPM: one beat = 500 ms = 96 ticks.
  TEST_ASSERT_EQUAL_INT64(0, Clock::usToTicks(0, 12000));
  TEST_ASSERT_EQUAL_INT64(96, Clock::usToTicks(500000, 12000));
  TEST_ASSERT_EQUAL_INT64(192, Clock::usToTicks(1000000, 12000));
  TEST_ASSERT_EQUAL_INT64(95, Clock::usToTicks(499999, 12000));
}

static void test_conversion_97_5_bpm() {
  // 97.5 BPM for one minute = 97.5 beats = 9360 ticks.
  TEST_ASSERT_EQUAL_INT64(9360, Clock::usToTicks(60000000ULL, 9750));
}

static void test_ticks_to_us_is_inverse_boundary() {
  const uint32_t tempos[] = {12000, 9750, 6000, 17777};
  for (uint32_t tempo : tempos) {
    for (Tick t = 1; t < 5000; ++t) {
      const uint64_t us = Clock::ticksToUs(t, tempo);
      TEST_ASSERT_EQUAL_INT64(t, Clock::usToTicks(us, tempo));
      TEST_ASSERT_EQUAL_INT64(t - 1, Clock::usToTicks(us - 1, tempo));
    }
  }
}

static void test_no_overflow_after_a_year() {
  const uint64_t year = 365ULL * 24 * 3600 * 1000000ULL;
  // 300 BPM for a year = 300 * 60 * 24 * 365 beats.
  const Tick expected = Tick(300) * 60 * 24 * 365 * kPPQN;
  TEST_ASSERT_EQUAL_INT64(expected, Clock::usToTicks(year, 30000));
}

// Steps the clock in fixed increments and checks the ticks never jump.
static void run_steps(uint32_t startUs, uint64_t durationUs, uint32_t stepUs) {
  Clock c;
  c.start(startUs, 12000);
  uint32_t now = startUs;
  Tick prev = 0;
  for (uint64_t elapsed = stepUs; elapsed <= durationUs; elapsed += stepUs) {
    now += stepUs;  // wraps naturally
    const Tick t = c.advance(now);
    TEST_ASSERT_TRUE(t >= prev);
    TEST_ASSERT_TRUE(t - prev <= 1);  // 1 ms is ~0.19 ticks at 120 BPM
    prev = t;
  }
  TEST_ASSERT_EQUAL_UINT64(durationUs, c.elapsedUs());
  TEST_ASSERT_EQUAL_INT64(Clock::usToTicks(durationUs, 12000), prev);
}

static void test_rollover_window() {
  // Start 5 s before the 32-bit wrap and run 10 s across it.
  run_steps(0xFFFFFFFFUL - 5000000UL, 10000000ULL, 1000);
}

static void test_full_run_past_rollover() {
  // 72 minutes from 0 at 1 ms steps: passes the 71.58-minute wrap.
  run_steps(0, 72ULL * 60 * 1000000ULL, 1000);
}

static void test_no_drift_one_hour_odd_steps() {
  // Irregular step (1.337 ms) for an hour; result must be exact.
  run_steps(123456, 3600ULL * 1000000ULL - (3600ULL * 1000000ULL) % 1337, 1337);
}

static void test_stale_timestamp_is_ignored() {
  Clock c;
  c.start(1000000, 12000);
  c.advance(1500000);              // +0.5 s = 96 ticks
  TEST_ASSERT_EQUAL_INT64(96, c.advance(1499990));  // 10 us in the past: no jump
  TEST_ASSERT_EQUAL_INT64(96, c.ticks());
  TEST_ASSERT_EQUAL_INT64(192, c.advance(2000000));
}

static void test_stopped_clock_reports_zero() {
  Clock c;
  TEST_ASSERT_FALSE(c.running());
  TEST_ASSERT_EQUAL_INT64(0, c.advance(5000000));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_conversion_120_bpm);
  RUN_TEST(test_conversion_97_5_bpm);
  RUN_TEST(test_ticks_to_us_is_inverse_boundary);
  RUN_TEST(test_no_overflow_after_a_year);
  RUN_TEST(test_rollover_window);
  RUN_TEST(test_full_run_past_rollover);
  RUN_TEST(test_no_drift_one_hour_odd_steps);
  RUN_TEST(test_stale_timestamp_is_ignored);
  RUN_TEST(test_stopped_clock_reports_zero);
  return UNITY_END();
}
