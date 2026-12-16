// The squad's voice (bot/brain/voice.hpp): the queue said line by line on the caller's clock.
//
// ge:summary The squad's voice: the queue said line by line, stale lines dropped
// ge:keywords voice squad-voice speech-pace speaker queue stale-line
// ge:skill bots
// ge:test tests/bot_voice_test.cpp
#include "bot/brain/voice.hpp"

#include <algorithm>
#include <utility>

namespace sebot::brain {

double voice_seconds(const std::string& text) {
  int words = 0;
  bool in_word = false;
  for (const char ch : text) {
    const bool space = ch == ' ' || ch == '\t';
    if (!space && !in_word) words++;
    in_word = !space;
  }
  return kVoiceStart_s + kVoiceWord_s * std::max(words, 1);
}

void voice_say(Voice& v, VoiceTalk talk, double now) {
  const auto same = [&](const VoiceTalk& o) { return o.seat == talk.seat && o.text == talk.text; };
  if ((v.until >= 0 && same(v.speaking)) || std::any_of(v.waiting.begin(), v.waiting.end(), same)) {
    v.stats.repeats++;
    return;
  }
  talk.queued = now;
  v.waiting.push_back(std::move(talk));
}

void voice_tick(Voice& v, double now, std::vector<VoiceTalk>& heard) {
  // The line being said ends; the next one begins where it ended (or when it was queued), so the
  // pace does not hang on how often the caller ticks.
  double free_at = now;
  for (;;) {
    if (v.until >= 0) {
      if (v.until > now) return;
      free_at = v.until;
      heard.push_back(std::move(v.speaking));
      v.stats.said++;
      v.until = -1;
    }
    while (!v.waiting.empty() && now - v.waiting.front().queued > kVoiceStale_s) {
      v.waiting.pop_front();
      v.stats.dropped++;
    }
    if (v.waiting.empty()) return;
    v.speaking = std::move(v.waiting.front());
    v.waiting.pop_front();
    const double start = std::max(free_at, v.speaking.queued);
    const double len = voice_seconds(v.speaking.text);
    v.until = start + len;
    v.stats.busy_s += len;
  }
}

}  // namespace sebot::brain
