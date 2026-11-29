// engine/server/match: the lobby before the match on its own, no game under it. Seats take the
// smaller team; everyone ready starts the countdown and a break stops it; only the leader starts
// it early; the countdown runs out once into the match and the map change brings warmup back;
// every refusal names what to do instead; a session of acts on the server's clock replays to the
// same phases and lines; with `humans` bots alone wait, and a player leads before a bot; nobody
// starts with too few seated; a player waits on the lobby's screen until he joins the warmup, and
// a dedicated server's players are in it as they join. The idle kick drops the unready once half
// are ready; prewar holds fire and jumps; each team needs its size to start; the match locks.
//
// ge:summary Test: the engine's lobby before the match: teams, ready, countdown, match, warmup
// ge:keywords test lobby match-phases warmup countdown ready break leader lobby_due lobby_back
// ge:keywords intermission lobby_end lobby_next_due
// ge:keywords humans bots-alone warmup-join sitout too-few lobby_on_map sv_idlekick sv_prewar
// ge:keywords sv_teamsize_min sv_lockjoin lobby_tick lobby_may_fire lobby_may_play
// ge:skill net testing
#include <string>

#include "check.hpp"
#include "server/match.hpp"

using namespace ge::server;

namespace {

bool said(const Lobby& l, const std::string& part) {
  for (const std::string& line : l.said)
    if (line.find(part) != std::string::npos) return true;
  return false;
}

// Four seats, two of them bots, through every phase; the phases and lines folded into a digest.
uint64_t session() {
  Lobby l;
  l.settings.min_players = 2;
  l.settings.countdown_s = 3;
  uint64_t h = 1469598103934665603ull;
  const auto fold = [&h](uint64_t v) { h = (h ^ v) * 1099511628211ull; };
  double now = 0;
  lobby_join(l, 0, "host", false, now);
  lobby_join(l, 1, "bot1", true, now);
  lobby_join(l, 2, "bot2", true, now);
  lobby_join(l, 3, "guest", false, now);
  for (int step = 0; step < 400; step++) {
    now = step * 0.05;
    if (step == 20) lobby_command(l, 3, "ready", now);
    if (step == 30) lobby_command(l, 0, "ready", now);
    if (step == 40) lobby_command(l, 3, "break", now);
    if (step == 50) lobby_command(l, 3, "team switch", now);
    if (step == 60) lobby_command(l, 3, "ready", now);
    if (step == 200) lobby_back(l);
    if (step == 210) lobby_command(l, 0, "start", now);
    lobby_due(l, now);
    fold(static_cast<uint64_t>(l.phase));
    fold(static_cast<uint64_t>(lobby_seconds_left(l, now)));
  }
  for (const std::string& line : l.said)
    for (char ch : line) fold(static_cast<uint8_t>(ch));
  fold(static_cast<uint64_t>(l.matches));
  return h;
}

}  // namespace

TEST(server_match_seats_take_the_smaller_team) {
  Lobby l;
  lobby_join(l, 0, "host", false, 0);
  lobby_join(l, 1, "bot", true, 0);
  lobby_join(l, 2, "guest", false, 0);
  CHECK(l.seats[0].team == Team::red);
  CHECK(l.seats[1].team == Team::blue);
  CHECK(l.seats[2].team == Team::red);
  CHECK(l.seats[1].ready);  // a bot is ready as it joins
  CHECK(lobby_smaller_team(l) == Team::blue);
  CHECK(lobby_team(l, 2, Team::blue, 0) == LobbyWhy::ok);
  CHECK(lobby_team(l, 2, Team::blue, 0) == LobbyWhy::same);
  CHECK(lobby_seated(l) == 3);
  CHECK(lobby_leader(l) == 0);
  // A match in teams names the seat's team; a match of each for their own does not.
  l.settings.teams = true;
  l.said.clear();
  lobby_join(l, 3, "fourth", true, 0);
  CHECK(!l.said.empty() && l.said.front().starts_with("fourth joins team "));
  Lobby ffa;
  lobby_join(ffa, 0, "bot1", true, 0);
  CHECK(!ffa.said.empty() && ffa.said.front() == "bot1 joins, ready");
}

