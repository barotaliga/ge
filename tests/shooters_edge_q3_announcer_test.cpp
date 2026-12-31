// Quake III Arena's announcer (games/shooters_edge/games/q3/client/q3_announcer.hpp): what the
// watched player's own numbers say from one frame to the next, as cues at the listener's head.
//
// ge:summary Tests the announcer: hits, awards, the lead, time and frags left, team calls
// ge:keywords q3 announcer q3_announce test hit award lead frag-limit time-limit team-call
// ge:skill shooter audio
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q3/client/q3_announcer.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

std::vector<std::string> said(const cl::Q3AnnounceAsk& ask, cl::Q3Announced& kept) {
  std::vector<cl::Q3SoundCue> cues;
  cl::q3_announce(ask, kept, cues);
  std::vector<std::string> names;
  for (const cl::Q3SoundCue& cue : cues) {
    CHECK(cue.from == cl::Q3CueFrom::listener);
    names.push_back(cue.name);
  }
  return names;
}

std::vector<std::string> said(const cl::Q3AnnounceAsk& ask) {
  cl::Q3Announced kept;
  return said(ask, kept);
}

using Names = std::vector<std::string>;

TEST(a_hit_beeps_a_team_mates_hit_warns_and_a_change_of_team_says_nothing) {
  cl::Q3AnnounceAsk ask;
  CHECK(said(ask).empty());
  ask.now.counts[gc::kQ3PersHits] = 2;
  CHECK(said(ask) == Names{"feedback/hit.wav"});
  ask.ending = true;  // still heard as the match ends
  CHECK(said(ask) == Names{"feedback/hit.wav"});
  ask.ending = false;
  ask.before.counts[gc::kQ3PersHits] = 3;
  CHECK(said(ask) == Names{"feedback/hit_teammate.wav"});
  ask.now.counts[gc::kQ3PersTeam] = gc::kQ3TeamBlue;
  CHECK(said(ask).empty());
}

TEST(an_award_says_its_word_and_keeps_the_lead_quiet) {
  cl::Q3AnnounceAsk ask;
  ask.before.counts[gc::kQ3PersRank] = 1;
  ask.now.counts[gc::kQ3PersImpressive] = 1;
  CHECK(said(ask) == Names{"feedback/impressive.wav"});
  ask.now.counts[gc::kQ3PersExcellent] = 4;
  CHECK((said(ask) == Names{"feedback/impressive.wav", "feedback/excellent.wav"}));
  ask.ending = true;
  CHECK(said(ask).empty());
  ask = {};
  ask.now.counts[gc::kQ3PersPlayerEvents] = 0x1 | 0x4;  // two bits: the first speaks alone
  CHECK(said(ask) == Names{"feedback/denied.wav"});
  ask.before.counts[gc::kQ3PersPlayerEvents] = 0x1;
  CHECK(said(ask) == Names{"feedback/voc_holyshit.wav"});
}

TEST(the_lead_is_taken_tied_or_lost_in_a_game_of_no_teams_once_it_has_begun) {
  cl::Q3AnnounceAsk ask;
  ask.before.counts[gc::kQ3PersRank] = 2;
  ask.now.counts[gc::kQ3PersRank] = 0;
  CHECK(said(ask) == Names{"feedback/takenlead.wav"});
  ask.warm_up = true;
  CHECK(said(ask).empty());
  ask.warm_up = false, ask.teams = true;
  CHECK(said(ask).empty());
  ask.teams = false;
  ask.now.counts[gc::kQ3PersRank] = 0x4000;
  CHECK(said(ask) == Names{"feedback/tiedlead.wav"});
  ask.before.counts[gc::kQ3PersRank] = 0x4000, ask.now.counts[gc::kQ3PersRank] = 1;
  CHECK(said(ask) == Names{"feedback/lostlead.wav"});
  ask.before.counts[gc::kQ3PersRank] = 2;  // third to second: nothing of the lead
  CHECK(said(ask).empty());
  ask = {};
  ask.teams = true, ask.now.flag = true;
  CHECK(said(ask) == Names{"teamplay/voc_you_flag.wav"});
}

