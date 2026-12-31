// Return to Castle Wolfenstein's multiplayer sides on the server (rtcw_match.hpp).
//
// ge:summary Return to Castle Wolfenstein's sides, limbo, waves, watchers and healing
// ge:keywords rtcw match team-select class-select limbo reinforcement respawn-wave follow
// ge:keywords spectator medic-regeneration rtcw_match_frame
// ge:skill shooter
// ge:test tests/rtcw_match_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match.hpp"

#include <algorithm>
#include <cstdlib>
#include <utility>

#include "gen3/angles.hpp"
#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "server/play_caps.hpp"
#include "shooters_edge/classic/match_log.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_told.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_flags.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_gate.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_log.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_mounted.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_past.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_spots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_stage.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_strikes.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_talk.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_votes.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_where.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

constexpr int32_t kFlagTeleported = 0x4;  // turns over whenever a body jumps to another place
constexpr int32_t kMoveFollow = 4096, kMoveRespawned = 512;
constexpr int32_t kGuardedMs = 3000;       // a fresh body cannot be hurt this long
constexpr int32_t kLateMs = 60000;         // joining this long after connecting waits for a wave
constexpr int32_t kSettleMs = 10000;       // sides change freely this long after connecting
constexpr int32_t kChangeEveryMs = 30000;  // and then once in this long

RtcwMatchPlayer& fighter_of(RtcwGameRules& r, int slot) { return r.match.players[size_t(slot)]; }
gc::RtcwPlayerState& state_of(RtcwGameRules& r, int slot) { return r.game.clients[size_t(slot)]; }

bool fights(int32_t team) { return team == kRtcwTeamAxis || team == kRtcwTeamAllies; }

int32_t number_of(std::string_view word) { return std::atoi(std::string(word).c_str()); }

// A line in the middle of the screen: everyone's (-1), or one client's.
void announce(RtcwGameRules& r, int client, const std::string& words, bool stays) {
  r.out.push_back({client, "cp \"" + words + "\n\"" + (stays ? " 3" : "")});
}

int32_t count_side(const RtcwGameRules& r, int32_t team, int except) {
  int32_t n = 0;
  for (int i = 0; i < int(r.seats.size()); ++i)
    n += i != except && r.seats[size_t(i)].state != RtcwSeatState::kEmpty &&
         r.seats[size_t(i)].team == team;
  return n;
}

// The side short of a player: the smaller, else the one with less score, else the Allies.
int32_t side_in_need(const RtcwGameRules& r, int slot) {
  const int32_t axis = count_side(r, kRtcwTeamAxis, slot);
  const int32_t allies = count_side(r, kRtcwTeamAllies, slot);
  if (axis != allies) return axis < allies ? kRtcwTeamAxis : kRtcwTeamAllies;
  return r.match.scores[0] < r.match.scores[1] ? kRtcwTeamAxis : kRtcwTeamAllies;
}

int32_t medics_of(const RtcwGameRules& r, int32_t team) {
  int32_t n = 0;
  for (size_t i = 0; i < r.seats.size(); ++i)
    n += r.seats[i].state == RtcwSeatState::kPlaying && r.seats[i].team == team &&
         r.match.players[i].play_as == gc::kRtcwMpMedic;
  return n;
}

// The lives left to a player of `team` after its first; -1: no end of them.
int32_t lives_at_first(const RtcwGameRules& r, int32_t team) {
  const std::array<int32_t, 2>& own = r.set.side_lives;
  int32_t lives = r.set.most_lives;
  if (own[0] > 0 || own[1] > 0) lives = fights(team) ? own[team == kRtcwTeamAxis ? 0 : 1] : 0;
  return lives > 0 ? lives - 1 : -1;
}

// Whether `watcher` may follow `slot`: a player with a body, and a waiting one its own side's.
bool may_follow(const RtcwGameRules& r, int watcher, int slot) {
  const RtcwSeat& seat = r.seats[size_t(slot)];
  if (slot == watcher || seat.state != RtcwSeatState::kPlaying || !fights(seat.team)) return false;
  if (rtcw_match_in_limbo(r, slot)) return false;
  return !rtcw_match_in_limbo(r, watcher) || seat.team == r.seats[size_t(watcher)].team;
}

// Whether `watcher` stays with the one it follows: one that watches does while that one waits too.
bool stays_with(const RtcwGameRules& r, int watcher, int slot) {
  if (rtcw_match_in_limbo(r, watcher)) return may_follow(r, watcher, slot);
  const RtcwSeat& seat = r.seats[size_t(slot)];
  return seat.state == RtcwSeatState::kPlaying && fights(seat.team);
}

