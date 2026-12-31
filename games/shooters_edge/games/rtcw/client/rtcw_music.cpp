// Return to Castle Wolfenstein's music as the server directs it (rtcw_music.hpp).
//
// ge:summary Return to Castle Wolfenstein's music: the server's words, the queue and the fades
// ge:keywords rtcw rtcw_music music music-queue music-fade sound-fade intro loop
// ge:skill audio classic shooter
// ge:test tests/rtcw_music_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_music.hpp"

#include <utility>

#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_words.hpp"

namespace shooters_edge::client {

namespace {

using Words = ge::classic::rtcw_anim::Words;

std::string track_name(std::string_view word) {
  std::string name(word);
  const size_t folder = name.find_last_of('/');
  const size_t dot = name.find_last_of('.');
  const bool has_ending = dot != std::string::npos && (folder == std::string::npos || dot > folder);
  if (!name.empty() && !has_ending) name += ".wav";
  return name;
}

void start(RtcwMusic& m, std::string file, int32_t fade_ms, int32_t now_ms) {
  m.file = std::move(file);
  ++m.starts;
  m.fade = {};
  if (fade_ms <= 0) return;
  m.fade = {.from = 0, .to = 0};
  m.fade.go(1, fade_ms, now_ms);
}

// The one playing is over: the queued track, or what comes round, or nothing.
void follow(RtcwMusic& m, bool faded_away) {
  if (!m.queued.empty())
    m.round = std::exchange(m.queued, {});
  else if (faded_away)
    m.round.clear();
  start(m, m.round, 0, 0);
}

}  // namespace

float RtcwFade::at(int32_t now_ms) const {
  if (now_ms >= ends) return to;
  return from + (to - from) * float(now_ms - begins) / float(ends - begins);
}

void RtcwFade::go(float volume, int32_t for_ms, int32_t now_ms) {
  from = at(now_ms);
  to = volume;
  begins = now_ms;
  ends = now_ms + for_ms;
}

void rtcw_music_level(RtcwMusic& m, std::string_view line, int32_t now_ms) {
  Words words(line);
  const std::string intro = track_name(words.word());
  const std::string round = track_name(words.word());
  if (intro.empty()) return;
  m.round = round.empty() ? intro : round;
  start(m, intro, 0, now_ms);
}

void rtcw_music_queue(RtcwMusic& m, std::string_view line) {
  Words words(line);
  m.queued = track_name(words.word());
  if (m.queued.empty()) m.round.clear();
}

bool rtcw_music_order(RtcwMusic& m, std::string_view text, int32_t now_ms) {
  Words words(text);
  const std::string order(words.word());
  const auto number = [&words] { return ge::gen3::read_int(words.word()); };
  if (order == "mu_start" || order == "mu_play") {
    const std::string file = track_name(words.word());
    if (order == "mu_start") m.round = file;
    start(m, file, number(), now_ms);
  } else if (order == "mu_stop") {
    rtcw_music_queue(m, "");
    m.fade.go(0, number(), now_ms);
  } else if (order == "mu_fade" || order == "snd_fade") {
    const float volume = ge::gen3::read_float(words.word());
    (order == "mu_fade" ? m.fade : m.all).go(volume, number(), now_ms);
  } else {
    return false;
  }
  return true;
}

RtcwMusicNow rtcw_music_frame(RtcwMusic& m, int32_t now_ms, bool ended) {
  const bool faded_away = now_ms >= m.fade.ends && m.fade.to <= 0;
  if (m.file.empty() ? !m.queued.empty() : ended || faded_away) follow(m, faded_away);
  const float all = m.all.at(now_ms);
  return {.file = m.file,
          .again = m.queued.empty() && m.file == m.round,
          .starts = m.starts,
          .volume = m.fade.at(now_ms) * all,
          .all = all};
}

bool rtcw_music_tell(RtcwMusicTold& told, RtcwMusicWord::Kind kind, std::string_view text,
                     int32_t at_ms) {
  RtcwMusic tried;
  if (kind == RtcwMusicWord::Kind::words && !rtcw_music_order(tried, text, at_ms)) return false;
  auto more = told ? std::make_shared<std::vector<RtcwMusicWord>>(*told)
                   : std::make_shared<std::vector<RtcwMusicWord>>();
  more->push_back({.text = std::string(text), .at_ms = at_ms, .kind = kind});
  told = std::move(more);
  return true;
}

RtcwMusicNow rtcw_music_follow(RtcwMusicPlayer& p, const RtcwMusicTold& told, int32_t level,
                               int32_t now_ms, bool ended) {
  const size_t many = told ? told->size() : 0;
  if (level != p.level || now_ms < p.last_ms || many < p.taken) {
    const uint32_t starts = p.music.starts;
    p = {};
    p.music.starts = starts;  // the same file is another start
    p.level = level;
    ended = false;
  }
  p.last_ms = now_ms;
  // What ended was what played before the new words.
  if (ended) rtcw_music_frame(p.music, now_ms, true);
  for (; p.taken < many; ++p.taken) {
    const RtcwMusicWord& said = (*told)[p.taken];
    rtcw_music_frame(p.music, said.at_ms, false);  // a fade that was over by then
    switch (said.kind) {
      case RtcwMusicWord::Kind::level:
        rtcw_music_level(p.music, said.text, said.at_ms);
        break;
      case RtcwMusicWord::Kind::queue:
        rtcw_music_queue(p.music, said.text);
        break;
      case RtcwMusicWord::Kind::words:
        rtcw_music_order(p.music, said.text, said.at_ms);
        break;
    }
  }
  return rtcw_music_frame(p.music, now_ms, false);
}

}  // namespace shooters_edge::client
