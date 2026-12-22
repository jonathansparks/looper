// Metronome: click timing, accents, note length, time signatures.
// (Count-in / click-after-first-loop behaviour inside the Looper is
// tested in test_looper.)
#include <unity.h>

#include "../support/FakeMidiSink.h"
#include "Metronome.h"

using namespace looper;

static FakeMidiSink sink;

void setUp() { sink = FakeMidiSink(); }
void tearDown() {}

static void run(Metronome& m, const SongSettings& s, Tick from, Tick to, bool active = true) {
  for (Tick t = from; t < to; ++t) {
    sink.tick = t;
    m.tick(t, active, s, sink);
  }
}

static void test_one_bar_four_four() {
  SongSettings s;
  Metronome m;
  run(m, s, 0, 384);
  auto ons = sink.ons(10);
  TEST_ASSERT_EQUAL_size_t(4, ons.size());
  TEST_ASSERT_EQUAL_INT64(0, ons[0].tick);
  TEST_ASSERT_EQUAL_UINT8(76, ons[0].note);  // accent on beat 1
  TEST_ASSERT_EQUAL_UINT8(110, ons[0].vel);
  for (int i = 1; i < 4; ++i) {
    TEST_ASSERT_EQUAL_INT64(96 * i, ons[i].tick);
    TEST_ASSERT_EQUAL_UINT8(77, ons[i].note);
  }
  // Every click has a note-off 12 ticks later.
  auto offs = sink.offs(10);
  TEST_ASSERT_EQUAL_size_t(4, offs.size());
  for (int i = 0; i < 4; ++i) TEST_ASSERT_EQUAL_INT64(96 * i + 12, offs[i].tick);
}

static void test_three_four_accents() {
  SongSettings s;
  s.beatsPerBar = 3;
  Metronome m;
  run(m, s, 0, 2 * 288);
  auto ons = sink.ons(10);
  TEST_ASSERT_EQUAL_size_t(6, ons.size());
  TEST_ASSERT_EQUAL_UINT8(76, ons[0].note);
  TEST_ASSERT_EQUAL_UINT8(77, ons[1].note);
  TEST_ASSERT_EQUAL_UINT8(77, ons[2].note);
  TEST_ASSERT_EQUAL_UINT8(76, ons[3].note);
  TEST_ASSERT_EQUAL_INT64(288, ons[3].tick);
}

static void test_six_eight_beat_is_eighth_note() {
  SongSettings s;
  s.beatsPerBar = 6;
  s.beatUnit = 8;  // beat = 48 ticks, bar = 288
  Metronome m;
  run(m, s, 0, 288);
  auto ons = sink.ons(10);
  TEST_ASSERT_EQUAL_size_t(6, ons.size());
  TEST_ASSERT_EQUAL_INT64(48, ons[1].tick);
}

static void test_inactive_or_disabled_is_silent_but_finishes_note() {
  SongSettings s;
  Metronome m;
  run(m, s, 0, 5);           // click starts at 0
  run(m, s, 5, 400, false);  // deactivated: its note-off still arrives
  TEST_ASSERT_EQUAL_size_t(1, sink.ons().size());
  TEST_ASSERT_EQUAL_size_t(1, sink.offs().size());
  TEST_ASSERT_EQUAL_INT64(12, sink.offs()[0].tick);

  sink.clear();
  s.metronome.enabled = false;
  run(m, s, 400, 800, true);
  TEST_ASSERT_EQUAL_size_t(0, sink.events.size());
}

static void test_custom_channel_and_notes() {
  SongSettings s;
  s.metronome.channel = 16;
  s.metronome.accentNote = 37;
  Metronome m;
  run(m, s, 0, 1);
  TEST_ASSERT_EQUAL_size_t(1, sink.ons(16, 37).size());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_one_bar_four_four);
  RUN_TEST(test_three_four_accents);
  RUN_TEST(test_six_eight_beat_is_eighth_note);
  RUN_TEST(test_inactive_or_disabled_is_silent_but_finishes_note);
  RUN_TEST(test_custom_channel_and_notes);
  return UNITY_END();
}
