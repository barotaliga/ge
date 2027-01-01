// A demo scanned for its kills (demo_scan.hpp).
//
// ge:summary DemoScanner: a recording's frames fed to the shooter's match scan as they come, its
// ge:summary kills in the game's weapons, the told deaths of a game that tells them
// ge:keywords scan demo_scanner live deaths frags kills rockets timeline match-frame told notices
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_highlights_test.cpp
#include "shooters_edge/client/demos/demo_scan.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

#include "shooters_edge/client/demos/demo_players.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"

namespace shooters_edge::client {

namespace {

namespace sh = ge::shooter;

constexpr int kSlots = 32;
constexpr int kWeaponBits[hud::kGuns] = {1, 2, 4, 8, 16, 32, 64};  // the active-weapon stat's bits
constexpr int32_t kItemLauncher = 32;  // the rocket launcher's bit in the items stat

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

namespace {

// What the killer's weapon throws, off the word a game tells a death with.
sh::Launch launch_of_word(std::string_view what) {
  if (what == "rl") return sh::Launch::rocket;
  if (what == "gl") return sh::Launch::grenade;
  if (what == "rg") return sh::Launch::slug;
  return sh::Launch::none;
}

}  // namespace

void DemoScanner::begin(const Demo& d) {
  *this = DemoScanner{};
  out.format = d.state.format;
  notices_read_ = d.state.notices_taken;
}

void DemoScanner::read_players(const Demo& d) {
  const DemoState& s = d.state;
  const auto stat_of = [&](int slot, int stat) { return demo_player_stat(d, slot, stat); };
  // Quake II's beam-gun bit is its precise weapons', the railgun first of them.
  const bool slugs = s.format == DemoFormat::q2 || s.format == DemoFormat::q2_multiview;
  for (int k = 0; k < frame_.players; k++) {
    const DemoEntity& p = s.players[static_cast<size_t>(k)];
    sh::MatchPlayer& m = frame_.player[static_cast<size_t>(k)];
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
    if (slugs && weapon_in_hand(m.active) == hud::Weapon::beam_gun) m.launch = sh::Launch::slug;
  }
  // A player the game sends no entity of is where it says he stands.
  if (s.own_at && s.player >= 0 && s.player < frame_.players) {
    sh::MatchPlayer& me = frame_.player[static_cast<size_t>(s.player)];
    if (!me.present && !s.intermission) {
      me.present = true;
      me.dead = s.stats[kStatHealth] <= 0;
      me.origin = *s.own_at;
    }
  }
}

void DemoScanner::read_shots(const DemoState& s) {
  frame_.entities = s.entities.size();
  frame_.shots.clear();
  for (size_t n = 1; n < s.entities.size(); n++) {
    const DemoEntity& e = s.entities[n];
    if (!e.present) continue;
    if (e.shot != sh::Launch::none) {  // the game's reader says what it is
      frame_.shots.push_back({static_cast<int>(n), e.origin, e.shot == sh::Launch::rocket,
                              e.shot == sh::Launch::grenade});
      continue;
    }
    if (e.model <= 0 || static_cast<size_t>(e.model) >= s.models.size()) continue;
    const std::string& model = s.models[static_cast<size_t>(e.model)];
    const bool missile = model.find("missile") != std::string::npos ||
                         model.find("objects/rocket") != std::string::npos;
    const bool grenade =  // one thrown, not a box of them lying there
        model.find("grenade") != std::string::npos && model.find("items/") == std::string::npos;
    if (missile || grenade)
      frame_.shots.push_back({static_cast<int>(n), e.origin, missile, grenade});
  }
}

void DemoScanner::read_told(const DemoState& s) {
  for (; notices_read_ < s.notices_taken; notices_read_++) {
    const int64_t back = s.notices_taken - notices_read_;
    if (back > static_cast<int64_t>(s.notices.size())) continue;  // more than are kept
    const DemoNotice& n = s.notices[s.notices.size() - static_cast<size_t>(back)];
    const auto team = [&](int slot) {
      return slot >= 0 && static_cast<size_t>(slot) < s.teams.size()
                 ? std::string_view(s.teams[static_cast<size_t>(slot)])
                 : std::string_view();
    };
    match_.tell({.victim = n.victim,
                 .killer = n.killer,
                 .what = n.what,
                 .launch = launch_of_word(n.what),
                 .telefrag = std::string_view(n.what) == "telefrag",
                 .mate = n.killer != n.victim && !team(n.killer).empty() &&
                         team(n.killer) == team(n.victim),
                 .at = n.at});
  }
}

void DemoScanner::frame(const Demo& d, double now, bool new_level, bool tracks) {
  const DemoState& s = d.state;
  out.frames++;
  if (new_level) {
    out.levels++;
    match_.level(s.frags);
  }
  out.length_s = now;
  out.tracked = s.player;
  if (tracks) {
    out.eyes.push_back({now, s.eye, s.angles.y, s.angles.x, s.stats[kStatHealth] <= 0});
    for (size_t k = 0; k < static_cast<size_t>(kSlots) && k < s.players.size(); k++) {
      const DemoEntity& p = s.players[k];
      if (!p.present) continue;
      const sh::Vec3f look = player_look(s, static_cast<int>(k), p);
      out.tracks[k].push_back({now, p.origin, look.y, look.x, p.dead});
    }
  }
  // The frame as the scan reads it: every player, and the rockets and grenades.
  frame_.t = now;
  frame_.players = static_cast<int>(std::min(s.players.size(), static_cast<size_t>(kSlots)));
  read_players(d);
  frame_.frags = s.frags;
  read_shots(s);
  read_told(s);
  told_.read(s.prints, now, now, out.told);
  for (int k = 0; k < frame_.players; k++) {
    if (!s.players[static_cast<size_t>(k)].present) continue;
    out.players |= 1u << k;
    if (!s.names[static_cast<size_t>(k)].empty())
      out.names[static_cast<size_t>(k)] = s.names[static_cast<size_t>(k)];
  }
  // A game that tells every death itself is believed over what a player's state looks like.
  match_.frame(frame_, s.format != DemoFormat::q3);
  out.map = s.map;
  out.frags = s.frags;
  take_kills();
}

void DemoScanner::finish() {
  match_.finish();
  take_kills();
  out.flights = std::move(match_.flights);
}

// The scan's new kills in the game's words: its weapons, and the rocket launcher among the items.
void DemoScanner::take_kills() {
  out.rockets = match_.rockets;
  out.deaths = match_.deaths;
  out.unmatched = match_.unmatched;
  out.hurts.insert(out.hurts.end(), match_.hurts.begin(), match_.hurts.end());
  match_.hurts.clear();
  for (size_t i = out.kills.size(); i < match_.kills.size(); i++) {
    const sh::MatchKill& m = match_.kills[i];
    DemoKill k;
    static_cast<sh::MatchKill&>(k) = m;
    if (m.killer >= 0) k.weapon = weapon_in_hand(m.killer_active);
    k.victim_weapon = weapon_in_hand(m.victim_active);
    k.victim_launcher = (std::max(m.victim_items, 0) & kItemLauncher) != 0;
    out.kills.push_back(k);
  }
}

bool scan_demo(const Demo& opened, DemoScan& out, std::string& error, bool tracks) {
  out = DemoScan{};
  Timedemo t;
  t.demo = opened;
  DemoScanner scan;
  scan.begin(t.demo);
  for (;;) {
    const TimedemoStep st = timedemo_step(t, error);
    if (st == TimedemoStep::error) return false;
    if (st == TimedemoStep::end) break;
    scan.frame(t.demo, t.timeline.t, st == TimedemoStep::new_level, tracks);
  }
  scan.finish();
  out = std::move(scan.out);
  out.length_s = t.timeline.t;
  return true;
}

}  // namespace shooters_edge::client