// On to the next one to watch after the one watched now, or back (`way` -1) to the one before;
// with none, it flies about.
void follow_next(RtcwGameRules& r, int slot, int way = 1) {
  RtcwMatchPlayer& f = fighter_of(r, slot);
  const int n = int(r.seats.size());
  const int from = f.follows >= 0 ? f.follows : slot;
  for (int step = 1; step <= n; ++step) {
    const int next = (from + (way < 0 ? n - step : step)) % n;
    if (!may_follow(r, slot, next)) continue;
    f.follows = next;
    f.watching = RtcwWatching::kFollow;
    return;
  }
  f.follows = -1;
  f.watching = RtcwWatching::kFree;
}

// The two in front by score: whom "follow1" and "follow2" watch.
int leader(const RtcwGameRules& r, int watcher, size_t place) {
  std::vector<int> rank;
  for (int i = 0; i < int(r.seats.size()); ++i)
    if (may_follow(r, watcher, i)) rank.push_back(i);
  std::ranges::stable_sort(rank, std::ranges::greater{}, [&](int i) {
    return r.game.clients[size_t(i)].persistant[kRtcwKeptScore];
  });
  return place < rank.size() ? rank[place] : -1;
}

// The body of `slot` anew at `spot`, dressed as what it plays. `kept` goes with it.
void dress(RtcwGameRules& r, int slot, const RtcwSpot* spot,
           const std::array<int32_t, gc::kRtcwListEntries>& kept) {
  const RtcwSeat& seat = r.seats[size_t(slot)];
  RtcwMatchPlayer& f = fighter_of(r, slot);
  const int32_t flags = state_of(r, slot).entity_flags;
  rtcw_appear(r, slot, spot, false);
  rtcw_match_past_dropped(r, slot);
  gc::RtcwPlayerState& ps = state_of(r, slot);
  std::ranges::copy(kept, std::begin(ps.persistant));
  ps.persistant[kRtcwKeptTeam] = seat.team;
  ++ps.persistant[kRtcwMpKeptSpawns];
  ps.entity_flags = (flags & kFlagTeleported) ^ kFlagTeleported;
  ps.move_flags |= kMoveRespawned;
  gc::RtcwMpOutfit outfit{.play_as = f.play_as,
                          .gun = f.gun,
                          .axis = seat.team == kRtcwTeamAxis,
                          .knives_only = r.set.knives_only};
  gc::rtcw_mp_outfit(ps, outfit);
  f.gun = outfit.gun;
  ps.powerups[gc::kRtcwPowerInvulnerable] = r.game.level_time + kGuardedMs;
  f.idle.reset();  // counted afresh from its first command
  // What cheats made of the last body goes with it.
  r.campaign.marks[size_t(slot)].unharmed = r.campaign.marks[size_t(slot)].not_target = false;
  r.seats[size_t(slot)].tireless = false;
  ps.stats[gc::kRtcwStatHealth] = ps.stats[gc::kRtcwStatMaxHealth] =
      gc::rtcw_mp_health(medics_of(r, seat.team));
}

// A body on its side's ground, dressed as what it asked for.
void stand_up(RtcwGameRules& r, int slot, const std::array<int32_t, gc::kRtcwListEntries>& kept) {
  const RtcwSeat& seat = r.seats[size_t(slot)];
  RtcwMatchPlayer& f = fighter_of(r, slot);
  const bool redress = f.play_as != f.next_class || f.skin != f.next_skin;
  f.play_as = f.next_class;
  f.gun = f.next_gun;
  f.skin = f.next_skin;
  f.watching = RtcwWatching::kNone;
  f.follows = -1;
  f.past_second = 0;
  if (redress)
    rtcw_set_text(r, rtcw_player_text(r.set.release) + slot, rtcw_match_player_text(r, slot));
  const RtcwSpot* spot = rtcw_match_spot(r, seat.team, f.first_body, f.objective);
  f.first_body = false;
  dress(r, slot, spot, kept);
  rtcw_show_player(r, slot, true);
}

// Among the watchers, where the map looks over its middle.
void stand_aside(RtcwGameRules& r, int slot) {
  const RtcwSpot* view = rtcw_match_view(r);
  rtcw_appear(r, slot, view ? view : rtcw_pick_spot(r, "info_player_deathmatch", false), true);
  gc::RtcwPlayerState& ps = state_of(r, slot);
  // Bare hands, and exactly where the map says.
  ps.weapon = 0;
  std::ranges::fill(ps.weapons, 0);
  std::ranges::fill(ps.ammo, 0);
  std::ranges::fill(ps.ammo_clip, 0);
  if (view)
    std::ranges::copy(std::array{view->origin.x, view->origin.y, view->origin.z}, ps.origin);
  rtcw_show_player(r, slot, true);
}

