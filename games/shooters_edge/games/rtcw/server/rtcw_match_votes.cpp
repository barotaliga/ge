// Return to Castle Wolfenstein's votes and complaints (rtcw_match_votes.hpp).
//
// ge:summary Return to Castle Wolfenstein's callvote and vote answered, counted and carried out
// ge:keywords rtcw match vote callvote vote-passed vote-failed kick complaint warning
// ge:skill shooter
// ge:test tests/rtcw_match_votes_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_votes.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>

#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_stage.hpp"

namespace shooters_edge::server {

namespace {

namespace g3 = ge::gen3;

constexpr int32_t kTextCalled = 8, kTextAbout = 9, kTextYes = 10, kTextNo = 11;
constexpr int32_t kVoteMs = 30000, kCarriedMs = 3000, kMostCalls = 3;
constexpr int32_t kAnswerMs = 20500;
constexpr int32_t kFlagVoted = 0x20000;  // on the player's own state: it is not asked again

enum class Vote : uint8_t { kPlain, kMatch, kNextMap, kMap, kType, kKickName, kKickSlot };

struct VoteWord {
  std::string_view word;
  int32_t allowed;  // its bit among those the server lets be voted on
  Vote kind;
};
constexpr VoteWord kVotes[] = {
    {"map_restart", 1, Vote::kPlain}, {"nextmap", 8, Vote::kNextMap},
    {"map", 128, Vote::kMap},         {"g_gametype", 32, Vote::kType},
    {"kick", 64, Vote::kKickName},    {"clientkick", 64, Vote::kKickSlot},
    {"start_match", 4, Vote::kMatch}, {"reset_match", 2, Vote::kMatch},
    {"swap_teams", 16, Vote::kMatch}};

void print(RtcwGameRules& r, int32_t slot, std::string_view words) {
  r.out.push_back({slot, "print \"" + std::string(words) + "\n\""});
}

bool in(const RtcwSeat& s) { return s.state == RtcwSeatState::kPlaying; }
bool watches(const RtcwSeat& s) { return s.team == kRtcwTeamSpectator; }

int32_t voters(const RtcwGameRules& r) {
  return int32_t(
      std::ranges::count_if(r.seats, [](const RtcwSeat& s) { return in(s) && !watches(s); }));
}

void carry_out(RtcwGameRules& r) {
  RtcwVote& v = r.match.vote;
  v.runs_ms = 0;
  const std::string line = v.line;
  if (!rtcw_match_ordered(r, {std::string_view(line)})) r.console.push_back(line);
}

// What the server runs and what the players read; `why` instead when it cannot be voted on.
struct Asked {
  std::string line, shown, why;
};

std::string in_quotes(std::string_view word, std::string_view about) {
  std::string line(word);
  if (!about.empty()) line.append(" \"").append(about).append("\"");
  return line;
}

Asked asked_for(const RtcwGameRules& r, const VoteWord& vote, std::string_view about) {
  Asked a;
  switch (vote.kind) {
    case Vote::kPlain:
      a.line = vote.word;
      a.shown = in_quotes(vote.word, about);
      break;
    case Vote::kMatch:  // what they do has no more to say, and is shown with that
      a.line = vote.word;
      a.shown = a.line + " \"" + std::string(about) + "\"";
      break;
    case Vote::kNextMap:
      // With none set the level starts again, so there is always something to vote for.
      a.line = a.shown = "vstr nextmap";
      break;
    case Vote::kMap:
      a.line = a.shown = "map " + std::string(about);
      // The maps to come stay as they were; with none set, that is the same level again.
      if (!r.set.next_map.empty()) a.line += "; set nextmap \"" + r.set.next_map + "\"";
      a.shown = r.set.next_map.empty() ? a.line + "; set nextmap \"map_restart 0\"" : a.line;
      break;
    case Vote::kType: {
      static constexpr std::string_view kNames[] = {"Wolf Multiplayer", "Wolf Stopwatch",
                                                    "Wolf Checkpoint", "Wolf Capture & Hold"};
      const int type = std::atoi(std::string(about).c_str()) - gc::kRtcwGameObjective;
      if (type < 0 || type >= int(std::size(kNames))) {
        a.why = "Invalid gametype.";
        break;
      }
      a.line = "g_gametype " + std::to_string(type + gc::kRtcwGameObjective);
      a.shown = "g_gametype " + std::string(kNames[type]);
      break;
    }
    case Vote::kKickName: {
      a.why = "Client not on server.";
      for (size_t n = 0; n < r.seats.size(); ++n) {
        if (!in(r.seats[n]) || !g3::same_word(g3::clean_text(r.seats[n].name), about)) continue;
        a = {"clientkick \"" + std::to_string(n) + "\"", "kick " + r.seats[n].name, {}};
      }
      break;
    }
    case Vote::kKickSlot:
      a.line = a.shown = in_quotes(vote.word, about);
      break;
  }
  return a;
}

void call(RtcwGameRules& r, int slot, std::string_view word, std::string_view about) {
  RtcwVote& v = r.match.vote;
  RtcwMatchPlayer& f = r.match.players[size_t(slot)];
  if (r.set.votes_allowed == 0) return print(r, slot, "Voting not enabled on this server.");
  if (v.called_ms != 0) return print(r, slot, "A vote is already in progress.");
  if (f.votes_called >= kMostCalls)
    return print(r, slot, "You have called the maximum number of votes.");
  if (watches(r.seats[size_t(slot)]))
    return print(r, slot, "Not allowed to call a vote as spectator.");
  const VoteWord* vote =
      std::ranges::find_if(kVotes, [&](const VoteWord& w) { return g3::same_word(w.word, word); });
  const bool two_lines = word.find(';') != word.npos || about.find(';') != about.npos;
  if (two_lines || vote == std::end(kVotes)) {
    print(r, slot, "Invalid vote string.");
    if (!two_lines)
      print(r, slot,
            "Vote commands are: map_restart, nextmap, start_match, swap_teams, reset_match, map "
            "<mapname>, g_gametype <n>, kick <player>, clientkick <clientnum>");
    return;
  }
  if ((r.set.votes_allowed & vote->allowed) == 0)
    return print(r, slot, "Voting for " + std::string(word) + " disabled on this server");
  if (v.runs_ms != 0) carry_out(r);
  Asked asked = asked_for(r, *vote, about);
  if (!asked.why.empty()) return print(r, slot, asked.why);

  print(r, -1, "[lof]" + r.seats[size_t(slot)].name + " [lon]called a vote.");
  ++f.votes_called;
  for (RtcwMatchPlayer& p : r.match.players) p.voted = false;
  f.voted = true;
  v = {.called_ms = r.game.level_time, .runs_ms = 0, .yes = 1, .no = 0, .line = asked.line};
  rtcw_set_text(r, kTextCalled, std::to_string(v.called_ms));
  rtcw_set_text(r, kTextAbout, asked.shown);
  rtcw_set_text(r, kTextYes, "1");
  rtcw_set_text(r, kTextNo, "0");
}

void answer_complaint(RtcwGameRules& r, int slot, bool yes) {
  RtcwMatchPlayer& f = r.match.players[size_t(slot)];
  const int32_t of = f.complains_of;
  f.complains_of = -1;
  if (of < 0 || !in(r.seats[size_t(of)])) return;
  if (!yes) return r.out.push_back({slot, "complaint -2"});
  r.out.push_back({slot, "complaint -1"});
  const int32_t left = r.set.most_complaints - ++r.match.players[size_t(of)].complaints;
  if (left <= 0) return r.drops.push_back({of, "kicked after too many complaints."});
  print(r, of,
        "^1Warning^7: Complaint filed against you. [lof](" + std::to_string(left) +
            " [lon]until kicked[lof])");
}

void cast(RtcwGameRules& r, int slot, bool yes) {
  RtcwVote& v = r.match.vote;
  RtcwMatchPlayer& f = r.match.players[size_t(slot)];
  if (v.called_ms == 0) return print(r, slot, "No vote in progress.");
  if (f.voted) return print(r, slot, "Vote already cast.");
  if (watches(r.seats[size_t(slot)])) return print(r, slot, "Not allowed to vote as spectator.");
  print(r, slot, "Vote cast.");
  f.voted = true;
  int32_t& count = yes ? v.yes : v.no;
  rtcw_set_text(r, yes ? kTextYes : kTextNo, std::to_string(++count));
}

}  // namespace

bool rtcw_match_vote_typed(RtcwGameRules& r, int slot, const std::vector<std::string_view>& words) {
  if (words.empty()) return false;
  const auto word = [&](size_t n) { return n < words.size() ? words[n] : std::string_view(); };
  if (g3::same_word(words[0], "callvote")) {
    call(r, slot, word(1), word(2));
    return true;
  }
  if (!g3::same_word(words[0], "vote")) return false;
  const bool yes = word(1).starts_with('y');
  const RtcwMatchPlayer& f = r.match.players[size_t(slot)];
  if (f.complains_of >= 0 && f.complains_until > r.game.level_time)
    answer_complaint(r, slot, yes);
  else
    cast(r, slot, yes);
  return true;
}

void rtcw_match_votes_frame(RtcwGameRules& r) {
  RtcwVote& v = r.match.vote;
  const int32_t now = r.game.level_time;
  if (v.runs_ms != 0 && v.runs_ms < now) carry_out(r);
  if (v.called_ms != 0) {
    const int32_t half = voters(r) / 2;
    const bool in_time = now - v.called_ms < kVoteMs;
    if (in_time && v.yes > half) {
      print(r, -1, "Vote passed.");
      v.runs_ms = now + kCarriedMs;
      v.called_ms = 0;
    } else if (!in_time || v.no >= half) {
      print(r, -1, "Vote failed.");
      v.called_ms = 0;
    }
    if (v.called_ms == 0) rtcw_set_text(r, kTextCalled, "");
  }
  for (size_t slot = 0; slot < r.seats.size(); ++slot) {
    if (!in(r.seats[slot])) continue;
    int32_t& flags = r.game.clients[slot].entity_flags;
    flags = r.match.players[slot].voted ? flags | kFlagVoted : flags & ~kFlagVoted;
  }
}

void rtcw_match_may_complain(RtcwGameRules& r, int32_t victim, int32_t killer) {
  RtcwMatchPlayer& f = r.match.players[size_t(victim)];
  f.complains_of = killer;
  f.complains_until = r.game.level_time + kAnswerMs;
  r.out.push_back({victim, "complaint " + std::to_string(killer)});
}

void rtcw_match_complaints_dropped(RtcwGameRules& r, int slot) {
  for (size_t n = 0; n < r.seats.size(); ++n) {
    if (r.match.players[n].complains_of != slot) continue;
    r.match.players[n].complains_of = -1;
    r.out.push_back({int32_t(n), "complaint -2"});
  }
}

}  // namespace shooters_edge::server
