// Track: note storage, wrap/sort on close, playback, independent length.
#include <unity.h>

#include <memory>

#include "../support/FakeMidiSink.h"
#include "Track.h"

using namespace looper;

static const Tick BAR = 384;

static std::unique_ptr<Track> tr;
static FakeMidiSink sink;

void setUp() {
  tr.reset(new Track());
  sink = FakeMidiSink();
}
void tearDown() { tr.reset(); }

static void playRange(Tick from, Tick to) {  // [from, to)
  for (Tick t = from; t < to; ++t) {
    sink.tick = t;
    tr->playTick(t, sink);
  }
}

static void test_record_and_play_in_order() {
  tr->beginRecording(3);
  tr->recordOn(10, 60, 100);
  tr->recordOn(20, 64, 90);
  tr->recordOff(30, 60);
  tr->recordOff(40, 64);
  tr->finishRecording(BAR, 0, 1000);
  TEST_ASSERT_EQUAL_INT(4, tr->eventCount());

  playRange(1000, 1000 + BAR);
  TEST_ASSERT_EQUAL_size_t(4, sink.events.size());
  TEST_ASSERT_EQUAL_INT64(1010, sink.events[0].tick);
  TEST_ASSERT_EQUAL_UINT8(60, sink.events[0].note);
  TEST_ASSERT_TRUE(sink.events[0].on);
  TEST_ASSERT_EQUAL_UINT8(3, sink.events[0].ch);
  TEST_ASSERT_EQUAL_INT64(1020, sink.events[1].tick);
  TEST_ASSERT_EQUAL_INT64(1030, sink.events[2].tick);
  TEST_ASSERT_FALSE(sink.events[2].on);
  TEST_ASSERT_EQUAL_INT64(1040, sink.events[3].tick);
}

static void test_wraparound_repeats() {
  tr->beginRecording(1);
  tr->recordOn(0, 60, 100);
  tr->recordOff(50, 60);
  tr->finishRecording(BAR, 0, 0);
  playRange(0, 3 * BAR);
  auto ons = sink.ons();
  TEST_ASSERT_EQUAL_size_t(3, ons.size());
  TEST_ASSERT_EQUAL_INT64(0, ons[0].tick);
  TEST_ASSERT_EQUAL_INT64(BAR, ons[1].tick);
  TEST_ASSERT_EQUAL_INT64(2 * BAR, ons[2].tick);
}

static void test_late_events_wrap_into_loop_and_sort() {
  tr->beginRecording(1);
  tr->recordOn(100, 60, 100);
  tr->recordOff(150, 60);
  tr->recordOn(BAR + 5, 62, 100);  // played after the loop end -> position 5
  tr->recordOff(BAR + 20, 62);
  tr->finishRecording(BAR, 0, 0);
  TEST_ASSERT_EQUAL_INT32(5, tr->event(0).tick);
  TEST_ASSERT_EQUAL_UINT8(62, tr->event(0).note);
  TEST_ASSERT_EQUAL_INT32(20, tr->event(1).tick);
  TEST_ASSERT_EQUAL_INT32(100, tr->event(2).tick);
  TEST_ASSERT_EQUAL_INT32(150, tr->event(3).tick);
}

static void test_off_sorts_before_on_at_same_tick() {
  tr->beginRecording(1);
  tr->recordOn(0, 60, 100);
  tr->recordOff(BAR, 60);  // wraps to 0, same tick as the on
  tr->recordOn(10, 62, 100);
  tr->finishRecording(BAR, 0, 0);
  TEST_ASSERT_EQUAL_INT32(0, tr->event(0).tick);
  TEST_ASSERT_FALSE(tr->event(0).on);
  TEST_ASSERT_TRUE(tr->event(1).on);
}

