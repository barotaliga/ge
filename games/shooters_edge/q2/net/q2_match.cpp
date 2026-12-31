// Our Quake II server's match (q2_match.hpp states it).
//
// ge:summary Our Quake II server's match: seats, the lobby's words, timeouts, overtime, the hold,
// ge:summary teams and captains, the referee, the teams' scores and the stats words
// ge:keywords q2_match_frame q2_match_open q2-lobby q2-timeout q2-overtime prewar lock
// ge:keywords q2-teams q2-referee q2-stats team-skins team-score q2-coach coach-chat
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_match_test.cpp
#include "shooters_edge/q2/net/q2_match.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "core/num.hpp"
#include "core/num_text.hpp"
#include "server/overtime.hpp"
#include "server/standby.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"
#include "shooters_edge/q2/server/q2_spectate.hpp"
#include "shooters_edge/server/chat_rules.hpp"

namespace shooters_edge::net {

namespace gs = ge::server;

namespace {

constexpr int kSlots = 32;

double rules_time(const Q2Match& m) { return (*m.rules)->sv.time; }

// A client on the map as a player: in the game, and not watching.
bool playing(const Q2Match& m, int i) {
  const Q2NetClient& c = m.net->clients[i];
  const sv::ClientInfo& r = (*m.rules)->clients[i];
  return c.stage == Q2Slot::active && r.active && !r.spectator;
}

void say(Q2Match& m, int to, const std::string& line) {
  const std::string text = line.ends_with('\n') ? line : line + "\n";
  for (int i = 0; i < kSlots && i < sh::kMaxClients; i++)
    if ((to < 0 || to == i) && q2_told(*m.net, i)) q2_net_print(*m.net, i, text);
}

double number(const Q2Match& m, const char* name) {
  const ge::console::Cvar* c = (*m.rules)->cvars.find(name);
  return c != nullptr ? c->number : 0;
}

std::string text(const Q2Match& m, const char* name) {
  const ge::console::Cvar* c = (*m.rules)->cvars.find(name);
  return c != nullptr ? c->value : std::string();
}

bool in_match(const Q2Match& m) { return !m.on || m.lobby.phase == gs::LobbyPhase::match; }

size_t team_index(gs::Team t) { return t == gs::Team::blue ? 1 : 0; }

// Capture the flag: the rules' sides are the lobby's teams.
bool flags_played(const Q2Match& m) {
  const sv::Q2Server* game = sv::q2_of(*m.rules);
  return game != nullptr && sv::ctf_on(*game);
}
gs::Team team_of_side(sv::CtfSide side) {
  return side == sv::CtfSide::red    ? gs::Team::red
         : side == sv::CtfSide::blue ? gs::Team::blue
                                     : gs::Team::none;
}
sv::CtfSide side_of_team(gs::Team team) {
  return team == gs::Team::red    ? sv::CtfSide::red
         : team == gs::Team::blue ? sv::CtfSide::blue
                                  : sv::CtfSide::none;
}

gs::Team seat_team(const Q2Match& m, int i) {
  const gs::LobbySeat& s = m.lobby.seats[static_cast<size_t>(i)];
  return s.used ? s.team : gs::Team::none;
}

// Every slot's name ("" a free one), for the words that name a player.
// A slot's name: its client's, or for a seat the rules made themselves (a bot) its user info's.
std::string seat_name(const Q2Match& m, int i) {
  if (m.net->clients[i].stage == Q2Slot::active) return m.net->clients[i].name;
  const sv::ClientInfo& r = (*m.rules)->clients[i];
  if (!r.active) return {};
  for (const auto& [k, v] : r.userinfo)
    if (k == "name") return v;
  return {};
}

std::array<std::string, gs::kLobbySeats> names(const Q2Match& m) {
  std::array<std::string, gs::kLobbySeats> out{};
  for (int i = 0; i < kSlots && i < sh::kMaxClients; i++)
    out[static_cast<size_t>(i)] = seat_name(m, i);
  return out;
}

void log_line(Q2Match& m, const std::string& line) {
  if (m.net->log.size() < 512) m.net->log.push_back(line);
}

// Lines a book left for the game: -1 everyone, -2 the server's log, else that slot.
void say_book(Q2Match& m, std::vector<std::string>& said, std::vector<int>& to) {
  for (size_t i = 0; i < said.size(); i++) {
    if (to[i] == -2)
      log_line(m, said[i]);
    else
      say(m, to[i], said[i]);
  }
  said.clear();
  to.clear();
}

// The lobby's words as the rules' events would carry them, printed: a print or a centre print to
// the slots it names (bit 0 the first slot).
void announce_turn(Q2Match& m) {
  sv::MatchLook look;
  look.deathmatch = static_cast<int>(number(m, "deathmatch"));
  look.timelimit = static_cast<int>(number(m, "timelimit"));
  look.fraglimit = static_cast<int>(number(m, "fraglimit"));
  if (m.hold.held) {  // the warmup holds them at 0: the match's are the kept ones
    look = sv::match_look(look, {"timelimit " + m.hold.timelimit, "fraglimit " + m.hold.fraglimit});
  }
  sv::RulesCommon& now = **m.rules;
  sv::announce(m.announcer, m.lobby, now.localinfo, look, now.sv.time);
  sv::announce_phase(now.localinfo, m.lobby.phase);
  for (const sv::NetEvent& e : m.announcer.pending) {
    if (e.kind != sv::EventKind::print && e.kind != sv::EventKind::centerprint) continue;
    for (int i = 0; i < kSlots && i < sh::kMaxClients; i++)
      if (((e.to >> i) & 1u) != 0 && q2_told(*m.net, i))
        q2_net_print(*m.net, i, e.text.ends_with('\n') ? e.text : e.text + "\n");
  }
  m.announcer.pending.clear();
}

// Every slot's place in the lobby kept to the clients: a player seated, one gone freed, a newcomer
// to a match closed to him held on the sidelines.
void seats_turn(Q2Match& m) {
  sv::Q2Server* game = sv::q2_of(*m.rules);
  const double t = rules_time(m);
  for (int i = 0; i < kSlots && i < sh::kMaxClients && i < gs::kLobbySeats; i++) {
    const auto k = static_cast<size_t>(i);
    const Q2NetClient& c = m.net->clients[i];
    gs::LobbySeat& seat = m.lobby.seats[k];
    const bool here = c.stage == Q2Slot::active;
    if (seat.used && (!here || m.seat_id[k] != c.userid || !playing(m, i))) {
      if (seat.team != gs::Team::none) m.team_left[team_index(seat.team)] += m.frags_seen[k];
      m.frags_seen[k] = 0;
      gs::lobby_leave(m.lobby, i, t);
      m.seat_id[k] = 0;
      m.deaths_left += m.deaths[k];
      m.deaths[k] = 0;
    }
    const uint32_t bit = 1u << i;
    if (!here && (m.held_out & bit) != 0) m.held_out &= ~bit;
    if (!here) {
      m.joining[k] = 0;
      gs::referee_left(m.referee, i);
    }
    if (!here || seat.used || !playing(m, i)) continue;
    if (m.on && m.joining[k] == 0) {  // an invite or a pick lets a player past the lock
      const std::string why = sv::lock_refusal(m.lobby, c.name);
      if (!why.empty()) {
        if ((m.held_out & bit) == 0) say(m, i, why);
        m.held_out |= bit;
        if (game != nullptr) sv::spectate_hold(*game, i, true);
        continue;
      }
    }
    gs::lobby_join(m.lobby, i, c.name, false, t);
    if (m.joining[k] != 0) gs::teams_seat(m.teams, m.lobby, i, static_cast<gs::Team>(m.joining[k]));
    m.joining[k] = 0;
    m.seat_id[k] = c.userid;
    if (game != nullptr) m.died_seen[k] = game->players[i].died_at;
  }
  // The rules' own flags follow the match's (a new map's rules start with none).
  if (game != nullptr && game->held_out != m.held_out)
    for (int i = 0; i < kSlots && i < sh::kMaxClients; i++) {
      const bool want = ((m.held_out >> i) & 1u) != 0;
      if (want != (((game->held_out >> i) & 1u) != 0)) sv::spectate_hold(*game, i, want);
    }
}

// The deaths the rules scored since the last frame, and the score a two-player match keeps.
gs::MatchScore score_turn(Q2Match& m, int64_t& deaths) {
  deaths = m.deaths_left;
  std::vector<gs::ScoredPlayer> players;
  sv::Q2Server* game = sv::q2_of(*m.rules);
  if (game == nullptr) return {};
  const bool flags = m.teams_on && sv::ctf_on(*game);  // the captures decide, not the frags
  for (int i = 0; i < kSlots && i < sh::kMaxClients && i < gs::kLobbySeats; i++) {
    const auto k = static_cast<size_t>(i);
    if (!m.lobby.seats[k].used) continue;
    const sv::Q2Player& p = game->players[i];
    if (p.died_at != m.died_seen[k]) {
      m.died_seen[k] = p.died_at;
      m.deaths[k]++;
    }
    deaths += m.deaths[k];
    m.frags_seen[k] = static_cast<int64_t>(p.frags);
    const gs::Team team = m.lobby.seats[k].team;
    players.push_back({m.teams_on ? gs::team_name(team) : m.lobby.seats[k].name,
                       flags ? 0 : static_cast<int64_t>(p.frags), true});
  }
  if (m.teams_on)  // the captures, or the frags of those who left: they still count
    for (const gs::Team team : {gs::Team::red, gs::Team::blue})
      players.push_back(
          {gs::team_name(team),
           flags ? int64_t{game->ctf.captures[team_index(team)]} : m.team_left[team_index(team)],
           false});
  return gs::match_score(players, m.teams_on);
}

// Each team's score: its captures where flags are played for, else its players' frags, those who
// left included.
std::array<int64_t, 2> team_scores(const Q2Match& m) {
  if (flags_played(m)) {
    const auto& c = sv::q2_of(*m.rules)->ctf.captures;
    return {int64_t{c[team_index(gs::Team::red)]}, int64_t{c[team_index(gs::Team::blue)]}};
  }
  std::array<int64_t, 2> out = m.team_left;
  for (int i = 0; i < kSlots && i < gs::kLobbySeats; i++)
    if (const gs::Team team = seat_team(m, i); team != gs::Team::none)
      out[team_index(team)] += m.frags_seen[static_cast<size_t>(i)];
  return out;
}

// The match's end in words, for a team match: who won, by how much.
void say_result(Q2Match& m) {
  if (!m.teams_on) return;
  const std::array<int64_t, 2> s = team_scores(m);
  say(m, -1,
      sv::team_result(gs::teams_name(m.teams, gs::Team::red), s[0],
                      gs::teams_name(m.teams, gs::Team::blue), s[1]));
}

// The stats as a match's report (the shared lines read one): a player for each slot counted, his
// score his kills less his suicides and team kills, his team while the teams are on.
ge::net::MatchReport stats_report(const Q2Match& m, const std::array<sv::Q2SlotStats, 32>& table,
                                  const std::array<std::string, 32>& who,
                                  std::vector<int>* slots = nullptr) {
  const sv::StatsGame& g = sv::q2_stats_game();
  ge::net::MatchReport r;
  for (int k = 0; k < sv::stats_columns(g); k++) r.columns.push_back(sv::stats_column_name(g, k));
  std::vector<const sv::PlayerStats*> stats;
  for (int i = 0; i < kSlots; i++) {
    const sv::Q2SlotStats& t = table[static_cast<size_t>(i)];
    const sv::ClientInfo& c = (*m.rules)->clients[i];  // a report: all who played, bots too
    const bool in = t.counted || (slots != nullptr && c.active && !c.spectator);
    if (!in || who[static_cast<size_t>(i)].empty()) continue;
    ge::net::ReportPlayer p;
    p.name = who[static_cast<size_t>(i)];
    if (m.teams_on && seat_team(m, i) != gs::Team::none)
      p.team = gs::teams_name(m.teams, seat_team(m, i));
    p.score = p.frags = t.kills - t.suicides - t.team_kills;
    p.deaths = t.deaths;
    p.suicides = t.suicides;
    p.team_kills = t.team_kills;
    p.columns = sv::stats_row(g, t.tally);
    r.players.push_back(std::move(p));
    stats.push_back(&t.tally);
    if (slots != nullptr) slots->push_back(i);
  }
  sv::stats_rivals(r, stats);
  return r;
}

// The match's stats kept as the last match's, with the names they were counted under.
bool keep_stats(Q2Match& m) {
  const sv::Q2Server* game = sv::q2_of(*m.rules);
  if (game == nullptr) return false;
  m.last_stats = game->stats.slot;
  for (int i = 0; i < kSlots && i < sh::kMaxClients; i++)
    m.last_names[static_cast<size_t>(i)] = seat_name(m, i);
  m.has_last = true;
  return true;
}

// Capture the flag: each seat's team follows its player's side, and the player the team the lobby
// gave him (a shuffle, a captain's pick), whichever moved last.
void sides_turn(Q2Match& m) {
  sv::Q2Server& game = *sv::q2_of(*m.rules);
  for (int i = 0; i < kSlots && i < sh::kMaxClients && i < gs::kLobbySeats; i++) {
    const auto k = static_cast<size_t>(i);
    gs::LobbySeat& seat = m.lobby.seats[k];
    const sv::CtfSide side = sv::ctf_side(game, i);
    if (seat.used && side == m.sides_seen[k] && seat.team != gs::Team::none &&
        seat.team != team_of_side(side))
      sv::ctf_join(game, i, side_of_team(seat.team));
    m.sides_seen[k] = sv::ctf_side(game, i);
    if (seat.used) seat.team = team_of_side(m.sides_seen[k]);
  }
}

// The teams as the server's settings and the dmflags say: on or off, names, sizes, looks worn.
void teams_turn(Q2Match& m) {
  const auto flags = static_cast<int64_t>(number(m, "dmflags"));
  const bool for_flags = m.on && flags_played(m);
  m.teams_on = for_flags || (m.on && (flags & (64 | 128)) != 0);
  m.lobby.settings.teams = m.teams_on;
  gs::TeamsSettings& ts = m.teams.settings;
  if (for_flags) {  // the sides' own names; the settings' come back with another game
    for (const sv::CtfSide side : sv::kCtfSides)
      ts.names[team_index(team_of_side(side))] = sv::ctf_name(side);
    m.team_names_set.fill({});
  }
  for (size_t i = 0; i < 2 && !for_flags; i++) {  // a setting changed wins over a captain's name
    const std::string set = text(m, i == 0 ? "g_team_a_name" : "g_team_b_name").substr(0, 15);
    if (set != m.team_names_set[i]) {
      m.team_names_set[i] = set;
      if (!set.empty()) ts.names[i] = set;
    }
  }
  ts.max_per_team = static_cast<int>(number(m, "g_max_players_per_team"));
  ts.allow_pick = number(m, "g_tdm_allow_pick") != 0;
  ts.names_locked = number(m, "g_locked_names") != 0;
  if (!m.teams_on) return;
  if (for_flags) sides_turn(m);
  gs::teams_tick(m.teams, m.lobby);
  say_book(m, m.teams.said, m.teams.to);
  if (for_flags) return;  // a side wears its own colour
  const std::string skins[2] = {text(m, "g_team_a_skin"), text(m, "g_team_b_skin")};
  for (int i = 0; i < kSlots && i < sh::kMaxClients; i++) {
    const gs::Team team = seat_team(m, i);
    if (team == gs::Team::none) continue;
    const std::string& want = skins[team_index(team)];
    if (want.empty()) continue;
    std::string now;
    for (const auto& [k, v] : (*m.rules)->clients[i].userinfo)
      if (k == "skin") now = v;
    if (now != want) m.rules->user_info(i, "skin", want);
  }
}

// What the teams' book asked: a spectator put on a team, a player taken off his.
void team_moves(Q2Match& m) {
  for (const gs::TeamMove& mv : m.teams.moves) {
    if (mv.slot < 0 || mv.slot >= kSlots) continue;
    const uint32_t bit = 1u << mv.slot;
    sv::Q2Server* game = sv::q2_of(*m.rules);
    if (mv.team == gs::Team::none) {
      m.rules->user_info(mv.slot, "spectator", "1");
      continue;
    }
    m.joining[static_cast<size_t>(mv.slot)] = static_cast<int8_t>(mv.team);
    m.held_out &= ~bit;
    if (game != nullptr) sv::spectate_hold(*game, mv.slot, false);
    m.rules->user_info(mv.slot, "spectator", "0");
    if (flags_played(m)) sv::ctf_join(*game, mv.slot, side_of_team(mv.team));
  }
  m.teams.moves.clear();
}

void timeout_turn(Q2Match& m) {
  gs::TimeoutBook& b = m.timeout;
  for (size_t i = 0; i < b.said.size(); i++) say(m, b.to[i], b.said[i]);
  b.said.clear();
  b.to.clear();
  sv::timeout_hold(b, *m.rules, m.timeout_held);
}

// Quake II's match words for a timeout: one word calls it and, from the side that called it, ends
// it.
std::string timeout_word(const Q2Match& m, int slot, const std::string& line) {
  if (line != "time" && line != "calltime" && line != "ctime" && line != "hold") return line;
  return m.timeout.phase != gs::TimeoutPhase::none && m.timeout.caller == slot ? "timein"
                                                                               : "timeout";
}

// What the referee asked, done; his words said.
void referee_turn(Q2Match& m) {
  say_book(m, m.referee.said, m.referee.to);
  sv::RulesCommon& rules = **m.rules;
  for (const gs::RefereeAct& a : m.referee.acts) {
    switch (a.kind) {
      case gs::RefereeActKind::end_match:
        m.overtime.over = true;  // no overtime after this
        m.rules->console("timelimit " + ge::core::num::to_string(rules.sv.time / 60));
        break;
      case gs::RefereeActKind::time_limit:
        if (m.hold.held)  // the warmup holds the limit: the match gets this one
          m.hold.timelimit = ge::core::num::to_string(a.value);
        else
          m.rules->console("timelimit " + ge::core::num::to_string(a.value));
        break;
      case gs::RefereeActKind::change_map:
        rules.pending_map = a.text;
        rules.pending_change = sv::MapChange::change_level;
        break;
      case gs::RefereeActKind::ban: {
        const ge::net::Address& at = m.net->clients[a.slot].address;
        uint8_t ip[4] = {};
        if (at.family == ge::net::Family::sim)
          ge::net::sim_to_ipv4(at, ip);
        else if (at.family == ge::net::Family::ipv4)
          std::copy(at.bytes, at.bytes + 4, ip);
        if (at.family == ge::net::Family::sim || at.family == ge::net::Family::ipv4) {
          const int64_t now = m.net->cfg.unix_time ? m.net->cfg.unix_time() : 0;
          std::string out;
          gs::ban_command(m.net->bans,
                          "addip " + std::to_string(ip[0]) + "." + std::to_string(ip[1]) + "." +
                              std::to_string(ip[2]) + "." + std::to_string(ip[3]) + " ban +" +
                              std::to_string(static_cast<int64_t>(a.value * 60)),
                          now, out);
        }
        q2_net_drop(*m.net, a.slot, "was banned by the referee");
        break;
      }
      case gs::RefereeActKind::kick:
        q2_net_drop(*m.net, a.slot, "was kicked by the referee");
        break;
      case gs::RefereeActKind::shuffle:
        if (!m.teams_on || m.lobby.phase != gs::LobbyPhase::warmup) {
          say(m, -1, "The teams are shuffled only in a team match's warmup.");
          break;
        }
        gs::teams_shuffle(m.teams, m.lobby,
                          static_cast<uint64_t>(rules.sv.time * 1000) + uint64_t(m.lobby.matches));
        say_book(m, m.teams.said, m.teams.to);
        break;
      case gs::RefereeActKind::ready_all:
        for (int i = 0; i < kSlots && i < gs::kLobbySeats; i++)
          if (m.lobby.seats[static_cast<size_t>(i)].used)
            gs::lobby_ready(m.lobby, i, a.value != 0, rules.sv.time);
        announce_turn(m);
        break;
    }
  }
  m.referee.acts.clear();
}

// The stats words (server/match_stats.hpp `stats_words`): the match so far and the last match's.
bool stats_word(Q2Match& m, int slot, const std::string& line) {
  const sv::Q2Server* game = sv::q2_of(*m.rules);
  const auto now_names = names(m);
  ge::net::MatchReport now, last;
  sv::StatsAsk ask;
  // The warmup shows the last match's.
  if (game != nullptr && !(m.on && m.lobby.phase != gs::LobbyPhase::match)) {
    now = stats_report(m, game->stats.slot, now_names);
    ask.now = &now;
  }
  if (m.has_last) {
    last = stats_report(m, m.last_stats, m.last_names);
    ask.last = &last;
  }
  ask.me = now_names[static_cast<size_t>(slot)];
  if (m.teams_on && seat_team(m, slot) != gs::Team::none)
    ask.my_team = gs::teams_name(m.teams, seat_team(m, slot));
  ask.teams = {gs::teams_name(m.teams, gs::Team::red), gs::teams_name(m.teams, gs::Team::blue)};
  for (const std::string& n : now_names)
    if (!n.empty()) ask.present.push_back(n);
  std::string out;
  if (!sv::stats_words(sv::q2_stats_game(), line, ask, out)) return false;
  say(m, slot, out);
  return true;
}

// A `say_team` the coaches are in (a coach's, or a player's on a team that has one): the engine's
// chat route with the coach seated on his team (server/chat.hpp), printed here.
bool coach_chat(Q2Match& m, int slot, const std::string& line) {
  if (!m.teams_on || !line.starts_with("say_team ")) return false;
  const gs::Team own = seat_team(m, slot);
  const gs::Team coached = gs::coach_team(m.coaches, slot);
  if (coached == gs::Team::none && (own == gs::Team::none || m.coaches.coach[team_index(own)] < 0))
    return false;
  std::string said = line.substr(9);
  if (said.size() >= 2 && said.front() == '"' && said.back() == '"')
    said = said.substr(1, said.size() - 2);
  if (said.empty()) return true;
  std::array<gs::ChatSeat, sh::kMaxClients> seats;
  for (int i = 0; i < kSlots && i < sh::kMaxClients; i++) {
    gs::ChatSeat& d = seats[static_cast<size_t>(i)];
    d.active = m.net->clients[i].stage == Q2Slot::active;
    if (!d.active) continue;
    d.name = m.net->clients[i].name;
    d.spectator = !playing(m, i);
    const gs::Team coaches = gs::coach_team(m.coaches, i);
    d.coach = coaches != gs::Team::none;
    const gs::Team team = d.coach ? coaches : seat_team(m, i);
    d.team = team != gs::Team::none ? std::string(gs::team_name(team)) : std::to_string(i);
  }
  const gs::ChatLine out = gs::chat_route(seats, slot, true, false, sv::chat_in_match(**m.rules),
                                          gs::chat_settings((*m.rules)->cvars), said);
  for (int i = 0; i < kSlots && i < sh::kMaxClients; i++)
    if (((out.to >> i) & 1u) != 0 && q2_told(*m.net, i)) q2_net_print(*m.net, i, out.text);
  return true;
}

// Each coach's chase camera kept on his team's players: one on another player steps on to the
// next of his team, or ends when the team has none.
void coach_cameras(Q2Match& m) {
  sv::Q2Server* game = sv::q2_of(*m.rules);
  if (game == nullptr) return;
  for (const int c : m.coaches.coach) {
    if (c < 0 || c >= sh::kMaxClients) continue;
    sv::Q2Player& p = game->players[c];
    if (p.chase < 0 || gs::coach_may_follow(m.coaches, m.lobby, c, p.chase)) continue;
    const int next = gs::coach_next_follow(m.coaches, m.lobby, c, p.chase);
    if (next >= 0 && next < sh::kMaxClients && playing(m, next)) {
      p.chase = next;
    } else {
      sv::spectate_stop(*game, c);
      say(m, c, "Your team has no player to follow.");
    }
  }
}

// A setting the standby words read: the limits the warmup holds for the match, else the rules'
// own; NaN for one this server has not got (no cap on the time limit is kept: the words' own).
double standby_number(void* ctx, std::string_view name) {
  const Q2Match& m = *static_cast<const Q2Match*>(ctx);
  if (name == "sv_prewar")
    return m.on ? static_cast<double>(m.lobby.settings.prewar) : std::nan("");
  if (m.hold.held && name == "timelimit") return std::strtod(m.hold.timelimit.c_str(), nullptr);
  if (m.hold.held && name == "fraglimit") return std::strtod(m.hold.fraglimit.c_str(), nullptr);
  const ge::console::Cvar* c = (*m.rules)->cvars.find(name);
  return c != nullptr ? c->number : std::nan("");
}

// `timeup`, `fragsup`, `overtime`, `silence`, `prewar` (server/standby.hpp): the setting stepped
// as the referee's limit is, held for the match in the warmup, and everyone told.
bool standby_words(Q2Match& m, int slot, const std::string& line) {
  gs::StandbyCaller who;
  who.admin = gs::referee_is(m.referee, slot);
  who.in_match = in_match(m);
  gs::StandbyAnswer out;
  if (!gs::standby_command(line, who, {&m, standby_number}, out)) return false;
  for (const gs::StandbyChange& c : out.changes) {
    if (c.name == "sv_prewar")
      m.lobby.settings.prewar = std::atoi(c.value.c_str());
    else if (m.hold.held && c.name == "timelimit")
      m.hold.timelimit = c.value;
    else if (m.hold.held && c.name == "fraglimit")
      m.hold.fraglimit = c.value;
    else
      m.rules->console(c.name + " \"" + c.value + "\"");
  }
  if (!out.everyone.empty()) say(m, -1, out.everyone);
  if (!out.caller.empty()) say(m, slot, out.caller);
  return true;
}

bool hook(void* ctx, int slot, const std::string& line) {
  Q2Match& m = *static_cast<Q2Match*>(ctx);
  if (m.rules != nullptr && slot >= 0 && slot < kSlots && slot < sh::kMaxClients) {
    const Q2NetClient& c = m.net->clients[slot];
    const double t = m.net->now;
    if ((line.starts_with("say ") || line.starts_with("say_team ")) &&
        gs::referee_muted(m.referee, slot, t)) {
      say_book(m, m.referee.said, m.referee.to);
      return true;
    }
    const auto all = names(m);
    const std::string password = text(m, "g_admin_password");
    gs::RefereeCaller ref;
    ref.slot = slot;
    ref.password = password;
    ref.in_match = m.on && m.lobby.phase == gs::LobbyPhase::match;
    ref.names = &all;
    if (gs::referee_command(m.referee, ref, line, t)) {
      referee_turn(m);
      return true;
    }
    if (standby_words(m, slot, line)) return true;
    if (stats_word(m, slot, line)) return true;
    if (line == "pause" && gs::timeout_paused(m.timeout)) {
      say(m, slot, "The game is in a timeout. Type timein to end yours early.");
      return true;
    }
    gs::TimeoutCaller who;
    who.slot = slot;
    who.name = c.name;
    const gs::Team side = seat_team(m, slot);
    const std::string side_name =
        m.teams_on && side != gs::Team::none ? std::string(gs::team_name(side)) : c.name;
    who.side = side_name;
    who.player = playing(m, slot);
    if (gs::timeout_command(m.timeout, who, in_match(m), timeout_word(m, slot, line), m.net->now)) {
      timeout_turn(m);
      return true;
    }
    if (m.on && c.stage == Q2Slot::active) {
      if (coach_chat(m, slot, line)) return true;
      if (m.coaches.candidate >= 0 && line.starts_with("vote ") && line != "vote yes" &&
          line != "vote no") {
        say(m, slot, "A coach election is under way. Call your vote when it ends.");
        return true;
      }
      gs::CoachCaller cc;
      cc.slot = slot;
      cc.admin = gs::referee_is(m.referee, slot);
      cc.spectator = !playing(m, slot);
      cc.vote_open = m.votes != nullptr && m.votes->open;
      cc.names = &all;
      if (gs::coach_command(m.coaches, m.lobby, m.teams, cc, line, m.teams_on, rules_time(m))) {
        say_book(m, m.coaches.said, m.coaches.to);
        return true;
      }
    }
    // A side is picked from the rules, which start him at its base: never the lobby's word.
    if (flags_played(m) && (line == "team" || line.starts_with("team ")))
      return m.prior != nullptr && m.prior(m.prior_ctx, slot, line);
    if (m.teams_on && c.stage == Q2Slot::active) {
      const gs::TeamsCaller tc{slot, gs::referee_is(m.referee, slot), &all};
      if (gs::teams_command(m.teams, m.lobby, tc, line, rules_time(m))) {
        say_book(m, m.teams.said, m.teams.to);
        announce_turn(m);
        team_moves(m);
        return true;
      }
    }
    if (m.on && c.stage == Q2Slot::active) {
      const std::string word =
          line == "unready" || line == "noready" ? std::string("notready") : line;
      if (gs::lobby_command(m.lobby, slot, word, rules_time(m))) {
        announce_turn(m);
        return true;
      }
    }
  }
  return m.prior != nullptr && m.prior(m.prior_ctx, slot, line);
}

// Prewar on a move: fire held, and the jump (the up move) for those the lobby holds.
void move(void* ctx, int slot, sh::MoveCmd& cmd) {
  Q2Match& m = *static_cast<Q2Match*>(ctx);
  if (!m.on || m.rules == nullptr || slot < 0 || slot >= kSlots || slot >= gs::kLobbySeats) return;
  std::string tell;
  cmd.buttons = sv::prewar_buttons(m.lobby, slot, cmd.buttons, rules_time(m),
                                   m.held_told[static_cast<size_t>(slot)], tell, false);
  if (sv::prewar_jump_held(m.lobby, slot) && cmd.up > 0) cmd.up = 0;
  if (!tell.empty()) say(m, slot, tell);
}

}  // namespace

void q2_match_open(Q2Match& m, Q2NetServer& net, sv::RulesRunner& rules,
                   const gs::ServerConfig& c) {
  m.net = &net;
  m.rules = &rules;
  m.on = c.lobby != 0;
  m.lobby.settings.countdown_s = c.countdown_s;
  m.lobby.settings.intermission_s = 0;  // the rules' own scoreboard is the intermission
  m.lobby.settings.humans = 1;
  m.lobby.settings.min_players = 2;
  sv::lobby_rules(m.lobby.settings, c, false);
  m.lobby.settings.idle_kick_s = 0;  // Quake II's sv_idlekick is the idle drop, not the lobby's
  if (!m.on) m.lobby.phase = gs::LobbyPhase::match;
  m.timeout.settings = gs::timeout_settings(c);
  if (rules && rules->cvars.find("sv_overtime") == nullptr) gs::add_overtime_settings(rules->cvars);
  m.prior = net.line_hook;
  m.prior_ctx = net.hook_ctx;
  net.line_hook = hook;
  net.hook_ctx = &m;
  net.move_hook = move;
  net.move_ctx = &m;
}

namespace {
void match_end(Q2Match& m);
}  // namespace

void q2_match_frame(Q2Match& m, const std::string& map, double now) {
  if (m.net == nullptr || m.rules == nullptr || !*m.rules) return;
  m.net->match_status = q2_match_status(m);  // told to our clients (*ge_ext bit 65536)
  m.map = map;
  gs::timeout_tick(m.timeout, now);
  timeout_turn(m);
  sv::RulesCommon& rules = **m.rules;
  if (m.on) {
    seats_turn(m);
    teams_turn(m);
    gs::coach_tick(m.coaches, m.lobby, m.teams, names(m), m.teams_on, rules.sv.time);
    say_book(m, m.coaches.said, m.coaches.to);
    coach_cameras(m);
    if (gs::lobby_due(m.lobby, rules.sv.time) && rules.pending_map.empty()) {
      rules.pending_map = map;  // the match: the map again, every score new
      rules.pending_change = sv::MapChange::restart;
      gs::teams_match_began(m.teams);
      gs::coach_match_began(m.coaches, m.teams);
    }
    gs::lobby_tick(m.lobby, rules.sv.time);
    std::vector<int> kicked;
    for (const gs::LobbyNote& n : m.lobby.notes)
      if (n.kind == gs::LobbyNoteKind::kicked) kicked.push_back(n.slot);
    announce_turn(m);
    for (int slot : kicked) q2_net_drop(*m.net, slot, "was kicked for not getting ready");
    sv::warmup_hold(m.hold, *m.rules, m.lobby.phase == gs::LobbyPhase::match);
  }
  if (sv::Q2Server* game = sv::q2_of(*m.rules); game != nullptr) {  // the stats count in a match
    game->stats.on = m.on ? m.lobby.phase == gs::LobbyPhase::match : number(m, "deathmatch") != 0;
    sv::stats_tick(*game);
    // The rules' limit reached: the intermission is the match's end, said while all still listen.
    if (game->intermission_at > 0 && !m.end_said && game->stats.on) match_end(m);
  }
  int64_t deaths = 0;
  const gs::MatchScore score = score_turn(m, deaths);
  std::vector<std::string> said;
  sv::overtime_step(m.overtime, *m.rules, score, deaths,
                    m.on && m.lobby.phase == gs::LobbyPhase::match && number(m, "deathmatch") != 0,
                    said);
  for (const std::string& line : said) say(m, -1, line);
}

namespace {

// The match just ended as the master keeps it (net/report.hpp): the mode, the map, how long and
// how it ended, the teams and their scores, and each player counted with his account, ping and
// the stats' columns (the server adds its own part). None when nobody was counted.
void make_report(Q2Match& m, const std::string& map) {
  std::vector<int> slots;
  ge::net::MatchReport r = stats_report(m, m.last_stats, m.last_names, &slots);
  if (r.players.empty()) return;
  const int seated = static_cast<int>(r.players.size());
  r.mode = flags_played(m) ? "ctf"
           : m.teams_on    ? (seated <= 4 ? "2on2" : "4on4")
                           : (seated <= 2 ? "1on1" : "ffa");
  r.map = map;
  const double played = (*m.rules)->sv.time;
  r.duration_ms = static_cast<int64_t>(ge::core::num::round(played * 1000));
  int64_t most = 0;
  for (size_t k = 0; k < r.players.size(); k++) {
    ge::net::ReportPlayer& p = r.players[k];
    const auto i = slots[k];
    const sv::ClientInfo& c = (*m.rules)->clients[i];
    p.bot = c.bot;
    if (m.logins != nullptr) p.account = gs::login_account(*m.logins, i);
    p.seconds = static_cast<int64_t>(played);
    if (const sv::Q2Server* game = sv::q2_of(*m.rules); game != nullptr)  // the frags shown
      p.score = p.frags = static_cast<int64_t>(game->players[i].frags);
    const int ping = m.net->clients[i].ping_ms;
    if (ping > 0) p.ping_min = p.ping_avg = p.ping_max = ping;
    most = std::max(most, p.score);
  }
  if (m.teams_on) {
    const std::array<int64_t, 2> score = team_scores(m);
    for (const gs::Team team : {gs::Team::red, gs::Team::blue})
      r.teams.push_back({gs::teams_name(m.teams, team), score[team == gs::Team::red ? 0 : 1], 0});
    std::stable_sort(r.teams.begin(), r.teams.end(),
                     [](const auto& a, const auto& b) { return a.score > b.score; });
  }
  ge::net::report_sort_players(r);  // the best first, the rivals following their places
  // How it ended: a limit reached, else a side gone, else broken off.
  const double fraglimit = number(m, "fraglimit"), timelimit = number(m, "timelimit");
  const bool limit_captured = flags_played(m) && sv::ctf_limit(*sv::q2_of(*m.rules));
  int sides = 0;
  if (m.teams_on) {
    for (const ge::net::ReportTeam& t : r.teams)
      for (const ge::net::ReportPlayer& p : r.players)
        if (p.team == t.name) {
          sides++;
          break;
        }
  } else {
    sides = seated;
  }
  r.ended = ge::net::MatchEnd::broken;
  if ((fraglimit > 0 && double(most) >= fraglimit) ||
      (timelimit > 0 && played >= timelimit * 60 - 0.5) || limit_captured)
    r.ended = ge::net::MatchEnd::limit;
  else if (sides < 2)
    r.ended = ge::net::MatchEnd::forfeit;
  m.report = std::move(r);
  m.report_ready = true;
}

// The match's end, said once: who won, every player's stats, the report for the master. At the
// intermission when the rules reach a limit, else when the map changes under the match.
void match_end(Q2Match& m) {
  m.end_said = true;
  if (number(m, "deathmatch") == 0) return;  // a level left, alone or in coop, is no match's end
  say_result(m);
  if (!keep_stats(m)) return;
  std::vector<int> slots;  // every player on the map, one who never fired or was hit too
  const ge::net::MatchReport r = stats_report(m, m.last_stats, m.last_names, &slots);
  if (!r.players.empty())  // every player's stats, as each classic game shows them
    for (const std::string& line : sv::stats_lines(sv::q2_stats_game(), r)) say(m, -1, line);
  make_report(m, m.map);
}

}  // namespace

void q2_match_map_change(Q2Match& m, bool restart, double now) {
  (void)now;
  if (m.rules == nullptr) return;  // never opened: a server with no network has no match
  const bool match_over = !restart;
  if (match_over) {
    gs::timeout_map_over(m.timeout);
  } else {
    m.timeout.phase = gs::TimeoutPhase::none;
    m.timeout.caller = -1;
  }
  m.timeout_held = false;
  m.deaths.fill(0);
  m.deaths_left = 0;
  m.died_seen.fill(0);  // a new map's rules: deaths counted from there
  const bool ended = m.on && match_over && m.lobby.phase == gs::LobbyPhase::match;
  if ((ended || (!m.on && match_over)) && !m.end_said) match_end(m);
  m.end_said = false;
  m.frags_seen.fill(0);
  m.team_left.fill(0);
  if (!ended) return;
  gs::teams_match_ended(m.teams);
  const double t = (*m.rules)->sv.time;
  gs::lobby_end(m.lobby, t);
  if (gs::lobby_next_due(m.lobby, t)) gs::lobby_back(m.lobby);
  m.held_out = 0;  // the sidelines open with the warmup
}

std::string q2_match_team(const Q2Match& m, int slot) {
  if (!m.teams_on || seat_team(m, slot) == gs::Team::none) return {};
  return gs::teams_name(m.teams, seat_team(m, slot));
}

bool q2_match_report(Q2Match& m, ge::net::MatchReport& out) {
  if (!m.report_ready) return false;
  out = std::move(m.report);
  m.report = {};
  m.report_ready = false;
  return true;
}

std::string q2_match_status(const Q2Match& m) {
  return m.on ? sv::phase_status(m.lobby.phase) : std::string();
}

}  // namespace shooters_edge::net