TEST(server_match_ready_counts_down_into_the_match_and_back) {
  Lobby l;
  l.settings.countdown_s = 2;
  lobby_join(l, 0, "host", false, 0);
  lobby_join(l, 1, "bot", true, 0);
  CHECK(l.phase == LobbyPhase::warmup);
  CHECK(lobby_ready(l, 0, true, 1) == LobbyWhy::ok);
  CHECK(l.phase == LobbyPhase::countdown);
  CHECK(lobby_seconds_left(l, 1.5) == 2);
  CHECK(lobby_command(l, 0, "break", 1.5));  // a break stops it
  CHECK(l.phase == LobbyPhase::warmup);
  CHECK(l.stopped == 1);
  CHECK(lobby_command(l, 0, "ready", 2));
  CHECK(!lobby_due(l, 3.9));
  CHECK(lobby_due(l, 4.0));
  CHECK(!lobby_due(l, 4.1));  // once
  CHECK(l.phase == LobbyPhase::match);
  CHECK(l.matches == 1);
  CHECK(lobby_ready(l, 0, false, 5) == LobbyWhy::in_match);
  CHECK(said(l, "The lobby comes back when the map changes."));
  lobby_back(l);
  CHECK(l.phase == LobbyPhase::warmup);
  CHECK(!l.seats[0].ready);
  CHECK(l.seats[1].ready);
}

TEST(server_match_the_intermission_keeps_the_scores_up_before_the_next_map) {
  Lobby l;
  l.settings.countdown_s = 1;
  l.settings.intermission_s = 3;
  lobby_join(l, 0, "host", false, 0);
  lobby_end(l, 0.5);  // not in a match: nothing
  CHECK(l.phase == LobbyPhase::warmup);
  CHECK(lobby_command(l, 0, "ready", 1));
  CHECK(lobby_due(l, 2));
  lobby_end(l, 10);
  CHECK(l.phase == LobbyPhase::intermission);
  CHECK(said(l, "the match is over: the next map in 3 s"));
  CHECK(lobby_seconds_left(l, 11.5) == 2);
  CHECK(lobby_on_map(l, 0));
  CHECK(lobby_ready(l, 0, false, 11) == LobbyWhy::in_match);  // the lobby waits, as in the match
  CHECK(!lobby_next_due(l, 12.9));
  CHECK(lobby_next_due(l, 13));
  CHECK(!lobby_next_due(l, 13.1));  // once
  lobby_back(l);
  CHECK(l.phase == LobbyPhase::warmup);
  Lobby none;  // 0 s: over at once
  lobby_join(none, 0, "host", false, 0);
  CHECK(lobby_command(none, 0, "start", 0));
  CHECK(lobby_due(none, 5));
  lobby_end(none, 6);
  CHECK(said(none, "the match is over"));
  CHECK(lobby_next_due(none, 6));
}

TEST(server_match_only_the_leader_starts_and_too_few_wait) {
  Lobby l;
  l.settings.min_players = 3;
  lobby_join(l, 0, "host", false, 0);
  lobby_join(l, 1, "guest", false, 0);
  CHECK(lobby_ready(l, 0, true, 0) == LobbyWhy::ok);
  CHECK(lobby_ready(l, 1, true, 0) == LobbyWhy::ok);
  CHECK(l.phase == LobbyPhase::warmup);  // two of the three it waits for
  CHECK(lobby_start(l, 1, 0) == LobbyWhy::not_leader);
  CHECK(said(l, "Type \"ready\""));
  CHECK(lobby_start(l, 0, 0) == LobbyWhy::too_few);  // the leader never starts with too few
  CHECK(said(l, "2 seated, 3 needed"));
  lobby_join(l, 2, "bot", true, 0);         // a bot counts
  CHECK(l.phase == LobbyPhase::countdown);  // and everyone is ready now
  CHECK(lobby_command(l, 2, "break", 0));
  CHECK(lobby_start(l, 0, 0) == LobbyWhy::ok);  // whoever is ready
  CHECK(l.phase == LobbyPhase::countdown);
  CHECK(!lobby_command(l, 0, "fraglimit 20", 0));  // not the lobby's
  CHECK(lobby_command(l, 0, "team purple", 0));
  CHECK(said(l, "Use team red, team blue"));
}

