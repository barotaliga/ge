// The way through's bosses and puzzles (way_bosses.hpp).
//
// ge:summary The way through's shot triggers and the lightning boss: its electrodes, bolt, bridge
// ge:keywords way_shot_triggers way_bolt_init way_bolt_pick shot-trigger event-lightning chthon
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp tests/shooterbots_way_bosses_test.cpp
#include "bot/brain/way_bosses.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "bot/brain/buttons.hpp"
#include "bot/brain/map_nav_parts.hpp"
#include "bot/brain/pilot_movers.hpp"
#include "brush/map.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;

constexpr float kWayShotTriggerFrom = 1200;  // a shot trigger is shot from this near, units

float dist(sh::Vec3f a, sh::Vec3f b) {
  const sh::Vec3f d = a - b;
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}

sh::Vec3f origin_of(const char* org) {
  sh::Vec3f o;
  char* end = nullptr;
  o.x = std::strtof(org, &end);
  o.y = std::strtof(end, &end);
  o.z = std::strtof(end, &end);
  return o;
}

// The edict the rules made of inline model `model`, or -1.
int edict_of(const ge::shooterbots::BotView& s, const char* model) {
  for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (d.free || d.modelindex <= 0 || static_cast<size_t>(d.modelindex) >= s.models.size())
      continue;
    if (s.models[static_cast<size_t>(d.modelindex)] == model) return e;
  }
  return -1;
}

// The doors (entities) named by what `target` fires, through relays.
std::vector<int> doors_fired(const ge::shooterbots::BotView& s,
                             const std::vector<sb::EntityBlock>& blocks, const char* target) {
  std::vector<int> out;
  const std::vector<std::string> fired = button_fires(blocks, target);
  for (const sb::EntityBlock& d : blocks) {
    const char* dc = sb::block_value(d, "classname");
    const char* dn = sb::block_value(d, "targetname");
    const char* dm = sb::block_value(d, "model");
    if (!dc || !dn || !dm || std::strcmp(dc, "func_door") != 0) continue;
    for (const std::string& n : fired)
      if (n == dn)
        if (const int door = edict_of(s, dm); door >= 0) out.push_back(door);
  }
  return out;
}

}  // namespace