struct Asked {
  int32_t team = kRtcwTeamSpectator;
  RtcwWatching watching = RtcwWatching::kFree;
  int follows = -1;
};

Asked read_side(const RtcwGameRules& r, int slot, std::string_view word) {
  const auto is = [&](std::string_view a, std::string_view b) {
    return g3::same_word(word, a) || g3::same_word(word, b);
  };
  if (is("spectator", "s")) return {};
  if (is("scoreboard", "score")) return {.watching = RtcwWatching::kScores};
  if (is("follow1", "follow2")) {
    const int who = leader(r, slot, word.back() == '1' ? 0 : 1);
    return {.watching = who < 0 ? RtcwWatching::kFree : RtcwWatching::kFollow, .follows = who};
  }
  Asked side{.team = side_in_need(r, slot), .watching = RtcwWatching::kNone};
  if (is("red", "r")) side.team = kRtcwTeamAxis;
  if (is("blue", "b")) side.team = kRtcwTeamAllies;
  return side;
}

// Whether `rule` keeps `slot` off `team`. In a full match nobody changes sides: who asks for
// one is counted where it is, and so watches.
bool capped(const RtcwGameRules& r, const ge::server::CapRule& rule, int slot, int32_t team) {
  if (!fights(team)) return false;
  const int except = rule.players > 0 ? -1 : slot;
  const int on[2] = {count_side(r, kRtcwTeamAxis, except), count_side(r, kRtcwTeamAllies, except)};
  return ge::server::caps_refuse(rule, on, team == kRtcwTeamAxis ? 0 : 1, -1) !=
         ge::server::CapWhy::none;
}

// Why `slot` may not change to `team` now, told to it; true when it may.
bool may_change(RtcwGameRules& r, int slot, int32_t team) {
  const RtcwSeat& seat = r.seats[size_t(slot)];
  const RtcwMatchPlayer& f = fighter_of(r, slot);
  const int32_t now = r.game.level_time;
  if (rtcw_lives_counted(r.set) && fights(seat.team) && f.kept[kRtcwMpKeptLives] == 0 &&
      rtcw_match_in_limbo(r, slot)) {
    announce(r, slot, "You can't switch teams because you are out of lives.", true);
    return false;
  }
  if (r.set.hold_sides && team != seat.team && fights(team) &&
      r.rounds.stage == RtcwStage::kFight) {
    announce(r, slot, "You cannot switch during a match, please wait until the round ends.", false);
    return false;
  }
  if (r.set.even_sides && capped(r, {.lead = 1}, slot, team)) {
    announce(r, slot,
             team == kRtcwTeamAxis ? "The Axis has too many players."
                                   : "The Allies have too many players.",
             false);
    return false;
  }
  const int32_t since = now - f.entered_at;
  if (team != seat.team && r.match.count_ends_ms == 0 && f.chose &&
      now - f.connected_at > kSettleMs && since < kChangeEveryMs) {
    const int32_t wait = 30 - since / 1000;
    announce(r, slot,
             "^3You must wait " + std::to_string(wait) + " seconds before joining ^3a new team.",
             true);
    return false;
  }
  return true;
}

void change_side(RtcwGameRules& r, int slot, std::string_view word) {
  RtcwSeat& seat = r.seats[size_t(slot)];
  RtcwMatchPlayer& f = fighter_of(r, slot);
  Asked asked = read_side(r, slot, word);
  if (r.set.most_fighting > 0 && capped(r, {.players = r.set.most_fighting}, slot, asked.team))
    asked.team = kRtcwTeamSpectator;
  if (asked.team == seat.team && asked.team != kRtcwTeamSpectator) return;
  if (!may_change(r, slot, asked.team)) return;
  const int32_t before = seat.team;
  if (fights(asked.team)) f.chose = true;
  if (fights(before) && !rtcw_match_in_limbo(r, slot)) rtcw_match_give_up(r, slot);
  seat.team = asked.team;
  if (fights(asked.team)) {
    const std::string_view side = asked.team == kRtcwTeamAxis ? "Axis" : "Allied";
    announce(r, -1, "[lof]" + seat.name + "^7 [lon]joined the " + std::string(side) + " team.",
             false);
  } else if (before != kRtcwTeamSpectator) {
    announce(r, -1, "[lof]" + seat.name + "^7 [lon]joined the spectators.", false);
  }
  rtcw_set_text(r, rtcw_player_text(r.set.release) + slot, rtcw_match_player_text(r, slot));
  if (seat.state != RtcwSeatState::kPlaying) return;
  rtcw_match_begin(r, slot);
  if (!fights(asked.team)) {
    f.watching = asked.watching;
    f.follows = asked.follows;
  }
}

