// A match's kills found in its frames (match_scan.hpp).
//
// ge:summary MatchScan: deaths, frags matched into kills, flights followed, each player's recent
// ge:summary heights and stacks
// ge:keywords match-scan deaths frags kills rockets airborne stack history flights
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_highlights_test.cpp
#include "shooter/match_scan.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace ge::shooter {

namespace {

float dist(Vec3f a, Vec3f b) {
  const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
  return static_cast<float>(std::sqrt(static_cast<double>(dx * dx + dy * dy + dz * dz)));
}

}  // namespace

void MatchScan::level(const std::array<int32_t, kMatchSlots>& frags) {
  was_dead_.fill(false);
  was_health_.fill(0);
  alive_weapon_.fill(0);
  alive_items_.fill(0);
  alive_rockets_.fill(0);
  was_frags_ = frags;
  for (auto& p : past_) p.clear();
  flying_.clear();
  flying_entity_.clear();
  live_.clear();
}

void MatchScan::follow_shots(const MatchFrame& f) {
  const double now = f.t;
  live_.resize(f.entities, 0);
  std::vector<bool> seen(flying_.size(), false);
  for (const MatchShot& e : f.shots) {
    int& at = live_[static_cast<size_t>(e.entity)];
    if (at == 0) {
      Flight fl;
      fl.t0 = fl.t1 = now;
      fl.from = fl.to = e.origin;
      fl.grenade = e.grenade;
      float nearest = kShooterReach;
      for (int k = 0; k < kMatchSlots && k < f.players; k++) {
        const MatchPlayer& p = f.player[static_cast<size_t>(k)];
        if (!p.present || p.dead) continue;
        const float dp = dist(p.origin, e.origin);
        if (dp <= nearest) {
          nearest = dp;
          fl.shooter = k;
        }
      }
      flying_.push_back(fl);
      flying_entity_.push_back(e.entity);
      seen.push_back(true);
      at = static_cast<int>(flying_.size());
      if (e.missile) rockets++;
    } else {
      flying_[static_cast<size_t>(at - 1)].to = e.origin;
      flying_[static_cast<size_t>(at - 1)].t1 = now;
      seen[static_cast<size_t>(at - 1)] = true;
    }
  }
  for (size_t i = flying_.size(); i-- > 0;) {  // gone this frame: landed
    if (seen[i]) continue;
    flights.push_back(flying_[i]);
    flights.back().t1 = now;
    live_[static_cast<size_t>(flying_entity_[i])] = 0;
    flying_.erase(flying_.begin() + static_cast<std::ptrdiff_t>(i));
    flying_entity_.erase(flying_entity_.begin() + static_cast<std::ptrdiff_t>(i));
    for (int& a : live_)
      if (a > static_cast<int>(i) + 1) a--;
  }
}

void MatchScan::frame(const MatchFrame& f, bool find_deaths) {
  const double now = f.t;
  follow_shots(f);
  for (int k = 0; k < kMatchSlots && k < f.players; k++) {
    const size_t ks = static_cast<size_t>(k);
    const MatchPlayer& p = f.player[ks];
    if (!p.present) continue;
    const int32_t health = p.health;
    const int32_t armour = p.armour;
    const bool dead = p.dead || (health >= 0 && health <= 0 && was_health_[ks] > 0);
    std::vector<Past>& h = past_[ks];
    if (!h.empty() && dist(p.origin, h.back().origin) >= kTeleportJump) jumped_[ks] = now;
    if (dead && !was_dead_[ks] && find_deaths) {
      Death dd;
      dd.t = now;
      dd.victim = k;
      dd.gib = p.gib;
      for (int j = 0; j < kMatchSlots && j < f.players; j++) {
        const size_t js = static_cast<size_t>(j);
        dd.origins[js] = f.player[js].origin;
        dd.weapons[js] = f.player[js].active;
        dd.launches[js] = f.player[js].launch;
      }
      dd.jumped = jumped_;
      dd.victim_weapon = alive_weapon_[ks];
      dd.victim_items = alive_items_[ks];
      dd.victim_rockets = alive_rockets_[ks];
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
      found_.push_back(dd);
      deaths++;
    }
    was_dead_[ks] = dead;
    if (health >= 0) was_health_[ks] = health;
    if (!dead) {
      if (p.active >= 0) alive_weapon_[ks] = p.active;
      if (p.items >= 0) alive_items_[ks] = p.items;
      if (p.rockets >= 0) alive_rockets_[ks] = p.rockets;
      h.push_back(
          {now, p.origin, health >= 0 ? health + std::max(armour, 0) : 0, std::max(armour, 0)});
      while (!h.empty() && now - h.front().t > kStackLookS + 0.5) h.erase(h.begin());
    }
  }
  for (int k = 0; k < kMatchSlots; k++) {
    const size_t ks = static_cast<size_t>(k);
    const int32_t gain = f.frags[ks] - was_frags_[ks];
    if (gain > 0) gains_.push_back({now, k, gain});
    was_frags_[ks] = f.frags[ks];
  }
}

void MatchScan::finish() {
  for (const Flight& r : flying_) flights.push_back(r);
  flying_.clear();
  flying_entity_.clear();
  // Each death given the nearest frag in time of another player within kKillMatchS.
  for (const Death& dd : found_) {
    MatchKill k;
    k.t = dd.t;
    k.victim = dd.victim;
    k.gib = dd.gib;
    k.airborne = dd.airborne;
    k.stack = dd.stack;
    k.stack_armour = dd.stack_armour;
    k.stack_s = dd.stack_s;
    k.victim_at = dd.victim_at;
    k.victim_active = dd.victim_weapon;
    k.victim_items = dd.victim_items;
    k.victim_rockets = dd.victim_rockets;
    Gain* best = nullptr;
    for (Gain& g : gains_) {
      if (g.left <= 0 || g.slot == dd.victim || std::fabs(g.t - dd.t) > kKillMatchS) continue;
      if (best == nullptr || std::fabs(g.t - dd.t) < std::fabs(best->t - dd.t)) best = &g;
    }
    if (best == nullptr) {
      unmatched++;
    } else {
      best->left--;
      k.killer = best->slot;
      const size_t ks = static_cast<size_t>(k.killer);
      k.killer_active = dd.weapons[ks];
      k.killer_at = dd.origins[ks];
      k.distance = dist(k.killer_at, dd.victim_at);
      k.telefrag = k.distance <= kTelefragReach && dd.t - dd.jumped[ks] <= kTelefragS;
      const Launch launch = dd.launches[ks];
      k.launch = launch;
      const bool rl = launch == Launch::rocket;
      if (launch != Launch::none) {
        float nearest = kRocketReach;
        for (const Flight& r : flights) {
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
    kills.push_back(k);
  }
  found_.clear();
}

}  // namespace ge::shooter