void way_shot_triggers(Fighter& f, const MapNav& nav, const ge::shooterbots::BotView& s,
                       const ge::shooter::MapSpec& spec,
                       const std::vector<sb::EntityBlock>& blocks) {
  const sb::NavGraph& g = nav.graph;
  // Quake's trigger with health answers only a shot (e4m3's window, far across the start room, is
  // the only way out of it; he waited by the shut doors for the whole map). The rules keep no
  // model on a trigger's edict: it is found by its box.
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    const char* health = sb::block_value(b, "health");
    const char* target = sb::block_value(b, "target");
    if (!cn || !model || model[0] != '*' || !health || std::atof(health) <= 0 || !target ||
        (std::strcmp(cn, "trigger_once") != 0 && std::strcmp(cn, "trigger_multiple") != 0 &&
         std::strcmp(cn, "trigger_damagethreshold") != 0))  // Scourge's, by the harm a hit does
      continue;
    const int m = std::atoi(model + 1);
    sh::Vec3f lo, hi;
    if (spec.brushes) {
      if (m <= 0 || static_cast<size_t>(m) >= spec.brushes->models.size()) continue;
      const ge::brush::Model& bm = spec.brushes->models[static_cast<size_t>(m)];
      lo = {bm.mins[0], bm.mins[1], bm.mins[2]};
      hi = {bm.maxs[0], bm.maxs[1], bm.maxs[2]};
    } else {
      if (m <= 0 || static_cast<size_t>(m) >= spec.models.size()) continue;
      lo = spec.models[static_cast<size_t>(m)].mins;
      hi = spec.models[static_cast<size_t>(m)].maxs;
    }
    int e = -1;
    for (int k = s.sv.set.maxclients + 1; k < s.sv.num_edicts && e < 0; k++) {
      const sh::Edict& d = s.sv.edicts[static_cast<size_t>(k)];
      if (!d.free && d.solid != sh::kSolidNot && dist(d.absmin, lo) < 4 && dist(d.absmax, hi) < 4)
        e = k;
    }
    if (e < 0) continue;
    const std::vector<std::string> fired = button_fires(blocks, target);
    ButtonSpot bs;
    bs.ent = e;
    bs.at = (lo + hi) * 0.5f;
    bs.shoot = true;
    bs.model = model;
    for (const sb::EntityBlock& d : blocks) {
      const char* dc = sb::block_value(d, "classname");
      const char* dn = sb::block_value(d, "targetname");
      const char* dm = sb::block_value(d, "model");
      if (!dc || !dn || !dm || std::strcmp(dc, "func_door") != 0) continue;
      for (const std::string& n : fired)
        if (n == dn)
          if (const int door = edict_of(s, dm); door >= 0) bs.doors.push_back(door);
    }
    // One that opens no door (e2m7's seven, counted by a trigger_counter that opens the way on)
    // is still shot: done once it answered (gone, or touching nothing).
    // Shot from the nearest node whose eye line reaches it (a window is shot through the room).
    float best_d = kWayShotTriggerFrom;
    sh::Vec3f aim = bs.at;
    for (size_t n = 0; n < g.nodes.size(); n++) {
      const sh::Vec3f o = g.nodes[n].origin;
      const float dd = dist(o, bs.at);
      if (dd >= best_d) continue;
      const sh::HullTrace tr = sh::trace_move(s.sv, {o.x, o.y, o.z + 22 - kShotUnder}, {}, {},
                                              bs.at, sh::kTraceNoMonsters, -1);
      // One wrapped round something solid (e4m6's altar) is aimed at where the line meets it.
      const bool on_it = !tr.startsolid && tr.endpos.x > lo.x && tr.endpos.x < hi.x &&
                         tr.endpos.y > lo.y && tr.endpos.y < hi.y && tr.endpos.z > lo.z &&
                         tr.endpos.z < hi.z;
      if (!on_it && !way_shot_sees(tr, e)) continue;  // not from inside a shut door
      aim = on_it ? tr.endpos + (o - tr.endpos) * (1 / dist(o, tr.endpos)) : bs.at;
      bs.node = static_cast<int32_t>(n);
      best_d = dd;
    }
    bs.at = aim;
    if (bs.node >= 0) f.button_spots.push_back(std::move(bs));
  }
}

const char* way_calmed_push(const std::vector<sb::EntityBlock>& blocks, const char* target) {
  if (!target) return nullptr;
  // What it removes: the killtargets of what it fires (hangar1's relay kills the push).
  std::vector<std::string> killed;
  for (const std::string& n : button_fires(blocks, target))
    for (const sb::EntityBlock& d : blocks) {
      const char* dn = sb::block_value(d, "targetname");
      const char* kt = sb::block_value(d, "killtarget");
      if (dn && kt && n == dn) killed.emplace_back(kt);
    }
  for (const sb::EntityBlock& d : blocks) {
    const char* dc = sb::block_value(d, "classname");
    const char* dn = sb::block_value(d, "targetname");
    const char* dm = sb::block_value(d, "model");
    const char* sp = sb::block_value(d, "speed");
    if (!dc || !dn || !dm || dm[0] != '*' || std::strcmp(dc, "trigger_push") != 0) continue;
    bool gone = false;
    for (const std::string& k : killed) gone = gone || k == dn;
    // A push's velocity is ten times its speed (1000 unless it says).
    const float v = 10 * (sp && std::atof(sp) > 0 ? static_cast<float>(std::atof(sp)) : 1000);
    if (gone && v >= kCurrentFast) return dm;
  }
  return nullptr;
}

