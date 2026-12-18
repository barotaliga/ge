// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// THE MATCH ITSELF IN QUAKE III ARENA'S RULES: who leads, when it starts, when it ends, what
// happens between maps, and what the players vote through.
//
// - **Ranks** (`q3_calculate_ranks`) are worked out again whenever a score or a seat changes:
//   the clients are counted (connected, playing, voting), put in order (players by score, then
//   spectators by how long they have waited, then the connecting, then the scoreboard's own
//   seats; q3_rank_sort.hpp says who leads among equals), each player's rank is his place with
//   a mark when he shares it (a team game's is 0 red leads, 1 blue leads, 2 level), and the
//   two scores every screen shows are told.
// - **The warm-up** (`q3_check_warmup`): with too few players the match waits (-1); once there
//   are enough a countdown of the warm-up's length less a second runs, and at its end the
//   rules ask for the restart that starts the match proper. A tournament seats the spectator
//   who has waited longest whenever fewer than two play.
// - **The end** (`q3_check_exit_rules`): never while the two leaders are level; else at the
//   time limit, or when a player or a side reaches the frag limit (the capture limit in the
//   flag games). A second later everyone is moved to the intermission point; there the match
//   waits at least five seconds, goes on when every human is ready and ten seconds after the
//   first one was, and asks the server for the next map (a tournament for a restart, its loser
//   sent to the back of the line).
// - **Votes** (`q3_check_votes`): one passes with more than half of the voters for it and
//   fails with half against or after 30 seconds; a passed one is run three seconds later. A
//   team's vote for a leader names him at once.
//
// ge:summary Quake III Arena's match rules: ranks, warm-up, limits, intermission, votes
// ge:keywords q3 q3-match ranks sorted-clients rank-tied scores warmup tournament next-in-line
// ge:keywords exit-rules timelimit fraglimit capturelimit sudden-death intermission ready-to-exit
// ge:keywords exit-level vote team-vote team-leader
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <algorithm>
#include <span>

#include "gen3/text.hpp"
#include "shooters_edge/q3/server/q3_rank_sort.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kStayMs = 5000;            // an intermission lasts this long at least
constexpr int32_t kWaitForOthersMs = 10000;  // and this long after the first human is ready
constexpr int32_t kRestartGraceMs = 10000;
constexpr int32_t kVoteRunsAfterMs = 3000;
constexpr int32_t kReadyShown = 16;  // players whose readiness the scoreboard can show
constexpr int32_t kLogged = 32;      // scores a match's end logs
constexpr int32_t kWorstPing = 999;
constexpr int32_t kRankRedLeads = 0, kRankBlueLeads = 1, kRankLevel = 2;

struct Side {
  int32_t team;
  std::string_view name;
};
constexpr Side kSides[] = {{gc::kQ3TeamRed, "Red"}, {gc::kQ3TeamBlue, "Blue"}};

constexpr int three_way(int32_t a, int32_t b) { return (a > b) - (a < b); }

int32_t& score_of(Q3Client& c) { return c.ps.persistant[gc::kQ3PersScore]; }
int32_t score_of(const Q3Client& c) { return c.ps.persistant[gc::kQ3PersScore]; }
bool playing(const Q3Client& c) { return c.pers.connected == Q3Connected::yes; }

// A seat the scoreboard never lists: its own watcher, or a follower of first or second place.
bool unlisted(const Q3Client& c) {
  return c.sess.spectator == Q3Spectator::scoreboard || c.sess.spectator_client < 0;
}

// Which of two clients the ranks list first (negative: `a`). Not an order: an unlisted or a
// connecting `a` is after `b` whatever `b` is.
int rank_order(const Q3Client& a, const Q3Client& b) {
  if (unlisted(a)) return 1;
  if (unlisted(b)) return -1;
  if (a.pers.connected == Q3Connected::connecting) return 1;
  if (b.pers.connected == Q3Connected::connecting) return -1;
  const bool a_watches = a.sess.team == gc::kQ3TeamSpectator;
  const bool b_watches = b.sess.team == gc::kQ3TeamSpectator;
  if (a_watches && b_watches) return three_way(a.sess.spectator_time, b.sess.spectator_time);
  if (a_watches != b_watches) return a_watches ? 1 : -1;
  return three_way(b.ps.persistant[gc::kQ3PersScore], a.ps.persistant[gc::kQ3PersScore]);
}

