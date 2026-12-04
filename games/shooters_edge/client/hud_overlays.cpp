// The death lines chosen, the roster read, the team's rows made.
//
// ge:summary game_obituaries, classic_gear and overlay_frame defined
// ge:keywords hud-overlays game_obituaries overlay_frame classic_gear team-rows roster
// ge:skill shooter ui
// ge:test tests/shooters_edge_hud_overlays_test.cpp
#include "shooters_edge/client/hud_overlays.hpp"

#include <array>
#include <cmath>
#include <string>
#include <string_view>

#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/demo_caption.hpp"
#include "shooters_edge/q1/defs/q1_team_gear.hpp"

namespace shooters_edge::client {

namespace sh = ge::shooter;

namespace {

std::string place_of(void* ctx, const sh::Vec3f& at) {
  const auto& places = *static_cast<const PlaceNames*>(ctx);
  // A map with no names shows no column, never the word for a place nobody named.
  return places.locs.points.empty() ? std::string() : place_at(places, at);
}

bool teams_play(const DemoState& s) {
  for (const auto& [key, value] : s.serverinfo)
    if (key == "teamplay") return !value.empty() && value != "0";
  return false;
}

void rows_of(hud::Hud& hud, const sh::TeamBook& book, const PlaceNames& places, double now) {
  hud.team_rows.clear();
  if (!hud::team_overlay_on(hud)) return;
  const sh::Roster roster{hud.names, hud.teams, hud.me, hud.teamplay};
  sh::TeamRead read;
  read.gear = &classic_gear;
  read.place_of = &place_of;
  // The reader takes no change of the names; the pointer is only read.
  read.ctx = const_cast<PlaceNames*>(&places);
  read.fresh_s = 5;
  read.show_me = hud.team_self != 0;
  sh::team_rows(book, roster, read, now, hud.team_rows);
}

}  // namespace

void game_obituaries(hud::Hud& hud, const profiles::GameProfile& game) {
  hud.obituaries.clear();
  hud.fragfeed.clear();
  for (const profiles::WordRow& w : game.words) hud.obituaries.add(w.key, w.text);
  if (hud.obituaries.size() != 0) return;
  const ClientModule* m = client_module(game.id);
  if (m != nullptr && m->obituaries != nullptr) m->obituaries(hud.obituaries);
}

hud::Hud& game_hud(hud::Hud& hud, const profiles::GameProfile& game) {
  if (hud.obituaries_of != game.id) {
    game_obituaries(hud, game);
    hud.obituaries_of = std::string(game.id);
  }
  return hud;
}

sh::TeamGear classic_gear(uint32_t items) { return ge::classic::q1_team_gear(items); }

void overlay_frame(hud::Hud& hud, const DemoState& s, const PlaceNames& places, bool team_allowed) {
  hud::set_roster(hud, s.names, s.teams, s.player, teams_play(s));
  if (team_allowed)
    rows_of(hud, s.team, places, s.time);
  else
    hud.team_rows.clear();
}

void overlay_frame(hud::Hud& hud, const DemoState& s, const PlaceNames& places,
                   const net::Remote* joined) {
  overlay_frame(hud, s, places, joined == nullptr || net::remote_team_overlay_allowed(*joined));
  // A watcher's two lines: a recording's always, a server's only when joined to watch.
  const bool watch = joined == nullptr || net::remote_watching(*joined);
  hud.watching = watch ? plain_text(watching_line(s)) : std::string();
  hud.teamscores = watch ? plain_text(match_line(s)) : std::string();
}

void overlay_frame(hud::Hud& hud, const Listen& l, const PlaceNames& places, double t) {
  hud.watching.clear(), hud.teamscores.clear();
  std::array<std::string, sh::kTeamSlots> names, teams;
  sh::TeamBook book;
  bool teamplay = false;
  if (l.server != nullptr) {
    const sv::RulesCommon& s = *l.server;
    const ge::console::Cvar* tp = s.cvars.find("teamplay");
    teamplay = tp != nullptr && tp->on();
    const bool told = hud::team_overlay_on(hud) && l.progs != nullptr;
    for (int slot = 0; slot < sh::kTeamSlots && slot < sh::kMaxClients; ++slot) {
      const sv::ClientInfo& c = s.clients[slot];
      if (!c.active || c.spectator) continue;
      const auto k = static_cast<size_t>(slot);
      names[k] = sv::info_value(c.userinfo, "name");
      teams[k] = sv::info_value(c.userinfo, "team");
      if (!told || names[k].empty()) continue;
      sh::TeamInfo info;
      info.slot = slot;
      float at[3] = {};
      if (vector_field_named(l, slot + 1, "origin", at)) info.origin = {at[0], at[1], at[2]};
      info.health = static_cast<int>(std::lround(field_named(l, slot + 1, "health")));
      info.armour = static_cast<int>(std::lround(field_named(l, slot + 1, "armorvalue")));
      info.items = static_cast<uint32_t>(field_named(l, slot + 1, "items"));
      book.take(info, t);
    }
  }
  hud::set_roster(hud, names, teams, l.server != nullptr ? 0 : -1, teamplay);
  rows_of(hud, book, places, t);
}

}  // namespace shooters_edge::client
