// Quake's items coming back clocked off the pickups heard (q1_items_back.hpp).
//
// ge:summary Quake's items coming back clocked off pickups heard (recordings, classic servers)
// ge:keywords q1 qw r_respawns item-back pickup respawn-time hologram q1_clock_items_back
// ge:keywords deathmatch
// ge:skill shooter replay
// ge:test tests/shooters_edge_q1_items_back_test.cpp
#include "shooters_edge/games/q1/client/q1_items_back.hpp"

#include <algorithm>
#include <cstdlib>

namespace shooters_edge::client {

namespace {

constexpr float kReach = 100;       // a taker stands this near the item he took, units
constexpr double kPickedFor = 0.5;  // a pickup heard waits this long for its item gone, s
constexpr double kOverdue = 5;      // one not back this long past its time is forgotten, s
constexpr double kKeptPast = 1;     // a hologram's entry kept this long past its time, s

struct Named {
  std::string_view name;
  Q1ItemKind kind;
};

constexpr Named kModels[] = {
    {"progs/armor.mdl", Q1ItemKind::armor},        {"maps/b_bh25.bsp", Q1ItemKind::health},
    {"maps/b_bh10.bsp", Q1ItemKind::health},       {"progs/g_shot.mdl", Q1ItemKind::weapon},
    {"progs/g_nail.mdl", Q1ItemKind::weapon},      {"progs/g_nail2.mdl", Q1ItemKind::weapon},
    {"progs/g_rock.mdl", Q1ItemKind::weapon},      {"progs/g_rock2.mdl", Q1ItemKind::weapon},
    {"progs/g_light.mdl", Q1ItemKind::weapon},     {"maps/b_shell0.bsp", Q1ItemKind::ammo},
    {"maps/b_shell1.bsp", Q1ItemKind::ammo},       {"maps/b_nail0.bsp", Q1ItemKind::ammo},
    {"maps/b_nail1.bsp", Q1ItemKind::ammo},        {"maps/b_rock0.bsp", Q1ItemKind::ammo},
    {"maps/b_rock1.bsp", Q1ItemKind::ammo},        {"maps/b_batt0.bsp", Q1ItemKind::ammo},
    {"maps/b_batt1.bsp", Q1ItemKind::ammo},        {"progs/quaddama.mdl", Q1ItemKind::quad},
    {"progs/invulner.mdl", Q1ItemKind::pentagram}, {"progs/invisibl.mdl", Q1ItemKind::ring},
    {"progs/suit.mdl", Q1ItemKind::suit},
};

constexpr Named kSounds[] = {
    {"items/armor1.wav", Q1ItemKind::armor},      {"items/health1.wav", Q1ItemKind::health},
    {"items/r_item1.wav", Q1ItemKind::health},    {"weapons/pkup.wav", Q1ItemKind::weapon},
    {"weapons/lock4.wav", Q1ItemKind::ammo},      {"items/damage.wav", Q1ItemKind::quad},
    {"items/protect.wav", Q1ItemKind::pentagram}, {"items/inv1.wav", Q1ItemKind::ring},
    {"items/suit.wav", Q1ItemKind::suit},
};

Q1ItemKind named(std::span<const Named> list, std::string_view name) {
  for (const Named& n : list)
    if (n.name == name) return n.kind;
  return Q1ItemKind::none;
}

// The deathmatch the game runs: a QuakeWorld server's info key; a single-player recording's game
// type (1 deathmatch, read as the first rules); none of either: 0, a game alone.
int deathmatch_of(const DemoState& s) {
  if (s.format == DemoFormat::single) return s.game_type == 1 ? 1 : 0;
  for (const auto& [key, value] : s.serverinfo)
    if (key == "deathmatch") return std::atoi(value.c_str());
  return 1;  // a QuakeWorld server that names none plays the first rules
}

std::string_view name_at(const std::vector<std::string>& list, int index) {
  return index > 0 && static_cast<size_t>(index) < list.size()
             ? std::string_view(list[static_cast<size_t>(index)])
             : std::string_view();
}

}  // namespace

Q1ItemKind q1_item_kind(std::string_view model) { return named(kModels, model); }

Q1ItemKind q1_pickup_kind(std::string_view sound) { return named(kSounds, sound); }

int q1_item_back_s(Q1ItemKind kind, int deathmatch) {
  switch (kind) {
    case Q1ItemKind::quad:
    case Q1ItemKind::suit:
      return 60;
    case Q1ItemKind::pentagram:
    case Q1ItemKind::ring:
      return 300;
    case Q1ItemKind::none:
      return 0;
    default:
      break;
  }
  if (deathmatch <= 0 || deathmatch == 2) return 0;  // alone, cooperative, or the old rules
  if (kind == Q1ItemKind::armor || kind == Q1ItemKind::health) return 20;
  if (kind == Q1ItemKind::ammo && (deathmatch == 3 || deathmatch == 5)) return 15;
  return 30;
}

void q1_clock_items_back(DemoState& s) {
  DemoItemWatch& w = s.item_watch;
  if (w.level != s.levels) w = {}, w.level = s.levels;
  if (s.items_told) return;
  const int deathmatch = deathmatch_of(s);
  if (deathmatch <= 0) return;
  // The items lying in this frame, each kept as what and where it is.
  if (w.lying.size() < s.entities.size()) w.lying.resize(s.entities.size());
  std::vector<bool> seen(w.lying.size(), false);
  for (size_t n = 0; n < s.entities.size(); ++n) {
    const DemoEntity& e = s.entities[n];
    if (!e.present || e.model <= 0) continue;
    if (q1_item_kind(name_at(s.models, e.model)) == Q1ItemKind::none) continue;
    seen[n] = true;
    w.lying[n] = {e.model, e.skin, e.origin, e.angles.y, 0};
  }
  // The pickups heard this frame.
  for (const DemoSound& d : s.started) {
    const Q1ItemKind kind = q1_pickup_kind(name_at(s.sounds, d.sound));
    if (kind != Q1ItemKind::none) w.picked.push_back({d.origin, static_cast<int>(kind), s.time});
  }
  // Each matched to the nearest item of its kind gone from the frame, then due back.
  std::erase_if(w.picked, [&](const DemoItemWatch::Picked& p) {
    if (s.time - p.time > kPickedFor) return true;
    size_t best = w.lying.size();
    float best_d = kReach * kReach;
    for (size_t n = 0; n < w.lying.size(); ++n) {
      const DemoItemWatch::Lying& l = w.lying[n];
      if (seen[n] || l.model <= 0 || l.back_at != 0) continue;
      if (static_cast<int>(q1_item_kind(name_at(s.models, l.model))) != p.kind) continue;
      const sh::Vec3f d = l.origin - p.at;
      const float d2 = d.x * d.x + d.y * d.y + d.z * d.z;
      if (d2 < best_d) best_d = d2, best = n;
    }
    if (best == w.lying.size()) return false;  // not gone yet: the next frame's
    DemoItemWatch::Lying& l = w.lying[best];
    const int secs = q1_item_back_s(static_cast<Q1ItemKind>(p.kind), deathmatch);
    if (secs > 0)
      l.back_at = p.time + secs;
    else
      l = {};
    return true;
  });
  // Every item due back kept for the hologram; one long overdue forgotten.
  std::erase_if(s.items_back, [&](const DemoItemBack& b) { return b.at + kKeptPast < s.time; });
  for (size_t n = 0; n < w.lying.size(); ++n) {
    DemoItemWatch::Lying& l = w.lying[n];
    if (l.back_at == 0) continue;
    if (s.time - l.back_at > kOverdue) {
      l = {};
      continue;
    }
    const int entity = static_cast<int>(n);
    if (l.back_at <= s.time) continue;  // due now: the item itself shows
    if (std::any_of(s.items_back.begin(), s.items_back.end(),
                    [&](const DemoItemBack& b) { return b.entity == entity; }))
      continue;
    s.items_back.push_back({entity, l.model, l.skin, l.origin, l.yaw, l.back_at});
  }
}

}  // namespace shooters_edge::client
