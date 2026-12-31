// The announcer on Quake III Arena's own client: its player's lasting numbers made the ask of the
// game's announcer rules (games/q3/defs/q3_voice.hpp), and the hit beeps only this client hears.
//
// ge:summary Quake III Arena's announcer on its own client: the state's counts made the voice's ask
// ge:keywords q3 announcer q3_announce feedback award lead frag-limit time-limit
// ge:skill shooter audio
// ge:test tests/shooters_edge_q3_announcer_test.cpp
#include "shooters_edge/games/q3/client/q3_announcer.hpp"

#include <string>
#include <utility>

#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace shooters_edge::client {
namespace {

namespace gc = ge::classic;

// The award counts in the state's rows, by gc::Q3Award.
constexpr int kAwardRows[gc::kQ3Awards] = {gc::kQ3PersCaptures,  gc::kQ3PersImpressive,
                                           gc::kQ3PersExcellent, gc::kQ3PersGauntletFrag,
                                           gc::kQ3PersDefend,    gc::kQ3PersAssist};

void say(std::vector<Q3SoundCue>& out, const std::vector<gc::Q3Word>& words) {
  for (const gc::Q3Word& w : words)
    out.push_back({std::string(w.file), kQ3ChanAnnouncer, Q3CueFrom::listener, w.hold_ms});
}

}  // namespace

void q3_announce(const Q3AnnounceAsk& ask, Q3Announced& said, std::vector<Q3SoundCue>& out) {
  const auto was = [&](int row) { return ask.before.counts[size_t(row)]; };
  const auto is = [&](int row) { return ask.now.counts[size_t(row)]; };
  if (was(gc::kQ3PersTeam) != is(gc::kQ3PersTeam)) return;

  if (const int32_t hits = is(gc::kQ3PersHits) - was(gc::kQ3PersHits); hits != 0)
    out.push_back({hits > 0 ? "feedback/hit.wav" : "feedback/hit_teammate.wav", kQ3ChanLocal,
                   Q3CueFrom::listener});

  gc::Q3VoiceAsk v;
  for (int i = 0; i < gc::kQ3Awards; i++) {
    v.awards_before[size_t(i)] = was(kAwardRows[i]);
    v.awards_now[size_t(i)] = is(kAwardRows[i]);
  }
  v.flipped = was(gc::kQ3PersPlayerEvents) ^ is(gc::kQ3PersPlayerEvents);
  v.place_before = was(gc::kQ3PersRank);
  v.place_now = is(gc::kQ3PersRank);
  v.flag_taken = ask.now.flag && !ask.before.flag;
  v.teams = ask.teams;
  v.warm_up = ask.warm_up;
  v.ending = ask.ending;
  v.flags = ask.flags;
  v.played_ms = ask.played_ms;
  v.time_limit = ask.time_limit;
  v.frag_limit = ask.frag_limit;
  v.top_score = ask.top_score;
  std::vector<gc::Q3Word> words;
  gc::q3_voice(v, said, words);
  say(out, words);
}

void q3_speak(Q3AnnouncerLine& line, std::vector<Q3SoundCue> fresh, int32_t time_ms,
              std::vector<Q3SoundCue>& out) {
  gc::q3_line_speak(line, std::move(fresh), time_ms, out);
}

void q3_team_call(const Q3TeamCallAsk& ask, std::vector<Q3SoundCue>& out) {
  std::vector<gc::Q3Word> words;
  gc::q3_team_call_words(ask, words);
  say(out, words);
}

void q3_count_down(int32_t starts, int32_t time_ms, Q3CountDown& kept,
                   std::vector<Q3SoundCue>& out) {
  std::vector<gc::Q3Word> words;
  gc::q3_count_down_words(starts, time_ms, kept, words);
  say(out, words);
}

}  // namespace shooters_edge::client
