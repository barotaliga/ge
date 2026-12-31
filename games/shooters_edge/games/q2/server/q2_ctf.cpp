// Capture the flag's settings and sides (q2_ctf.hpp): who plays for whom, what a side wears, where
// its players start, and the words that move a player.
//
// ge:summary Capture the flag's settings and sides on our Quake II server: join, look, start, words
// ge:keywords q2-ctf ctf capturelimit ctf_join team-command side-skin ctf_r ctf_b info_player_team1
// ge:keywords auto-team force-join observer id-command
// ge:skill shooter
// ge:test tests/shooters_edge_q2_ctf_test.cpp
#include "shooters_edge/games/q2/server/q2_ctf.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_grapple.hpp"
#include "shooters_edge/games/q2/server/q2_screens.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_server_internal.hpp"
#include "shooters_edge/games/q2/server/q2_spectate.hpp"
#include "shooters_edge/games/q2/server/q2_techs.hpp"

namespace shooters_edge::server {

namespace rules = detail::q2_server;

namespace {

namespace con = ge::console;

constexpr int kSeatAtOnce = 131072;  // dmflags: a newcomer is put on a side, not asked

std::string* info_at(Q2Server& s, int slot, std::string_view key) {
  for (auto& [k, v] : s.clients[slot].userinfo)
    if (k == key) return &v;
  return nullptr;
}

// The models the game has a red and a blue skin for; another player's choice plays as the first.
std::string_view side_model(std::string_view look) {
  const std::string_view model = look.substr(0, look.find_first_of("/\\"));
  return q2_same_name(std::string(model), "female") ? "female" : "male";
}

// The side a player nobody asks goes to: the one with fewer, either of two as large.
CtfSide smaller_side(Q2Server& s) {
  const int red = ctf_players(s, CtfSide::red), blue = ctf_players(s, CtfSide::blue);
  if (red != blue) return red < blue ? CtfSide::red : CtfSide::blue;
  return kCtfSides[ge::core::pick_index(s.rng, kCtfSides.size())];
}

// The side a word names: its colour, whatever the letters' case.
CtfSide side_named(const std::string& word) {
  for (const CtfSide side : kCtfSides)
    if (q2_same_name(word, ctf_name(side))) return side;
  return CtfSide::none;
}

void seat(Q2Server& s, int slot, CtfSide side) {
  Q2Player& p = s.players[slot];
  p.ctf.side = side;
  p.ctf.fresh = true;
  p.want_spectator = side == CtfSide::none;
  s.clients[slot].spectator = p.want_spectator;
  p.frags = 0;
  p.chase = -1;
  ctf_dress(s, slot);
}

}  // namespace

void ctf_cvars(Q2Server& s) {
  s.cvars.add({.name = "ctf",
               .fallback = "1",
               .flags = con::kServer | con::kLatch,
               .help = "Whether the capture the flag maps are played for the flags, from the next "
                       "map.",
               .values = "0: plain deathmatch, the flags left out; 1: capture the flag (the "
                         "default)",
               .related = "capturelimit dmflags"});
  s.cvars.add({.name = "capturelimit",
               .fallback = "0",
               .flags = con::kServer,
               .help = "The captures by one side that end the level.",
               .values = "0: no limit (the default); 1..N: that many captures",
               .related = "ctf fraglimit timelimit"});
}

void ctf_begin(Q2Server& s) {
  s.ctf = Q2Ctf{};
  if (s.opt.pack != gc::Q2Pack::ctf) return;
  const con::Cvar* wanted = s.cvars.find("ctf");
  s.ctf.on = wanted != nullptr && wanted->on();
  for (int i = 0; i < sh::kMaxClients; i++) {
    Q2CtfSeat& c = s.players[i].ctf;  // the seats go on to the new map, their deeds do not
    c = Q2CtfSeat{.side = s.ctf.on ? c.side : CtfSide::none, .asked = c.asked, .names = c.names};
    if (!s.clients[i].active) continue;
    if (s.ctf.on && c.side == CtfSide::none) {
      ctf_arrived(s, i);
    } else if (!s.ctf.on) {  // plain deathmatch again: everyone who did not ask to watch plays
      s.players[i].want_spectator = spectate_wish(s, i);
      s.clients[i].spectator = s.players[i].want_spectator;
    }
  }
  if (!s.ctf.on) return;
  // The flags are played for in deathmatch alone.
  s.cvars.set("coop", "0", con::Source::local);
  s.cvars.set("deathmatch", "1", con::Source::local);
}

bool ctf_on(const Q2Server& s) { return s.ctf.on; }

void ctf_things(Q2Server& s) {
  const auto asked = [&s](const char* setting) { return s.cvars.find(setting)->value == "q2"; };
  const gc::Q2Pack pack = s.opt.pack;
  const bool here = pack == gc::Q2Pack::base || pack == gc::Q2Pack::ctf;  // a mission pack has none
  s.hooks = here && (pack == gc::Q2Pack::ctf || asked("sv_grapple"));
  s.techs = here && (s.ctf.on || asked("sv_techs"));
  s.things = s.hooks || s.techs ? gc::Q2Pack::ctf : pack;
}

void ctf_things_heard(Q2Server& s) {
  const auto list = [&s](std::span<const char* const> samples) {
    for (const char* name : samples)
      if (std::find(s.sounds.begin(), s.sounds.end(), name) == s.sounds.end())
        s.sounds.emplace_back(name);
  };
  if (s.techs) list(tech_sounds());
  if (s.hooks) list(grapple_sounds());
}

CtfSide ctf_side(const Q2Server& s, int slot) {
  if (!s.ctf.on || slot < 0 || slot >= sh::kMaxClients || !s.clients[slot].active)
    return CtfSide::none;
  return s.players[slot].ctf.side;
}

bool ctf_mates(const Q2Server& s, int a, int b) {
  const CtfSide side = ctf_side(s, a);
  return side != CtfSide::none && side == ctf_side(s, b);
}

int ctf_players(const Q2Server& s, CtfSide side) {
  int n = 0;
  for (int i = 0; i < sh::kMaxClients; i++) n += ctf_side(s, i) == side && s.clients[i].active;
  return n;
}

int ctf_frags(const Q2Server& s, CtfSide side) {
  int n = 0;
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.clients[i].active && ctf_side(s, i) == side) n += static_cast<int>(s.players[i].frags);
  return n;
}