bool way_stops_push(const std::vector<sb::EntityBlock>& blocks, const char* killtarget) {
  if (!killtarget) return false;
  return std::any_of(blocks.begin(), blocks.end(), [&](const sb::EntityBlock& d) {
    const char* dc = sb::block_value(d, "classname");
    const char* dn = sb::block_value(d, "targetname");
    return dc && dn && std::strcmp(dc, "trigger_push") == 0 && std::strcmp(dn, killtarget) == 0;
  });
}

void way_draft_rides(WayThrough& w, const NavGraph& g, const ge::shooter::MapSpec& spec,
                     const std::vector<sb::EntityBlock>& blocks, const char* killtarget,
                     int button) {
  if (!way_stops_push(blocks, killtarget)) return;
  for (const sb::EntityBlock& d : blocks) {
    const char* dn = sb::block_value(d, "targetname");
    const char* dm = sb::block_value(d, "model");
    if (!dn || !dm || dm[0] != '*' || std::strcmp(dn, killtarget) != 0) continue;
    const map_nav_parts::ModelBox box = map_nav_parts::model_box(spec, std::atoi(dm + 1));
    if (!box.ok) continue;
    for (size_t n = 0; n < g.nodes.size(); n++) {
      const sb::NavNode& a = g.nodes[n];
      if (!pilot_parts::boxes_meet(a.origin + sh::kPlayerMins, a.origin + sh::kPlayerMaxs, box.mins,
                                   box.maxs))
        continue;
      for (int32_t li = a.first_link; li < a.first_link + a.links; li++)
        if (g.links[static_cast<size_t>(li)].teleport)
          w.draft_rides.push_back({li, static_cast<int32_t>(n), button});
    }
  }
}

std::vector<std::string> way_blown_names(const std::vector<sb::EntityBlock>& blocks,
                                         const char* target) {
  std::vector<std::string> out;
  if (target == nullptr || target[0] == '\0') return out;
  std::vector<std::string> names{target};
  for (size_t k = 0; k < names.size(); k++)
    for (const sb::EntityBlock& b : blocks) {
      const char* cn = sb::block_value(b, "classname");
      const char* tn = sb::block_value(b, "targetname");
      const char* next = sb::block_value(b, "target");
      if (cn == nullptr || tn == nullptr || next == nullptr || names[k] != tn ||
          std::strcmp(cn, "func_explosive") != 0 ||
          std::find(names.begin(), names.end(), next) != names.end())
        continue;
      names.emplace_back(next);
      out.emplace_back(next);
    }
  return out;
}

namespace {

// Whether what is fired by `names`, on through relays and counters, takes away a wall that stands
// from the start, one `barring` says yes to (its entity).
bool takes_wall_away(const std::vector<sb::EntityBlock>& blocks, std::vector<std::string> names,
                     const std::function<bool(const sb::EntityBlock&)>& barring) {
  constexpr int kSpawnsOnFire = 1, kToggle = 2, kStartOn = 4;  // a wall's spawnflags
  for (size_t k = 0; k < names.size(); k++)
    for (const sb::EntityBlock& b : blocks) {
      const char* cn = sb::block_value(b, "classname");
      const char* tn = sb::block_value(b, "targetname");
      if (cn == nullptr || tn == nullptr || names[k] != tn) continue;
      if (std::strcmp(cn, "func_wall") == 0) {
        const char* sf = sb::block_value(b, "spawnflags");
        const int flags = sf != nullptr ? std::atoi(sf) : 0;
        const bool stands = (flags & (kSpawnsOnFire | kToggle)) == 0 || (flags & kStartOn) != 0;
        if (stands && barring(b)) return true;
      }
      const char* next = sb::block_value(b, "target");
      if (next != nullptr &&
          (std::strcmp(cn, "trigger_relay") == 0 || std::strcmp(cn, "trigger_counter") == 0) &&
          std::find(names.begin(), names.end(), next) == names.end())
        names.emplace_back(next);
    }
  return false;
}

// Whether door `e` stands round `at`: a cover over it, drawn off before it can be shot.
bool covers(const ge::shooterbots::BotView& s, const std::vector<sb::EntityBlock>& blocks, int e,
            sh::Vec3f at) {
  if (e <= 0 || e >= s.sv.num_edicts) return false;
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
  if (at.x <= d.absmin.x || at.x >= d.absmax.x || at.y <= d.absmin.y || at.y >= d.absmax.y ||
      at.z <= d.absmin.z || at.z >= d.absmax.z)
    return false;
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    if (cn != nullptr && model != nullptr && std::strcmp(cn, "func_door") == 0 &&
        edict_of(s, model) == e)
      return true;
  }
  return false;
}

}  // namespace