// `slot`, which follows another, is sent that one's own state; what is its own stays with it.
void look_through(RtcwGameRules& r, int slot) {
  RtcwMatchPlayer& f = fighter_of(r, slot);
  if (f.follows < 0 || !stays_with(r, slot, f.follows)) {
    const bool waits = rtcw_match_in_limbo(r, slot);
    if (!waits && f.follows >= 0) {  // the one it watched is gone: back above the map
      f.watching = RtcwWatching::kFree;
      f.follows = -1;
      stand_aside(r, slot);
    } else {
      follow_next(r, slot);
    }
    if (f.watching != RtcwWatching::kFollow) return;
  }
  gc::RtcwPlayerState& own = state_of(r, slot);
  const bool waits = rtcw_match_in_limbo(r, slot);
  const int32_t move_time = own.move_time;
  own = state_of(r, f.follows);
  own.move_flags |= kMoveFollow;
  if (!waits) return;
  own.move_flags |= gc::kRtcwFlagLimbo;
  own.move_time = move_time;
  own.persistant[kRtcwKeptScore] = f.kept[kRtcwKeptScore];
  own.persistant[kRtcwMpKeptLives] = f.kept[kRtcwMpKeptLives];
  own.stats[gc::kRtcwStatPlayerClass] = f.play_as;
}

// One that follows flies about again, from a little above where it looked.
void let_go_of(RtcwGameRules& r, int slot) {
  constexpr float kAbove = 16;
  RtcwMatchPlayer& f = fighter_of(r, slot);
  if (rtcw_match_in_limbo(r, slot) || f.watching != RtcwWatching::kFollow) return;
  const gc::RtcwPlayerState seen = state_of(r, slot);
  f.watching = RtcwWatching::kFree;
  f.follows = -1;
  stand_aside(r, slot);
  gc::RtcwPlayerState& ps = state_of(r, slot);
  for (int i = 0; i < 3; ++i) ps.origin[i] = seen.origin[i];
  ps.origin[2] += kAbove;
  rtcw_turn_view(r, slot, seen.view_angles);
}

// Whether `slot` is among the watchers, where one who fights goes first.
bool steps_aside(RtcwGameRules& r, int slot) {
  if (fights(r.seats[size_t(slot)].team)) change_side(r, slot, "spectator");
  return !fights(r.seats[size_t(slot)].team);
}

// `follow <player>`, `follow` alone to let go, `follownext` and `followprev`.
bool follow_typed(RtcwGameRules& r, int slot, const std::vector<std::string_view>& words) {
  const bool next = g3::same_word(words[0], "follownext");
  if (next || g3::same_word(words[0], "followprev")) {
    // One that waits keeps its side, and looks among its own.
    if (rtcw_match_in_limbo(r, slot) || steps_aside(r, slot)) follow_next(r, slot, next ? 1 : -1);
    return true;
  }
  if (!g3::same_word(words[0], "follow")) return false;
  if (words.size() != 2) {
    let_go_of(r, slot);
    return true;
  }
  std::string why;
  const int who = rtcw_match_who(r, words[1], why);
  if (who < 0) {
    r.out.push_back({slot, "print \"" + why + "\n\""});
    return true;
  }
  const bool there =
      who != slot && fights(r.seats[size_t(who)].team) && !rtcw_match_in_limbo(r, who);
  if (!there || !steps_aside(r, slot)) return true;
  fighter_of(r, slot).watching = RtcwWatching::kFollow;
  fighter_of(r, slot).follows = who;
  return true;
}

// Whether `team`'s wave came between the last frame and this one.
bool wave_comes(const RtcwGameRules& r, int32_t team) {
  const int32_t every = r.match.wave_ms[team == kRtcwTeamAxis ? 0 : 1];
  if (every <= 0) return true;
  return r.game.level_time / every != r.game.previous_time / every;
}

}  // namespace

bool rtcw_match_in_limbo(const RtcwGameRules& r, int slot) {
  // A watcher's state is a copy of the one it follows, the mark of its waiting with it.
  return fights(r.seats[size_t(slot)].team) &&
         (r.game.clients[size_t(slot)].move_flags & gc::kRtcwFlagLimbo) != 0;
}

int rtcw_match_who(const RtcwGameRules& r, std::string_view word, std::string& why) {
  const auto playing = [](const RtcwSeat& s) { return s.state == RtcwSeatState::kPlaying; };
  if (!word.empty() && word[0] >= '0' && word[0] <= '9') {
    const int slot = number_of(word);
    if (slot < 0 || slot >= int(r.seats.size())) {
      why = "Bad client slot: [lof]" + std::to_string(slot);
      return -1;
    }
    if (playing(r.seats[size_t(slot)])) return slot;
    why = "Client[lof] " + std::to_string(slot) + " [lon]is not active";
    return -1;
  }
  const std::string wanted = g3::clean_text(word);
  for (int slot = 0; slot < int(r.seats.size()); ++slot) {
    const RtcwSeat& seat = r.seats[size_t(slot)];
    if (playing(seat) && g3::same_word(g3::clean_text(seat.name), wanted)) return slot;
  }
  why = "User [lof]" + std::string(word) + " [lon]is not on the server";
  return -1;
}