TEST(the_time_and_the_frags_left_are_each_said_once_a_level) {
  cl::Q3AnnounceAsk ask;
  cl::Q3Announced kept;
  ask.time_limit = 10;
  ask.played_ms = 4 * 60000;
  CHECK(said(ask, kept).empty());
  ask.played_ms = 5 * 60000 + 1;
  CHECK(said(ask, kept) == Names{"feedback/5_minute.wav"});
  CHECK(said(ask, kept).empty());
  ask.played_ms = 9 * 60000 + 1;
  CHECK(said(ask, kept) == Names{"feedback/1_minute.wav"});
  ask.played_ms = 10 * 60000 + 2001;
  CHECK(said(ask, kept) == Names{"feedback/sudden_death.wav"});
  CHECK(said(ask, kept).empty());
  kept = {};
  ask.time_limit = 5;  // too short a match for the five minutes' word
  ask.played_ms = 1;
  CHECK(said(ask, kept).empty());
  ask.played_ms = 4 * 60000 + 1;
  CHECK(said(ask, kept) == Names{"feedback/1_minute.wav"});

  ask = {};
  kept = {};
  ask.frag_limit = 20;
  ask.top_score = 17;
  CHECK(said(ask, kept) == Names{"feedback/3_frags.wav"});
  CHECK(said(ask, kept).empty());
  ask.top_score = 19;  // two were taken at once
  CHECK(said(ask, kept) == Names{"feedback/1_frag.wav"});
  ask.top_score = 18;  // a frag lost: the nearer word has been said
  CHECK(said(ask, kept).empty());
  kept = {};
  ask.flags = true;
  CHECK(said(ask, kept).empty());
  ask.flags = false, ask.frag_limit = 2, ask.top_score = 0;  // no room for "two left"
  CHECK(said(ask, kept).empty());
  ask.top_score = 1;
  CHECK(said(ask, kept) == Names{"feedback/1_frag.wav"});
}

TEST(a_count_down_says_prepare_its_last_three_seconds_and_fight) {
  cl::Q3CountDown kept;
  const auto heard = [&kept](int32_t starts, int32_t time) {
    std::vector<cl::Q3SoundCue> cues;
    cl::q3_count_down(starts, time, kept, cues);
    Names names;
    for (const cl::Q3SoundCue& cue : cues) names.push_back(cue.name);
    return names;
  };
  CHECK(heard(0, 1000).empty());
  CHECK(heard(-1, 2000).empty());  // waiting for players
  CHECK(heard(20000, 10000) == Names{"feedback/prepare.wav"});
  CHECK(heard(20000, 16999).empty());
  CHECK(heard(20000, 17001) == Names{"feedback/three.wav"});
  CHECK(heard(20000, 17500).empty());
  CHECK(heard(20000, 18100) == Names{"feedback/two.wav"});
  CHECK(heard(20000, 19100) == Names{"feedback/one.wav"});
  CHECK(heard(20000, 20100).empty());  // the server has not said so yet
  CHECK(heard(0, 20200) == Names{"feedback/fight.wav"});
  CHECK(heard(0, 20300).empty());
  // A count down joined in its last seconds says the word and the second together.
  CHECK((heard(30000, 28500) == Names{"feedback/prepare.wav", "feedback/two.wav"}));
}

TEST(awards_are_spoken_one_after_another_and_a_beep_waits_for_nothing) {
  cl::Q3AnnounceAsk ask;
  ask.now.counts[gc::kQ3PersHits] = 1;
  ask.now.counts[gc::kQ3PersImpressive] = 1;
  ask.now.counts[gc::kQ3PersExcellent] = 1;
  cl::Q3Announced kept;
  std::vector<cl::Q3SoundCue> fresh;
  cl::q3_announce(ask, kept, fresh);
  cl::Q3AnnouncerLine line;
  const auto at = [&line](int32_t time, std::vector<cl::Q3SoundCue> in = {}) {
    std::vector<cl::Q3SoundCue> out;
    cl::q3_speak(line, std::move(in), time, out);
    Names names;
    for (const cl::Q3SoundCue& cue : out) names.push_back(cue.name);
    return names;
  };
  CHECK((at(50000, fresh) == Names{"feedback/hit.wav", "feedback/impressive.wav"}));
  CHECK(at(52900).empty());
  CHECK(at(53000) == Names{"feedback/excellent.wav"});
  CHECK(at(57000).empty());
  // A word about the lead holds the line for less.
  ask = {};
  ask.before.counts[gc::kQ3PersRank] = 1;
  fresh.clear();
  cl::q3_announce(ask, kept, fresh);
  CHECK(at(60000, fresh) == Names{"feedback/takenlead.wav"});
  CHECK(line.free_at == 60000 + cl::kQ3WordHoldMs);
  // The clock ran back (a recording started over): the line is let go.
  line.waiting.push_back({"feedback/excellent.wav", cl::kQ3ChanAnnouncer, cl::Q3CueFrom::listener,
                          cl::kQ3AwardHoldMs});
  line.free_at = 90000;
  CHECK(at(1000).empty() && line.waiting.empty());
}

std::vector<std::string> called(const cl::Q3TeamCallAsk& ask) {
  std::vector<cl::Q3SoundCue> cues;
  cl::q3_team_call(ask, cues);
  std::vector<std::string> names;
  for (const cl::Q3SoundCue& cue : cues) {
    CHECK(cue.from == cl::Q3CueFrom::listener && cue.channel == cl::kQ3ChanAnnouncer);
    CHECK(cue.hold_ms == cl::kQ3WordHoldMs);
    names.push_back(cue.name);
  }
  return names;
}