void count_clients(Q3Game& g) {
  Q3Level& level = g.level;
  level.follow1 = level.follow2 = -1;
  level.connected_clients = level.non_spectator_clients = level.playing_clients = 0;
  level.voting_clients = 0;
  std::ranges::fill(level.team_voting_clients, 0);
  for (int32_t n = 0; n < level.max_clients; ++n) {
    const Q3Client& c = g.clients[n];
    if (c.pers.connected == Q3Connected::no) continue;
    level.sorted_clients[level.connected_clients++] = n;
    const int32_t team = c.sess.team;
    if (team == gc::kQ3TeamSpectator) continue;
    ++level.non_spectator_clients;
    if (!playing(c)) continue;
    ++level.playing_clients;
    if (!q3_is_bot(g.ents[n])) {  // bots have no vote
      ++level.voting_clients;
      if (team == gc::kQ3TeamRed || team == gc::kQ3TeamBlue)
        ++level.team_voting_clients[team - gc::kQ3TeamRed];
    }
    // The first two players are whom the scoreboard's followers watch.
    if (level.follow1 < 0)
      level.follow1 = n;
    else if (level.follow2 < 0)
      level.follow2 = n;
  }
}

void rank_sides(Q3Game& g, std::span<const int32_t> listed) {
  const int lead =
      three_way(g.level.team_scores[gc::kQ3TeamRed], g.level.team_scores[gc::kQ3TeamBlue]);
  const int32_t rank = lead == 0 ? kRankLevel : lead > 0 ? kRankRedLeads : kRankBlueLeads;
  for (const int32_t n : listed) g.clients[n].ps.persistant[gc::kQ3PersRank] = rank;
}

// A player's rank is the place of the first player with his score, marked when shared.
void rank_players(Q3Game& g, std::span<const int32_t> players) {
  const auto rank = [&](size_t place) -> int32_t& {
    return g.clients[players[place]].ps.persistant[gc::kQ3PersRank];
  };
  const auto score = [&](size_t place) { return score_of(g.clients[players[place]]); };
  const bool alone = g.set.game_type == gc::kQ3GameSinglePlayer && players.size() == 1;
  int32_t first = 0;
  for (size_t place = 0; place < players.size(); ++place) {
    if (place == 0 || score(place) != score(place - 1)) {
      first = static_cast<int32_t>(place);
      rank(place) = first;
    } else {
      rank(place - 1) = rank(place) = first | kQ3RankTied;
    }
    if (alone) rank(place) = first | kQ3RankTied;
  }
}

// The two scores every screen shows: the sides', or first and second place's.
void tell_scores(Q3Game& g) {
  const Q3Level& level = g.level;
  const auto place = [&](int32_t at) {
    return at < level.connected_clients ? score_of(g.clients[level.sorted_clients[at]])
                                        : kQ3ScoreNotPresent;
  };
  const bool sides = g.set.game_type >= gc::kQ3GameTeam;
  q3_set_config(g, kQ3CsScores1,
                std::to_string(sides ? level.team_scores[gc::kQ3TeamRed] : place(0)));
  q3_set_config(g, kQ3CsScores2,
                std::to_string(sides ? level.team_scores[gc::kQ3TeamBlue] : place(1)));
}

void send_scores_to_all(Q3Game& g) {
  for (int32_t n = 0; n < g.level.max_clients; ++n)
    if (playing(g.clients[n])) q3_send_scores(g, g.ents[n]);
}

void ask_server(Q3Game& g, std::string command) { g.console.push_back(std::move(command)); }
void tell_all(Q3Game& g, std::string_view line) {
  q3_send(g, -1, "print \"" + std::string(line) + "\n\"");
}

// THE WARM-UP.

// Too few to play: the match waits for players.
void wait_for_players(Q3Game& g) {
  if (g.level.warmup_time == -1) return;
  g.level.warmup_time = -1;
  q3_set_config(g, kQ3CsWarmup, "-1");
  q3_log(g, "Warmup:");
}

