// A demo read into hot spots (demo_hotspots.hpp).
//
// ge:summary demo_hotspots: the pass that reads damage, attackers, deaths, rocket jumps and time
// ge:summary spent off any recording's frames
// ge:keywords demo_hotspots attacker beam blast aim fired rocket-jump landing stay speed
// ge:skill shooter replay bots
// ge:test tests/shooters_edge_demo_hotspots_test.cpp
#include "shooters_edge/client/demos/demo_hotspots.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooters_edge/client/demos/demo_scan.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"

namespace shooters_edge::client {

namespace {

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;

constexpr int kSlots = 32;
constexpr float kTeleportStep = 160;  // a frame's move this long is a teleport, units
constexpr int kMuzzleFlashBit = 2;    // a single-player demo's entity effects bit
constexpr int kWeaponChannel = 1;
constexpr std::array<const char*, 8> kWeaponWord = {"axe", "sg", "ssg", "ng",
                                                    "sng", "gl", "rl",  "lg"};

float dist(sh::Vec3f a, sh::Vec3f b) {
  const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

bool quake_family(DemoFormat f) {
  return f == DemoFormat::single || f == DemoFormat::client || f == DemoFormat::multiview;
}

// A player as the pass wants him this frame.
struct Seen {
  bool present = false, dead = false;
  sh::Vec3f origin;
  float yaw = 0;  // the view's, degrees
};

struct Past {
  double t = 0;
  sh::Vec3f origin;
};

struct Slot {
  std::vector<Past> past;  // the last second
  int32_t total = -1;      // health and armour (-1: unknown)
  bool alive = false;
  double fired = -1e9, flashed = kNeverFlashed, shot = kNeverFlashed, seen_t = -1e9;
  int beam_by = -1;
  double beam_t = -1e9, own_blast_t = -1e9;
  // A blast under him that may throw him, and the flight when it did.
  bool blast = false, flying = false;
  double blast_t = 0;
  sh::Vec3f blast_from;
  const char* kind = "rocket";
};

// The slot's place `back` seconds before `now`: the latest kept at or before it.
const Past* place_at(const Slot& s, double t) {
  for (size_t i = s.past.size(); i-- > 0;)
    if (s.past[i].t <= t + 1e-9) return &s.past[i];
  return nullptr;
}

// The velocity over [now - from - span, now - from], units/s; false when the track is too short.
bool velocity(const Slot& s, double now, double from, double span, sh::Vec3f& out) {
  const Past* a = place_at(s, now - from);
  const Past* b = place_at(s, now - from - span);
  if (a == nullptr || b == nullptr || a->t - b->t < span * 0.5) return false;
  const float dt = static_cast<float>(a->t - b->t);
  out = {(a->origin.x - b->origin.x) / dt, (a->origin.y - b->origin.y) / dt,
         (a->origin.z - b->origin.z) / dt};
  return true;
}

float speed_across(const Slot& s, double now) {
  sh::Vec3f v;
  if (!velocity(s, now, 0, kHotSpeedS, v)) return 0;
  return std::sqrt(v.x * v.x + v.y * v.y);
}

void frame_players(const Demo& d, std::array<Seen, kSlots>& out, int& own) {
  const DemoState& s = d.state;
  out.fill(Seen{});
  if (s.format == DemoFormat::single) {
    own = s.view_entity - 1;
    for (int k = 0; k < kSlots && k < s.max_clients; k++) {
      const size_t n = static_cast<size_t>(k) + 1;
      if (n >= s.entities.size() || !s.entities[n].present) continue;
      const DemoEntity& e = s.entities[n];
      out[static_cast<size_t>(k)] = {true, false, e.origin, e.angles.y};
      if (k == own) {
        out[static_cast<size_t>(k)].dead = s.stats[kStatHealth] <= 0;
        out[static_cast<size_t>(k)].yaw = s.angles.y;
      }
    }
    return;
  }
  own = s.player;
  for (size_t k = 0; k < static_cast<size_t>(kSlots) && k < s.players.size(); k++) {
    const DemoEntity& p = s.players[k];
    if (!p.present || s.spectator[k]) continue;
    const int32_t health = demo_player_stat(d, static_cast<int>(k), kStatHealth);
    out[k] = {true, p.dead || (health != -1 && health <= 0), p.origin, p.angles.y};
  }
  // The third generation sends the recording player no entity of his own: he stands under his eye.
  if (third_generation(s.format) && own >= 0 && own < kSlots) {
    sh::Vec3f at = s.eye;
    at.z -= s.view_height;
    out[static_cast<size_t>(own)] = {true, s.stats[kStatHealth] <= 0, at, s.angles.y};
  }
}

int32_t stat_of(const Demo& d, int slot, int own, int stat) {
  if (d.state.format == DemoFormat::single) return slot == own ? d.state.stats[stat] : -1;
  return demo_player_stat(d, slot, stat);
}

const char* weapon_word(const Demo& d, int slot, int own) {
  const DemoState& s = d.state;
  if (s.format == DemoFormat::q3)  // the recording player's weapon number
    return slot == own ? q3_weapon_word(s.stats[kStatActiveWeapon]) : "";
  if (s.format == DemoFormat::gen3) return "";  // its module's own numbers
  if (!quake_family(s.format)) {                // Quake II: the view model in a player's hand
    const int32_t gun = demo_player_stat(d, slot, kStatWeapon);
    if (gun <= 0 || static_cast<size_t>(gun) >= s.models.size()) return "";
    return q2_weapon_word(s.models[static_cast<size_t>(gun)]);
  }
  const int32_t active = stat_of(d, slot, own, kStatActiveWeapon);
  if (active < 0) return "";
  return kWeaponWord[static_cast<size_t>(weapon_in_hand(active))];
}

}  // namespace

const char* q2_weapon_word(std::string_view view_model) {
  struct Row {
    std::string_view folder;
    const char* word;
  };
  static constexpr Row kRows[] = {
      {"v_blast", "blaster"}, {"v_shotg", "sg"},        {"v_shotg2", "ssg"}, {"v_machn", "mg"},
      {"v_chain", "cg"},      {"v_handgr", "grenades"}, {"v_launch", "gl"},  {"v_rocket", "rl"},
      {"v_hyperb", "hb"},     {"v_rail", "rg"},         {"v_bfg", "bfg"},
  };
  const size_t end = view_model.rfind('/');
  if (end == std::string_view::npos) return "";
  const size_t start = view_model.rfind('/', end - 1);
  if (start == std::string_view::npos) return "";
  const std::string_view folder = view_model.substr(start + 1, end - start - 1);
  for (const Row& r : kRows)
    if (r.folder == folder) return r.word;
  return "";
}

const char* q3_weapon_word(int weapon) {
  static constexpr const char* kWords[] = {"",   "gauntlet", "mg", "sg", "gl",
                                           "rl", "lg",       "rg", "pg", "bfg"};
  return weapon >= 1 && weapon <= 9 ? kWords[weapon] : "";
}

const char* demo_family(DemoFormat f) {
  switch (f) {
    case DemoFormat::q2:
    case DemoFormat::q2_multiview:
      return "quake2";
    case DemoFormat::q3:
      return "quake3";
    case DemoFormat::gen3:
      return "gen3";
    default:
      return "quake";
  }
}

std::string demo_first_map(const Demo& opened) {
  Demo d = opened;
  std::string error;
  for (int k = 0; k < 4096 && d.state.map.empty(); k++)
    if (next_frame(d, error) != DemoRead::frame) break;
  return d.state.map;
}

bool demo_hotspots(const Demo& opened, const std::string& name, HotRead& out, std::string& error) {
  out = HotRead{};
  DemoScan scan;
  if (!scan_demo(opened, scan, error)) return false;
  Timedemo t;
  t.demo = opened;
  const Demo& d = t.demo;
  const DemoState& s = d.state;
  out.format = s.format;
  // A recording of every player (multiview) knows who killed whom; another sees one player's part.
  const bool every_player = s.format == DemoFormat::multiview || !d.multiview_source.empty();

  std::array<Slot, kSlots> slots;
  std::array<Seen, kSlots> seen;
  std::vector<double> map_seconds;
  sb::HotSpots* cur = nullptr;
  size_t cur_at = 0, next_kill = 0, first_flight = 0;
  double last = 0;
  const float aim_cos = static_cast<float>(
      ge::core::libm::cos(static_cast<double>(kHotAimDeg) * ge::core::kPi / 180));

  const auto level = [&]() {
    for (Slot& sl : slots) sl = Slot{};
    cur = nullptr;
    if (s.map.empty()) return;
    for (size_t i = 0; i < out.maps.size(); i++)
      if (out.maps[i].map == s.map) cur_at = i, cur = &out.maps[i];
    if (cur == nullptr) {
      out.maps.emplace_back();
      map_seconds.push_back(0);
      cur_at = out.maps.size() - 1;
      cur = &out.maps.back();
      cur->map = s.map;
      cur->game = demo_family(s.format);
    }
  };

  for (;;) {
    const TimedemoStep st = timedemo_step(t, error);
    if (st == TimedemoStep::error) return false;
    if (st == TimedemoStep::end) break;
    const double now = t.timeline.t;
    out.frames++;
    if (st == TimedemoStep::new_level || (cur == nullptr && !s.map.empty())) level();
    const double frame_s = now - last;
    last = now;
    if (cur == nullptr) continue;
    if (frame_s > 0 && frame_s <= 1) map_seconds[cur_at] += frame_s;
    int own = 0;
    frame_players(d, seen, own);
    const bool held = s.intermission || s.paused;

    // Who fired.
    for (int k = 0; k < kSlots; k++) {
      Slot& sl = slots[static_cast<size_t>(k)];
      const double flashed = s.flashed[static_cast<size_t>(k)];
      if (flashed != sl.flashed) sl.flashed = flashed, sl.fired = now;
      if (s.fired[static_cast<size_t>(k)] != sl.shot)
        sl.shot = s.fired[static_cast<size_t>(k)], sl.fired = now;
      if (s.format == DemoFormat::single && static_cast<size_t>(k) + 1 < s.entities.size() &&
          (s.entities[static_cast<size_t>(k) + 1].effects & kMuzzleFlashBit) != 0)
        sl.fired = now;
    }
    for (const DemoSound& snd : s.started) {
      const int k = snd.entity - 1;
      if (k >= 0 && k < kSlots && (snd.channel == kWeaponChannel || snd.flash >= 0))
        slots[static_cast<size_t>(k)].fired = now;
    }

    // Where everyone stands, and the time spent there.
    for (int k = 0; k < kSlots; k++) {
      Slot& sl = slots[static_cast<size_t>(k)];
      const Seen& p = seen[static_cast<size_t>(k)];
      if (!p.present || p.dead) {
        sl.past.clear();
        sl.blast = sl.flying = false;
        continue;
      }
      if (!sl.past.empty() && dist(sl.past.back().origin, p.origin) >= kTeleportStep) {
        sl.past.clear();
        sl.blast = sl.flying = false;
      }
      sl.past.push_back({now, p.origin});
      while (sl.past.size() > 2 && now - sl.past.front().t > 1.0) sl.past.erase(sl.past.begin());
      const double dt = now - sl.seen_t;
      if (!held && dt > 0 && dt <= kHotStayGapS)
        sb::add_stay(*cur, p.origin, static_cast<float>(dt), speed_across(sl, now));
      sl.seen_t = now;
    }

    // Beams and blasts.
    for (const DemoEffect& e : s.effects) {
      if (e.kind == DemoEffectKind::beam) {
        const int a = e.entity - 1;
        if (a < 0 || a >= kSlots) continue;
        for (int v = 0; v < kSlots; v++) {
          const Seen& p = seen[static_cast<size_t>(v)];
          if (v == a || !p.present || p.dead || dist(e.end, p.origin) > kHotBeamNear) continue;
          slots[static_cast<size_t>(v)].beam_by = a;
          slots[static_cast<size_t>(v)].beam_t = now;
        }
      } else if (e.kind == DemoEffectKind::explosion) {
        for (int k = 0; k < kSlots; k++) {
          Slot& sl = slots[static_cast<size_t>(k)];
          const Seen& p = seen[static_cast<size_t>(k)];
          if (!p.present || p.dead || now - sl.fired > kHotFiredS ||
              dist(e.at, p.origin) > kHotOwnBlast)
            continue;
          sl.own_blast_t = now;
          if (sl.flying) continue;
          sl.blast = true;
          sl.blast_t = now;
          sl.blast_from = p.origin;
          sl.kind = std::string_view(weapon_word(d, k, own)) == "gl" ? "grenade" : "rocket";
        }
      }
    }

    // Damage.
    while (first_flight < scan.flights.size() && scan.flights[first_flight].t1 < now - 1.0)
      first_flight++;
    for (int v = 0; v < kSlots; v++) {
      Slot& sl = slots[static_cast<size_t>(v)];
      const Seen& p = seen[static_cast<size_t>(v)];
      const int32_t health = stat_of(d, v, own, kStatHealth);
      const int32_t armour = stat_of(d, v, own, kStatArmour);
      const int32_t total = health < 0 && armour < 0 ? -1 : health + std::max(armour, 0);
      const bool alive = p.present && !p.dead && health > 0;
      if (sl.alive && alive && sl.total > 0 && sl.total <= kHotMostStack && total >= 0 &&
          sl.total - total > 1 && !held) {
        const int32_t damage = sl.total - total;
        int by = -1;
        const char* weapon = nullptr;
        bool own_blast = now - sl.own_blast_t <= kHotBlowS;
        if (now - sl.beam_t <= kHotBlowS) {
          by = sl.beam_by;
          weapon = "lg";
        }
        if (by < 0 && !own_blast) {
          float nearest = kHotBlastReach;
          for (size_t i = first_flight; i < scan.flights.size(); i++) {
            const ge::shooter::Flight& f = scan.flights[i];
            if (f.t1 > now + 0.05) break;
            if (now - f.t1 > kHotBlowS || f.shooter < 0) continue;
            const float df = dist(f.to, p.origin);
            if (df > nearest) continue;
            nearest = df;
            by = f.shooter;
            weapon = f.grenade ? "gl" : "rl";
          }
          if (by == v) own_blast = true, by = -1;
        }
        if (by < 0 && !own_blast) {
          float best = aim_cos;
          for (int a = 0; a < kSlots; a++) {
            const Seen& q = seen[static_cast<size_t>(a)];
            const Slot& qs = slots[static_cast<size_t>(a)];
            if (a == v || !q.present || q.dead || now - qs.fired > kHotFiredS) continue;
            const std::string& ta = s.teams[static_cast<size_t>(a)];
            if (!ta.empty() && ta == s.teams[static_cast<size_t>(v)] &&
                scan.format != DemoFormat::single)
              continue;
            const float dx = p.origin.x - q.origin.x, dy = p.origin.y - q.origin.y;
            const float len = std::sqrt(dx * dx + dy * dy);
            if (len < 1) continue;
            const double yaw = static_cast<double>(q.yaw) * ge::core::kPi / 180;
            const float dot = (dx * static_cast<float>(ge::core::libm::cos(yaw)) +
                               dy * static_cast<float>(ge::core::libm::sin(yaw))) /
                              len;
            if (dot >= best) best = dot, by = a;
          }
          if (by >= 0) weapon = weapon_word(d, by, own);
        }
        if (!own_blast) {
          sb::HotEvent e;
          e.at = p.origin;
          e.damage = damage;
          if (by >= 0 && seen[static_cast<size_t>(by)].present) {
            e.kind = sb::HotKind::hit;
            e.from = seen[static_cast<size_t>(by)].origin;
            e.speed = speed_across(slots[static_cast<size_t>(by)], now);
            e.what = weapon != nullptr ? weapon : "";
          } else {
            e.kind = sb::HotKind::hurt;
            e.what = every_player ? "world" : "unknown";
          }
          cur->events.push_back(std::move(e));
        }
      }
      // A single-player demo's own death (the scan reads the multiplayer formats' alone).
      if (s.format == DemoFormat::single && v == own && sl.alive && p.present && health <= 0) {
        sb::HotEvent e;
        e.kind = sb::HotKind::death;
        e.at = p.origin;
        e.what = "unknown";
        cur->events.push_back(std::move(e));
      }
      if (total >= 0) sl.total = total;
      sl.alive = alive;
    }

    // Rocket jumps: thrown, then followed to the landing.
    for (int k = 0; k < kSlots; k++) {
      Slot& sl = slots[static_cast<size_t>(k)];
      const Seen& p = seen[static_cast<size_t>(k)];
      if (!p.present || p.dead) continue;
      sh::Vec3f va, vb;
      if (sl.blast && !sl.flying) {
        if (now - sl.blast_t > kHotJumpS) {
          sl.blast = false;
        } else if (sl.past.size() >= 2) {
          const Past& a = sl.past[sl.past.size() - 1];
          const Past& b = sl.past[sl.past.size() - 2];
          if (a.t > b.t &&
              (a.origin.z - b.origin.z) / static_cast<float>(a.t - b.t) >= kHotJumpRise)
            sl.flying = true;
        }
      } else if (sl.flying) {
        const double flown = now - sl.blast_t;
        if (flown > kHotJumpMostS) {
          sl.blast = sl.flying = false;
        } else if (flown >= 3 * kHotLandS && velocity(sl, now, 0, kHotLandS, va) &&
                   velocity(sl, now, kHotLandS, kHotLandS, vb) &&
                   va.z - vb.z > -0.5f * kHotGravity * static_cast<float>(kHotLandS)) {
          const Past* land = place_at(sl, now - kHotLandS);
          const sh::Vec3f to = land != nullptr ? land->origin : p.origin;
          const float dx = to.x - sl.blast_from.x, dy = to.y - sl.blast_from.y;
          if (std::sqrt(dx * dx + dy * dy) >= kHotJumpFar ||
              std::fabs(to.z - sl.blast_from.z) >= kHotJumpHigh) {
            sb::HotEvent e;
            e.kind = sb::HotKind::jump;
            e.from = sl.blast_from;
            e.at = to;
            e.what = sl.kind;
            cur->events.push_back(std::move(e));
          }
          sl.blast = sl.flying = false;
        }
      }
    }

    // The scan's kills that fell this frame.
    for (; next_kill < scan.kills.size() && scan.kills[next_kill].t <= now + 1e-9; next_kill++) {
      const DemoKill& k = scan.kills[next_kill];
      sb::HotEvent e;
      e.at = k.victim_at;
      // A killer the recording never showed (out of the recording player's sight) has no place.
      const bool placed =
          k.killer >= 0 && (k.killer_at.x != 0 || k.killer_at.y != 0 || k.killer_at.z != 0);
      const bool is_told = k.told[0] != 0;
      if (is_told && !placed) {
        // The game said by whom and how: a player out of sight, his own doing, or the map's.
        e.kind = sb::HotKind::death;
        e.what = k.killer < 0 ? k.told : k.killer == k.victim ? "self" : "player";
      } else if (placed) {
        e.kind = sb::HotKind::kill;
        e.from = k.killer_at;
        e.speed = speed_across(slots[static_cast<size_t>(k.killer)], now);
        if (is_told)
          e.what = k.told;
        else if (k.telefrag)
          e.what = "telefrag";
        else if (quake_family(s.format))
          e.what = kWeaponWord[static_cast<size_t>(k.weapon)];
        else
          e.what = weapon_word(d, k.killer, own);
      } else {
        e.kind = sb::HotKind::death;
        // Only a recording of every player knows that no player did it.
        e.what = k.killer >= 0 || !every_player ? "unknown" : "world";
        for (size_t i = first_flight; i < scan.flights.size(); i++) {
          const ge::shooter::Flight& f = scan.flights[i];
          if (f.t1 > now + 0.05) break;
          if (f.shooter == k.victim && now - f.t1 <= kHotBlowS + 0.1 &&
              dist(f.to, k.victim_at) <= kHotBlastReach)
            e.what = "self";
        }
        if (now - slots[static_cast<size_t>(k.victim)].own_blast_t <= kHotBlowS + 0.1)
          e.what = "self";
      }
      cur->events.push_back(std::move(e));
    }
  }
  out.seconds = t.timeline.t;
  for (size_t i = 0; i < out.maps.size(); i++)
    out.maps[i].sources.push_back(
        {name, map_seconds[i], static_cast<int64_t>(out.maps[i].events.size())});
  return true;
}

}  // namespace shooters_edge::client