void ctf_dress(Q2Server& s, int slot) {
  const CtfSide side = ctf_side(s, slot);
  if (side == CtfSide::none) return;
  std::string* skin = info_at(s, slot, "skin");
  if (skin == nullptr) skin = &s.clients[slot].userinfo.emplace_back("skin", "").second;
  *skin = std::string(side_model(*skin)) + (side == CtfSide::red ? "/ctf_r" : "/ctf_b");
}

void ctf_arrived(Q2Server& s, int slot) {
  if (!s.ctf.on) return;
  const std::string* wish = info_at(s, slot, "spectator");  // he came to watch
  const bool watches = wish != nullptr && !wish->empty() && *wish != "0";
  const bool held = slot < 32 && ((s.held_out >> slot) & 1u) != 0;
  const bool at_once = s.clients[slot].bot || fight_anyflag(s, kSeatAtOnce);
  s.players[slot].ctf.asked = !watches;
  seat(s, slot, at_once && !watches && !held ? smaller_side(s) : CtfSide::none);
}

bool ctf_join(Q2Server& s, int slot, CtfSide side) {
  if (!s.ctf.on || !s.clients[slot].active) return false;
  if (side != CtfSide::none && slot < 32 && ((s.held_out >> slot) & 1u) != 0) return false;
  Q2Player& p = s.players[slot];
  const CtfSide was = p.ctf.side;
  ctf_let_go(s, slot);
  if (was == CtfSide::none) p.died_at = 0;  // a watcher leaves no body
  seat(s, slot, side);
  const std::string name = rules::info_name(s, slot);
  if (side == CtfSide::none) {
    rules::spawn_player(s, slot, false);
    if (was != CtfSide::none) fight_print(s, -1, name + " is watching the match.\n", 2);
    return true;
  }
  rules::spawn_player(s, slot, true);  // the burst and the short hold of a respawn
  rules::arrival_flash(s, slot, "sq_login");
  const std::string team = std::string(ctf_name(side)) + " team.\n";
  fight_print(s, -1, name + (was == CtfSide::none ? " joined the " : " changed to the ") + team, 2);
  return true;
}

const Q2Entity* ctf_start_spot(Q2Server& s, int slot) {
  const CtfSide side = ctf_side(s, slot);
  if (side == CtfSide::none || !s.players[slot].ctf.fresh) return nullptr;
  s.players[slot].ctf.fresh = false;
  const std::string_view named = side == CtfSide::red ? "info_player_team1" : "info_player_team2";
  struct Spot {
    const Q2Entity* at;
    double clear;  // how far the nearest player is, squared
  };
  std::vector<Spot> spots;
  for (const Q2Entity& e : s.entities)
    if (e.classname == named) spots.push_back({&e, rules::nearest_player(s, e.origin, slot)});
  if (spots.empty()) return nullptr;
  // Any but the two most crowded.
  constexpr size_t kCrowded = 2;
  if (spots.size() > kCrowded) {
    std::stable_sort(spots.begin(), spots.end(),
                     [](const Spot& a, const Spot& b) { return a.clear > b.clear; });
    spots.resize(spots.size() - kCrowded);
  }
  return spots[ge::core::pick_index(s.rng, spots.size())].at;
}

bool ctf_command(Q2Server& s, int slot, const std::string& word, const std::string& rest) {
  if (!s.ctf.on) return false;
  if (word == "observer") {
    if (ctf_side(s, slot) != CtfSide::none)
      ctf_join(s, slot, CtfSide::none);
    else
      fight_print(s, slot, "You are watching already.\n");
    return true;
  }
  if (word == "id") {
    bool& names = s.players[slot].ctf.names;
    names = !names;
    s.players[slot].ctf.looked_at = -1;
    fight_print(s, slot,
                names ? "Players' names are shown as you look at them.\n"
                      : "Players' names are no longer shown.\n");
    return true;
  }
  if (word != "team") return false;
  const CtfSide mine = ctf_side(s, slot);
  if (rest.empty()) {
    fight_print(s, slot, "You are on the " + std::string(ctf_name(mine)) + " team.\n");
    return true;
  }
  const CtfSide wanted = side_named(rest);
  if (wanted == CtfSide::none)
    fight_print(s, slot, "Unknown team " + rest + ". Join red or blue.\n");
  else if (wanted == mine)
    fight_print(s, slot, "You are already on the " + std::string(ctf_name(mine)) + " team.\n");
  else if (!ctf_join(s, slot, wanted))
    fight_print(s, slot, "The match is closed to new players.\n");
  if (ctf_side(s, slot) == wanted && s.players[slot].screen == kScreenMenu)
    s.players[slot].screen = kScreenNone;
  return true;
}

}  // namespace shooters_edge::server