// Enough to play: the countdown starts (again when the warm-up's length was changed), and at
// its end the rules ask for the restart that begins the match.
void count_down(Q3Game& g) {
  Q3Level& level = g.level;
  int32_t& ends = level.warmup_time;
  if (ends == 0) return;
  const int32_t length = g.set.warmup;
  if (std::exchange(level.warmup_seen, length) != length || ends < 0) {
    ends = level.time + (length - 1) * 1000;  // a second for the restart
    return q3_set_config(g, kQ3CsWarmup, std::to_string(ends));
  }
  if (level.time <= ends) return;
  ends += kRestartGraceMs;
  level.restarted = g.set.restarted = true;
  ask_server(g, "map_restart 0");
}

// A tournament with a free seat gives it to the spectator who has waited longest.
void seat_next_in_line(Q3Game& g) {
  if (g.level.playing_clients >= 2 || g.level.intermission_time) return;
  int32_t next = -1;
  for (int32_t n = 0; n < g.level.max_clients; ++n) {
    const Q3Client& c = g.clients[n];
    if (!playing(c) || c.sess.team != gc::kQ3TeamSpectator || unlisted(c)) continue;
    if (next < 0 || c.sess.spectator_time < g.clients[next].sess.spectator_time) next = n;
  }
  if (next < 0) return;
  g.level.warmup_time = -1;
  q3_set_team(g, g.ents[next], "f");
}

// THE END.

bool leaders_level(const Q3Game& g) {
  const Q3Level& level = g.level;
  const bool enough = level.playing_clients >= 2;
  if (g.set.game_type >= gc::kQ3GameTeam) {
    const auto& side = level.team_scores;
    return enough && side[gc::kQ3TeamRed] == side[gc::kQ3TeamBlue];
  }
  const auto& order = level.sorted_clients;
  return enough && score_of(g.clients[order[0]]) == score_of(g.clients[order[1]]);
}

// The match is over: the log takes the reason and the scores, and the intermission is a
// second away (the last frag is seen first).
void end_match(Q3Game& g, std::string_view why) {
  Q3Level& level = g.level;
  q3_log(g, "Exit: " + std::string(why));
  level.intermission_queued = level.time;
  q3_set_config(g, kQ3CsIntermission, "1");  // clients start no more voices
  if (g.set.game_type >= gc::kQ3GameTeam)
    q3_log(g, "red:" + std::to_string(level.team_scores[gc::kQ3TeamRed]) +
                  "  blue:" + std::to_string(level.team_scores[gc::kQ3TeamBlue]));
  const auto listed = std::span(level.sorted_clients)
                          .first(static_cast<size_t>(std::min(level.connected_clients, kLogged)));
  for (const int32_t n : listed) {
    Q3Client& c = g.clients[n];
    if (c.sess.team == gc::kQ3TeamSpectator || c.pers.connected == Q3Connected::connecting)
      continue;
    q3_log(g, "score: " + std::to_string(score_of(c)) +
                  "  ping: " + std::to_string(std::min(c.ps.ping, kWorstPing)) +
                  "  client: " + std::to_string(n) + " " + c.pers.name);
  }
}

// A side at `limit`: everyone is told, and the match ends.
bool side_reached(Q3Game& g, int32_t limit, std::string_view what, std::string_view logged) {
  for (const Side& side : kSides) {
    if (g.level.team_scores[side.team] < limit) continue;
    tell_all(g, std::string(side.name) + " hit the " + std::string(what) + ".");
    end_match(g, logged);
    return true;
  }
  return false;
}

bool player_reached(Q3Game& g, int32_t limit) {
  for (int32_t n = 0; n < g.level.max_clients; ++n) {
    Q3Client& c = g.clients[n];
    if (!playing(c) || c.sess.team != gc::kQ3TeamFree || score_of(c) < limit) continue;
    end_match(g, "Fraglimit hit.");
    tell_all(g, c.pers.name + "^7 hit the fraglimit.");
    return true;
  }
  return false;
}

