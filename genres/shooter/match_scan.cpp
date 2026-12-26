// A match's kills found in its frames (match_scan.hpp).
//
// ge:summary MatchScan: deaths, frags matched into kills, flights followed, each player's recent
// ge:summary heights and stacks
// ge:keywords match-scan deaths frags kills rockets airborne stack history flights launch
// ge:skill shooter replay
// ge:test tests/shooter_match_scan_test.cpp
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
  lived_.fill(0);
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

MatchScan::Death MatchScan::death_of(const MatchFrame& f, int victim) const {
  const double now = f.t;
  const size_t ks = static_cast<size_t>(victim);
  const std::vector<Past>& h = past_[ks];
  Death dd;
  dd.t = now;
  dd.victim = victim;
  dd.gib = f.player[ks].gib;
  for (int j = 0; j < kMatchSlots && j < f.players; j++) {
    const size_t js = static_cast<size_t>(j);
    dd.seen[js] = f.player[js].present;
    if (dd.seen[js]) dd.origins[js] = f.player[js].origin;
    dd.weapons[js] = f.player[js].active;
    dd.launches[js] = f.player[js].launch;
    if (was_dead_[js]) dd.dead_s[js] = static_cast<float>(now - lived_[js]);
  }
  dd.jumped = jumped_;
  dd.victim_weapon = alive_weapon_[ks];
  dd.victim_items = alive_items_[ks];
  dd.victim_rockets = alive_rockets_[ks];
  dd.victim_at = h.empty() ? f.player[ks].origin : h.back().origin;
  dd.path = h;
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
  return dd;
}

void MatchScan::frame(const MatchFrame& f, bool find_deaths) {
  const double now = f.t;
  follow_shots(f);
  for (const ToldDeath& d : told_) {
    if (d.victim < 0 || d.victim >= kMatchSlots) continue;
    Death dd = death_of(f, d.victim);
    dd.was_told = true;
    dd.told = d;
    // A path that ends somewhere else is not his last one (he was not among the frame's players).
    if (dd.path.empty() || now - dd.path.back().t > 0.5) {
      dd.path.clear();
      dd.airborne = false;
      dd.victim_at = d.at;
    }
    found_.push_back(std::move(dd));
    deaths++;
  }
  told_.clear();
  for (int k = 0; k < kMatchSlots && k < f.players; k++) {
    const size_t ks = static_cast<size_t>(k);
    const MatchPlayer& p = f.player[ks];
    // A told death's body may be torn a frame after the word of it, and gone.
    if (p.gib)
      for (Death& dd : found_)
        if (dd.was_told && dd.victim == k) dd.gib = true;
    if (!p.present) continue;
    const int32_t health = p.health;
    const int32_t armour = p.armour;
    const bool dead = p.dead || (health >= 0 && health <= 0 && was_health_[ks] > 0);
    std::vector<Past>& h = past_[ks];
    if (!h.empty() && dist(p.origin, h.back().origin) >= kTeleportJump) jumped_[ks] = now;
    if (dead && !was_dead_[ks] && find_deaths) {
      found_.push_back(death_of(f, k));
      deaths++;
    }
    was_dead_[ks] = dead;
    if (health >= 0) was_health_[ks] = health;
    if (!dead) {
      lived_[ks] = now;
      if (p.active >= 0) alive_weapon_[ks] = p.active;
      if (p.items >= 0) alive_items_[ks] = p.items;
      if (p.rockets >= 0) alive_rockets_[ks] = p.rockets;
      const int stack = health >= 0 ? health + std::max(armour, 0) : 0;
      if (!h.empty() && h.back().stack - stack >= kHurtLeast) hurts.push_back({now, k});
      h.push_back({now, p.origin, stack, std::max(armour, 0)});
      // Trimmed now and then, not every frame: the whole vector moves.
      if (now - h.front().t > kPathLookS * 1.5) {
        size_t old = 0;
        while (now - h[old].t > kPathLookS) old++;
        h.erase(h.begin(), h.begin() + static_cast<std::ptrdiff_t>(old));
      }
    }
  }
  for (int k = 0; k < kMatchSlots; k++) {
    const size_t ks = static_cast<size_t>(k);
    const int32_t gain = f.frags[ks] - was_frags_[ks];
    if (gain > 0) gains_.push_back({now, k, gain});
    was_frags_[ks] = f.frags[ks];
  }
  // What no later frame can change.
  size_t done = 0;
  while (done < found_.size() && now - found_[done].t > kKillMatchS) settle(found_[done++]);
  found_.erase(found_.begin(), found_.begin() + static_cast<std::ptrdiff_t>(done));
}