bool way_blows_a_wall(const std::vector<sb::EntityBlock>& blocks, const char* target) {
  return takes_wall_away(blocks, way_blown_names(blocks, target),
                         [](const sb::EntityBlock&) { return true; });
}

bool way_drops_field(const ge::shooter::MapSpec& spec, const std::vector<sb::EntityBlock>& blocks,
                     const char* target) {
  if (target == nullptr || target[0] == '\0') return false;
  return takes_wall_away(blocks, {target}, [&](const sb::EntityBlock& b) {
    const char* model = sb::block_value(b, "model");
    if (model == nullptr || model[0] != '*') return false;
    const map_nav_parts::ModelBox box = map_nav_parts::model_box(spec, std::atoi(model + 1));
    const sh::Vec3f d = box.maxs - box.mins;
    return box.ok && std::fmax(d.x, d.y) >= kFieldWide && d.z >= kFieldTall;
  });
}

bool way_shot_door(const Fighter& f, int e) {
  for (const ButtonSpot& bs : f.button_spots)
    if (e >= 0 && bs.shoot && bs.ent == e && bs.doors.size() == 1 && bs.doors[0] == e &&
        bs.calm_lo.x == bs.calm_hi.x && bs.model.empty())
      return true;
  return false;
}

void way_shot_currents(Fighter& f, const MapNav& nav, const ge::shooterbots::BotView& s,
                       const ge::shooter::MapSpec& spec,
                       const std::vector<sb::EntityBlock>& blocks) {
  const sb::NavGraph& g = nav.graph;
  const auto box_of = [&](const char* model, sh::Vec3f& lo, sh::Vec3f& hi) {
    const int m = std::atoi(model + 1);
    if (spec.brushes) {
      if (m <= 0 || static_cast<size_t>(m) >= spec.brushes->models.size()) return false;
      const ge::brush::Model& bm = spec.brushes->models[static_cast<size_t>(m)];
      lo = {bm.mins[0], bm.mins[1], bm.mins[2]};
      hi = {bm.maxs[0], bm.maxs[1], bm.maxs[2]};
      return true;
    }
    if (m <= 0 || static_cast<size_t>(m) >= spec.models.size()) return false;
    lo = spec.models[static_cast<size_t>(m)].mins;
    hi = spec.models[static_cast<size_t>(m)].maxs;
    return true;
  };
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    const char* health = sb::block_value(b, "health");
    if (!cn || std::strcmp(cn, "func_explosive") != 0 || !model || model[0] != '*' || !health ||
        std::atof(health) <= 0 || sb::block_value(b, "targetname"))
      continue;
    sh::Vec3f calm_lo{0, 0, 0}, calm_hi{0, 0, 0};
    const char* push = way_calmed_push(blocks, sb::block_value(b, "target"));
    if (push) box_of(push, calm_lo, calm_hi);
    const int e = edict_of(s, model);
    if (e < 0) continue;
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    // A lid: flat (no thicker than kLidThick) with a link of the nav climbing through it, the nav
    // leaving breakables out of its world (xship's pod, shut by a hatch over the start).
    bool lid = false;
    if (calm_lo.x == calm_hi.x && d.absmax.z - d.absmin.z <= kLidThick) {
      const float mid_z = (d.absmin.z + d.absmax.z) * 0.5f;
      for (size_t a = 0; a < g.nodes.size() && !lid; a++) {
        const sb::NavNode& n = g.nodes[a];
        for (int32_t k = 0; k < n.links && !lid; k++) {
          const sh::Vec3f p = n.origin;
          const int32_t li = n.first_link + k;
          const sh::Vec3f q =
              g.nodes[static_cast<size_t>(g.links[static_cast<size_t>(li)].to)].origin;
          if ((p.z - mid_z) * (q.z - mid_z) >= 0) continue;
          const float u = (mid_z - p.z) / (q.z - p.z);
          const float x = p.x + (q.x - p.x) * u, y = p.y + (q.y - p.y) * u;
          lid = x > d.absmin.x && x < d.absmax.x && y > d.absmin.y && y < d.absmax.y;
        }
      }
    }
    const char* fires = sb::block_value(b, "target");
    const bool bursts = way_blows_a_wall(blocks, fires) || way_drops_field(spec, blocks, fires);
    if (calm_lo.x == calm_hi.x && !lid && !bursts) continue;  // it opens nothing
    ButtonSpot bs;
    bs.ent = e;
    bs.at = (d.absmin + d.absmax) * 0.5f;
    bs.shoot = true;
    bs.model = model;
    bs.doors = {e};
    bs.calm_lo = calm_lo;
    bs.calm_hi = calm_hi;
    bs.lid = lid;
    bs.bursts = bursts;
    // Shot from the nearest node whose eye line reaches it.
    float best_d = kWayShotTriggerFrom;
    for (size_t n = 0; n < g.nodes.size(); n++) {
      const sh::Vec3f o = g.nodes[n].origin;
      const float dd = dist(o, bs.at);
      if (dd >= best_d) continue;
      const sh::HullTrace tr = sh::trace_move(s.sv, {o.x, o.y, o.z + 22 - kShotUnder}, {}, {},
                                              bs.at, sh::kTraceNoMonsters, -1);
      // Not from inside a shut door; past one that covers it, which is drawn off it first.
      if (!way_shot_sees(tr, e) && (tr.startsolid || !covers(s, blocks, tr.ent, bs.at))) continue;
      bs.node = static_cast<int32_t>(n);
      best_d = dd;
    }
    if (bs.node >= 0) f.button_spots.push_back(std::move(bs));
  }
}