TEST(server_match_bots_alone_wait_for_a_player_who_leads) {
  Lobby l;
  l.settings.humans = 1;
  lobby_join(l, 1, "bot1", true, 0);
  lobby_join(l, 2, "bot2", true, 0);
  CHECK(l.phase == LobbyPhase::warmup);  // every seat ready, but nobody to play against
  CHECK(lobby_humans(l) == 0);
  lobby_join(l, 3, "guest", false, 1);
  CHECK(lobby_leader(l) == 3);  // the player, not the lowest bot
  CHECK(lobby_ready(l, 3, true, 2) == LobbyWhy::ok);
  CHECK(l.phase == LobbyPhase::countdown);
  lobby_leave(l, 3, 3);
  CHECK(l.phase == LobbyPhase::warmup);
  CHECK(said(l, "no player left"));
  CHECK(lobby_leader(l) == 1);  // bots alone: the lowest seat
}

TEST(server_match_a_session_replays) { CHECK(session() == session()); }

TEST(server_match_players_wait_in_the_lobby_until_they_join_the_warmup) {
  Lobby l;
  l.settings.warm_on_join = false;
  l.settings.min_players = 2;
  l.settings.countdown_s = 1;
  lobby_join(l, 0, "host", false, 0);
  lobby_join(l, 1, "bot", true, 0);
  CHECK(!l.seats[0].warm);  // on the lobby's screen
  CHECK(l.seats[1].warm);   // a bot is in the warmup as it joins
  CHECK(!lobby_on_map(l, 0));
  CHECK(lobby_on_map(l, 1));
  CHECK(lobby_warm_count(l) == 1);
  CHECK(lobby_command(l, 0, "warmup", 0));
  CHECK(lobby_on_map(l, 0));
  CHECK(lobby_warmup(l, 0, true, 0) == LobbyWhy::same);
  CHECK(lobby_command(l, 0, "togglewarmup", 0));  // F4 on the map: back to the lobby
  CHECK(!lobby_on_map(l, 0));
  CHECK(said(l, "host goes back to the lobby"));
  // Ready from the lobby's screen: the match puts every seat on the map.
  CHECK(lobby_ready(l, 0, true, 1) == LobbyWhy::ok);
  CHECK(lobby_due(l, 2));
  CHECK(lobby_on_map(l, 0));
  CHECK(lobby_warmup(l, 0, true, 2) == LobbyWhy::in_match);
  lobby_back(l);  // the next map: the player on the lobby's screen again, the bot warm
  CHECK(!lobby_on_map(l, 0));
  CHECK(lobby_on_map(l, 1));
  CHECK(lobby_command(l, 5, "warmup", 3));  // nobody there
  CHECK(said(l, "warmup: not in the game"));
}

TEST(server_match_a_dedicated_servers_players_are_warm_as_they_join) {
  Lobby l;  // warm_on_join: no lobby's screen to wait on
  lobby_join(l, 3, "guest", false, 0);
  CHECK(lobby_on_map(l, 3));
  CHECK(lobby_warmup(l, 3, false, 0) == LobbyWhy::no_screen);
  CHECK(lobby_on_map(l, 3));
  lobby_back(l);
  CHECK(l.seats[3].warm);
}

TEST(the_idle_kick_counts_down_the_unready_and_starts_the_match) {
  Lobby l;
  l.settings.idle_kick_s = 10;
  l.settings.countdown_s = 3;
  for (int i = 0; i < 4; i++) lobby_join(l, i, "p" + std::to_string(i), false, 0);
  lobby_tick(l, 0);
  CHECK(l.idle_ends == 0);  // nobody ready
  lobby_ready(l, 0, true, 1);
  lobby_ready(l, 1, true, 1);
  l.said.clear();
  l.notes.clear();
  lobby_tick(l, 1);  // half are ready: 10 s for the rest
  CHECK(l.idle_ends == 11);
  CHECK(said(l, "the rest have 10 seconds"));
  lobby_tick(l, 1.5);  // 10 s left: told
  CHECK(said(l, "p2, 10 seconds to get ready."));
  l.said.clear();
  lobby_tick(l, 3);  // 8 s: not a multiple of five, quiet
  CHECK(l.said.empty());
  lobby_tick(l, 7.5);  // 4 s
  CHECK(said(l, "p3, 4 seconds to get ready."));
  lobby_tick(l, 11);
  CHECK(said(l, "p2 was kicked for not getting ready."));
  CHECK(said(l, "p3 was kicked for not getting ready."));
  int kicked = 0;
  for (const LobbyNote& n : l.notes) kicked += n.kind == LobbyNoteKind::kicked ? 1 : 0;
  CHECK(kicked == 2);
  CHECK(lobby_seated(l) == 2);
  CHECK(l.phase == LobbyPhase::countdown);  // the ready two count down
}

