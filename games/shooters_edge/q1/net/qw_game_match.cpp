// The QuakeWorld dedicated server, its match (qw_game.hpp): the tally, overtime and the end, a
// map change asked, seats and the host kept in step, the lobby, and the words players type at the
// room and their mates.
//
// ge:summary The QuakeWorld dedicated server: the match's turns, map changes, seats, lobby, room
// ge:summary words
// ge:keywords qw_game tally overtime end-match lobby room-words mate-words referee
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_game_test.cpp
#include "shooters_edge/q1/net/qw_game_internal.hpp"

namespace shooters_edge::net {

using namespace detail::qw_game;

namespace detail::qw_game {

double rule_number(const Game& g, const char* name) {
  const ge::console::Cvar* v = g.rules ? g.rules->cvars.find(name) : nullptr;
  return v ? v->number : 0;
}

// The match's tally after the rules' frame: a deathmatch's players (a lobby's alone; tally.hpp).
void tally(Game& g) {
  std::array<uint64_t, sh::kMaxClients> accounts{};
  if (g.login)
    for (int i = 0; i < sh::kMaxClients; i++) accounts[i] = gs::login_account(g.login->logins, i);
  const bool lobby = g.room && g.settings.lobby != 0;
  const bool counting =
      rule_number(g, "deathmatch") != 0 && (!lobby || g.room->lobby.phase == gs::LobbyPhase::match);
  tally_frame(g.tally, g.rules->world, counting, accounts);
  cheat_watch_frame(g.cheats, g.rules->sv);
  const std::array<sh::AimSpread*, sh::kMaxClients> aims = tally_aims(g.tally);
  sh::aim_spread_frame(g.rules->sv, aims);
  for (int i = 0; i < sh::kMaxClients; i++)
    if (cheat_watch_out(g.cheats, i)) tally_flag(g.tally, i, cheat_watch_verdict(g.cheats, i));
  if (const sv::QcServer* q = sv::qc_of(g.rules))
    stats_frame(g.stats_eyes, tally_stats(g.tally), *q);
}

// Overtime after the tally: a lobby's deathmatch tied at its time limit plays on.
void overtime_turn(Game& g) {
  overtime_frame(g.overtime, g.rules, g.tally, g.qw.get(),
                 g.room && g.settings.lobby != 0 && g.room->lobby.phase == gs::LobbyPhase::match &&
                     rule_number(g, "deathmatch") != 0);
}

// A dedicated server nobody is on goes back to its home map (sv_homemap,
// engine/server/homemap.hpp).
void home_turn(Game& g) {
  if (g.host != nullptr || !g.qw || !g.map) return;
  int people = 0;
  for (const QwClient& c : g.qw->clients) people += c.state != ConnState::free && !c.local ? 1 : 0;
  if (gs::home_due(g.home, g.settings.homemap, g.map->name, people, g.now_s) &&
      g.rules->pending_map.empty()) {
    g.rules->pending_map = g.settings.homemap;
    g.rules->pending_change = sv::MapChange::new_game;
  }
}

// The match is over: its report made, for the core to take.
void end_match(Game& g) {
  TallyFacts f;
  f.teams = rule_number(g, "teamplay") != 0;
  f.mode = match_mode(f.teams, false, g.settings.maxclients);
  f.fraglimit = rule_number(g, "fraglimit");
  f.timelimit = rule_number(g, "timelimit");
  f.stopped = g.rules->map_stopped;
  f.stats = sv::qc_of(g.rules) != nullptr;
  ge::net::MatchReport r;
  if (!tally_end(g.tally, g.rules->world, f, r)) return;
  if (g.qw)
    for (const std::string& line : stats_lines(r)) qw_print_all(*g.qw, line + "\n");
  if (f.stats) g.last_stats = r;
  g.report = std::move(r);
  g.report_ready = true;
}

// The change the mod or the console asked for (`changelevel`, `map`, `restart`). A listen server's
// next map is its window's to read (`ListenHost::asked`, then `change`); a restart is the same map.
void change_if_asked(Game& g) {
  sv::RulesCommon& now = *g.rules;
  const std::string current = g.map->name;
  std::string name = g.repo.map;  // a change waiting on a map repository goes on
  bool match_over = name.empty() || g.repo_over;
  gs::Lobby* lobby = g.room && g.settings.lobby != 0 ? &g.room->lobby : nullptr;
  if (!name.empty()) {
    now.pending_map.clear();
  } else if (lobby != nullptr && lobby->phase == gs::LobbyPhase::intermission) {
    // The scores stay up: the map the match's end asked for waits until the intermission is over
    // (what the mod asks meanwhile, its intermission's own, is dropped).
    now.pending_map.clear();
    if (!gs::lobby_next_due(*lobby, now.sv.time)) return;
    name = std::move(g.held_map);
    g.held_map.clear();
  } else {
    if (now.pending_map.empty()) return;
    name = now.pending_map;
    // The mod's end of a match asks for the next map, or for its own again: the rotation's turn.
    if (now.pending_change == sv::MapChange::restart)
      name = current;
    else if (now.pending_change == sv::MapChange::change_level || name == current)
      name = next_map(g.settings, current, name);
    match_over = now.pending_change != sv::MapChange::restart;
    now.pending_map.clear();
    if (match_over) end_match(g);
    if (match_over && lobby != nullptr && lobby->phase == gs::LobbyPhase::match &&
        lobby->settings.intermission_s > 0) {  // the intermission first, then this map
      gs::lobby_end(*lobby, now.sv.time);
      g.held_map = std::move(name);
      return;
    }
  }
  if (g.host != nullptr && name != current) {
    g.host->asked = name;
    return;
  }
  g.repo_over = match_over;
  QwServer* to = g.qw.get();
  const auto say = [to, &g](const std::string& line) {
    if (to != nullptr) qw_print_all(*to, line + "\n");
    g.repo_said.push_back(line);
  };
  if (repo_holds(g.repo, g.files(), name, g.now_s, say, g.failed)) return;
  std::string error;
  move_to(g, name, match_over, error);
}

// A listen server's player (slot 0) on the rules while the lobby has it on the map (always without
// a lobby), off them on the lobby's screen.
void sync_host(Game& g) {
  if (g.host == nullptr || !g.qw) return;
  QwClient& c = g.qw->clients[0];
  const bool on = !g.room || gs::lobby_on_map(g.room->lobby, 0);
  if (on && !c.rules_active) {
    g.rules.connect(0, g.host->player, false, false);
    c.rules_active = true;
    g.applied[0] = nullptr;  // its team again
  } else if (!on && c.rules_active) {
    g.rules.drop(0);
    c.rules_active = false;
  }
}

// The room kept to the endpoint's seats: a bot seated is shown as a local seat and one gone is
// freed; a client who signed on takes a lobby seat and one who left frees it; a seat's team is
// put in its user info (every client sees the colours) and the mod's `.team`.
void sync_seats(Game& g) {
  if (!g.room || !g.qw) return;
  cl::Room& r = *g.room;
  QwServer& cs = *g.qw;
  const sv::RulesCommon& now_rules = *g.rules;
  const double now = now_rules.sv.time;
  for (int i = 0; i < gs::kLobbySeats && i < sh::kMaxClients; i++) {
    const auto at = static_cast<size_t>(i);
    const bool bot = r.seats.bots[at] != nullptr;
    if (cs.clients[i].local && !bot && !(i == 0 && g.host != nullptr)) {
      cs.clients[i].rules_active = false;  // the room let it go from the rules
      qw_drop(cs, i, "left the room");
    }
    std::string error;
    if (bot && cs.clients[i].state == ConnState::free)
      qw_add_local(cs, i, r.seats.bots[at]->name, error);
    const QwClient& c = cs.clients[i];
    gs::LobbySeat& seat = r.lobby.seats[at];
    if (!c.local && c.state == ConnState::free && seat.used && !seat.bot) {
      gs::lobby_leave(r.lobby, i, now);
      g.applied[at] = nullptr;
    }
    if (i == 0) sync_host(g);
    if (!c.rules_active) continue;
    if (!c.local && c.spectator) {  // no seat: a spectator never holds a countdown back
      if (seat.used && !seat.bot) gs::lobby_leave(r.lobby, i, now), g.applied[at] = nullptr;
      continue;
    }
    if (!c.local && !seat.used) {
      gs::lobby_join(r.lobby, i, c.name, false, now);
      seat.warm = true;  // a client who joined over the network is on the map already
    }
    if (!seat.used || (g.applied[at] == &now_rules && g.shown[at] == seat.team)) continue;
    const std::string colour = std::to_string(sv::team_colour(seat.team));
    qw_set_info(cs, i, "team", gs::team_name(seat.team));
    qw_set_info(cs, i, "topcolor", colour);
    qw_set_info(cs, i, "bottomcolor", colour);
    sv::lobby_apply(g.rules, r.lobby, i);  // the mod's own `.team`
    g.applied[at] = &now_rules;
    g.shown[at] = seat.team;
  }
}

// The lobby's turn after a frame: its lines printed to everyone, and a countdown run out restarts
// the map with every seat on it, the match.
void lobby_turn(Game& g) {
  if (!g.room) return;
  cl::Room& r = *g.room;
  sv::RulesCommon& now = *g.rules;
  if (g.settings.lobby != 0 && gs::lobby_due(r.lobby, now.sv.time)) {
    now.pending_map = g.map->name;
    now.pending_change = sv::MapChange::restart;
  }
  gs::lobby_tick(r.lobby, now.sv.time);
  std::vector<int> kicked;  // the idle kick's: dropped once their lines are out
  for (const gs::LobbyNote& n : r.lobby.notes)
    if (n.kind == gs::LobbyNoteKind::kicked) kicked.push_back(n.slot);
  g.said += static_cast<int>(r.lobby.said.size());
  sv::MatchLook look;
  if (const ge::console::Cvar* c = now.cvars.find("deathmatch"); c != nullptr)
    look.deathmatch = static_cast<int>(c->number);
  if (const ge::console::Cvar* c = now.cvars.find("teamplay"); c != nullptr)
    look.teamplay = static_cast<int>(c->number);
  std::vector<std::string> lines;
  if (g.host != nullptr) lines = g.host->lines;
  for (const auto& [rule, value] : g.settings.rules)
    if (!value.empty()) {
      std::string line = rule;
      line += ' ';
      line += value;
      lines.push_back(std::move(line));
    }
  sv::announce(r.announcer, r.lobby, now.localinfo, sv::match_look(look, lines), now.sv.time);
  if (g.qw)
    for (int slot : kicked) qw_drop(*g.qw, slot, "was kicked for not getting ready");
}

// The lobby's words handed to the rules playing now (after a change, the new map's): they go out
// with the next frame's events, and into its recording; the phase as the server info's `status`.
void lobby_words(Game& g) {
  if (!g.room) return;
  sv::announce_phase(g.rules->localinfo, g.room->lobby.phase);
  if (g.qw != nullptr) {  // the match's `status` as other servers say it (a recording starts on it)
    const gs::LobbyPhase p = g.room->lobby.phase;
    qw_set_serverinfo(*g.qw, "status", sv::phase_status(p));
  }
  sv::announce_flush(g.room->announcer, g.rules->out, g.rules->sv.time);
}

// A game module's companions outside deathmatch (Quake II's): `addbot [skill]` and `removebot` from
// the window's player (slot 0), the leader they escort. A single-player game turns cooperative for
// the first and back for the last one leaving. False when the line is not theirs.
bool mate_words(Game& g, int slot, const std::string& line) {
  const size_t space = line.find(' ');
  const std::string word = line.substr(0, space);
  if ((word != "addbot" && word != "removebot") || !g.qw || g.host == nullptr || slot != 0)
    return false;
  const ge::console::Cvar* dm = g.rules->cvars.find("deathmatch");
  const cl::ClientModule* cm = g.rules ? cl::client_module(g.rules.calls->form) : nullptr;
  if (cm == nullptr || cm->companions == nullptr || (dm != nullptr && dm->on())) return false;
  QwServer& cs = *g.qw;
  if (!g.mates) g.mates = cm->companions(g.settings.seed);
  cl::Companions& p = *g.mates;
  const ge::console::Cvar* coop = g.rules->cvars.find("coop");
  if (word == "removebot") {
    const int last = p.last();
    if (last < 0) {
      client_print(cs, slot, 2, "There is no companion to send away.\n");
      return true;
    }
    qw_drop(cs, last, "left the game");  // off the rules too
    p.forget(last);
    if (p.turned_coop && p.size() == 0) {
      g.rules.console("coop 0");
      p.turned_coop = false;
      client_print(cs, slot, 2, "You play alone again.\n");
    }
    return true;
  }
  sb::AimSkill skill = sb::AimSkill::average;
  bool helper = false;
  std::string bad;
  const std::string named = space == std::string::npos ? "" : line.substr(space + 1);
  if (!cl::companion_words(named, skill, helper, bad)) {
    client_print(cs, slot, 2,
                 "addbot: unknown word \"" + bad +
                     "\" (use novice, average or expert, and escort or helper)\n");
    return true;
  }
  const bool turned = coop == nullptr || !coop->on();
  if (turned) g.rules.console("coop 1");
  uint32_t held = 0;
  for (int i = 0; i < sh::kMaxClients; i++)
    if (cs.clients[i].state != ConnState::free) held |= 1u << i;
  std::string error;
  const int at = p.add(g.rules, g.map->spec, skill, held, error, helper);
  if (at < 0 || !qw_add_local(cs, at, p.name(at), error)) {
    if (at > 0) {
      g.rules.drop(at);
      p.forget(at);
    }
    if (turned) g.rules.console("coop 0");
    client_print(cs, slot, 2, "addbot: " + error + "\n");
    return true;
  }
  if (turned) {
    p.turned_coop = true;
    client_print(cs, slot, 2, "The game is cooperative while you have company.\n");
  }
  client_print(cs, slot, 2,
               p.name(at) + " (" + sb::aim_skill_name(skill) + (helper ? ", helper" : "") +
                   ") joins the game\n");
  return true;
}

// The admin's view of the game (qw_referee.hpp); none (`qw` null) while a mod's program plays.
QwRefereeGame referee_game(Game& g) {
  if (!g.qw || !g.progs_crc.empty() || !g.module.empty() || !g.native_library.empty()) return {};
  cl::Room* room = g.room && g.settings.lobby != 0 ? g.room.get() : nullptr;
  QwRefereeGame f{
      g.qw.get(),  &g.rules,   room ? &room->lobby : nullptr, room ? &room->announcer : nullptr,
      &g.overtime, &g.settings};
  f.in_match = !room || room->lobby.phase == gs::LobbyPhase::match;
  f.vote_open = g.vote.open;
  f.now = g.now_s;
  f.map_known = [](const void* c, std::string_view m) {
    gs::VoteCheck out;
    return act_vote_check(*static_cast<const Game*>(c), "map", m, out);
  };
  f.map_ctx = &g;
  return f;
}

// A client's words before the mod: the admin's, the vote's, a room's `addbot`, sv_lobby's own.
bool room_words(void* ctx, int slot, const std::string& line) {
  Game& g = *static_cast<Game*>(ctx);
  if (g.qw && line.starts_with("ge_sheet") && slot >= 0 && slot < 32) {  // sheet.hpp
    const uint32_t bit = 1u << slot;
    g.sheet_watchers = line == "ge_sheet stop" ? g.sheet_watchers & ~bit : g.sheet_watchers | bit;
    if (line != "ge_sheet stop") {
      gs::SettingsSheet sheet;
      sheet_rows(g, sheet);
      qw_send_sheet(*g.qw, slot, sheet, g.sheet_out[static_cast<size_t>(slot)]);
    }
    return true;
  }
  // A dedicated server seats no bots for its players (they bring sebot's): `addbot` and
  // `removebot` are the program's own words there, a mod's bots for one.
  if (g.host == nullptr && (line == "addbot" || line.starts_with("addbot ") ||
                            line == "removebot" || line.starts_with("removebot ")))
    return false;
  if (g.qw) {
    if (qw_referee_line(g.referee, referee_game(g), slot, line)) return true;
    if (qw_standby_line(g.referee, referee_game(g), slot, line)) return sheet_resend(g), true;
    const gs::VoteTarget target{&g, vote_check};
    if (gs::vote_command(g.vote, target, slot, line, g.rules->sv.time)) {
      vote_turn(g);
      return true;
    }
    if (timeout_words(g, slot, line)) return true;
  }
  // A deathmatch with no lobby and no seated bots has no room until its first bot is asked for.
  if (!g.room && (line == "addbot" || line.starts_with("addbot ")) &&
      bots::bot_seats_match(g.rules) && g.qw) {
    std::string error;
    if (!open_room(g, error, true)) {
      g.room.reset();
      client_print(*g.qw, slot, 2, "addbot: " + error + "\n");
      return true;
    }
    if (g.host != nullptr) g.host->room = g.room.get();
  }
  // With no lobby, `team <name>` keeps Quake's meaning: the player's team in his user info, in a
  // room of bots (seated, or `addbot`) as much as alone.
  if ((!g.room || g.settings.lobby == 0) && g.qw && (line == "team" || line.starts_with("team ")) &&
      slot >= 0 && slot < 32) {
    std::string name = line.substr(4);
    name.erase(0, name.find_first_not_of(" \t\""));
    name.erase(std::min(name.size(), name.find_first_of('"')));
    while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) name.pop_back();
    if (name.empty())
      client_print(*g.qw, slot, 2,
                   "\"team\" is \"" +
                       info_get(g.qw->clients[static_cast<size_t>(slot)].userinfo, "team") +
                       "\"\n");
    else
      qw_set_info(*g.qw, slot, "team", name);
    return true;
  }
  if (!g.room) return mate_words(g, slot, line);
  cl::Room& r = *g.room;
  QwServer& cs = *g.qw;
  const size_t space = line.find(' ');
  const std::string word = line.substr(0, space);
  if (word == "addbot" || word == "removebot") {
    const int leader = gs::lobby_leader(r.lobby);
    if (slot != leader) {
      const std::string who =
          leader >= 0 ? r.lobby.seats[static_cast<size_t>(leader)].name : std::string("nobody");
      client_print(cs, slot, 2, word + ": only the leader (" + who + ") changes the bots\n");
      return true;
    }
    std::string error;
    if (word == "removebot") {
      for (int i = gs::kLobbySeats - 1; i > 0; i--)
        if (r.seats.bots[static_cast<size_t>(i)]) {
          cs.clients[i].rules_active = false;  // room_remove_bot lets it go from the rules
          break;
        }
      if (!cl::room_remove_bot(r, g.rules))
        client_print(cs, slot, 2, "There are no bots to remove.\n");
      sync_seats(g);
      return true;
    }
    bots::BotCall call;
    const std::string named = space == std::string::npos ? "" : line.substr(space + 1);
    if (!bots::bot_seats_call(g.rules, named, call, error)) {
      client_print(cs, slot, 2, "addbot: " + error + "\n");
      return true;
    }
    r.seats.held = 0;
    for (int i = 0; i < sh::kMaxClients; i++)
      if (cs.clients[i].state != ConnState::free) r.seats.held |= 1u << i;
    if (cl::room_add_bot(r, g.rules, g.map->spec, call, error) < 0)
      client_print(cs, slot, 2, "addbot: " + error + "\n");
    sync_seats(g);
    return true;
  }
  if (g.settings.lobby == 0) return false;
  return gs::lobby_command(r.lobby, slot, line, g.rules->sv.time);
}

}  // namespace detail::qw_game

}  // namespace shooters_edge::net
