// The announcer's tables and its one pass over them (q3_announcer.hpp).
//
// ge:summary Quake III Arena's announcer: the tables of counts, bits and limits, and the pass
// ge:keywords q3 announcer q3_announce feedback award lead frag-limit time-limit
// ge:skill shooter audio
// ge:test tests/shooters_edge_q3_announcer_test.cpp
#include "shooters_edge/q3/client/q3_announcer.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

#include "shooters_edge/q3/defs/q3_defs.hpp"

namespace shooters_edge::client {
namespace {

namespace gc = ge::classic;

struct Word {
  std::string_view file;
  int32_t key;  // a count's row, a bit, or how far from the limit
};

// A count that changed says its word.
constexpr Word kAwards[] = {
    {"teamplay/flagcapture_yourteam.wav", gc::kQ3PersCaptures},
    {"feedback/impressive.wav", gc::kQ3PersImpressive},
    {"feedback/excellent.wav", gc::kQ3PersExcellent},
    {"feedback/humiliation.wav", gc::kQ3PersGauntletFrag},
    {"feedback/defense.wav", gc::kQ3PersDefend},
    {"feedback/assist.wav", gc::kQ3PersAssist},
};

// A bit that flipped says its word: the first of these that did, alone.
constexpr Word kFlips[] = {
    {"feedback/denied.wav", 0x1},
    {"feedback/humiliation.wav", 0x2},
    {"feedback/voc_holyshit.wav", 0x4},
};

// The frags left, furthest first: `key` short of the limit.
constexpr Word kFragsLeft[] = {
    {"feedback/3_frags.wav", 3},
    {"feedback/2_frags.wav", 2},
    {"feedback/1_frag.wav", 1},
};

constexpr int32_t kTied = 0x4000;  // the rank's mark for a place shared

void say(std::vector<Q3SoundCue>& out, std::string_view file, int channel = kQ3ChanAnnouncer,
         int32_t hold_ms = 0) {
  out.push_back({std::string(file), channel, Q3CueFrom::listener, hold_ms});
}

void queue(std::vector<Q3SoundCue>& out, std::string_view file, int32_t hold_ms) {
  say(out, file, kQ3ChanAnnouncer, hold_ms);
}

// The lead, by the place before and now (0 is first; `kTied` marks it shared).
std::string_view lead_word(int32_t before, int32_t now) {
  if (now == 0) return "feedback/takenlead.wav";
  if (now == kTied) return "feedback/tiedlead.wav";
  if ((before & ~kTied) == 0) return "feedback/lostlead.wav";
  return {};
}

// The time's warnings in the order they come: how many are behind `played_ms`.
int time_stage(int32_t played_ms, int32_t limit) {
  const int64_t ms = played_ms, minute = 60000;
  if (ms > (int64_t(limit) * 60 + 2) * 1000) return 3;
  if (ms > (int64_t(limit) - 1) * minute) return 2;
  if (limit > 5 && ms > (int64_t(limit) - 5) * minute) return 1;
  return 0;
}

}  // namespace

void q3_announce(const Q3AnnounceAsk& ask, Q3Announced& said, std::vector<Q3SoundCue>& out) {
  const auto was = [&](int row) { return ask.before.counts[size_t(row)]; };
  const auto is = [&](int row) { return ask.now.counts[size_t(row)]; };
  if (was(gc::kQ3PersTeam) != is(gc::kQ3PersTeam)) return;

  if (const int32_t hits = is(gc::kQ3PersHits) - was(gc::kQ3PersHits); hits != 0)
    say(out, hits > 0 ? "feedback/hit.wav" : "feedback/hit_teammate.wav", kQ3ChanLocal);
  if (ask.ending) return;

  bool spoke = false;
  for (const Word& award : kAwards)
    if (was(award.key) != is(award.key)) queue(out, award.file, kQ3AwardHoldMs), spoke = true;
  if (const int32_t flipped = was(gc::kQ3PersPlayerEvents) ^ is(gc::kQ3PersPlayerEvents)) {
    spoke = true;
    for (const Word& flip : kFlips)
      if (flipped & flip.key) {
        say(out, flip.file);
        break;
      }
  }
  if (ask.teams && ask.now.flag && !ask.before.flag) say(out, "teamplay/voc_you_flag.wav");

  const int32_t place = is(gc::kQ3PersRank);
  if (!spoke && !ask.warm_up && !ask.teams && place != was(gc::kQ3PersRank))
    if (const std::string_view word = lead_word(was(gc::kQ3PersRank), place); !word.empty())
      queue(out, word, kQ3WordHoldMs);

  // The time: the latest warning now due, the ones before it passed over.
  if (ask.time_limit > 0) {
    constexpr std::string_view kTimeWords[] = {"feedback/5_minute.wav", "feedback/1_minute.wav",
                                               "feedback/sudden_death.wav"};
    const int stage = time_stage(ask.played_ms, ask.time_limit);
    if (stage > said.time) say(out, kTimeWords[stage - 1]), said.time = uint8_t(stage);
  }
  // The frags: the word for exactly how many are left, when none as near has been said.
  if (ask.frag_limit > 0 && !ask.flags) {
    int stage = 0;
    for (const Word& left : kFragsLeft) {
      stage++;
      const bool room = left.key == 1 || ask.frag_limit > left.key;
      if (room && stage > said.frags && ask.top_score == ask.frag_limit - left.key) {
        queue(out, left.file, kQ3WordHoldMs);
        said.frags = uint8_t(stage);
        break;
      }
    }
  }
}

void q3_speak(Q3AnnouncerLine& line, std::vector<Q3SoundCue> fresh, int32_t time_ms,
              std::vector<Q3SoundCue>& out) {
  constexpr int32_t kRanBackMs = 10000;
  if (time_ms + kRanBackMs < line.free_at) line = {};
  for (Q3SoundCue& cue : fresh) {
    if (cue.hold_ms <= 0)
      out.push_back(std::move(cue));
    else if (line.waiting.size() < size_t(kQ3LineLength))
      line.waiting.push_back(std::move(cue));
  }
  if (line.waiting.empty() || time_ms < line.free_at) return;
  line.free_at = time_ms + line.waiting.front().hold_ms;
  out.push_back(std::move(line.waiting.front()));
  line.waiting.erase(line.waiting.begin());
}

void q3_count_down(int32_t starts, int32_t time_ms, Q3CountDown& kept,
                   std::vector<Q3SoundCue>& out) {
  constexpr std::string_view kSeconds[] = {"feedback/one.wav", "feedback/two.wav",
                                           "feedback/three.wav"};
  const int32_t before = std::exchange(kept.starts, starts);
  if (starts != before) kept.second = -1;
  if (starts <= 0) {
    if (starts == 0 && before > 0) say(out, "feedback/fight.wav");
    return;
  }
  if (before <= 0) say(out, "feedback/prepare.wav");
  const int32_t second = std::max(0, (starts - time_ms) / 1000);
  if (std::exchange(kept.second, second) != second && second < 3) say(out, kSeconds[second]);
}

}  // namespace shooters_edge::client