// (`complete`) Quake's Chthon, killed only by the bolt the map's `event_lightning` throws between
// its two electrodes (the doors whose target is `lightning`) while both have moved: each
// electrode's buttons, the button that fires the bolt, and the doors the boss's death opens.
void way_bolt_init(WayThrough& w, const Fighter& f, const ge::shooterbots::BotView& s,
                   const std::vector<sb::EntityBlock>& blocks) {
  WayThrough::Bolt& b = w.bolt;
  b = {};
  const char* bolt_name = nullptr;
  for (const sb::EntityBlock& d : blocks) {
    const char* dc = sb::block_value(d, "classname");
    const char* dt = sb::block_value(d, "target");
    const char* dm = sb::block_value(d, "model");
    if (dc && std::strcmp(dc, "event_lightning") == 0) bolt_name = sb::block_value(d, "targetname");
    if (dc && dt && dm && std::strcmp(dc, "func_door") == 0 && std::strcmp(dt, "lightning") == 0)
      if (const int e = edict_of(s, dm); e >= 0) {
        b.electrodes.push_back(e);
        b.electrodes_at.push_back(s.sv.edicts[static_cast<size_t>(e)].origin);
      }
    if (dc && dt && std::strcmp(dc, "monster_boss") == 0)
      for (const int e : doors_fired(s, blocks, dt)) {
        b.after.push_back(e);
        b.after_at.push_back(s.sv.edicts[static_cast<size_t>(e)].origin);
      }
  }
  // What wakes him: the steps standing on a thing whose target is his name (e1m7's rune).
  for (const sb::EntityBlock& d : blocks) {
    const char* dc = sb::block_value(d, "classname");
    const char* boss = sb::block_value(d, "targetname");
    if (!dc || !boss || std::strcmp(dc, "monster_boss") != 0) continue;
    for (const sb::EntityBlock& o : blocks) {
      const char* ot = sb::block_value(o, "target");
      const char* oo = sb::block_value(o, "origin");
      if (!ot || !oo || std::strcmp(ot, boss) != 0) continue;
      const sh::Vec3f at = origin_of(oo);
      for (size_t k = 0; k < w.steps.size(); k++) {
        const WayStep& st = w.steps[k];
        if (st.kind != WayKind::button && at.x >= st.lo.x - 32 && at.x <= st.hi.x + 32 &&
            at.y >= st.lo.y - 32 && at.y <= st.hi.y + 32 && at.z >= st.lo.z - 32 &&
            at.z <= st.hi.z + 32)
          b.wake.push_back(static_cast<int>(k));
      }
    }
  }
  if (!bolt_name || b.electrodes.size() != 2 || b.after.empty()) {
    b = {};
    return;
  }
  b.plates.resize(b.electrodes.size());
  for (size_t k = 0; k < w.steps.size(); k++) {
    const WayStep& st = w.steps[k];
    if (st.kind != WayKind::button || st.button < 0) continue;
    const int ent = f.button_spots[static_cast<size_t>(st.button)].ent;
    const sh::Edict& be = s.sv.edicts[static_cast<size_t>(ent)];
    for (const sb::EntityBlock& d : blocks) {
      const char* dm = sb::block_value(d, "model");
      const char* dt = sb::block_value(d, "target");
      if (!dm || !dt || be.modelindex <= 0 ||
          static_cast<size_t>(be.modelindex) >= s.models.size() ||
          s.models[static_cast<size_t>(be.modelindex)] != dm)
        continue;
      for (const std::string& n : button_fires(blocks, dt))
        if (n == bolt_name) b.fire = static_cast<int>(k);
      for (const int e : doors_fired(s, blocks, dt))
        for (size_t i = 0; i < b.electrodes.size(); i++)
          if (b.electrodes[i] == e) b.plates[i].push_back(static_cast<int>(k));
    }
  }
  if (b.fire < 0 || b.plates[0].empty() || b.plates[1].empty()) b = {};
}

