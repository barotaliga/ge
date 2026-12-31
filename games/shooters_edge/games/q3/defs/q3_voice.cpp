// The announcer's tables and its one pass over them (q3_voice.hpp).
//
// ge:summary Quake III Arena's announcer: the tables of awards, bits and limits, and the pass
// ge:keywords q3 announcer voice q3_voice award lead frag-limit time-limit count-down
// ge:skill shooter audio
// ge:test tests/shooters_edge_q3_announcer_test.cpp
#include "shooters_edge/games/q3/defs/q3_voice.hpp"

#include <iterator>

#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace ge::classic {
namespace {

struct Said {
  std::string_view word, name;
};

// By Q3Award.
constexpr Said kAwardWords[kQ3Awards] = {
    {"teamplay/flagcapture_yourteam.wav", "capture"},
    {"feedback/impressive.wav", "impressive"},
    {"feedback/excellent.wav", "excellent"},
    {"feedback/humiliation.wav", "gauntlet"},
    {"feedback/defense.wav", "defend"},
    {"feedback/assist.wav", "assist"},
};

// A bit that flipped says its word: the first of these that did, alone.
constexpr std::pair<std::string_view, int32_t> kFlips[] = {
    {"feedback/denied.wav", 0x1},
    {"feedback/humiliation.wav", 0x2},
    {"feedback/voc_holyshit.wav", 0x4},
};

// The frags left, furthest first.
constexpr std::pair<std::string_view, int32_t> kFragsLeft[] = {
    {"feedback/3_frags.wav", 3},
    {"feedback/2_frags.wav", 2},
    {"feedback/1_frag.wav", 1},
};

constexpr std::string_view kTimeWords[] = {"feedback/5_minute.wav", "feedback/1_minute.wav",
                                           "feedback/sudden_death.wav"};

// The lead, by the place before and now.
std::string_view lead_word(int32_t before, int32_t now) {
  if (now == 0) return "feedback/takenlead.wav";
  if (now == kQ3PlaceTied) return "feedback/tiedlead.wav";
  if ((before & ~kQ3PlaceTied) == 0) return "feedback/lostlead.wav";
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

std::string_view q3_award_word(Q3Award a) { return kAwardWords[size_t(a)].word; }
std::string_view q3_award_name(Q3Award a) { return kAwardWords[size_t(a)].name; }

void q3_voice(const Q3VoiceAsk& ask, Q3VoiceSaid& said, std::vector<Q3Word>& out) {
  if (ask.ending) return;
  bool spoke = false;
  for (size_t i = 0; i < std::size(kAwardWords); i++)
    if (ask.awards_before[i] != ask.awards_now[i]) {
      spoke = true;
      if (ask.awards_said) out.push_back({kAwardWords[i].word, kQ3AwardHoldMs});
    }
  if (ask.flipped != 0) {
    spoke = true;
    for (const auto& [file, bit] : kFlips)
      if (ask.flipped & bit) {
        out.push_back({file});
        break;
      }
  }
  if (ask.teams && ask.flag_taken) out.push_back({"teamplay/voc_you_flag.wav"});

  if (!spoke && !ask.warm_up && !ask.teams && ask.place_now != ask.place_before)
    if (const std::string_view word = lead_word(ask.place_before, ask.place_now); !word.empty())
      out.push_back({word, kQ3WordHoldMs});

  // The time: the latest warning now due, the ones before it passed over.
  if (ask.time_limit > 0) {
    const int stage = time_stage(ask.played_ms, ask.time_limit);
    if (stage > said.time) out.push_back({kTimeWords[stage - 1]}), said.time = uint8_t(stage);
  }
  // The frags: the word for exactly how many are left, when none as near has been said.
  if (ask.frag_limit > 0 && !ask.flags) {
    int stage = 0;
    for (const auto& [file, left] : kFragsLeft) {
      stage++;
      const bool room = left == 1 || ask.frag_limit > left;
      if (room && stage > said.frags && ask.top_score == ask.frag_limit - left) {
        out.push_back({file, kQ3WordHoldMs});
        said.frags = uint8_t(stage);
        break;
      }
    }
  }
}

void q3_count_down_words(int32_t starts, int32_t time_ms, Q3CountDown& kept,
                         std::vector<Q3Word>& out) {
  constexpr std::string_view kSeconds[] = {"feedback/one.wav", "feedback/two.wav",
                                           "feedback/three.wav"};
  const int32_t before = std::exchange(kept.starts, starts);
  if (starts != before) kept.second = -1;
  if (starts <= 0) {
    if (starts == 0 && before > 0) out.push_back({"feedback/fight.wav"});
    return;
  }
  if (before <= 0) out.push_back({"feedback/prepare.wav"});
  const int32_t second = std::max(0, (starts - time_ms) / 1000);
  if (std::exchange(kept.second, second) != second && second < 3) out.push_back({kSeconds[second]});
}

void q3_team_call_words(const Q3TeamCallAsk& ask, std::vector<Q3Word>& out) {
  const auto say = [&](std::string_view file) { out.push_back({file, kQ3WordHoldMs}); };
  const bool red = ask.team == kQ3TeamRed, blue = ask.team == kQ3TeamBlue;
  // A flag taken: said to the side that lost it and the side that took it, not to whoever holds it.
  const auto taken = [&](bool held, bool takers_side, bool losers_side) {
    if (held || !ask.flags) return;
    if (losers_side)
      say("teamplay/voc_enemy_flag.wav");
    else if (takers_side)
      say("teamplay/voc_team_flag.wav");
  };
  switch (ask.call) {
    case kQ3CallRedCapture:
    case kQ3CallBlueCapture:
      say((ask.call == kQ3CallRedCapture ? red : blue) ? "teamplay/flagcapture_yourteam.wav"
                                                       : "teamplay/flagcapture_opponent.wav");
      break;
    case kQ3CallRedReturn:
    case kQ3CallBlueReturn: {
      const bool of_red = ask.call == kQ3CallRedReturn;
      say((of_red ? red : blue) ? "teamplay/flagreturn_yourteam.wav"
                                : "teamplay/flagreturn_opponent.wav");
      if (ask.flags)
        say(of_red ? "teamplay/voc_blue_returned.wav" : "teamplay/voc_red_returned.wav");
      break;
    }
    case kQ3CallRedTaken:
      taken(ask.blue_flag || ask.neutral_flag, red, blue);
      break;
    case kQ3CallBlueTaken:
      taken(ask.red_flag || ask.neutral_flag, blue, red);
      break;
    case kQ3CallRedScored:
      say("teamplay/voc_red_scores.wav");
      break;
    case kQ3CallBlueScored:
      say("teamplay/voc_blue_scores.wav");
      break;
    case kQ3CallRedTookLead:
      say("feedback/redleads.wav");
      break;
    case kQ3CallBlueTookLead:
      say("feedback/blueleads.wav");
      break;
    case kQ3CallTeamsTied:
      say("feedback/teamstied.wav");
      break;
    case kQ3CallRedObeliskAttacked:  // Team Arena's Overload: said to the side whose it is
    case kQ3CallBlueObeliskAttacked:
      if (ask.call == kQ3CallRedObeliskAttacked ? red : blue) say("teamplay/voc_base_attack.wav");
      break;
    case kQ3CallKamikaze:  // a kamikaze gone off anywhere: heard at once, holding nobody up
      out.push_back({"items/kam_explode_far.wav", 0});
      break;
    default:
      break;
  }
}

}  // namespace ge::classic