// A tournament's two players get a win and a loss on their sessions.
void book_tournament(Q3Game& g) {
  const auto book = [&](int place, int32_t Q3Session::*tally) {
    const int32_t n = g.level.sorted_clients[place];
    if (!playing(g.clients[n])) return;
    ++(g.clients[n].sess.*tally);
    q3_client_userinfo_changed(g, n);
  };
  book(0, &Q3Session::wins);
  book(1, &Q3Session::losses);
}

void begin_intermission(Q3Game& g) {
  if (g.level.intermission_time) return;
  if (g.set.game_type == gc::kQ3GameTournament) book_tournament(g);
  g.level.intermission_time = g.level.time;
  q3_find_intermission_point(g);
  q3_podium_begin(g);  // single player's ending, before anyone moves there
  for (int32_t n = 0; n < g.level.max_clients; ++n) {
    Q3Ent& e = g.ents[n];
    if (!e.in_use) continue;
    if (e.health <= 0) q3_respawn(g, e);
    q3_move_to_intermission(g, e);
  }
  send_scores_to_all(g);
}

// The intermission is left: the server is asked for the next map, and nothing of this match
// can start another intermission meanwhile.
void leave(Q3Game& g) {
  Q3Level& level = g.level;
  if (g.set.game_type == gc::kQ3GameTournament) {
    // The loser goes to the back of the line; the restart seats whoever is next. Seating him
    // ranks everyone again, which comes back here when the wait is already over: the restart
    // is asked for once all the same, and no scores follow him out.
    if (level.restarted) return;
    if (const int32_t loser = level.sorted_clients[1];
        level.playing_clients == 2 && playing(g.clients[loser]))
      q3_set_team(g, g.ents[loser], "s");
    if (!std::exchange(level.restarted, true)) ask_server(g, "map_restart 0");
    level.intermission_time = 0;
    return;
  }
  ask_server(g, "vstr nextmap");
  level.intermission_time = 0;
  for (const Side& side : kSides) level.team_scores[side.team] = 0;
  for (int32_t n = 0; n < level.max_clients; ++n)
    if (playing(g.clients[n])) score_of(g.clients[n]) = 0;
  q3_store_sessions(g);  // while they still count as there
  // Whoever is first into the next map knows the others are still on their way.
  for (int32_t n = 0; n < level.max_clients; ++n)
    if (playing(g.clients[n])) g.clients[n].pers.connected = Q3Connected::connecting;
}

void wait_at_intermission(Q3Game& g) {
  if (g.set.game_type == gc::kQ3GameSinglePlayer) return;
  Q3Level& level = g.level;
  // Which humans are ready, also for the scoreboard to show.
  int32_t ready = 0, waiting = 0, shown = 0;
  for (int32_t n = 0; n < level.max_clients; ++n) {
    const Q3Client& c = g.clients[n];
    if (!playing(c) || q3_is_bot(g.ents[c.ps.client])) continue;
    if (!c.ready_to_exit) {
      ++waiting;
      continue;
    }
    ++ready;
    if (n < kReadyShown) shown |= 1 << n;
  }
  for (int32_t n = 0; n < level.max_clients; ++n)
    if (playing(g.clients[n])) g.clients[n].ps.stats[gc::kQ3StatClientsReady] = shown;

  if (level.time < level.intermission_time + kStayMs) return;
  if (!ready) {
    level.ready_to_exit = false;
    return;
  }
  if (!waiting) return leave(g);
  if (!std::exchange(level.ready_to_exit, true)) level.exit_time = level.time;
  if (level.time >= level.exit_time + kWaitForOthersMs) leave(g);
}

// VOTES.

enum class Vote : uint8_t { open, passed, failed };

Vote verdict(const Q3Game& g, int32_t since, int32_t yes, int32_t no, int32_t voters) {
  if (g.level.time - since >= kQ3VoteMs) return Vote::failed;
  if (yes > voters / 2) return Vote::passed;
  return no >= voters / 2 ? Vote::failed : Vote::open;
}