// The walk back along his path (match_scan.hpp's LAUNCHED).
void MatchScan::find_launch(const Death& dd, MatchKill& k) const {
  // The path at an even pace: what two samples a few ms apart say of a speed is the clock's
  // rounding, not his.
  constexpr double kStepS = 0.045;
  std::vector<Past> p;  // the latest first
  for (size_t i = dd.path.size(); i-- > 0;) {
    const Past& q = dd.path[i];
    if (dd.t - q.t > kPathLookS) break;
    if (!p.empty()) {
      const double dt = p.back().t - q.t;
      if (dt > 0.25 || dist(p.back().origin, q.origin) >= kTeleportJump) break;
      if (dt < kStepS) continue;
    }
    p.push_back(q);
  }
  if (p.size() < 4) return;
  const auto speed = [&](size_t i) {  // over the step that ends at p[i]
    const float s = static_cast<float>(1.0 / (p[i].t - p[i + 1].t));
    return (p[i].origin - p[i + 1].origin) * s;
  };
  // The speed change at p[i] less what a free fall gives it, per second.
  constexpr float kGravity = 800;
  constexpr float kFallSlack = 400;
  const auto falls = [&](size_t i) {
    const double dt = (p[i - 1].t - p[i + 1].t) * 0.5;
    const float a = static_cast<float>((speed(i - 1).z - speed(i).z) / dt);
    return a < -(kGravity - kFallSlack);
  };
  const auto blast_at = [&](size_t i) -> const Flight* {
    const Flight* best = nullptr;
    for (size_t n = flights.size(); n-- > 0;) {
      const Flight& r = flights[n];
      if (r.t1 < p[i].t - 1) break;  // in the order they landed
      if (r.t1 > dd.t - kLaunchLeastS) continue;
      if (r.t1 < p[i].t - 0.12 || r.t1 > p[i].t + 0.12) continue;
      if (dist(r.to, p[i].origin) > kLaunchReach) continue;
      if (best == nullptr || std::fabs(r.t1 - p[i].t) < std::fabs(best->t1 - p[i].t)) best = &r;
    }
    return best;
  };
  size_t i = 1;
  while (i + 1 < p.size()) {
    if (falls(i)) {
      i++;
      continue;
    }
    // A jolt, or the ground. The speed on either side of it, clear of the step it fell in.
    const size_t after = i >= 2 ? i - 2 : 0, before = std::min(i + 1, p.size() - 2);
    const Vec3f change = speed(after) - speed(before);
    const bool thrown = dist(change, Vec3f{}) >= kLaunchSpeed;
    const Flight* r = thrown ? blast_at(i) : nullptr;
    if (r == nullptr) {
      k.took_off = p[i].t;
      break;
    }
    k.launched = true;
    k.launcher = r->shooter;
    k.launch_fired = r->t0;
    k.launched_at = r->t1;
    k.took_off = r->t1;
    // On from before the blast: in the air there too, or this was the ground he left.
    const double at = r->t1;
    i++;
    while (i + 1 < p.size() && p[i - 1].t > at - 0.02) i++;
  }
  if (k.launched && !k.airborne)
    for (const Past& q : p)
      if (q.t <= k.launched_at) {
        k.airborne = dd.victim_at.z - q.origin.z >= kAirHeight;
        break;
      }
}

void MatchScan::settle(const Death& dd) {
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
  if (dd.was_told) {
    k.killer = dd.told.killer;
    k.told = dd.told.what;
    k.mate = dd.told.mate;
  } else {  // the nearest frag in time of another player within kKillMatchS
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
    }
  }
  if (k.killer >= 0 && k.killer < kMatchSlots && k.killer != k.victim) {
    const size_t ks = static_cast<size_t>(k.killer);
    k.killer_active = dd.weapons[ks];
    k.killer_at = dd.origins[ks];
    k.killer_dead_s = dd.dead_s[ks];
    if (dd.seen[ks]) k.distance = dist(k.killer_at, dd.victim_at);
    k.telefrag = dd.was_told ? dd.told.telefrag
                             : dd.seen[ks] && k.distance <= kTelefragReach &&
                                   dd.t - dd.jumped[ks] <= kTelefragS;
    k.launch = dd.was_told ? dd.told.launch : dd.launches[ks];
    const bool rl = k.launch == Launch::rocket;
    if (rl || k.launch == Launch::grenade) {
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
  find_launch(dd, k);
  kills.push_back(k);
}

void MatchScan::finish() {
  for (const Flight& r : flying_) flights.push_back(r);
  flying_.clear();
  flying_entity_.clear();
  live_.clear();
  for (const Death& dd : found_) settle(dd);
  found_.clear();
}

}  // namespace ge::shooter