// (`complete`) The step the lightning boss asks for now, or -1: nothing while his death's doors
// have moved; an electrode at rest, its nearest button; both moved, the bolt's button.
int way_bolt_pick(WayThrough& w, const ge::shooterbots::BotView& s) {
  WayThrough::Bolt& b = w.bolt;
  if (b.fire < 0) return -1;
  // The bolt over, both go back: nothing keeps him on its button until they are there.
  b.off.resize(b.electrodes.size(), 0);
  b.home.resize(b.electrodes.size(), 0);
  for (size_t i = 0; i < b.electrodes.size(); i++) {
    const double off =
        dist(s.sv.edicts[static_cast<size_t>(b.electrodes[i])].origin, b.electrodes_at[i]);
    if (off != b.off[i]) b.home[i] = off < b.off[i];
    b.off[i] = off;
  }
  for (const int k : b.wake)
    if (!w.steps[static_cast<size_t>(k)].done) return -1;  // not woken yet
  for (size_t i = 0; i < b.after.size(); i++)
    if (dist(s.sv.edicts[static_cast<size_t>(b.after[i])].origin, b.after_at[i]) >= 1) return -1;
  for (size_t i = 0; i < b.electrodes.size(); i++) {
    if (b.off[i] >= 1 && !b.home[i]) continue;
    int best = -1;
    double best_c = 0;
    for (const int k : b.plates[i]) {
      const int32_t n = w.steps[static_cast<size_t>(k)].node;
      if (n < 0 || !w.search.reached(n)) continue;
      const double c = w.search.cost(n);
      if (best < 0 || c < best_c) {
        best = k;
        best_c = c;
      }
    }
    return best;
  }
  return b.fire;
}

