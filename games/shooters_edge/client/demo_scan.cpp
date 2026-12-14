// A demo scanned for its kills (demo_scan.hpp).
//
// ge:summary scan_demo: a recording's frames fed to the shooter's match scan, its kills in the
// ge:summary game's weapons, the told deaths of a game that tells them
// ge:keywords scan deaths frags kills rockets timeline match-frame told notices
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_highlights_test.cpp
#include "shooters_edge/client/demo_scan.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

#include "shooters_edge/client/timedemo.hpp"

namespace shooters_edge::client {

namespace {

namespace sh = ge::shooter;

constexpr int kSlots = 32;
constexpr int kWeaponBits[hud::kGuns] = {1, 2, 4, 8, 16, 32, 64};  // the active-weapon stat's bits
constexpr int32_t kItemLauncher = 32;  // the rocket launcher's bit in the items stat

float dist(sh::Vec3f a, sh::Vec3f b) {
  const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
  return static_cast<float>(std::sqrt(static_cast<double>(dx * dx + dy * dy + dz * dz)));
}

sh::Launch launch_of(int32_t active) {
  const hud::Weapon w = weapon_in_hand(active);
  if (w == hud::Weapon::rocket_launcher) return sh::Launch::rocket;
  if (w == hud::Weapon::grenade_launcher) return sh::Launch::grenade;
  return sh::Launch::none;
}

}  // namespace

hud::Weapon weapon_in_hand(int32_t active) {
  for (int k = 0; k < hud::kGuns; k++)
    if (active == kWeaponBits[k]) return static_cast<hud::Weapon>(k + 1);
  return hud::Weapon::melee;
}

int32_t demo_player_stat(const Demo& d, int slot, int stat) {
  const DemoState& s = d.state;
  // A multiview recording's: the multiplayer's own, Quake II's in its view (q2_demo_mvd2.hpp).
  if ((s.format == DemoFormat::multiview || !d.multiview_source.empty()) &&
      static_cast<size_t>(slot) < d.player_stats.size())
    return d.player_stats[static_cast<size_t>(slot)][static_cast<size_t>(stat)];
  if (slot == s.player) return s.stats[stat];
  return -1;  // unknown
}

bool scan_demo(const Demo& opened, DemoScan& out, std::string& error, bool tracks) {
  out = DemoScan{};
  Timedemo t;
  t.demo = opened;
  const Demo& d = t.demo;
  const DemoState& s = d.state;
  out.format = s.format;

  sh::MatchScan scan;
  sh::MatchFrame f;
  const auto stat_of = [&](int slot, int stat) { return demo_player_stat(d, slot, stat); };
  // A game that tells every death itself is believed over what a player's state looks like.
  const bool told = s.format == DemoFormat::q3;
  int64_t notices_read = s.notices_taken;
  int64_t told_deaths = 0;

  for (;;) {
    const TimedemoStep st = timedemo_step(t, error);
    if (st == TimedemoStep::error) return false;
    if (st == TimedemoStep::end) break;
    const double now = t.timeline.t;
    out.frames++;
    if (st == TimedemoStep::new_level) {
      out.levels++;
      scan.level(s.frags);
    }
    out.tracked = s.player;
    if (tracks)
      for (size_t k = 0; k < static_cast<size_t>(kSlots) && k < s.players.size(); k++) {
        const DemoEntity& p = s.players[k];
        if (p.present) out.tracks[k].push_back({now, p.origin, p.angles.y, p.angles.x, p.dead});
      }

    // The frame as the scan reads it: every player, and the rockets and grenades by their models.
    f.t = now;
    f.players = static_cast<int>(std::min(s.players.size(), static_cast<size_t>(kSlots)));
    for (int k = 0; k < f.players; k++) {
      const DemoEntity& p = s.players[static_cast<size_t>(k)];
      sh::MatchPlayer& m = f.player[static_cast<size_t>(k)];
      m.present = p.present;
      m.dead = p.dead;
      m.gib = p.gib;
      m.origin = p.origin;
      m.health = stat_of(k, kStatHealth);
      m.armour = stat_of(k, kStatArmour);
      m.active = stat_of(k, kStatActiveWeapon);
      m.items = stat_of(k, kStatItems);
      m.rockets = stat_of(k, kStatRockets);
      m.launch = launch_of(m.active);
    }
    f.frags = s.frags;
    f.entities = s.entities.size();
    f.shots.clear();
    for (size_t n = 1; n < s.entities.size(); n++) {
      const DemoEntity& e = s.entities[n];
      const std::string* model =
          e.present && e.model > 0 && static_cast<size_t>(e.model) < s.models.size()
              ? &s.models[static_cast<size_t>(e.model)]
              : nullptr;
      if (model == nullptr) continue;
      const bool missile = model->find("missile") != std::string::npos ||
                           model->find("objects/rocket") != std::string::npos;
      const bool grenade = model->find("grenade") != std::string::npos;
      if (missile || grenade) f.shots.push_back({static_cast<int>(n), e.origin, missile, grenade});
    }

    // The deaths told since the last frame, each a kill as the game gave it.
    for (; notices_read < s.notices_taken; notices_read++) {
      const int64_t back = s.notices_taken - notices_read;
      if (back > static_cast<int64_t>(s.notices.size())) continue;  // more than are kept
      const DemoNotice& n = s.notices[s.notices.size() - static_cast<size_t>(back)];
      DemoKill k;
      k.t = now;
      k.victim = n.victim;
      k.killer = n.killer;
      k.told = n.what;
      k.victim_at = n.at;
      k.telefrag = std::string_view(n.what) == "telefrag";
      const bool other = n.killer >= 0 && n.killer != n.victim;
      if (other && static_cast<size_t>(n.killer) < s.players.size() &&
          s.players[static_cast<size_t>(n.killer)].present) {
        k.killer_at = s.players[static_cast<size_t>(n.killer)].origin;
        k.distance = dist(k.killer_at, k.victim_at);
      } else if (other && n.killer == s.player) {
        // The recording player has no entity of his own in this game: he stands under his eye.
        k.killer_at = s.eye;
        k.killer_at.z -= s.view_height;
        k.distance = dist(k.killer_at, k.victim_at);
      }
      out.kills.push_back(k);
      told_deaths++;
    }

    for (int k = 0; k < f.players; k++) {
      if (!s.players[static_cast<size_t>(k)].present) continue;
      out.players |= 1u << k;
      if (!s.names[static_cast<size_t>(k)].empty())
        out.names[static_cast<size_t>(k)] = s.names[static_cast<size_t>(k)];
    }
    scan.frame(f, !told);
  }
  scan.finish();
  out.length_s = t.timeline.t;
  out.map = s.map;
  out.frags = s.frags;
  out.flights = std::move(scan.flights);
  out.rockets = scan.rockets;
  out.deaths = told_deaths + scan.deaths;
  out.unmatched = scan.unmatched;

  // The scan's kills in the game's words: its weapons, and the rocket launcher among the items.
  for (const sh::MatchKill& m : scan.kills) {
    DemoKill k;
    k.t = m.t;
    k.killer = m.killer;
    k.victim = m.victim;
    if (m.killer >= 0) k.weapon = weapon_in_hand(m.killer_active);
    k.distance = m.distance;
    k.rocket_flight = m.rocket_flight;
    k.killer_at = m.killer_at;
    k.victim_at = m.victim_at;
    k.shot = m.shot;
    k.shot_from = m.shot_from;
    k.shot_to = m.shot_to;
    k.airborne = m.airborne;
    k.gib = m.gib;
    k.telefrag = m.telefrag;
    k.stack = m.stack;
    k.stack_s = m.stack_s;
    k.stack_armour = m.stack_armour;
    k.victim_weapon = weapon_in_hand(m.victim_active);
    k.victim_launcher = (m.victim_items & kItemLauncher) != 0;
    k.victim_rockets = m.victim_rockets;
    out.kills.push_back(k);
  }
  return true;
}

}  // namespace shooters_edge::client