bool rtcw_match_unseen(const RtcwGameRules& r, int slot) {
  return !r.game.single() && (rtcw_match_at_end(r) || rtcw_match_in_limbo(r, slot) ||
                              r.match.players[size_t(slot)].watching == RtcwWatching::kFollow);
}

std::string rtcw_match_player_text(const RtcwGameRules& r, int slot) {
  static constexpr std::string_view kClasses[] = {"soldier", "medic", "engineer", "lieutenant"};
  const RtcwSeat& seat = r.seats[size_t(slot)];
  const RtcwMatchPlayer& f = r.match.players[size_t(slot)];
  const bool allies = seat.team == kRtcwTeamAllies;
  const int32_t as = std::clamp(f.play_as, 0, 3), skin = f.skin >= 1 && f.skin <= 3 ? f.skin : 1;
  const std::string look =
      std::string(allies ? "blue" : "red") + std::string(kClasses[as]) + std::to_string(skin);
  std::string text = "n\\" + seat.name + "\\t\\" + std::to_string(seat.team);
  text += std::string("\\model\\") + (allies ? "multi/" : "multi_axis/") + look;
  text += "\\head\\" + look + "\\c1\\4\\hc\\100\\w\\0\\l\\0";
  return text;
}

void rtcw_match_connected(RtcwGameRules& r, int slot, bool first) {
  RtcwMatchPlayer& f = fighter_of(r, slot);
  if (first) f = {};
  f.connected_at = r.game.level_time;
  rtcw_match_logs(r, gc::log_comes(slot));
}

void rtcw_match_carry_over(const RtcwMatch& from, RtcwMatch& to) {
  to.log = from.log;
  for (size_t slot = 0; slot < to.players.size(); ++slot) {
    const RtcwMatchPlayer& was = from.players[slot];
    RtcwMatchPlayer& is = to.players[slot];
    is.play_as = was.play_as;
    is.gun = was.gun;
    is.skin = was.skin;
    is.next_class = was.next_class;
    is.next_gun = was.next_gun;
    is.next_skin = was.next_skin;
    is.objective = was.objective;
    is.chose = was.chose;
    is.at_home = was.at_home;
  }
}

void rtcw_match_begin(RtcwGameRules& r, int slot) {
  RtcwSeat& seat = r.seats[size_t(slot)];
  RtcwMatchPlayer& f = fighter_of(r, slot);
  f.entered_at = r.game.level_time;
  f.first_body = true;
  f.tally = {};
  rtcw_match_logs(r, gc::log_enters(slot));
  std::array<int32_t, gc::kRtcwListEntries> kept{};
  kept[kRtcwMpKeptSpawns] = state_of(r, slot).persistant[kRtcwMpKeptSpawns];
  kept[kRtcwMpKeptLives] = lives_at_first(r, seat.team);
  rtcw_match_counted_in(r, slot);
  state_of(r, slot).move_flags &= ~gc::kRtcwFlagLimbo;
  if (!fights(seat.team)) {
    f.watching = RtcwWatching::kFree;
    f.follows = -1;
    stand_aside(r, slot);
    if (rtcw_match_at_end(r)) rtcw_match_show_end(r, slot);
    return;
  }
  stand_up(r, slot, kept);
  if (rtcw_match_at_end(r)) return rtcw_match_show_end(r, slot);
  if (r.game.level_time - f.connected_at <= kLateMs) return;
  // Too late for this wave: down again, with the life it was not given.
  gc::RtcwPlayerState& ps = state_of(r, slot);
  ps.stats[gc::kRtcwStatHealth] = 0;
  ps.move_type = gc::kRtcwMoveDead;
  if (ps.persistant[kRtcwMpKeptLives] >= 0) ++ps.persistant[kRtcwMpKeptLives];
  rtcw_match_to_limbo(r, slot, false);
}

void rtcw_match_put_on_side(RtcwGameRules& r, std::string_view word, std::string_view side) {
  std::string why;
  const int slot = rtcw_match_who(r, word, why);
  if (slot >= 0) return change_side(r, slot, side);
  // The marks for the players' own language mean nothing at the console.
  for (const std::string_view mark : {"[lof]", "[lon]"})
    if (const size_t at = why.find(mark); at != std::string::npos) why.erase(at, mark.size());
  r.printed += why + "\n";
}

