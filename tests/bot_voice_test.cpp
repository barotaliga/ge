// THE SQUAD'S VOICE (bot/brain/voice.hpp): lines are heard when said, one speaker at a time, at
// the pace of speech; the same words from the same bot are not queued twice; a line waiting too
// long is dropped; the point a line is about comes with it.
//
// ge:summary Tests: the squad's voice paces lines like speech, one speaker at a time,
// ge:summary drops stale ones
// ge:keywords test voice squad-voice speech-pace speaker stale-line exact-point
// ge:skill bots testing
#include <string>
#include <utility>
#include <vector>

#include "bot/brain/voice.hpp"
#include "check.hpp"

namespace br = sebot::brain;

namespace {

br::VoiceTalk talk(int seat, const char* text) {
  br::VoiceTalk t;
  t.seat = seat;
  t.from = "bot" + std::to_string(seat);
  t.text = text;
  return t;
}

// The voice ticked every 13 ms from `from` to `to`, s; the lines heard with the time each came.
std::vector<std::pair<double, br::VoiceTalk>> run(br::Voice& v, double from, double to) {
  std::vector<std::pair<double, br::VoiceTalk>> out;
  for (int i = 0; from + i * 0.013 <= to; i++) {
    const double t = from + i * 0.013;
    std::vector<br::VoiceTalk> heard;
    br::voice_tick(v, t, heard);
    for (br::VoiceTalk& h : heard) out.emplace_back(t, std::move(h));
  }
  return out;
}

}  // namespace

TEST(a_line_takes_as_long_as_saying_it) {
  CHECK(br::voice_seconds("ra safe") == br::kVoiceStart_s + 2 * br::kVoiceWord_s);
  CHECK(br::voice_seconds("") == br::kVoiceStart_s + br::kVoiceWord_s);
  br::Voice v;
  br::voice_say(v, talk(0, "quad in 5"), 0);
  const auto heard = run(v, 0, 3);
  CHECK(heard.size() == 1);
  // Heard within one tick of the end of its saying.
  CHECK(heard[0].first >= br::voice_seconds("quad in 5") - 1e-9);
  CHECK(heard[0].first < br::voice_seconds("quad in 5") + 0.014);
}

TEST(one_bot_speaks_at_a_time_in_the_order_asked) {
  br::Voice v;
  br::voice_say(v, talk(0, "ra safe"), 0);
  br::voice_say(v, talk(1, "lost mega"), 0);
  br::voice_say(v, talk(2, "help quad"), 0);
  const auto heard = run(v, 0, 3);
  CHECK(heard.size() == 3);
  if (heard.size() != 3) return;
  CHECK(heard[0].second.seat == 0 && heard[1].second.seat == 1 && heard[2].second.seat == 2);
  // Back to back: the second ends one line's length after the first.
  CHECK(heard[1].first - heard[0].first >= br::voice_seconds("lost mega") - 0.014);
  CHECK(v.stats.said == 3 && v.stats.dropped == 0);
}

TEST(the_same_words_are_not_queued_twice_and_old_news_is_dropped) {
  br::Voice v;
  br::voice_say(v, talk(0, "enemy quad at ra"), 0);
  br::voice_say(v, talk(0, "enemy quad at ra"), 0);
  CHECK(v.stats.repeats == 1);
  // Many lines at once: those not begun within kVoiceStale_s are never said.
  for (int k = 1; k <= 12; k++) br::voice_say(v, talk(k, "rl low at mega"), 0);
  const auto heard = run(v, 0, 10);
  CHECK(v.stats.dropped > 0);
  CHECK(static_cast<int64_t>(heard.size()) + v.stats.dropped == 13);
  for (const auto& h : heard)
    CHECK(h.first - br::voice_seconds(h.second.text) <= br::kVoiceStale_s + 0.014);
}

TEST(a_line_carries_its_point) {
  br::Voice v;
  br::VoiceTalk t = talk(3, "enemy at quad");
  t.at = {128, -64, 24};
  t.has_at = true;
  br::voice_say(v, t, 1);
  const auto heard = run(v, 1, 3);
  CHECK(heard.size() == 1);
  if (heard.empty()) return;
  CHECK(heard[0].second.has_at && heard[0].second.at.x == 128 && heard[0].second.at.y == -64);
  CHECK(heard[0].second.from == "bot3");
}