int way_eyes_on(const WayThrough& w, const ge::shooterbots::BotView& s) {
  if (const int rift = way_rift_boss(w, s); rift >= 0) return rift;
  if (w.bolt.fire < 0) return -1;
  for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (!d.free && (d.flags & sh::kFlagMonster) != 0 && d.health > 0 && d.modelindex > 0 &&
        static_cast<size_t>(d.modelindex) < s.models.size() &&
        s.models[static_cast<size_t>(d.modelindex)] == "progs/boss.mdl")
      return e;
  }
  return -1;
}

namespace {

// The first thing on the map drawn with `model`, its edict's number, or -1.
int number_of(const BotView& s, const char* model) {
  for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (!d.free && d.modelindex > 0 && static_cast<size_t>(d.modelindex) < s.models.size() &&
        s.models[static_cast<size_t>(d.modelindex)] == model)
      return e;
  }
  return -1;
}
const sh::Edict* drawn_as(const BotView& s, const char* model) {
  const int e = number_of(s, model);
  return e < 0 ? nullptr : &s.sv.edicts[static_cast<size_t>(e)];
}

constexpr const char* kRiftBoss = "progs/oldone.mdl";
constexpr const char* kRiftRide = "progs/teleport.mdl";

}  // namespace

void way_rift_init(WayThrough& w, const MapNav& nav, const ge::shooter::MapSpec& spec,
                   const std::vector<EntityBlock>& blocks) {
  w.rift = {};
  const auto is = [](const EntityBlock& b, const char* cn) {
    const char* c = block_value(b, "classname");
    return c != nullptr && std::strcmp(c, cn) == 0;
  };
  const char* ride = nullptr;
  bool boss = false;
  for (const EntityBlock& b : blocks) {
    if (is(b, "misc_teleporttrain")) ride = block_value(b, "targetname");
    boss = boss || is(b, "monster_oldone");
  }
  if (ride == nullptr || !boss) return;
  for (const EntityBlock& b : blocks) {
    const char* target = block_value(b, "target");
    const char* model = block_value(b, "model");
    if (!is(b, "trigger_teleport") || target == nullptr || std::strcmp(target, ride) != 0 ||
        model == nullptr || model[0] != '*')
      continue;
    const map_nav_parts::ModelBox box = map_nav_parts::model_box(spec, std::atoi(model + 1));
    if (!box.ok) continue;
    // The nearest place beside it he can stand at without touching it.
    constexpr float kClear = 16 + 6;  // his half width and a little, units
    constexpr float kBeside = 96;
    const sh::Vec3f mid = (box.mins + box.maxs) * 0.5f;
    int32_t node = -1;
    float near = kBeside;
    for (size_t n = 0; n < nav.graph.nodes.size(); n++) {
      const sh::Vec3f o = nav.graph.nodes[n].origin;
      if (o.z + 32 < box.mins.z || o.z - 24 > box.maxs.z) continue;
      if (o.x > box.mins.x - kClear && o.x < box.maxs.x + kClear && o.y > box.mins.y - kClear &&
          o.y < box.maxs.y + kClear)
        continue;
      const float d = static_cast<float>(dist(o, {mid.x, mid.y, o.z}));
      if (d >= near) continue;
      near = d;
      node = static_cast<int32_t>(n);
    }
    if (node < 0) continue;
    const sh::Vec3f at = nav.graph.nodes[static_cast<size_t>(node)].origin;
    WayStep wait;
    wait.kind = WayKind::trigger;
    wait.name = "wait";
    wait.lo = wait.hi = at;
    wait.node = node;
    wait.left_until = kWayForever;  // picked by `way_rift_pick` alone
    WayStep gate = wait;
    gate.name = "ride";
    gate.lo = box.mins;
    gate.hi = box.maxs;
    gate.reach_in = true;
    w.rift.wait = static_cast<int>(w.steps.size());
    w.steps.push_back(wait);
    w.rift.gate = static_cast<int>(w.steps.size());
    w.steps.push_back(gate);
    return;
  }
}