TEST(the_idle_kick_stops_when_fewer_than_half_are_ready) {
  Lobby l;
  l.settings.idle_kick_s = 10;
  for (int i = 0; i < 2; i++) lobby_join(l, i, "p" + std::to_string(i), false, 0);
  lobby_ready(l, 0, true, 0);
  lobby_tick(l, 0);
  CHECK(l.idle_ends == 10);
  lobby_ready(l, 0, false, 2);
  l.said.clear();
  lobby_tick(l, 2);
  CHECK(l.idle_ends == 0);
  CHECK(said(l, "nobody will be kicked"));
  Lobby bots;  // never with bots seated
  bots.settings.idle_kick_s = 10;
  lobby_join(bots, 0, "p", false, 0);
  lobby_join(bots, 1, "q", false, 0);
  lobby_join(bots, 2, "bot", true, 0);
  lobby_ready(bots, 0, true, 0);
  lobby_ready(bots, 1, true, 0);
  lobby_tick(bots, 0);
  CHECK(bots.idle_ends == 0);
}

TEST(prewar_holds_fire_and_jumps_before_the_match) {
  Lobby l;
  lobby_join(l, 0, "a", false, 0);
  lobby_join(l, 1, "b", false, 0);
  CHECK(lobby_may_fire(l, 0) && lobby_may_jump(l, 0));  // 1: free
  l.settings.prewar = 0;
  CHECK(!lobby_may_fire(l, 0) && lobby_may_jump(l, 0));
  l.settings.prewar = 2;
  lobby_ready(l, 0, true, 0);
  CHECK(lobby_may_fire(l, 0) && lobby_may_jump(l, 0));
  CHECK(!lobby_may_fire(l, 1) && !lobby_may_jump(l, 1));
  lobby_ready(l, 1, true, 0);  // the countdown: nobody fires
  CHECK(l.phase == LobbyPhase::countdown);
  CHECK(!lobby_may_fire(l, 0) && lobby_may_jump(l, 0));
  CHECK(lobby_due(l, 100));
  CHECK(lobby_may_fire(l, 1) && lobby_may_jump(l, 1));
}

TEST(each_team_needs_its_size_to_start_and_the_match_locks) {
  Lobby l;
  l.settings.teams = true;
  l.settings.team_size_min = 2;
  l.settings.countdown_s = 1;
  for (int i = 0; i < 3; i++) lobby_join(l, i, "p" + std::to_string(i), false, 0);
  CHECK(lobby_start(l, 0, 0) == LobbyWhy::team_small);
  for (int i = 0; i < 3; i++) lobby_ready(l, i, true, 0);
  CHECK(l.phase == LobbyPhase::warmup);
  CHECK(said(l, "Each team needs at least 2 players"));
  lobby_join(l, 3, "p3", false, 0);
  lobby_ready(l, 3, true, 0);
  CHECK(l.phase == LobbyPhase::countdown);
  CHECK(lobby_due(l, 1));
  CHECK(lobby_may_play(l, "newcomer") == LobbyWhy::ok);  // 0: anyone
  l.settings.lock_join = 1;
  CHECK(lobby_may_play(l, "newcomer") == LobbyWhy::locked);
  CHECK(lobby_may_play(l, "p2") == LobbyWhy::ok);  // back after a drop
  l.settings.lock_join = 2;
  CHECK(lobby_may_play(l, "p2") == LobbyWhy::locked);
}