static void test_open_notes_end_at_loop_end() {
  tr->beginRecording(1);
  tr->recordOn(10, 60, 100);  // never released
  TEST_ASSERT_EQUAL_INT(1, tr->openNotes());
  tr->finishRecording(BAR, 0, 0);
  TEST_ASSERT_EQUAL_INT(2, tr->eventCount());
  TEST_ASSERT_EQUAL_INT32(BAR - 1, tr->event(1).tick);
  TEST_ASSERT_FALSE(tr->event(1).on);
  TEST_ASSERT_EQUAL_INT(0, tr->openNotes());
}

static void test_independent_length_and_anchor() {
  // A 1.5-bar loop against an imagined 2-bar master keeps its own phase.
  tr->beginRecording(1);
  tr->recordOn(0, 60, 100);
  tr->recordOff(10, 60);
  tr->finishRecording(BAR + BAR / 2, 0, 200);
  playRange(0, 200 + 4 * BAR);
  auto ons = sink.ons();
  TEST_ASSERT_EQUAL_size_t(3, ons.size());  // 200, 776, 1352 (< 1736)
  TEST_ASSERT_EQUAL_INT64(200, ons[0].tick);
  TEST_ASSERT_EQUAL_INT64(200 + 576, ons[1].tick);
  TEST_ASSERT_EQUAL_INT64(200 + 1152, ons[2].tick);
  TEST_ASSERT_EQUAL_INT64(376, tr->positionAt(0));  // before the anchor: still mod length
}

static void test_silence_sends_note_offs() {
  tr->beginRecording(2);
  tr->recordOn(0, 60, 100);
  tr->recordOn(0, 64, 100);
  tr->recordOff(200, 60);
  tr->recordOff(200, 64);
  tr->finishRecording(BAR, 0, 0);
  playRange(0, 50);
  TEST_ASSERT_TRUE(tr->anySounding());
  sink.clear();
  tr->silence(sink);
  TEST_ASSERT_EQUAL_size_t(2, sink.offs(2).size());
  TEST_ASSERT_FALSE(tr->anySounding());
  // The recorded note-off later must not produce a stray off.
  sink.clear();
  playRange(50, BAR);
  TEST_ASSERT_EQUAL_size_t(0, sink.events.size());
}

static void test_full_buffer_drops_ons_but_keeps_offs() {
  tr->beginRecording(1);
  int accepted = 0;
  // Hold one long note, then spam short notes until full.
  TEST_ASSERT_TRUE(tr->recordOn(0, 100, 100));
  for (int i = 0; i < kMaxEventsPerTrack; ++i) {
    if (tr->recordOn(i + 1, 60, 100)) {
      ++accepted;
      tr->recordOff(i + 1, 60);
    }
  }
  TEST_ASSERT_TRUE(accepted < kMaxEventsPerTrack / 2);
  TEST_ASSERT_FALSE(tr->recordOn(9999, 61, 100));
  tr->recordOff(9999, 100);  // the long note's off still fits
  TEST_ASSERT_EQUAL_INT(kMaxEventsPerTrack, tr->eventCount());
  TEST_ASSERT_EQUAL_INT(0, tr->openNotes());
}

static void test_retrigger_closes_previous() {
  tr->beginRecording(1);
  tr->recordOn(0, 60, 100);
  tr->recordOn(50, 60, 100);  // same note again without release
  tr->recordOff(80, 60);
  tr->finishRecording(BAR, 0, 0);
  TEST_ASSERT_EQUAL_INT(4, tr->eventCount());
  TEST_ASSERT_EQUAL_INT(0, tr->openNotes());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_record_and_play_in_order);
  RUN_TEST(test_wraparound_repeats);
  RUN_TEST(test_late_events_wrap_into_loop_and_sort);
  RUN_TEST(test_off_sorts_before_on_at_same_tick);
  RUN_TEST(test_open_notes_end_at_loop_end);
  RUN_TEST(test_independent_length_and_anchor);
  RUN_TEST(test_silence_sends_note_offs);
  RUN_TEST(test_full_buffer_drops_ons_but_keeps_offs);
  RUN_TEST(test_retrigger_closes_previous);
  return UNITY_END();
}
