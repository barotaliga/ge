// A demo scanned for its kills (demo_scan.hpp).
//
// ge:summary scan_demo: deaths, frags matched into kills, rockets followed, each player's recent
// ge:summary heights and stacks
// ge:keywords scan deaths frags kills rockets airborne stack history timeline
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_highlights_test.cpp
#include "shooters_edge/client/demo_scan.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>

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

// One frame of a player, kept for the look back at his death.
struct Past {
  double t = 0;
  sh::Vec3f origin;
  int stack = 0, armour = 0;
};

// What the scan knows at one death, before its killer is matched.
struct Death {
  double t = 0;
  int victim = 0;
  bool gib = false;
  std::array<sh::Vec3f, kSlots> origins{};
  std::array<int32_t, kSlots> weapons{};
  std::array<double, kSlots> jumped{};  // each player's last jump across the map, timeline s
  sh::Vec3f victim_at;                  // where he stood the frame before
  bool airborne = false;
  int stack = 0, stack_armour = 0;
  double stack_s = 0;
  int32_t victim_weapon = 0, victim_items = 0;  // his active weapon and items while last alive
  int32_t victim_rockets = 0;                   // and his rockets
};

struct Gain {
  double t = 0;
  int slot = 0;
  int left = 0;  // frags not yet given to a death
};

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

  std::array<std::vector<Past>, kSlots> past;
  std::array<bool, kSlots> was_dead{};
  std::array<int32_t, kSlots> was_health{};
  // Each player's weapon in hand and items while last alive (the hide: what a death drops).
  std::array<int32_t, kSlots> alive_weapon{}, alive_items{}, alive_rockets{};
  std::array<int32_t, kSlots> was_frags{};
  std::array<double, kSlots> jumped;
  jumped.fill(-1e9);
  std::vector<Death> deaths;
  std::vector<Gain> gains;
  std::vector<DemoFlight>& rockets = out.flights;
  std::vector<int> live_rocket;  // by entity number: an index into `flying` + 1 (0: none)
  std::vector<DemoFlight> flying;
  std::vector<int> flying_entity;

  const auto stat_of = [&](int slot, int stat) { return demo_player_stat(d, slot, stat); };
  // A game that tells every death itself is believed over what a player's state looks like.
  const bool told = s.format == DemoFormat::q3;
  int64_t notices_read = s.notices_taken;

  for (;;) {
    const TimedemoStep st = timedemo_step(t, error);
    if (st == TimedemoStep::error) return false;
    if (st == TimedemoStep::end) break;
    const double now = t.timeline.t;
    out.frames++;
    if (st == TimedemoStep::new_level) {
      out.levels++;
      was_dead.fill(false);
      was_health.fill(0);
      alive_weapon.fill(0);
      alive_items.fill(0);
      alive_rockets.fill(0);
      was_frags = s.frags;
      for (auto& p : past) p.clear();
      flying.clear();
      flying_entity.clear();
      live_rocket.clear();
    }
    out.tracked = s.player;
    if (tracks)
      for (size_t k = 0; k < static_cast<size_t>(kSlots) && k < s.players.size(); k++) {
        const DemoEntity& p = s.players[k];
        if (p.present) out.tracks[k].push_back({now, p.origin, p.angles.y, p.angles.x, p.dead});
      }
    // The rockets and grenades in flight: each followed while it is in the list.
    live_rocket.resize(s.entities.size(), 0);
    std::vector<bool> seen(flying.size(), false);
    for (size_t n = 1; n < s.entities.size(); n++) {
      const DemoEntity& e = s.entities[n];
      const std::string* model =
          e.present && e.model > 0 && static_cast<size_t>(e.model) < s.models.size()
              ? &s.models[static_cast<size_t>(e.model)]
              : nullptr;
      const bool missile = model != nullptr && (model->find("missile") != std::string::npos ||
                                                model->find("objects/rocket") != std::string::npos);
      const bool grenade = model != nullptr && model->find("grenade") != std::string::npos;
      int& at = live_rocket[n];
      if (!missile && !grenade) continue;
      if (at == 0) {
        DemoFlight f;
        f.t0 = f.t1 = now;
        f.from = f.to = e.origin;
        f.grenade = grenade;
        float nearest = kShooterReach;
        for (size_t k = 0; k < static_cast<size_t>(kSlots) && k < s.players.size(); k++) {
          const DemoEntity& p = s.players[k];
          if (!p.present || p.dead) continue;
          const float dp = dist(p.origin, e.origin);
          if (dp <= nearest) {
            nearest = dp;
            f.shooter = static_cast<int>(k);
          }
        }
        flying.push_back(f);
        flying_entity.push_back(static_cast<int>(n));
        seen.push_back(true);
        at = static_cast<int>(flying.size());
        if (missile) out.rockets++;
      } else {
        flying[static_cast<size_t>(at - 1)].to = e.origin;
        flying[static_cast<size_t>(at - 1)].t1 = now;
        seen[static_cast<size_t>(at - 1)] = true;
      }
    }
    for (size_t i = flying.size(); i-- > 0;) {  // gone this frame: landed
      if (seen[i]) continue;
      rockets.push_back(flying[i]);
      rockets.back().t1 = now;
      live_rocket[static_cast<size_t>(flying_entity[i])] = 0;
      flying.erase(flying.begin() + static_cast<std::ptrdiff_t>(i));
      flying_entity.erase(flying_entity.begin() + static_cast<std::ptrdiff_t>(i));
      for (int& a : live_rocket)
        if (a > static_cast<int>(i) + 1) a--;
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
      out.deaths++;
    }

    for (int k = 0; k < kSlots && static_cast<size_t>(k) < s.players.size(); k++) {
      const DemoEntity& p = s.players[static_cast<size_t>(k)];
      if (!p.present) continue;
      out.players |= 1u << k;
      if (!s.names[static_cast<size_t>(k)].empty())
        out.names[static_cast<size_t>(k)] = s.names[static_cast<size_t>(k)];
      const int32_t health = stat_of(k, kStatHealth);
      const int32_t armour = stat_of(k, kStatArmour);
      const bool dead =
          p.dead || (health >= 0 && health <= 0 && was_health[static_cast<size_t>(k)] > 0);
      std::vector<Past>& h = past[static_cast<size_t>(k)];
      if (!h.empty() && dist(p.origin, h.back().origin) >= kTeleportJump)
        jumped[static_cast<size_t>(k)] = now;
      if (dead && !was_dead[static_cast<size_t>(k)] && !told) {
        Death dd;
        dd.t = now;
        dd.victim = k;
        dd.gib = p.gib;
        for (int j = 0; j < kSlots && static_cast<size_t>(j) < s.players.size(); j++) {
          dd.origins[static_cast<size_t>(j)] = s.players[static_cast<size_t>(j)].origin;
          dd.weapons[static_cast<size_t>(j)] = stat_of(j, kStatActiveWeapon);
        }
        dd.jumped = jumped;
        dd.victim_weapon = alive_weapon[static_cast<size_t>(k)];
        dd.victim_items = alive_items[static_cast<size_t>(k)];
        dd.victim_rockets = alive_rockets[static_cast<size_t>(k)];
        dd.victim_at = h.empty() ? p.origin : h.back().origin;
        // In the air: well over the lowest he stood lately, and moving up or down.
        float floor = dd.victim_at.z;
        for (const Past& q : h)
          if (now - q.t <= kAirLookS) floor = std::min(floor, q.origin.z);
        float vz = 0;
        for (size_t i = h.size(); i-- > 0;)
          if (now - h[i].t >= 0.1 && i + 1 < h.size()) {
            const double dt = h.back().t - h[i].t;
            if (dt > 0) vz = static_cast<float>((h.back().origin.z - h[i].origin.z) / dt);
            break;
          }
        dd.airborne = dd.victim_at.z - floor >= kAirHeight && std::fabs(vz) >= kAirSpeed;
        // His stack at its most lately, and the latest moment it stood there.
        for (const Past& q : h) {
          if (now - q.t > kStackLookS) continue;
          if (q.stack >= dd.stack) {
            dd.stack = q.stack;
            dd.stack_armour = q.armour;
            dd.stack_s = now - q.t;
          }
        }
        deaths.push_back(dd);
        out.deaths++;
      }
      was_dead[static_cast<size_t>(k)] = dead;
      if (health >= 0) was_health[static_cast<size_t>(k)] = health;
      if (!dead) {
        const int32_t aw = stat_of(k, kStatActiveWeapon), it = stat_of(k, kStatItems);
        if (aw >= 0) alive_weapon[static_cast<size_t>(k)] = aw;
        if (it >= 0) alive_items[static_cast<size_t>(k)] = it;
        const int32_t rk = stat_of(k, kStatRockets);
        if (rk >= 0) alive_rockets[static_cast<size_t>(k)] = rk;
        h.push_back(
            {now, p.origin, health >= 0 ? health + std::max(armour, 0) : 0, std::max(armour, 0)});
        while (!h.empty() && now - h.front().t > kStackLookS + 0.5) h.erase(h.begin());
      }
    }
    for (int k = 0; k < kSlots; k++) {
      const int32_t gain = s.frags[static_cast<size_t>(k)] - was_frags[static_cast<size_t>(k)];
      if (gain > 0) gains.push_back({now, k, gain});
      was_frags[static_cast<size_t>(k)] = s.frags[static_cast<size_t>(k)];
    }
  }
  for (const DemoFlight& r : flying) rockets.push_back(r);
  out.length_s = t.timeline.t;
  out.map = s.map;
  out.frags = s.frags;

  // Each death given the nearest frag in time of another player within kKillMatchS.
  for (const Death& dd : deaths) {
    DemoKill k;
    k.t = dd.t;
    k.victim = dd.victim;
    k.gib = dd.gib;
    k.airborne = dd.airborne;
    k.stack = dd.stack;
    k.stack_armour = dd.stack_armour;
    k.stack_s = dd.stack_s;
    k.victim_at = dd.victim_at;
    k.victim_weapon = weapon_in_hand(dd.victim_weapon);
    k.victim_launcher = (dd.victim_items & kItemLauncher) != 0;
    k.victim_rockets = dd.victim_rockets;
    Gain* best = nullptr;
    for (Gain& g : gains) {
      if (g.left <= 0 || g.slot == dd.victim || std::fabs(g.t - dd.t) > kKillMatchS) continue;
      if (best == nullptr || std::fabs(g.t - dd.t) < std::fabs(best->t - dd.t)) best = &g;
    }
    if (best == nullptr) {
      out.unmatched++;
    } else {
      best->left--;
      k.killer = best->slot;
      k.weapon = weapon_in_hand(dd.weapons[static_cast<size_t>(k.killer)]);
      k.killer_at = dd.origins[static_cast<size_t>(k.killer)];
      k.distance = dist(k.killer_at, dd.victim_at);
      k.telefrag = k.distance <= kTelefragReach &&
                   dd.t - dd.jumped[static_cast<size_t>(k.killer)] <= kTelefragS;
      const bool rl = k.weapon == hud::Weapon::rocket_launcher;
      if (rl || k.weapon == hud::Weapon::grenade_launcher) {
        float nearest = kRocketReach;
        for (const DemoFlight& r : rockets) {
          if (r.grenade == rl || std::fabs(r.t1 - dd.t) > kRocketWindowS) continue;
          const float dv = dist(r.to, dd.victim_at);
          if (dv <= nearest) {
            nearest = dv;
            k.shot = true;
            k.shot_from = r.from;
            k.shot_to = r.to;
            if (rl) k.rocket_flight = dist(r.from, r.to);
          }
        }
      }
    }
    out.kills.push_back(k);
  }
  return true;
}

}  // namespace shooters_edge::client