void rtcw_match_give_up(RtcwGameRules& r, int slot) {
  gc::RtcwPlayerState& ps = state_of(r, slot);
  ps.stats[gc::kRtcwStatHealth] = 0;
  ps.persistant[kRtcwMpKeptMountedGun] = 0;
  rtcw_match_die(r, {.target = slot, .attacker = slot, .cause = gc::kRtcwMpDeathSuicide});
}

void rtcw_match_revive(RtcwGameRules& r, int slot) {
  constexpr int32_t kRisesMs = 2100;
  const gc::RtcwPlayerState was = state_of(r, slot);
  std::array<int32_t, gc::kRtcwListEntries> kept{};
  std::ranges::copy(was.persistant, kept.begin());
  RtcwSpot here;
  here.origin = {was.origin[0], was.origin[1], was.origin[2]};
  const int32_t faced = was.stats[gc::kRtcwStatDeadYaw];
  here.angles = {0, faced == gc::kRtcwLooksAbout ? was.view_angles[1] : float(faced), 0};
  dress(r, slot, &here, kept);
  gc::RtcwPlayerState& ps = state_of(r, slot);
  std::ranges::copy(was.origin, std::begin(ps.origin));
  std::ranges::copy(was.weapons, std::begin(ps.weapons));
  std::ranges::copy(was.ammo, std::begin(ps.ammo));
  std::ranges::copy(was.ammo_clip, std::begin(ps.ammo_clip));
  ps.weapon = was.weapon;
  ps.weapon_state = was.weapon_state;
  ps.class_weapon_time = was.class_weapon_time;
  ps.entity_flags |= was.entity_flags & kRtcwFlagHatOff;
  ps.stats[gc::kRtcwStatHealth] = was.stats[gc::kRtcwStatMaxHealth] / 2;
  const RtcwTrace room = g3::space_trace(
      r.space, r.game.ents.data(), here.origin, {ps.mins[0], ps.mins[1], ps.mins[2]},
      {ps.maxs[0], ps.maxs[1], ps.maxs[2]}, here.origin, slot, gc::kRtcwMaskPlayerSolid);
  if (room.all_solid) ps.move_flags |= gc::kRtcwFlagDucked;
  if (r.set.quick_revival > 0) {
    rtcw_anims_event(r.game.anims, ps, gc::kRtcwEventJump, false, true);
  } else {
    ps.move_time = kRisesMs;
    rtcw_anims_event(r.game.anims, ps, gc::kRtcwEventRevive, false, true);
    ps.move_flags |= gc::kRtcwFlagTimeLoad;  // it is held in place while it gets up
  }
  if (r.set.quick_revival == 1)
    ps.powerups[gc::kRtcwPowerInvulnerable] = r.game.level_time + r.set.quick_guard_ms;
  rtcw_show_player(r, slot, true);
  r.game.ents[size_t(slot)].s.effect_times[2] = r.game.level_time;
}

void rtcw_match_look_for_medic(RtcwGameRules& r, int slot) {
  constexpr float kFarthest = 1024, kSeen = 0.95f;
  constexpr int32_t kLooksAtBody = 7;
  gc::RtcwPlayerState& ps = state_of(r, slot);
  if (ps.stats[gc::kRtcwStatHealth] > 0 || rtcw_match_in_limbo(r, slot)) return;
  const auto eye_of = [&r](int who) {
    const float(&at)[3] = r.game.ents[size_t(who)].s.pos.base;
    return sh::Vec3f{at[0], at[1], at[2] + float(state_of(r, who).view_height)};
  };
  const sh::Vec3f eye = eye_of(slot);
  float nearest = kFarthest;
  ps.view_locked = ps.view_locked_entity = 0;
  ps.stats[gc::kRtcwStatDeadYaw] = gc::kRtcwLooksAbout;
  for (int other = 0; other < int(r.seats.size()); ++other) {
    const RtcwSeat& seat = r.seats[size_t(other)];
    if (other == slot || seat.state != RtcwSeatState::kPlaying ||
        seat.team != r.seats[size_t(slot)].team || rtcw_match_in_limbo(r, other) ||
        fighter_of(r, other).play_as != gc::kRtcwMpMedic ||
        state_of(r, other).stats[gc::kRtcwStatHealth] <= 0)
      continue;
    const sh::Vec3f there = eye_of(other);
    const float far = sh::length(there - eye);
    if (far >= nearest) continue;
    if (g3::space_trace(r.space, r.game.ents.data(), eye, {}, {}, there, slot, gc::kRtcwSolid)
            .fraction < kSeen)
      continue;
    nearest = far;
    ps.view_locked = kLooksAtBody;
    ps.view_locked_entity = other;
    ps.stats[gc::kRtcwStatDeadYaw] = int32_t(g3::yaw_of(there - eye));
  }
}