bool way_rift_turned(WayThrough& w, const BotView& s) {
  if (w.rift.gate < 0) return false;
  constexpr float kLead_s = 0.3f;  // his walk in from beside it
  constexpr float kWell = 24;      // this far inside him, units
  const sh::Edict* boss = drawn_as(s, kRiftBoss);
  const sh::Edict* ride = drawn_as(s, kRiftRide);
  bool in = false;
  if (boss != nullptr && ride != nullptr) {
    const sh::Vec3f p = ride->origin + ride->velocity * kLead_s;
    in = p.x > boss->absmin.x + kWell && p.x < boss->absmax.x - kWell &&
         p.y > boss->absmin.y + kWell && p.y < boss->absmax.y - kWell && p.z > boss->absmin.z &&
         p.z < boss->absmax.z;
  }
  const bool turned = in != w.rift.in;
  w.rift.in = in;
  return turned;
}

int way_rift_boss(const WayThrough& w, const BotView& s) {
  return w.rift.gate < 0 ? -1 : number_of(s, kRiftBoss);
}

void way_rift_shut(WayThrough& w, const MapNav& nav, const BotView& s) {
  const int e = way_rift_boss(w, s);
  if (e < 0) return;
  if (!w.rift.known) {
    w.rift.known = true;
    const sh::Edict& boss = s.sv.edicts[static_cast<size_t>(e)];
    const sh::Vec3f lo = boss.absmin - sh::Vec3f{16, 16, 32},
                    hi = boss.absmax + sh::Vec3f{16, 16, 24};
    const auto in = [&](sh::Vec3f p) {
      return p.x > lo.x && p.x < hi.x && p.y > lo.y && p.y < hi.y && p.z > lo.z && p.z < hi.z;
    };
    const sb::NavGraph& g = nav.graph;
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const sb::NavNode& n = g.nodes[a];
      for (int32_t li = n.first_link; li < n.first_link + n.links; li++) {
        const sh::Vec3f to =
            g.nodes[static_cast<size_t>(g.links[static_cast<size_t>(li)].to)].origin;
        if (!in(to) && !in((n.origin + to) * 0.5f)) continue;
        w.rift.links.push_back(li);
        w.rift.froms.push_back(static_cast<int32_t>(a));
      }
    }
  }
  w.closed_shut.insert(w.closed_shut.end(), w.rift.links.begin(), w.rift.links.end());
  w.closed_from.insert(w.closed_from.end(), w.rift.froms.begin(), w.rift.froms.end());
}

int way_rift_pick(const WayThrough& w, const BotView& s) {
  if (w.rift.gate < 0 || drawn_as(s, kRiftBoss) == nullptr) return -1;
  const int32_t node = w.steps[static_cast<size_t>(w.rift.wait)].node;
  if (!w.search.reached(node)) return -1;
  return w.rift.in ? w.rift.gate : w.rift.wait;
}

bool way_fires_traps(const std::vector<EntityBlock>& blocks, const char* target) {
  bool traps = false;
  for (const EntityBlock& b : blocks) {
    const char* name = block_value(b, "targetname");
    if (name == nullptr || std::strcmp(name, target) != 0) continue;
    const char* cn = block_value(b, "classname");
    if (cn == nullptr || std::strncmp(cn, "trap_", 5) != 0) return false;
    traps = true;
  }
  return traps;
}

bool way_fires_nobody(const std::vector<EntityBlock>& blocks, const EntityBlock& trigger) {
  if (block_value(trigger, "killtarget") != nullptr || block_value(trigger, "message") != nullptr)
    return false;
  const char* target = block_value(trigger, "target");
  return target != nullptr && std::ranges::none_of(blocks, [&](const EntityBlock& b) {
           const char* name = block_value(b, "targetname");
           return name != nullptr && std::strcmp(name, target) == 0;
         });
}

bool way_shot_only(const EntityBlock& b) {
  const char* hp = block_value(b, "health");
  return hp != nullptr && std::atof(hp) > 0;
}

}  // namespace ge::shooterbots