void check_vote(Q3Game& g) {
  Q3Level& level = g.level;
  if (level.vote_execute_time && level.vote_execute_time < level.time) {
    level.vote_execute_time = 0;
    ask_server(g, level.vote_string);
  }
  if (!level.vote_time) return;
  const Vote v = verdict(g, level.vote_time, level.vote_yes, level.vote_no, level.voting_clients);
  if (v == Vote::open) return;
  if (v == Vote::passed) level.vote_execute_time = level.time + kVoteRunsAfterMs;
  tell_all(g, v == Vote::passed ? "Vote passed." : "Vote failed.");
  level.vote_time = 0;
  q3_set_config(g, kQ3CsVoteTime, "");
}

void check_team_vote(Q3Game& g, const Side& side) {
  Q3Level& level = g.level;
  const int32_t i = side.team - gc::kQ3TeamRed;
  if (!level.team_vote_time[i]) return;
  const Vote v = verdict(g, level.team_vote_time[i], level.team_vote_yes[i], level.team_vote_no[i],
                         level.team_voting_clients[i]);
  if (v == Vote::open) return;
  tell_all(g, v == Vote::passed ? "Team vote passed." : "Team vote failed.");
  if (v == Vote::passed) {
    constexpr std::string_view kLeader = "leader";
    const std::string& asked = level.team_vote_string[i];
    if (asked.starts_with(kLeader))
      q3_set_leader(g, side.team,
                    ge::gen3::read_int(std::string_view(asked).substr(
                        std::min(asked.size(), kLeader.size() + 1))));
    else
      ask_server(g, asked);
  }
  level.team_vote_time[i] = 0;
  q3_set_config(g, kQ3CsTeamVoteTime + i, "");
}

// A line for everyone whose seat is on `team`.
void tell_team(Q3Game& g, int32_t team, const std::string& line) {
  for (int32_t n = 0; n < g.level.max_clients; ++n)
    if (g.clients[n].sess.team == team) q3_send(g, n, "print \"" + line + "\n\"");
}

}  // namespace

void q3_calculate_ranks(Q3Game& g) {
  count_clients(g);
  Q3Level& level = g.level;
  const auto listed =
      std::span(level.sorted_clients).first(static_cast<size_t>(level.connected_clients));
  q3_rank_sort(listed,
               [&](int32_t a, int32_t b) { return rank_order(g.clients[a], g.clients[b]); });
  if (g.set.game_type >= gc::kQ3GameTeam)
    rank_sides(g, listed);
  else
    rank_players(g, listed.first(static_cast<size_t>(level.playing_clients)));
  tell_scores(g);
  q3_check_exit_rules(g);
  if (level.intermission_time) send_scores_to_all(g);
}

void q3_check_warmup(Q3Game& g) {
  const Q3Level& level = g.level;
  if (level.playing_clients == 0) return;  // a restart's first frames, before anyone is back
  const int32_t type = g.set.game_type;
  bool enough = level.playing_clients >= 2;
  if (type == gc::kQ3GameTournament) {
    if (!enough) seat_next_in_line(g);
    enough = level.playing_clients == 2;
  } else if (type == gc::kQ3GameSinglePlayer || level.warmup_time == 0) {
    return;
  } else if (type > gc::kQ3GameTeam) {
    enough =
        q3_team_count(g, -1, gc::kQ3TeamBlue) >= 1 && q3_team_count(g, -1, gc::kQ3TeamRed) >= 1;
  }
  return enough ? count_down(g) : wait_for_players(g);
}

void q3_check_exit_rules(Q3Game& g) {
  Q3Level& level = g.level;
  if (level.intermission_time) return wait_at_intermission(g);
  if (level.intermission_queued) {
    if (level.time - level.intermission_queued < kQ3IntermissionDelayMs) return;
    level.intermission_queued = 0;
    return begin_intermission(g);
  }
  if (leaders_level(g)) return;  // sudden death: nothing ends a level match
  if (g.set.time_limit && !level.warmup_time &&
      level.time - level.start_time >= g.set.time_limit * 60000) {
    tell_all(g, "Timelimit hit.");
    return end_match(g, "Timelimit hit.");
  }
  if (level.playing_clients < 2) return;
  if (g.set.game_type >= gc::kQ3GameCaptureTheFlag) {
    if (g.set.capture_limit)
      side_reached(g, g.set.capture_limit, "capturelimit", "Capturelimit hit.");
  } else if (g.set.frag_limit) {
    if (!side_reached(g, g.set.frag_limit, "fraglimit", "Fraglimit hit."))
      player_reached(g, g.set.frag_limit);
  }
}