void rtcw_match_hears(RtcwGameRules& r, sh::Vec3f at, int32_t team, std::string_view file) {
  RtcwEnt& told = rtcw_tell(r, at, kRtcwSpEventSoundAll);
  told.s.event_parm = rtcw_file_number(r, kRtcwSpTextSounds, file);
  told.s.team = team;
  told.r.sv_flags |= kRtcwSvBroadcast;
}

void rtcw_match_to_limbo(RtcwGameRules& r, int slot, bool leave_body) {
  if (rtcw_match_in_limbo(r, slot)) return;
  gc::RtcwPlayerState& ps = state_of(r, slot);
  RtcwMatchPlayer& f = fighter_of(r, slot);
  ps.persistant[kRtcwMpKeptMountedGun] = 0;  // no gun is manned in the next life
  std::ranges::copy(ps.persistant, f.kept.begin());
  if (leave_body) {
    rtcw_match_leave_gun(r, slot);
    rtcw_match_lay_body(r, slot);
  }
  RtcwEnt& e = r.game.ents[size_t(slot)];
  if (e.r.linked) g3::space_unlink(r.space, e);
  ps.move_flags |= gc::kRtcwFlagLimbo | kMoveFollow;
  ps.view_locked = ps.view_locked_entity = 0;
  f.follows = -1;
  follow_next(r, slot);
  // Those who wait and looked through this one's eyes look on at somebody else; one that only
  // watches stays with it.
  for (int i = 0; i < int(r.seats.size()); ++i)
    if (i != slot && rtcw_match_in_limbo(r, i) && fighter_of(r, i).follows == slot)
      follow_next(r, i);
}

bool rtcw_match_watch(RtcwGameRules& r, int slot, int32_t pressed, int32_t at_ms) {
  RtcwMatchPlayer& f = fighter_of(r, slot);
  const bool waits = rtcw_match_in_limbo(r, slot);
  if (f.watching == RtcwWatching::kNone && !waits) return false;
  if ((pressed & gc::kRtcwButtonAttack) != 0) {
    follow_next(r, slot);
  } else if ((pressed & gc::kRtcwButtonActivate) != 0) {
    let_go_of(r, slot);
  }
  if (waits && f.watching != RtcwWatching::kFollow) {
    // With nobody of its side to look through it hangs where it fell, but its commands count: a
    // client whose clock stands calls the connection broken.
    gc::RtcwPlayerState& ps = state_of(r, slot);
    ps.move_type = gc::kRtcwMoveSpectator;
    ps.command_time = std::max(ps.command_time, at_ms);
  }
  return waits || f.watching == RtcwWatching::kFollow;
}

void rtcw_match_lived(RtcwGameRules& r, int slot, int32_t ms) {
  gc::RtcwPlayerState& ps = state_of(r, slot);
  RtcwMatchPlayer& f = fighter_of(r, slot);
  int32_t& health = ps.stats[gc::kRtcwStatHealth];
  const int32_t full = ps.stats[gc::kRtcwStatMaxHealth];
  if (f.watching != RtcwWatching::kNone || health <= 0) return;
  int32_t& heals = ps.powerups[gc::kRtcwPowerRegen];
  if (f.play_as == gc::kRtcwMpMedic && heals == 0) heals = r.game.level_time;
  for (f.past_second += ms; f.past_second >= 1000; f.past_second -= 1000) {
    // A medic mends fast up to full health, then on a little past it; anyone else wears down.
    constexpr int32_t kFast = 3, kSlow = 2;
    if (heals != 0 && health < full)
      health = std::min(health + kFast, full * 11 / 10);
    else if (heals != 0 && health * 100 < full * 112)
      health = std::min(health + kSlow, full * 112 / 100);
    else if (heals == 0 && health > full)
      --health;
  }
}

