// The QuakeWorld dedicated server, its votes and timeouts (qw_game.hpp): the settings voted on and
// the aids granted, the settings sheet, timeouts, the map voted over, mates following, and the
// parms carried to the next level.
//
// ge:summary The QuakeWorld dedicated server: votes, aids, the settings sheet, timeouts, parms
// ge:keywords qw_game vote aids settings-sheet timeout next-level carry-parms
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_game_test.cpp
#include "shooters_edge/q1/net/qw_game_internal.hpp"

namespace shooters_edge::net {

using namespace detail::qw_game;

namespace detail::qw_game {

// ---- The players' votes on the settings (engine/server/vote.hpp) ----
//
// What may be voted on here: the mod's rules (`fraglimit`, `teamplay`) and the move's and the
// loop's settings (`sv_gravity`, `pm_speedjump`), past the vote's lists; never the endpoint's own
// (read when the server starts). A passed change is written into `settings.rules`, which every map
// is made from: a mod's rule is set in the running rules at once (a limit the warmup holds waits
// for the match), and a setting the players' own moves are predicted with restarts the map, so
// every client is told it as it signs on again, as does midair (`k_midair`, which takes the items
// off the map); `k_midair_minheight` is told in the mode's words. A restart keeps the change; the
// next map puts it back.
//
// `vote <aid> <id|name> on|off|<value>` grants one player an aid for this map (`speedjump`,
// `aimhelp`, `rjump`: qw_admin.hpp's grants, engine/server/aids.hpp), or takes it back. The
// change is keyed `<aid>:<user id>`, so two votes on one player are one change and two players are
// two; its value names the player and the grant (`Ann on`, `Ann 0.5`, `Ann off`), its `before`
// what he had. The next map puts each back; a player who left is passed over.

// A rule the warmup holds at 0 (hold_limits) while the lobby waits for its match.
bool held_now(const Game& g, std::string_view name) {
  return g.room && g.settings.lobby != 0 && g.room->lobby.phase != gs::LobbyPhase::match &&
         (name == "fraglimit" || name == "timelimit");
}

// `vote <aid> <id|name> on|off|<value>`: the player named, and the grant asked for him.
bool aid_vote_check(const Game& g, const gs::AidKind& kind, std::string_view value,
                    gs::VoteCheck& out) {
  std::string who, grant;
  if (!g.qw) {
    out.error = std::string(kind.words) + " is granted only on a server players join.";
    return false;
  }
  if (!gs::aid_vote_split(kind, value, who, grant, out.error)) return false;
  const QwServer& cs = *g.qw;
  const int slot = qw_find_seat(cs, who);
  if (slot < 0) {
    out.error = "No player is called " + who + ". Type \"users\" to see the ids and names.";
    return false;
  }
  const QwClient& c = cs.clients[slot];
  out.key = gs::aid_vote_key(kind, c.userid);
  out.value = c.name + " " + gs::aid_vote_word(kind, grant);
  out.before = c.name + " " + gs::aid_vote_word(kind, qw_aid_granted(cs, slot, kind));
  return true;
}

// The aid a vote's change is about (its name), or null.
const gs::AidKind* vote_aid(std::string_view name) { return gs::aid_find(qw_aids(), name); }

// A passed or put-back aid change made: the grant set on the user id its key names while they play.
void aid_vote_apply(Game& g, const gs::AidKind& kind, const gs::VoteChange& c) {
  if (!g.qw) return;
  const int userid = std::atoi(c.key.c_str() + std::string_view(kind.name).size() + 1);
  const size_t space = c.value.find_last_of(' ');
  std::string grant, error;
  gs::aid_value(kind, space == std::string::npos ? c.value : c.value.substr(space + 1), grant,
                error);
  qw_grant(*g.qw, kind, userid, grant, error);
}

// `vote kick <player>` and `vote map <name>`: acts, not settings: nothing put back at map's end.
bool act_vote_check(const Game& g, std::string_view name, std::string_view value,
                    gs::VoteCheck& out) {
  const std::string text(value);
  out.act = true;
  if (name == "map") {
    std::vector<uint8_t> store;
    if (text.empty() || text.find_first_of("/\\.") != std::string::npos ||
        (text != "arena" &&
         g.repo.repos.empty() &&  // a repository may hold it: found on the change
         cl::find_file(g.files(), "maps/" + text + ".bsp", store).empty())) {
      out.error = "There is no map called " + text + " on this server.";
      return false;
    }
    out.before = g.map ? g.map->name : std::string();
    return true;
  }
  if (!g.qw) {
    out.error = "Players are kicked only on a server players join.";
    return false;
  }
  const QwServer& cs = *g.qw;
  const int slot = qw_find_seat(cs, text);
  if (slot < 0) {
    out.error = "No player is called " + text + ". Type \"users\" to see the ids and names.";
    return false;
  }
  const QwClient& c = cs.clients[slot];
  if (c.local) {
    out.error = c.name + (info_get(c.userinfo, "*bot").empty()
                              ? " is the host's own player and can't be kicked."
                              : " is a bot. The server's bots are set by its owner.");
    return false;
  }
  out.key = "kick " + std::to_string(c.userid);
  out.value = c.name;
  return true;
}

bool vote_check(void* ctx, std::string_view name, std::string_view value, gs::VoteCheck& out) {
  const Game& g = *static_cast<const Game*>(ctx);
  if (const gs::AidKind* aid = vote_aid(name)) return aid_vote_check(g, *aid, value, out);
  if (name == "kick" || name == "map") return act_vote_check(g, name, value, out);
  const std::string rule(name), text(value);
  bool known = false;
  for (const gs::GameRule& r : all_rules()) known = known || rule == r.name;
  if (!known) {
    out.error = rule +
                " is not a setting of this server. Type \"vote rules\" to see what may be "
                "voted on (map <name>, kick <player>, fraglimit, timelimit, teamplay, sv_gravity, "
                "pm_speedjump, sv_rjump, speedjump <player> on, aimhelp <player> on...).";
    return false;
  }
  if (is_endpoint_rule(rule) || cl::is_remix_rule(rule)) {
    out.error = rule + " is set when the server starts, so it can't be voted on";
    return false;
  }
  if (const sh::Setting* setting = sh::find_setting(rule); setting != nullptr) {
    sh::ServerSettings check;
    std::string error;
    if (!sh::set_setting(check, rule, text, error)) {
      out.error = error;
      return false;
    }
  } else if (rule == "sv_aimhelp_allow" || rule == "sv_aimhelp_deny") {
    // A list of weapons' names: any text.
  } else {
    char* end = nullptr;
    std::strtod(text.c_str(), &end);
    if (end == text.c_str() || *end != '\0') {
      out.error = rule + " \"" + text + "\" is not a number";
      return false;
    }
  }
  if (rule == "timelimit" || rule == "fraglimit") {  // the cap and the one limit left
    const ge::console::Cvar* frags = g.rules->cvars.find("fraglimit");
    const ge::console::Cvar* time = g.rules->cvars.find("timelimit");
    out.error =
        gs::vote_limit_refusal(rule, std::strtod(text.c_str(), nullptr), frags ? frags->number : 0,
                               time ? time->number : 0, g.settings.timelimit_max);
    if (!out.error.empty()) return false;
  }
  const auto it = g.settings.rules.find(rule);
  out.before = it == g.settings.rules.end() ? std::string() : it->second;
  return true;
}

// The settings sheet (sheet.hpp) as the server stands now, and sent to everyone keeping it.
void sheet_rows(const Game& g, gs::SettingsSheet& out) {
  RulesSheetFacts f;
  f.rules = all_rules();
  f.value = [&g](std::string_view name) {
    if (const auto it = g.settings.rules.find(std::string(name)); it != g.settings.rules.end())
      return it->second;
    const ge::console::Cvar* c = g.rules ? g.rules->cvars.find(std::string(name)) : nullptr;
    return c != nullptr ? c->value : std::string();
  };
  f.fixed = [](std::string_view name) { return is_endpoint_rule(std::string(name)); };
  f.vote = &g.vote.settings;
  f.map = g.map ? g.map->name : std::string();
  if (g.qw) f.ruleset = g.qw->cfg.ruleset;
  rules_sheet_rows(f, out);
  if (g.qw) qw_sheet_aids(*g.qw, f.vote, out);
}
void sheet_resend(Game& g) {
  if (g.sheet_watchers == 0 || !g.qw) return;
  gs::SettingsSheet sheet;
  sheet_rows(g, sheet);
  for (int i = 0; i < sh::kMaxClients && i < 32; i++)
    if ((g.sheet_watchers >> i & 1u) != 0)
      qw_send_sheet(*g.qw, i, sheet, g.sheet_out[static_cast<size_t>(i)]);
}

// The vote's lines printed (each to everyone, or to the one player), and its passed changes made.
void vote_turn(Game& g) {
  gs::VoteBook& b = g.vote;
  if (g.qw)
    for (size_t i = 0; i < b.said.size(); i++) {
      const gs::VoteNote& n = b.notes[i];
      const std::string line = b.said[i] + "\n";
      if (n.to < 0)
        qw_print_all(*g.qw, line);
      else if (n.to < sh::kMaxClients)
        client_print(*g.qw, n.to, 2, line);
    }
  b.said.clear();
  b.notes.clear();
  bool restart = false;
  bool changed = false;
  std::string to_map;  // a map vote passed
  const char* why = "The map restarts so everyone moves by the new setting\n";
  for (const gs::VoteChange& c : gs::vote_take(b)) {
    changed = true;
    if (const gs::AidKind* aid = vote_aid(c.name)) {
      aid_vote_apply(g, *aid, c);
      continue;
    }
    if (c.name == "kick") {  // the player by the user id in the key, if he is still on
      std::string error;
      if (g.qw) qw_kick(*g.qw, qw_find_seat(*g.qw, c.key.substr(5)), error);
      continue;
    }
    if (c.name == "map") {
      to_map = c.value;
      continue;
    }
    g.settings.rules[c.name] = c.value;
    // The aim help's leeway is the server's alone: nobody predicts with it, so no restart.
    if (sh::find_setting(c.name) != nullptr && !c.name.starts_with("sv_aimhelp")) {
      restart = true;
    } else if (c.name == "k_midair") {
      // Midair takes the items off the map and arms every spawn: a new start.
      g.rules.console(c.name + " \"" + c.value + "\"");
      restart = true;
      why = c.value == "0" ? "The map restarts without midair\n" : "The map restarts for midair\n";
    } else if (!held_now(g, c.name)) {
      g.rules.console(c.name + " \"" + c.value + "\"");
    }
    if (c.name == "k_midair_minheight" && g.qw)
      qw_print_all(*g.qw, sh::midair_level_line(sh::midair_level(c.value)));
  }
  if (changed) sheet_resend(g);
  if (!to_map.empty()) {
    if (g.qw) qw_print_all(*g.qw, "The vote moves the server to " + to_map + "\n");
    g.rules->pending_map = to_map;
    g.rules->pending_change = sv::MapChange::change_level;
  } else if (restart && g.qw) {
    qw_print_all(*g.qw, why);
    sv::RulesCommon& now = *g.rules;
    now.pending_map = g.map->name;
    now.pending_change = sv::MapChange::restart;
  }
}

// The voters kept to the endpoint: every person on the server (players and spectators who have
// signed on, a listen server's own player), never a bot; an open vote's time checked.
void vote_sync(Game& g) {
  if (!g.qw) return;
  const double now = g.rules->sv.time;
  for (int i = 0; i < sh::kMaxClients && i < gs::kVoteSeats; i++) {
    const QwClient& c = g.qw->clients[i];
    const bool person =
        c.state == ConnState::spawned && (!c.local || (i == 0 && g.host != nullptr));
    gs::vote_seat(g.vote, i, person ? std::string_view(c.name) : std::string_view(), now);
    if (c.state != ConnState::spawned) g.sheet_watchers &= ~(1u << i);  // a new client asks anew
    qw_sheet_pump(*g.qw, i, g.sheet_out[static_cast<size_t>(i)]);
  }
  gs::vote_tick(g.vote, now);
  vote_turn(g);
}

// ---- Timeouts in the match (engine/server/timeout.hpp) ----
//
// A side is a team in a team game (the player's `team`), else the player. The match is on when the
// lobby's phase is the match (always, with no lobby). While a timeout is on, a player's own
// `pause` is answered with the timeout's words, so nobody starts the game under it.

// The timeout's lines printed, and the rules paused or let go as it says.
void timeout_turn(Game& g) {
  gs::TimeoutBook& b = g.timeout;
  if (g.qw)
    for (size_t i = 0; i < b.said.size(); i++) {
      const std::string line = b.said[i] + "\n";
      if (b.to[i] < 0)
        qw_print_all(*g.qw, line);
      else if (b.to[i] < sh::kMaxClients)
        client_print(*g.qw, b.to[i], 2, line);
    }
  b.said.clear();
  b.to.clear();
  sv::timeout_hold(b, g.rules, g.timeout_held);
}

// `timeout` and `timein` from a client; `pause` while one is on.
bool timeout_words(Game& g, int slot, const std::string& line) {
  if (!g.qw || slot < 0 || slot >= sh::kMaxClients) return false;
  const QwClient& c = g.qw->clients[slot];
  if (line == "pause" && gs::timeout_paused(g.timeout)) {
    client_print(*g.qw, slot, 2, "The game is in a timeout. Type timein to end yours early.\n");
    return true;
  }
  const ge::console::Cvar* teamplay = g.rules ? g.rules->cvars.find("teamplay") : nullptr;
  const bool teams = teamplay != nullptr && teamplay->number != 0;
  const std::string team = teams ? info_get(c.userinfo, "team") : std::string();
  gs::TimeoutCaller who;
  who.slot = slot;
  who.name = c.name;
  who.side = team.empty() ? std::string_view(c.name) : std::string_view(team);
  who.player = c.state == ConnState::spawned && !c.spectator &&
               (!c.local || (slot == 0 && g.host != nullptr));
  const bool in_match =
      !g.room || g.settings.lobby == 0 || g.room->lobby.phase == gs::LobbyPhase::match;
  if (!gs::timeout_command(g.timeout, who, in_match, line, g.now_s)) return false;
  timeout_turn(g);
  return true;
}

// A map change ends any timeout (the next map's rules start unpaused); a match's end gives every
// side its timeouts back.
void timeout_map_change(Game& g, bool match_over) {
  if (match_over) {
    gs::timeout_map_over(g.timeout);
  } else {
    g.timeout.phase = gs::TimeoutPhase::none;
    g.timeout.caller = -1;
  }
  g.timeout_held = false;
}

// A map change: every change a vote made goes back in the settings the next map is made from.
// Their lines go out at once, while the players are still on the map that is ending.
void vote_map_over(Game& g) {
  for (const gs::VoteChange& c : gs::vote_map_over(g.vote)) {
    if (const gs::AidKind* aid = vote_aid(c.name))
      aid_vote_apply(g, *aid, c);
    else
      g.settings.rules[c.name] = c.value;
  }
  vote_turn(g);
}

// The game moved onto the map `name` (`supplied`: a listen server's, read by its window): the
// next map's server made, the endpoint moved onto it, the old one let go. A map that does not load
// leaves the game on the one it was playing (`failed` says why, `error` too).
// A game module's rules that keep a campaign (`GameModule::keeps_campaign`: Quake II's outside
// deathmatch) keep it in their own server, so a level change starts the next map on the same
// server rather than a new one; the players stay seated through it. A lobby's game and a map
// without brushes make new rules as before.
// The companions follow onto the campaign's next level (seated, made afresh on its nav); new
// rules (a new game, deathmatch) send them away, as a map no companion can walk does.
void mates_follow(Game& g, bool same_rules) {
  if (!g.mates || g.mates->size() == 0) return;
  cl::Companions& p = *g.mates;
  std::vector<int> gone;
  std::string error;
  if (same_rules) p.enter(g.rules, g.map->spec, false, gone, error);
  for (int i = p.last(); !same_rules && i > 0; i = p.last()) {
    if (g.qw) g.qw->clients[i].rules_active = false;  // never on the new rules
    gone.push_back(i);
    p.forget(i);
  }
  for (const int i : gone)
    if (g.qw) qw_drop(*g.qw, i, "left the game");
  if (p.size() == 0) p.turned_coop = false;
  if (same_rules && !gone.empty() && g.qw)
    client_print(*g.qw, 0, 2, error + " Your companions leave.\n");
}

bool keeps_campaign(const Game& g, const cl::LoadedMap& next) {
  if (g.room || next.spec.brushes == nullptr) return false;
  const sv::GameModule* m = sv::rules_module(g.rules);
  return m != nullptr && m->keeps_campaign != nullptr && m->keeps_campaign(g.rules);
}

bool next_level_on_same_rules(Game& g, std::shared_ptr<cl::LoadedMap> map, std::string& error) {
  if (!ask_load(g, g.rules, error) || !g.rules.start(map->spec, error)) {
    error = "the map " + map->name + " did not load: " + error;
    g.failed = error;
    return false;
  }
  if (map->from_file) sv::use_map_sets(*g.rules, map->bsp);
  if (g.qw && !qw_change(*g.qw, g.rules, error)) {
    g.failed = error;
    return false;
  }
  g.map = std::move(map);
  g.changes++;
  g.failed.clear();
  mates_follow(g, true);
  host_bind(g);
  return true;
}

// A classic program's map change: a dedicated server's network players' spawn parms saved (its
// change parms hook), handed back when each begins on the next map.
void carry_parms(Game& g) {
  if (!g.qw || !g.rules || g.host != nullptr) return;
  const std::string_view form = g.rules.calls->form;
  if (form != "qc" && form != "qvm") return;
  g.rules.carry();
  for (int i = 0; i < sh::kMaxClients; i++) {
    QwClient& c = g.qw->clients[i];
    const sv::ClientInfo& r = g.rules->clients[i];
    c.carried = !c.local && c.rules_active && r.active && !r.spectator;
    if (c.carried) std::copy(std::begin(r.spawn_parms), std::end(r.spawn_parms), c.parms);
  }
}

bool move_to(Game& g, const std::string& name, bool match_over, std::string& error,
             std::shared_ptr<cl::LoadedMap> supplied) {
  // A vote lasts the map: put back before the next map is made (a restart keeps it).
  if (match_over) vote_map_over(g);
  timeout_map_change(g, match_over);
  if (supplied && keeps_campaign(g, *supplied))
    return next_level_on_same_rules(g, std::move(supplied), error);
  if (!supplied && g.map && g.map->name == name && keeps_campaign(g, *g.map))
    return next_level_on_same_rules(g, g.map, error);  // a restart: as each player came in
  std::shared_ptr<cl::LoadedMap> map;
  sv::RulesRunner next;
  carry_parms(g);
  if (!open_map(g, name, map, next, error, std::move(supplied), &g.rules)) {
    g.failed = error;
    return false;
  }
  // The endpoint keeps the runner's address: it is moved to where it lives before it is handed on.
  sv::RulesRunner old = std::move(g.rules);
  g.rules = std::move(next);
  if (g.qw && !qw_change(*g.qw, g.rules, error)) {
    g.rules = std::move(old);
    g.failed = error;
    return false;
  }
  old = {};  // the old rules go before the map they view
  g.map = std::move(map);
  g.changes++;
  g.failed.clear();
  if (g.host != nullptr && g.qw)  // the player joins the next map's rules (sync_host)
    g.qw->clients[0].rules_active = false;
  if (g.room) {  // the seats onto the new rules: warmup again after a match the mod ended
    if (match_over && g.settings.lobby != 0) gs::lobby_back(g.room->lobby);
    cl::room_enter(*g.room, g.rules, g.map->spec);
    g.applied.fill(nullptr);
  }
  mates_follow(g, false);
  host_bind(g);
  return true;
}

// A number the rules hold (0 when they have no such setting).

}  // namespace detail::qw_game

}  // namespace shooters_edge::net