void q3_begin_intermission(Q3Game& g) { begin_intermission(g); }

ge::server::LobbyPhase q3_match_phase(const Q3Game& g) {
  const Q3Level& l = g.level;
  if (l.intermission_time != 0) return ge::server::LobbyPhase::intermission;
  if (l.warmup_time < 0) return ge::server::LobbyPhase::warmup;
  return l.warmup_time > 0 ? ge::server::LobbyPhase::countdown : ge::server::LobbyPhase::match;
}

void q3_check_votes(Q3Game& g) {
  check_vote(g);
  for (const Side& side : kSides) check_team_vote(g, side);
}

void q3_find_intermission_point(Q3Game& g) {
  Q3Level& level = g.level;
  const int32_t at = q3_find_class(g, -1, "info_player_intermission");
  if (at < 0) {  // a map without one: any start will do
    q3_select_spawn_point(g, {}, level.intermission_origin, level.intermission_angle);
    return;
  }
  const Q3Ent& spot = g.ents[at];
  level.intermission_origin = gc::q3_vec(spot.s.origin);
  level.intermission_angle = gc::q3_vec(spot.s.angles);
  if (!q3_has(spot.target)) return;
  // It looks at what it targets.
  if (const int32_t aim = q3_pick_target(g, spot.target); aim >= 0)
    level.intermission_angle =
        gc::q3_to_angles(gc::q3_vec(g.ents[aim].s.origin) - level.intermission_origin);
}

void q3_move_to_intermission(Q3Game& g, Q3Ent& e) {
  Q3Client& c = g.client_of(e);
  if (c.sess.spectator == Q3Spectator::follow) q3_stop_following(g, e);
  gc::Q3PlayerState& ps = c.ps;
  gc::q3_put(e.s.origin, g.level.intermission_origin);
  gc::q3_put(ps.origin, g.level.intermission_origin);
  gc::q3_put(ps.view_angles, g.level.intermission_angle);
  ps.move_type = gc::kQ3MoveIntermission;
  std::ranges::fill(ps.powerups, 0);
  // Nothing of him is drawn or heard there.
  ps.entity_flags = 0;
  gc::Q3EntityState& s = e.s;
  s.flags = s.model = s.loop_sound = s.event = 0;
  s.type = gc::kQ3KindGeneral;
  e.r.contents = 0;
}

void q3_set_leader(Q3Game& g, int32_t team, int32_t client) {
  if (client < 0 || client >= g.level.max_clients) return;
  Q3Client& c = g.clients[client];
  if (c.pers.connected == Q3Connected::no)
    return tell_team(g, team, c.pers.name + " is not connected");
  if (c.sess.team != team) return tell_team(g, team, c.pers.name + " is not on the team anymore");
  for (int32_t n = 0; n < g.level.max_clients; ++n) {
    Q3Session& sess = g.clients[n].sess;
    if (sess.team == team && std::exchange(sess.team_leader, false))
      q3_client_userinfo_changed(g, n);
  }
  c.sess.team_leader = true;
  q3_client_userinfo_changed(g, client);
  tell_team(g, team, c.pers.name + " is the new team leader");
}

void q3_check_team_leader(Q3Game& g, int32_t team) {
  const auto members = [&](auto&& wanted) {
    for (int32_t n = 0; n < g.level.max_clients; ++n)
      if (g.clients[n].sess.team == team && wanted(n)) return n;
    return -1;
  };
  if (members([&](int32_t n) { return g.clients[n].sess.team_leader; }) >= 0) return;
  // A team without a leader: its first human leads, and its first member too.
  for (const int32_t n : {members([&](int32_t m) { return !q3_is_bot(g.ents[m]); }),
                          members([](int32_t) { return true; })})
    if (n >= 0) g.clients[n].sess.team_leader = true;
}

}  // namespace shooters_edge::server