void rtcw_match_frame(RtcwGameRules& r) {
  rtcw_match_tell_places(r);
  rtcw_match_bodies_frame(r);
  rtcw_match_items_frame(r);
  rtcw_match_strikes_frame(r);
  rtcw_flags_frame(r);
  rtcw_match_round_frame(r);
  rtcw_match_stage_frame(r);
  if (rtcw_match_at_end(r)) return;  // nobody comes back, and all see the same
  for (int slot = 0; slot < int(r.seats.size()); ++slot) {
    RtcwSeat& seat = r.seats[size_t(slot)];
    if (seat.state != RtcwSeatState::kPlaying) continue;
    RtcwMatchPlayer& f = fighter_of(r, slot);
    if (rtcw_match_in_limbo(r, slot)) {
      int32_t& lives = f.kept[kRtcwMpKeptLives];
      if (lives != 0 && wave_comes(r, seat.team)) {
        if (lives > 0) --lives;
        state_of(r, slot).move_flags &= ~gc::kRtcwFlagLimbo;
        stand_up(r, slot, std::array(f.kept));
      }
    }
    for (int32_t& until : state_of(r, slot).powerups)
      if (until < r.game.level_time) until = 0;
    // Told until he is next heard from, when he is shown anew.
    constexpr int32_t kUnheardMs = 1000;
    if (!rtcw_match_in_limbo(r, slot) &&
        r.game.level_time - state_of(r, slot).command_time > kUnheardMs)
      r.game.ents[size_t(slot)].s.flags |= gc::kRtcwFlagUnheard;
  }
  for (int slot = 0; slot < int(r.seats.size()); ++slot)
    if (r.seats[size_t(slot)].state == RtcwSeatState::kPlaying &&
        (rtcw_match_in_limbo(r, slot) || fighter_of(r, slot).watching == RtcwWatching::kFollow))
      look_through(r, slot);
  // What each side has scored, for whoever shows it.
  constexpr int32_t kTextScores = 6;
  for (int32_t side = 0; side < 2; ++side)
    rtcw_set_text(r, kTextScores + side, std::to_string(r.match.scores[size_t(side)]));
  rtcw_match_votes_frame(r);
  rtcw_match_where_frame(r);
  rtcw_match_past_kept(r);
}

void rtcw_match_left(RtcwGameRules& r, int slot) {
  rtcw_match_complaints_dropped(r, slot);
  rtcw_match_logs(r, gc::log_leaves(slot));
  const RtcwSeat& seat = r.seats[size_t(slot)];
  if (seat.state == RtcwSeatState::kPlaying && fights(seat.team) && !rtcw_match_in_limbo(r, slot))
    rtcw_match_let_go(r, slot);
  if (seat.state != RtcwSeatState::kPlaying || !fights(seat.team) || !rtcw_match_fought(r) ||
      r.match.round.ended)
    return;
  const RtcwMatchPlayer& f = fighter_of(r, slot);
  r.match.gone.push_back({.name = seat.name,
                          .team = seat.team,
                          .play_as = f.play_as,
                          .score = rtcw_match_points(r, slot),
                          .ping = seat.ping,
                          .played_ms = r.game.level_time - f.entered_at,
                          .tally = f.tally});
}

int32_t rtcw_match_points(const RtcwGameRules& r, int slot) {
  const RtcwMatchPlayer& f = r.match.players[size_t(slot)];
  return f.watching != RtcwWatching::kNone
             ? f.kept[kRtcwKeptScore]
             : r.game.clients[size_t(slot)].persistant[kRtcwKeptScore];
}

bool rtcw_match_typed(RtcwGameRules& r, int slot, const std::vector<std::string_view>& words) {
  if (words.empty()) return false;
  RtcwMatchPlayer& f = fighter_of(r, slot);
  const RtcwSeat& seat = r.seats[size_t(slot)];
  if (g3::same_word(words[0], "score")) {
    rtcw_match_tell_scores(r, slot);
    return true;
  }
  if (rtcw_match_talk_typed(r, slot, words)) return true;
  if (rtcw_match_at_end(r) && !g3::same_word(words[0], "team")) return true;
  if (rtcw_match_vote_typed(r, slot, words)) return true;
  if (g3::same_word(words[0], "kill")) {
    if (seat.state == RtcwSeatState::kPlaying && fights(seat.team) && rtcw_match_fought(r) &&
        !rtcw_match_in_limbo(r, slot))
      rtcw_match_give_up(r, slot);
    return true;
  }
  if (g3::same_word(words[0], "setspawnpt")) {
    if (words.size() == 2) f.objective = number_of(words[1]);
    return true;
  }
  if (follow_typed(r, slot, words)) return true;
  if (!g3::same_word(words[0], "team")) return false;
  if (words.size() < 2) {
    static constexpr std::string_view kSides[] = {"Free", "Red", "Blue", "Spectator"};
    r.out.push_back(
        {slot, "print \"" + std::string(kSides[std::clamp(seat.team, 0, 3)]) + " team\n\""});
    return true;
  }
  // After the side: the class, the gun, the pistol and the grenade its side has anyway, the skin.
  const auto word = [&](size_t n) { return n < words.size() ? number_of(words[n]) : 0; };
  f.next_class = std::clamp(word(2), 0, 3);
  f.next_gun = word(3);
  f.next_skin = word(6);
  change_side(r, slot, words[1]);
  return true;
}

}  // namespace shooters_edge::server