TEST(a_capture_or_a_return_is_called_by_the_listeners_side) {
  cl::Q3TeamCallAsk ask;
  ask.flags = true;
  ask.call = gc::kQ3CallBlueCapture;
  ask.team = gc::kQ3TeamBlue;
  CHECK(called(ask) == Names{"teamplay/flagcapture_yourteam.wav"});
  ask.team = gc::kQ3TeamRed;
  CHECK(called(ask) == Names{"teamplay/flagcapture_opponent.wav"});
  ask.team = gc::kQ3TeamSpectator;  // off both teams: the other side's call
  CHECK(called(ask) == Names{"teamplay/flagcapture_opponent.wav"});
  // A return names whose flag came home after the side's call; only a game of flags says it.
  ask.call = gc::kQ3CallRedReturn;
  ask.team = gc::kQ3TeamRed;
  CHECK(
      (called(ask) == Names{"teamplay/flagreturn_yourteam.wav", "teamplay/voc_blue_returned.wav"}));
  ask.call = gc::kQ3CallBlueReturn;
  CHECK(
      (called(ask) == Names{"teamplay/flagreturn_opponent.wav", "teamplay/voc_red_returned.wav"}));
  ask.flags = false;
  CHECK(called(ask) == Names{"teamplay/flagreturn_opponent.wav"});
}

TEST(a_flag_taken_is_told_to_both_sides_but_not_to_its_carrier) {
  cl::Q3TeamCallAsk ask;
  ask.flags = true;
  ask.call = gc::kQ3CallRedTaken;  // red took blue's flag
  ask.team = gc::kQ3TeamBlue;
  CHECK(called(ask) == Names{"teamplay/voc_enemy_flag.wav"});
  ask.team = gc::kQ3TeamRed;
  CHECK(called(ask) == Names{"teamplay/voc_team_flag.wav"});
  ask.blue_flag = true;  // the one who took it hears their own word, not this
  CHECK(called(ask).empty());
  // A blue player holding red's flag still hears that blue's was taken.
  ask = {};
  ask.flags = true;
  ask.call = gc::kQ3CallRedTaken;
  ask.team = gc::kQ3TeamBlue;
  ask.red_flag = true;
  CHECK(called(ask) == Names{"teamplay/voc_enemy_flag.wav"});
  ask.call = gc::kQ3CallBlueTaken;
  CHECK(called(ask).empty());
  ask.team = gc::kQ3TeamSpectator;
  ask.red_flag = false;
  CHECK(called(ask).empty());
  ask.team = gc::kQ3TeamRed;
  ask.flags = false;  // no flag's words outside a game of flags
  CHECK(called(ask).empty());
}

TEST(the_score_the_lead_and_a_draw_are_called_to_everyone) {
  cl::Q3TeamCallAsk ask;
  const auto of = [&](int32_t call) {
    ask.call = call;
    return called(ask);
  };
  CHECK(of(gc::kQ3CallRedScored) == Names{"teamplay/voc_red_scores.wav"});
  CHECK(of(gc::kQ3CallBlueScored) == Names{"teamplay/voc_blue_scores.wav"});
  CHECK(of(gc::kQ3CallRedTookLead) == Names{"feedback/redleads.wav"});
  CHECK(of(gc::kQ3CallBlueTookLead) == Names{"feedback/blueleads.wav"});
  CHECK(of(gc::kQ3CallTeamsTied) == Names{"feedback/teamstied.wav"});
  CHECK(of(gc::kQ3CallRedObeliskAttacked).empty());  // said to neither side here
}

TEST(team_arena_tells_a_side_its_obelisk_is_attacked_and_everyone_a_far_kamikaze) {
  cl::Q3TeamCallAsk ask;
  ask.call = gc::kQ3CallRedObeliskAttacked;
  ask.team = gc::kQ3TeamRed;
  CHECK(called(ask) == Names{"teamplay/voc_base_attack.wav"});
  ask.team = gc::kQ3TeamBlue;
  CHECK(called(ask).empty());
  ask.call = gc::kQ3CallBlueObeliskAttacked;
  CHECK(called(ask) == Names{"teamplay/voc_base_attack.wav"});
  // The far blast holds the line for nobody.
  ask.call = gc::kQ3CallKamikaze;
  std::vector<cl::Q3SoundCue> cues;
  cl::q3_team_call(ask, cues);
  CHECK(cues.size() == 1 && cues[0].name == "items/kam_explode_far.wav" && cues[0].hold_ms == 0);
}

}  // namespace
