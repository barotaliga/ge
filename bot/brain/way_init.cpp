// The way through a map, read once: every step a level's entities ask for (its exits, buttons,
// keys, triggers, walls to shoot, places to look at) and every door, gate and bridge only something
// else opens, as `way_plan` (way_through.cpp) then works from.
//
// ge:summary The way through a map read once: steps, locked doors, gates, plats and bridges
// ge:keywords way_init steps locked doors gates plats bridges key-doors crossings exit button
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp
#include "bot/brain/beams.hpp"
#include "bot/brain/way_bosses.hpp"
#include "bot/brain/way_charge.hpp"
#include "bot/brain/way_exits.hpp"
#include "bot/brain/way_gates.hpp"
#include "bot/brain/way_keys.hpp"
#include "bot/brain/way_parts.hpp"
#include "bot/brain/way_shots.hpp"
#include "bot/brain/way_through.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <utility>

#include "bot/brain/buttons.hpp"
#include "bot/brain/entities.hpp"
#include "bot/brain/map_nav_parts.hpp"
#include "bot/brain/pilot_movers.hpp"
#include "brush/map.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/map_spec.hpp"
#include "shooter/trace.hpp"
#include "shooter/usercmd.hpp"
#include "shooter/world.hpp"

namespace sb = ge::shooterbots;

namespace ge::shooterbots {

namespace {

constexpr float kGateWide = 64;      // an explosive narrower both ways is no way's gate, units
constexpr float kPlateThick = 16;    // a door this thin lying flat is a floor's plate, units
constexpr float kStepOver = 18;      // the move steps up this far, units
constexpr float kButtonClose = 320;  // at a button's spot this near, he presses it, units
constexpr int kToggleDoor = 32;      // a door's flag: it stays where a press sends it
constexpr float kSillRoom = 4;  // a jump up lands on a sill before a shut gate this wide, units

// Whether a laser's beam (`target_laser` block `d`, by its angle) runs through the box `lo`..`hi`.
bool laser_meets(const sb::EntityBlock& d, sh::Vec3f lo, sh::Vec3f hi) {
  constexpr float kBeam = 2048;  // as far as the game's beam runs, units
  const char *o = sb::block_value(d, "origin"), *an = sb::block_value(d, "angle");
  sh::Vec3f at;
  if (o == nullptr || std::sscanf(o, "%f %f %f", &at.x, &at.y, &at.z) != 3) return false;
  const float angle = an ? static_cast<float>(std::atof(an)) : 0;
  const sh::Vec3f way = angle == -1   ? sh::Vec3f{0, 0, 1}
                        : angle == -2 ? sh::Vec3f{0, 0, -1}
                                      : sh::angle_vectors({0, angle, 0}).forward;
  return sb::line_meets_box(at, at + way * kBeam, lo, hi);
}

// Whether a thing lies where the map's text puts one, dropped to the floor under it: one left out
// at every skill is a deathmatch's and never there (city1's machinegun, whose place they went back
// to for minutes; another thing lies where it would).
bool way_item_lies(const sb::BotView& s, const sb::EntityBlock& b, sh::Vec3f o) {
  constexpr int kNoSkill = 256 | 512 | 1024;  // not easy, not normal, not hard
  const char* flags = sb::block_value(b, "spawnflags");
  if (flags != nullptr && (std::atoi(flags) & kNoSkill) == kNoSkill) return false;
  constexpr float kAcross = 24, kDropped = 256;
  for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (d.free || d.modelindex <= 0) continue;
    if (std::fabs(d.origin.x - o.x) < kAcross && std::fabs(d.origin.y - o.y) < kAcross &&
        d.origin.z < o.z + kAcross && d.origin.z > o.z - kDropped)
      return true;
  }
  return false;
}

// A wall its name turns off and on: a `func_togglewall`, or a toggled `func_wall` that starts off
// (security's field across the way to its boss, put up by the button and by the strip past it).
// One that starts on is a gate like any other wall (`gate_of`).
bool toggled_wall(const sb::EntityBlock& b) {
  const char* cn = sb::block_value(b, "classname");
  if (cn == nullptr) return false;
  if (std::strcmp(cn, "func_togglewall") == 0) return true;
  constexpr int kToggle = 2, kStartOn = 4;
  const char* sf = sb::block_value(b, "spawnflags");
  const int flags = sf ? std::atoi(sf) : 0;
  return std::strcmp(cn, "func_wall") == 0 && (flags & kToggle) != 0 && (flags & kStartOn) == 0;
}

}  // namespace

using namespace way_parts;

void way_init(WayThrough& w, const Fighter& f, const MapNav& nav, const ge::shooterbots::BotView& s,
              const ge::shooter::MapSpec& spec) {
  w.steps.clear();
  w.locked.clear();
  w.fields.clear();
  w.field_boxes.clear();
  w.plats.clear();
  w.openings.clear();
  w.passing.clear();
  w.locked_at.clear();
  w.locked_turns.clear();
  w.found_shut.clear();
  w.forgiven_at = -1e9;
  w.cars.clear();
  w.cars_at.clear();
  w.car_calls.clear();
  w.sinks.clear();
  w.sinks_at.clear();
  w.turners.clear();
  w.turners_at.clear();
  w.hatches.clear();
  w.draft_rides.clear();
  w.barred.clear();
  w.stats = WayStats{};
  w.plan_at = -1;
  w.step_since = 0;
  w.step_for = kWayGiveUp_s;
  w.step = -1;
  w.calling = -1;
  w.busy_at = -kWayForever;
  w.explore = -1;
  w.explore_since = 0;
  w.idle_since = -1;
  w.dive = -1;
  w.out = -1;
  w.no_route_since = -1;
  w.kind = WayKind::explore;
  w.prey = -1;
  w.prey_since = 0;
  w.prey_left.assign(s.sv.edicts.size(), -1);
  w.prey_tries.assign(s.sv.edicts.size(), 0);
  w.prey_spent.assign(s.sv.edicts.size(), 0);
  w.prey_full.assign(s.sv.edicts.size(), 0);
  w.arm_ent = w.tend_ent = w.tend_last = -1;
  w.arm_tick = 0;
  w.arm_spent.assign(s.sv.edicts.size(), 0);
  w.arm_left.assign(s.sv.edicts.size(), 0);
  w.tend_falls.assign(s.sv.edicts.size(), 0);
  w.tend_starts.assign(s.sv.edicts.size(), 0);
  w.prey_tick = -1;
  w.prey_last = -1;
  w.spots_on = false;
  w.prey_spot.assign(s.sv.edicts.size(), -1);
  w.prey_spot_at.assign(s.sv.edicts.size(), -kWayForever);
  const sb::NavGraph& g = nav.graph;
  w.seen.assign(g.nodes.size(), 0);
  w.node_door.assign(g.nodes.size(), -1);
  w.barred_was.clear();
  w.held_shut_was.clear();
  w.held_trap.clear();
  w.crossings.clear();
  w.clear_of.clear();
  w.walls.clear();
  w.raised.clear();
  w.met.clear();
  w.closers.clear();
  w.bodies.clear();
  w.leaves.clear();
  w.unstarted.clear();
  w.closed_shut.clear();
  w.closed_from.clear();
  w.closed_was.clear();
  // The nodes standing on a mover's top (its box under his feet, his middle over it).
  w.on_top.assign(g.nodes.size(), 0);
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const sb::NavNode& nd = g.nodes[n];
    if (nd.mover <= 0 || static_cast<size_t>(nd.mover) >= s.sv.edicts.size()) continue;
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(nd.mover)];
    const sh::Vec3f o = nd.origin;
    w.on_top[n] = o.z - 24 >= d.absmax.z - 4 && o.x >= d.absmin.x && o.x <= d.absmax.x &&
                  o.y >= d.absmin.y && o.y <= d.absmax.y;
  }
  std::vector<sb::EntityBlock> blocks;
  std::string error;
  if (!sb::parse_entity_text(spec.entities.c_str(), blocks, error)) return;
  name_linked_doors(s, spec, blocks);
  // The edict of a gate (`gates` below) at the start: a named wall, explosive or waiting train
  // standing in the world; -1 for anything else. One out of the world at the start bars nothing:
  // a wall or an explosive that appears when fired (spawnflag 1), a toggled wall not on (a wall's
  // 1 or 2 without 4: `toggled_wall`). A small explosive (a crate, a lamp: base3's four that a
  // button breaks) is walked round, no gate.
  // (`tough`: an unnamed explosive no gun of his breaks is asked about: `kToughPane`.)
  const auto gate_of = [&](const sb::EntityBlock& d, bool tough = false) -> int {
    const char* dc = sb::block_value(d, "classname");
    const char* dm = sb::block_value(d, "model");
    const char* dsf = sb::block_value(d, "spawnflags");
    const int flags = dsf ? std::atoi(dsf) : 0;
    if (!dc || !dm || dm[0] != '*') return -1;
    if (!tough && !sb::block_value(d, "targetname") && !way_tough_wall(d)) return -1;
    const bool wall = std::strcmp(dc, "func_wall") == 0;
    const bool blast = std::strcmp(dc, "func_explosive") == 0;
    const bool train = std::strcmp(dc, "func_train") == 0 && (flags & 1) == 0;
    const bool hurt = sb::hurt_gate(blocks, d);  // a killing field something removes
    if (!wall && !blast && !train && !hurt) return -1;
    if (wall ? (flags & 3) != 0 && (flags & 4) == 0 : blast && (flags & 1) != 0) return -1;
    const int dmi = std::atoi(dm + 1);
    const size_t models = !spec.models.empty() ? spec.models.size()
                          : spec.brushes       ? spec.brushes->models.size()
                                               : 0;
    if (dmi <= 0 || static_cast<size_t>(dmi) >= models) return -1;
    sh::Vec3f glo, ghi;
    if (!spec.models.empty()) {
      glo = spec.models[static_cast<size_t>(dmi)].mins;
      ghi = spec.models[static_cast<size_t>(dmi)].maxs;
    } else {
      const ge::brush::Model& gm = spec.brushes->models[static_cast<size_t>(dmi)];
      glo = {gm.mins[0], gm.mins[1], gm.mins[2]};
      ghi = {gm.maxs[0], gm.maxs[1], gm.maxs[2]};
    }
    if (blast && std::fmax(ghi.x - glo.x, ghi.y - glo.y) < kGateWide) return -1;
    int e = edict_of(s, dm);
    // A trigger keeps no model to the server's view (Quake II's): found by its box instead.
    if (e < 0 && hurt) e = way_edict_by_box(s, glo, ghi);
    return e >= 0 && !s.sv.edicts[static_cast<size_t>(e)].free ? e : -1;
  };
  // An explosive no gun of his breaks (`kToughPane`) that a laser of the map meets.
  const auto burnt = [&](const sb::EntityBlock& c) {
    const char *cc = sb::block_value(c, "classname"), *hp = sb::block_value(c, "health");
    if (!cc || !hp || std::strcmp(cc, "func_explosive") != 0 || std::atoi(hp) < kToughPane)
      return false;
    const int slab = gate_of(c, true);
    if (slab < 0) return false;
    const sh::Edict& e = s.sv.edicts[static_cast<size_t>(slab)];
    for (const sb::EntityBlock& d : blocks) {
      const char* dc = sb::block_value(d, "classname");
      if (dc && std::strcmp(dc, "target_laser") == 0 && laser_meets(d, e.absmin, e.absmax))
        return true;
    }
    return false;
  };
  // A waiting train that stands round the button that starts it is walked into, no gate.
  const auto round_its_button = [&](int train, const char* name) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(train)];
    for (const sb::EntityBlock& b : blocks) {
      const char* bc = sb::block_value(b, "classname");
      const char* bt = sb::block_value(b, "target");
      const char* bm = sb::block_value(b, "model");
      if (!bc || !bt || !bm || std::strcmp(bc, "func_button") != 0 || std::strcmp(bt, name) != 0)
        continue;
      const int button = edict_of(s, bm);
      for (const ButtonSpot& bs : f.button_spots)
        if (bs.ent == button && bs.at.x > d.absmin.x && bs.at.x < d.absmax.x &&
            bs.at.y > d.absmin.y && bs.at.y < d.absmax.y && bs.at.z > d.absmin.z &&
            bs.at.z < d.absmax.z)
          return true;
    }
    return false;
  };
  // What opens a door only something else opens: its name, or a counter's, relay's or door's on.
  // A door that rests as a ramp (`MapNav::rest_ramps`) is his way up, no door.
  const auto rests_as_ramp = [&](int e) {
    return std::find(nav.rest_ramps.begin(), nav.rest_ramps.end(), e) != nav.rest_ramps.end();
  };
  const auto names_door = [&](const std::string& t, std::vector<int>& out) {
    bool any = false;
    for (const sb::EntityBlock& d : blocks) {
      const char* dc = sb::block_value(d, "classname");
      const char* dn = sb::block_value(d, "targetname");
      const char* dm = sb::block_value(d, "model");
      const char* sf = sb::block_value(d, "spawnflags");
      if (!dc || !dn || t != dn) continue;
      if (std::strcmp(dc, "target_laser") == 0) {
        // A laser that burns through what no gun of his does (mine4's four slabs across the way on,
        // 3800 health the first: the button back by the laser is the only way past them).
        for (const sb::EntityBlock& c : blocks) {
          const char *cc = sb::block_value(c, "classname"), *hp = sb::block_value(c, "health");
          if (!cc || !hp || std::strcmp(cc, "func_explosive") != 0 || std::atoi(hp) < kToughPane ||
              sb::block_value(c, "targetname"))
            continue;
          const int slab = gate_of(c, true);
          if (slab < 0) continue;
          const sh::Edict& e = s.sv.edicts[static_cast<size_t>(slab)];
          if (!laser_meets(d, e.absmin, e.absmax)) continue;
          any = true;
          out.push_back(slab);
        }
        continue;
      }
      if (const int gate = gate_of(d); gate >= 0) {
        any = true;  // a gate (a field, rubble, a waiting train): open once gone or moved
        out.push_back(gate);
      } else if ((std::strcmp(dc, "func_door") == 0 && !(sf && (std::atoi(sf) & 1) != 0)) ||
                 std::strcmp(dc, "func_door_secret") == 0 || std::strcmp(dc, "func_plat") == 0 ||
                 std::strcmp(dc, "func_plat2") == 0 || toggled_wall(d)) {
        const int e = dm ? edict_of(s, dm) : -1;
        // (bunk1's bridge on its cables: pressed, it only goes from under him.)
        const bool hung = std::any_of(nav.bridges.begin(), nav.bridges.end(),
                                      [&](const NavBridge& br) { return br.ent == e && br.hung; });
        if (hung) continue;
        any = true;
        if (e >= 0) {
          const sh::Edict& door = s.sv.edicts[static_cast<size_t>(e)];
          if (door_snaps(d, door.absmax - door.absmin)) continue;
        }
        if (e >= 0) out.push_back(e);
      } else if (std::strcmp(dc, "func_door") == 0) {
        // One that starts open and is a floor once it is moved (map_nav.hpp: a bridge in its slot,
        // e2m2's floor sunk in the water behind the gold doors).
        const int e = dm ? edict_of(s, dm) : -1;
        const auto lifts = [&](int door) {  // or lifts a ladder up out of the water
          return std::find(nav.ladder_doors.begin(), nav.ladder_doors.end(), door) !=
                 nav.ladder_doors.end();
        };
        const bool slides =
            std::any_of(nav.bridges.begin(), nav.bridges.end(), [&](const NavBridge& br) {
              return br.ent == e && !br.floor && !br.touch && !br.turns;
            });
        if (slides || lifts(e)) {
          any = true;
          out.push_back(e);
        }
      } else if (std::strcmp(dc, "func_door_rotating") == 0 && sf && (std::atoi(sf) & 1) != 0) {
        // A turning bridge (map_nav.hpp: turned up until used, then a floor).
        const int e = dm ? edict_of(s, dm) : -1;
        for (const NavBridge& br : nav.bridges)
          if (br.turns && br.ent == e) {
            any = true;
            out.push_back(e);
          }
      } else if (std::strcmp(dc, "func_door_rotating") == 0 && !(sf && (std::atoi(sf) & 1) != 0)) {
        // A turning door (a hatch, a lever): open once it has turned off its rest.
        const int e = dm ? edict_of(s, dm) : -1;
        const bool span =
            std::any_of(nav.hatches.begin(), nav.hatches.end(),
                        [&](const MapNav::Hatch& h) { return h.span && h.door == e; });
        if (e < 0 || (rests_as_ramp(e) && !span)) continue;
        any = true;
        out.push_back(e);
        if (span) continue;
        if (std::find(w.turners.begin(), w.turners.end(), e) == w.turners.end()) {
          w.turners.push_back(e);
          w.turners_at.push_back(
              {});  // its spawn angles (a level kept from before may have it turned)
        }
      }
    }
    return any;
  };
  const auto opens = [&](const char* t, std::vector<int>& out) {
    if (!t) return false;
    bool any = names_door(t, out);
    any = way_laser_opens(s, blocks, t, out) || any;
    for (const sb::EntityBlock& d : blocks) {
      const char* dc = sb::block_value(d, "classname");
      const char* dn = sb::block_value(d, "targetname");
      const char *dt = sb::block_value(d, "target"), *dk = sb::block_value(d, "killtarget");
      if (!dc || !dn || (!dt && !dk) || std::strcmp(dn, t) != 0) continue;
      // (A door that fires its own target passes it on: base2's lever opens the exit's door.)
      const auto is = [&](const char* c) { return std::strcmp(dc, c) == 0; };
      // A named trigger passes on what fires it (e3m4's last button calls its lift and opens the
      // door at the top through two of them); one that waits to be woken is only made live by it.
      const bool named = !trigger_waits(d) && (is("trigger_multiple") || is("trigger_once"));
      const bool relays =
          is("trigger_counter") || is("trigger_relay") || is("trigger_key") || named;
      if (dt && (relays || is("func_door_rotating") || is("func_door")))
        any = names_door(dt, out) || any;
      if (dt && relays) any = way_laser_opens(s, blocks, dt, out) || any;
      // A train opens in passing what its corners name (ware1's crate, on its way through a door
      // that shuts behind it: he waited at that door for minutes with nothing on its way to it).
      if (dt && is("func_train") && way_train_opens(w, s, blocks, d, names_door, out)) any = true;
      // What a counter or a relay removes opens too (boss1's wall before the lift to the boss).
      if (dk && relays) any = names_door(dk, out) || any;
      // A relay into a counter (r1m7's floor) or into one more relay (fact1's floor over its last
      // pool: a line walked through, its own door unknown, was done before he ever crossed it).
      for (const sb::EntityBlock& c : blocks) {
        const char *cc = sb::block_value(c, "classname"), *cn = sb::block_value(c, "targetname");
        const char* ct = sb::block_value(c, "target");
        if (dt && relays && cc && cn && ct && !std::strcmp(cn, dt) &&
            (!std::strcmp(cc, "trigger_counter") || !std::strcmp(cc, "trigger_relay")))
          any = names_door(ct, out) || any;
      }
    }
    return any;
  };
  // The walls a trigger takes out of the world itself (cool1's, across the water slide back to the
  // pool: gone once the slide's top is walked into).
  const auto removes = [&](const sb::EntityBlock& b, std::vector<int>& out) {
    const char* gone = sb::block_value(b, "killtarget");
    return gone != nullptr && names_door(gone, out);
  };
  // A name a `target_secret` answers to (Quake II's secrets: the trigger that fires one).
  const auto fires_secret = [&](const char* t) {
    for (const sb::EntityBlock& d : blocks) {
      const char* dc = sb::block_value(d, "classname");
      const char* dn = sb::block_value(d, "targetname");
      if (t && dc && dn && std::strcmp(dn, t) == 0 && std::strcmp(dc, "target_secret") == 0)
        return true;
    }
    return false;
  };
  // A name nothing fires (e3m5's trigger hung in the pit, named but never a target): touched,
  // like one with no name.
  const auto fired = [&](const char* n) { return name_fired(blocks, n); };
  const auto avoided = [&](std::string_view map) {
    for (const std::string& a : w.avoid)
      if (map == a) return true;
    return false;
  };
  const auto level_change = [&](const char* t) -> const char* {
    for (const sb::EntityBlock& d : blocks) {
      const char* dc = sb::block_value(d, "classname");
      const char* dn = sb::block_value(d, "targetname");
      if (t && dc && dn && std::strcmp(dn, t) == 0 && std::strcmp(dc, "target_changelevel") == 0) {
        const char* map = sb::block_value(d, "map");
        return map ? map : "";
      }
    }
    return nullptr;
  };
  // The level change a trigger's target reaches through relays and key locks (rboss's last exit:
  // a trigger, a `trigger_key` wanting the nuke, a relay, then the end), up to four hops.
  const auto level_change_via = [&](const char* t) -> const char* {
    for (int hop = 0; t != nullptr && hop < 4; hop++) {
      if (const char* to = level_change(t)) return to;
      const char* next = nullptr;
      for (const sb::EntityBlock& d : blocks) {
        const char* dc = sb::block_value(d, "classname");
        const char* dn = sb::block_value(d, "targetname");
        if (dc && dn && std::strcmp(dn, t) == 0 &&
            (std::strcmp(dc, "trigger_relay") == 0 || std::strcmp(dc, "trigger_key") == 0))
          next = sb::block_value(d, "target");
      }
      t = next;
    }
    return nullptr;
  };
  const bool quake_keys = way_quake_keys(blocks);  // keys are items: their doors open to a touch
  w.key_doors.clear();
  std::vector<int> gates;       // the shut doors barred by the links through their shut boxes
  std::vector<int> gone_walls;  // those of them that go (`gate_of`'s): their rims open out
  way_key_hatches(w, s, blocks, gates);
  // The links that pass through secret wall `e` (shut while it is barred).
  // One lying flat (e2m1's slab over the pool's shaft) is crossed through its floor.
  constexpr float kOnSlab = 64;  // a ride's foot this far over a flat wall stands on it, units
  const auto add_crossings = [&](int e) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    const sh::Vec3f size = d.absmax - d.absmin;
    const bool flat = size.z < size.x && size.z < size.y;
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const sb::NavNode& n = g.nodes[a];
      for (int32_t k = 0; k < n.links; k++) {
        const int32_t li = n.first_link + k;
        const sb::NavLink& l = g.links[static_cast<size_t>(li)];
        // A draft carries him up and over, never along the straight line (e3m5's wind to its exit
        // read as through the trap door under it, and the exit as shut).
        if (l.updraft) continue;
        const sh::Vec3f to = g.nodes[static_cast<size_t>(l.to)].origin;
        // A ride boarded on it: the plat's trigger lies under the slab (e3m1's plat *64 at the
        // foot of its shaft, under slab t58), so it never rises while the slab is there.
        // (Its box is a unit wider all round.)
        const bool on = l.kind == sb::NavKind::ride && n.origin.z >= d.absmax.z - 4 &&
                        n.origin.z - d.absmax.z <= kOnSlab && n.origin.x >= d.absmin.x &&
                        n.origin.x <= d.absmax.x && n.origin.y >= d.absmin.y &&
                        n.origin.y <= d.absmax.y;
        if (flat ? on || way_through_floor(n.origin, to, d.absmin, d.absmax)
                 : crosses(n.origin, to, d.absmin, d.absmax))
          w.crossings.push_back({li, static_cast<int32_t>(a), e});
      }
    }
  };
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    const char* target = sb::block_value(b, "target");
    const char* name = sb::block_value(b, "targetname");
    if (!cn) continue;
    const int m = model && model[0] == '*' ? std::atoi(model + 1) : -1;
    // The brush models' boxes: the spec's hulls, or (Quake II's runner keeps none) the map's.
    const size_t model_count = !spec.models.empty() ? spec.models.size()
                               : spec.brushes       ? spec.brushes->models.size()
                                                    : 0;
    const bool brush = m > 0 && static_cast<size_t>(m) < model_count;
    // The lip a trapdoor leaves is walked on whether it has fallen or not.
    if (brush && !nav.trap_lips.empty() &&
        std::find(nav.trap_lips.begin(), nav.trap_lips.end(), edict_of(s, model)) !=
            nav.trap_lips.end())
      continue;
    if (std::strcmp(cn, "func_door") == 0 && brush) {
      const char* sf = sb::block_value(b, "spawnflags");
      way_note_closer(w, s, edict_of(s, model), sf, name != nullptr && name[0] != 0);
      way_note_leaf(w, s, edict_of(s, model), sf, sb::block_value(b, "wait"));
    }
    if (std::strcmp(cn, "func_train") == 0 && brush && name != nullptr && name[0] != 0)
      way_note_unstarted(w, edict_of(s, model));
    WayStep st;
    // Whether the mode spawned this brush entity (a trigger keeps no model once spawned, so it is
    // known by its box): r1m5's deathmatch trigger by the silver door stood him there for good.
    const auto live = [&] {
      return spec.models.empty() || way_edict_by_box(s, spec.models[static_cast<size_t>(m)].mins,
                                                     spec.models[static_cast<size_t>(m)].maxs) >= 0;
    };
    const bool trigger =
        (std::strcmp(cn, "trigger_once") == 0 || std::strcmp(cn, "trigger_multiple") == 0) &&
        brush && live();
    if (std::strcmp(cn, "trigger_changelevel") == 0 && brush) {
      st.kind = WayKind::exit;
      const char* map = sb::block_value(b, "map");
      st.name = map ? map : "";
      if (avoided(st.name)) continue;  // a secret level the run leaves for its own
      // One the mode never spawns is no exit (hip2m2's deathmatch way out beside the start, the
      // campaign's down through the floor: he stood at the first for minutes). A trigger keeps no
      // model once spawned, so it is known by its box.
      if (!live()) continue;
    } else if (w.complete && std::strcmp(cn, "trigger_secret") == 0 && brush) {
      st.kind = WayKind::secret;  // Quake's: walked into, it counts
      st.name = cn;
    } else if (w.complete && trigger && brush && target && !name && fires_secret(target)) {
      st.kind = WayKind::secret;
      st.name = "secret";
    } else if (const char* to = trigger && brush && target ? level_change_via(target) : nullptr) {
      st.kind = WayKind::exit;  // Quake II's: walked through, it fires the level change
      st.name = to;
      // The way back to a map he has played (base2's start: the car up to base1) is taken only
      // once nothing else is left (base3's way on is back to base2, by another way in).
      std::string_view goes(to);
      if (!goes.empty() && goes[0] == '*') goes.remove_prefix(1);
      goes = goes.substr(0, goes.find('$'));
      way_note_been(w.been, goes, st);
      way_note_other_door(w.used, to, st);
      if (avoided(goes)) continue;
    } else if (std::vector<int> cleared; trigger && (target || removes(b, cleared)) &&
                                         (!fired(name) || trigger_waits(b)) && !way_shot_only(b)) {
      if (!target) target = sb::block_value(b, "killtarget");
      if (way_fires_traps(blocks, target) || way_fires_nobody(blocks, b)) continue;
      st.kind = WayKind::trigger;  // one fired by something else is not walked into, but one
      st.target = target;          // made live by it is, once it is
      st.repeats = std::strcmp(cn, "trigger_multiple") == 0;
      st.once = !st.repeats;
      if (fired(name)) way_gate_names(st, name, blocks, s);
      st.opens = opens(target, st.doors);
      if (cleared.empty()) removes(b, cleared);
      for (const int d : cleared)
        if (std::find(st.doors.begin(), st.doors.end(), d) == st.doors.end()) st.doors.push_back(d);
      st.opens = st.opens || !cleared.empty();
      st.lock = way_lock_item(blocks, target);
      st.keyed = !st.lock.empty();
    } else if (std::strcmp(cn, "item_key1") == 0 || std::strcmp(cn, "item_key2") == 0) {
      const char* org = sb::block_value(b, "origin");
      if (!org) continue;
      st.kind = WayKind::key;
      st.opens = true;
      st.key_bit = cn[8] == '1' ? kKeySilver : kKeyGold;
      const sh::Vec3f o = origin_of(org);
      st.lo = {o.x - 16, o.y - 16, o.z};
      st.hi = {o.x + 16, o.y + 16, o.z + 32};
      st.node = way_node_in(g, st.lo, st.hi);
      st.lies = way_key_lying(s, o);
      st.name = cn;
      w.steps.push_back(st);
      continue;
    } else if (std::vector<int> shut_by;
               target &&
               (std::strncmp(cn, "weapon_", 7) == 0 || std::strncmp(cn, "ammo_", 5) == 0 ||
                std::strncmp(cn, "item_", 5) == 0) &&
               (w.complete || opens(target, shut_by))) {
      // A thing that fires its target when taken: walked over, like a trigger. One that opens a
      // door is on the way out (e2m6's rune, before the exit's gate); any other is taken only for
      // the map's whole count (`complete`: base1's shotgun, two soldiers come for it).
      const char* org = sb::block_value(b, "origin");
      if (!org || !way_item_lies(s, b, origin_of(org))) continue;
      st.kind = WayKind::trigger;
      st.taken = true;
      st.once = true;  // gone once taken: never gone back for (mine4's rocket launcher)
      st.target = target;
      st.opens = opens(target, st.doors);
      const sh::Vec3f o = origin_of(org);
      // As far as the thing itself reaches: his at its edge, it is his (mine4's, whose taking
      // starts the drill down the tunnel; he went back for what he had, into it).
      st.lo = {o.x - 15, o.y - 15, o.z - 8};
      st.hi = {o.x + 15, o.y + 15, o.z + 24};
      st.node = way_node_in(g, {o.x - 16, o.y - 16, o.z}, {o.x + 16, o.y + 16, o.z + 32});
      st.name = cn;
      w.steps.push_back(st);
      continue;
    } else if (std::strncmp(cn, "key_", 4) == 0) {
      // Quake II's keys: taken when the thing lying there is gone.
      const char* org = sb::block_value(b, "origin");
      if (!org) continue;
      st.kind = WayKind::key;
      st.opens = true;
      const sh::Vec3f o = origin_of(org);
      float best = 64;
      for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++) {
        const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
        if (d.free || d.modelindex <= 0) continue;
        const float dd = dist(d.origin, o);
        if (dd < best) {
          best = dd;
          st.ent = e;
        }
      }
      const sh::Vec3f at = st.ent >= 0 ? s.sv.edicts[static_cast<size_t>(st.ent)].origin : o;
      st.lo = {at.x - 16, at.y - 16, at.z - 16};
      st.hi = {at.x + 16, at.y + 16, at.z + 32};
      st.node = way_node_in(g, st.lo, st.hi, true);
      st.name = cn;
      if (target) opens(target, st.doors);  // (ware1's cube turns the tracks' current off)
      w.steps.push_back(st);
      continue;
    } else if ((std::strcmp(cn, "func_plat") == 0 || std::strcmp(cn, "func_plat2") == 0) && name &&
               brush) {
      // A plat with a name waits up top for what fires it, and only then runs: shut to a ride
      // till then (e1m3's took him down into a pit by a ride that never came back up; Ground
      // Zero's plat that goes either way the same, rmine1's till its soldier falls).
      const int e = edict_of(s, model);
      if (e >= 0) {
        w.locked.push_back(e);
        w.locked_at.push_back(s.sv.edicts[static_cast<size_t>(e)].origin);
        w.locked_turns.push_back(0);
        w.plats.push_back(e);
      }
      continue;
    } else if (brush && (name || way_tough_wall(b)) && gate_of(b) >= 0) {
      // A wall with a name standing at the start (a force field something turns off) and one that
      // something blows up: shut to him until they are gone (bunk1's field across the door of its
      // button room, walked into for minutes; the rubble a button blows open). The nav leaves them
      // out of its world (a plain wall it keeps: map_nav's add_walls). A train that waits for its
      // name is shut the same way until it moves (bunk1's over the pit of a secret: a drop through
      // it stood him still for minutes). What fires one opens it (`names_door`).
      const int e = gate_of(b);
      // (e2m5: the frame round the button that starts it; shut, he never got to it, and neither the
      // frame nor the walls it opens moved.)
      if (std::strcmp(cn, "func_train") == 0 && round_its_button(e, name)) continue;
      if (sb::hurt_gate(blocks, b)) {
        w.fields.push_back(e);
        const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
        w.field_boxes.push_back(way_hurt_box(g, d.absmin, d.absmax));
      }
      gone_walls.push_back(e);
      {  // (its rest)
        // A train rests with its least corner on its first corner's place: it may not stand
        // there yet when he starts (it finds its corner a moment after the map spawns).
        sh::Vec3f rest = s.sv.edicts[static_cast<size_t>(e)].origin;
        if (std::strcmp(cn, "func_train") == 0 && target)
          for (const sb::EntityBlock& c : blocks) {
            const char* cname = sb::block_value(c, "targetname");
            const char* corg = sb::block_value(c, "origin");
            if (cname && corg && std::strcmp(cname, target) == 0) {
              const sh::Vec3f lo =
                  !spec.models.empty()
                      ? spec.models[static_cast<size_t>(m)].mins
                      : sh::Vec3f{spec.brushes->models[static_cast<size_t>(m)].mins[0],
                                  spec.brushes->models[static_cast<size_t>(m)].mins[1],
                                  spec.brushes->models[static_cast<size_t>(m)].mins[2]};
              rest = origin_of(corg) - lo;
              break;
            }
          }
        w.locked.push_back(e);
        w.locked_at.push_back(rest);
        w.locked_turns.push_back(0);
        gates.push_back(e);
        way_trap_floor(w, nav.bridges, e);  // a trap's floor where it rests for good
        // One he rides stands at its first stop until it is called: its top at any other is shut
        // with it (e2m4's ring over the pit: he waited beside its button for a train that nobody
        // had started).
        for (size_t n = 0; n < g.nodes.size(); n++)
          if (g.nodes[n].mover == e && g.nodes[n].stop > 0) w.node_door[n] = e;
        // One on a round with no last stop runs for good once called: back at its first stop on
        // its way round, it is not to be called again (e2m6's two: he turned from the one he
        // waited for to their trigger each time either passed its start).
        for (const sb::NavMover& mv : g.movers)
          if (mv.ent == e && sb::moving_platform(mv) && mv.end_stop < 0) w.plats.push_back(e);
      }
      continue;
    } else if (brush && !name && burnt(b)) {
      // A slab only a laser burns through is shut to him till it is gone: the button by mine4's
      // laser left for later, he walked at the first of its four for minutes.
      const int e = gate_of(b, true);
      w.locked.push_back(e);
      w.locked_at.push_back(s.sv.edicts[static_cast<size_t>(e)].origin);
      w.locked_turns.push_back(0);
      gates.push_back(e);
      continue;
    } else if (toggled_wall(b) && name && brush) {
      // A wall its name switches off (Scourge of Armagon's force fields: hip1m1's by the button
      // that says "Force field deactivated"): shut to him while it is solid; the nav never saw it,
      // so the links through its box are its crossings.
      // One that starts off and is a floor is a lit bridge (`way_lit_bridge`).
      const int e = edict_of(s, model);
      if (e >= 0 && !way_lit_bridge(w, nav, e)) {
        w.locked.push_back(e);
        w.locked_at.push_back(s.sv.edicts[static_cast<size_t>(e)].origin);
        w.locked_turns.push_back(kLockedGone);
        gates.push_back(e);
      }
      continue;
    } else if (std::strcmp(cn, "func_water") == 0 && name && brush) {
      // Water that rises in its pit: no way across until it stands. Lava that sinks: no way over
      // its bed until it lies at the bottom.
      const int e = edict_of(s, model);
      for (const MapNav::Flood& fl : nav.floods) {
        if (fl.ent != e) continue;
        w.locked.push_back(e);
        w.locked_at.push_back(spawned_at(b) - sh::Vec3f{0, 0, fl.sinks});
        w.locked_turns.push_back(fl.sinks > 0  ? kLockedSunk
                                 : fl.drawn_up ? kLockedOut
                                               : uint8_t{0});
        if (fl.sinks > 0) {
          w.fields.push_back(e);
          // Its box at rest: a map come back to finds the pool down at its bed (fact1's: held to
          // where it lay, the dry bed stayed a pit to the feet and he stood on it to the end).
          w.field_boxes.push_back(way_hurt_box(g, fl.box.mins, fl.box.maxs));
          // And the killing field over it that goes by its name: off with it, and no longer there
          // to be seen on a map come back to (fact1's other pool, stood in to the end).
          for (const sb::EntityBlock& d : blocks) {
            const char* by = sb::block_value(d, "targetname");
            const char* dm = sb::block_value(d, "model");
            if (by == nullptr || dm == nullptr || std::strcmp(by, name) != 0 ||
                !sb::hurt_gate(blocks, d))
              continue;
            const auto field = sb::map_nav_parts::model_box(spec, std::atoi(dm + 1));
            w.fields.push_back(e);
            w.field_boxes.push_back(way_hurt_box(g, field.mins, field.maxs));
          }
        }
        for (const int32_t n : fl.nodes) w.node_door[static_cast<size_t>(n)] = e;
      }
      continue;
    } else if (std::strcmp(cn, "func_door_secret") == 0 && brush) {
      // A secret wall stays shut to a walk: its trigger, its button or a shot opens it (the nav's
      // links through it waited there for ever: e1m1's wall by the slime pit stood him still for
      // nine minutes).
      const int e = edict_of(s, model);
      if (e >= 0) {
        w.locked.push_back(e);
        w.walls.push_back(e);
        w.locked_at.push_back(spawned_at(b));  // open already, maybe, on a map come back to
        w.locked_turns.push_back(0);
        add_crossings(e);
      }
      continue;
    } else if (std::strcmp(cn, "func_door") == 0 && !name && brush && quake_keys &&
               ((std::atoi(sb::block_value(b, "spawnflags") ? sb::block_value(b, "spawnflags")
                                                            : "0") &
                 24) != 0)) {
      // Quake's key door (spawnflag 8 gold, 16 silver: each map's doors pair so with the key it
      // lays, e1m2's silver key with doors of 16, e1m3's gold with doors of 8): shut to him until
      // he holds its key (a route through e1m2's silver doors before the key stood him at them for
      // minutes).
      const int e = edict_of(s, model);
      if (e >= 0) {
        const int sf = std::atoi(sb::block_value(b, "spawnflags"));
        w.locked.push_back(e);
        w.locked_at.push_back(s.sv.edicts[static_cast<size_t>(e)].origin);
        w.locked_turns.push_back(0);
        w.key_doors.push_back({e, (sf & 16) != 0 ? kKeySilver : kKeyGold});
        gates.push_back(e);
      }
      continue;
    } else if (std::strcmp(cn, "func_door") == 0 && !name && brush &&
               way_shot_door(f, edict_of(s, model))) {
      // A door a shot opens (`way_complete_init`'s, its shot a step) stays shut to a walk till it
      // moves, and is shut again once it falls back: hangar1's by the duct, taken as open from the
      // start, stood him in front of it for eight minutes.
      const int e = edict_of(s, model);
      w.locked.push_back(e);
      w.locked_at.push_back(s.sv.edicts[static_cast<size_t>(e)].origin);
      w.locked_turns.push_back(0);
      gates.push_back(e);
      continue;
    } else if (std::strcmp(cn, "func_door") == 0 && name && brush) {
      // One on a clock is never shut to him (jail1's crushers across a corridor: taken for gates,
      // the way past them came and went at every tick, and he turned back each time).
      if (way_on_clock(blocks, name)) continue;
      const char* sf = sb::block_value(b, "spawnflags");
      if (std::strcmp(cn, "func_door") == 0 && sf && (std::atoi(sf) & 1) != 0) {
        // Starts open: a bridge still in is shut to him (its nodes are where it slides out to);
        // any other is open.
        const int e = edict_of(s, model);
        for (const NavBridge& br : nav.bridges)
          if (br.ent == e && name) {
            w.locked.push_back(e);
            w.locked_at.push_back(spawned_at(b));
            w.locked_turns.push_back(kLockedOut);
            for (const int32_t n : br.nodes) w.node_door[static_cast<size_t>(n)] = e;
          }
        if (std::find(nav.ladder_doors.begin(), nav.ladder_doors.end(), e) !=
            nav.ladder_doors.end()) {
          // Its ladder is let down out of reach till it is used (hangar2's pool: he swam at the
          // wall it comes up along for minutes).
          w.locked.push_back(e);
          w.locked_at.push_back(spawned_at(b));
          w.locked_turns.push_back(kLockedOut);
        }
        // A lift called from on it (map_nav's `called_lift`): a car, its button pressed first.
        for (const sb::NavMover& mv : g.movers)
          if (mv.ent == e && sb::ridden(mv)) {
            w.cars.push_back(e);
            w.cars_at.push_back(mv.rest);
            way_car_calls(w, blocks, s, b, e);
          }
        continue;
      }
      const int e = edict_of(s, model);
      if (e < 0) continue;
      // A floor that sinks for good once called (map_nav's `sinks_for_good`): floor until then, and
      // what lies below is reached through it, so it is never shut to him.
      bool slab = false;
      for (const NavBridge& br : nav.bridges)
        slab = slab || (br.ent == e && (br.sink_s > 0 || br.hung));
      if (slab) continue;
      // A floor that sinks under its button and comes back (the nav rides it from where it
      // sinks to, map_nav's sink lift) is a lift, not a barrier: barred, its top kept him on it for
      // good.
      bool lift = false;
      for (const sb::NavMover& mv : g.movers) lift = lift || (mv.ent == e && sb::ridden(mv));
      // One that stays where it is sent is the pilot's (`pilot_cars_away`).
      if (std::any_of(g.movers.begin(), g.movers.end(),
                      [&](const sb::NavMover& mv) { return mv.ent == e && sb::elevator(mv); }))
        continue;
      if (lift) {
        w.sinks.push_back(e);  // open while away from where it stands (called down)
        w.sinks_at.push_back(spawned_at(b));
        continue;
      }
      // A door whose own button rides inside it is a lift's car, not a barrier (base1's exit and
      // base2's start: a hollow car the button on its inner wall sends along its shaft): it keeps
      // no one out, and barring it kept him from the button that moves it.
      bool holds = false, bars_one = true;
      const sh::Edict& de = s.sv.edicts[static_cast<size_t>(e)];
      for (const sb::NavNode& n : g.nodes) holds = holds || n.mover == e;
      for (const ButtonSpot& bs : f.button_spots) {
        bool its = false;
        for (const int d : bs.doors) its = its || d == e;
        constexpr float kIn = 16;  // the button's middle this near the car's box counts as in it
        if (its && bs.at.x > de.absmin.x - kIn && bs.at.x < de.absmax.x + kIn &&
            bs.at.y > de.absmin.y - kIn && bs.at.y < de.absmax.y + kIn &&
            bs.at.z > de.absmin.z - kIn && bs.at.z < de.absmax.z + kIn) {
          bars_one = false;
          // A car with no node in it (base2's lift down to bunk1: its button is pressed from
          // the node at its doors) holds the one its button is pressed from.
          if (bs.node >= 0) {
            const sh::Vec3f o = g.nodes[static_cast<size_t>(bs.node)].origin;
            holds =
                holds || (o.x > de.absmin.x - kButtonClose && o.x < de.absmax.x + kButtonClose &&
                          o.y > de.absmin.y - kButtonClose && o.y < de.absmax.y + kButtonClose);
          }
        }
      }
      if (holds && !bars_one) {
        // Still watched: the button that sends it is pressed only once it has moved.
        w.cars.push_back(e);
        w.cars_at.push_back(spawned_at(b));
        continue;
      }
      // A bridge that slides away and stays away till a button brings it back (city1's over the
      // pool, sent off by the trigger before it, back by the button across it), or a hung one
      // dropped for a moment (bunk1's): shut to him then.
      const bool stays = sf && (std::atoi(sf) & kToggleDoor) != 0;
      const bool away = std::any_of(
          nav.bridges.begin(), nav.bridges.end(),
          [&](const NavBridge& br) { return br.ent == e && br.floor && (stays || br.hung); });
      if (away) {
        // Slid along itself, it lies under part of its way still (city1's covers two thirds of
        // it): only what it leaves bare is shut.
        const sh::Vec3f rest = spawned_at(b) - de.origin;
        const sh::Vec3f lo = de.absmin + rest, hi = de.absmax + rest;
        const sh::Vec3f move = door_fired_move(b, lo, hi);
        for (const NavBridge& br : nav.bridges)
          if (br.ent == e)
            for (const int32_t n : br.nodes) {
              const sh::Vec3f o = g.nodes[static_cast<size_t>(n)].origin - move;
              const bool still =
                  move.z == 0 && o.x > lo.x && o.x < hi.x && o.y > lo.y && o.y < hi.y;
              if (!still) w.node_door[static_cast<size_t>(n)] = e;
            }
      }
      w.locked.push_back(e);
      w.locked_at.push_back(spawned_at(b));
      w.locked_turns.push_back(away ? kLockedAway : 0);
      gates.push_back(e);
      // One with a lock as well opens to its key like any other (e2m5's last, named only for the
      // ambush behind it: he stood before it with its key).
      const int locks = quake_keys && sf ? std::atoi(sf) & 24 : 0;
      if (locks != 0) w.key_doors.push_back({e, (locks & 16) != 0 ? kKeySilver : kKeyGold});
      // A bridge it slides out into (map_nav.hpp `slides_out`): its nodes are shut till it moves.
      for (const NavBridge& br : nav.bridges)
        if (br.ent == e && !br.floor && !br.turns)
          for (const int32_t n : br.nodes) w.node_door[static_cast<size_t>(n)] = e;
      continue;
    } else if (std::strcmp(cn, "func_door_rotating") == 0 && name && brush) {
      // A turning bridge still turned up is shut to him (its nodes are where it turns down to).
      const int e = edict_of(s, model);
      if (rests_as_ramp(e)) {
        // Shut only while it is swung up: he waits for it to come down, for under it is a closet
        // with no way out but the button that swings it (train's secret).
        w.locked.push_back(e);
        w.locked_at.push_back({});  // as the map drew it, also on a map come back to
        w.locked_turns.push_back(kLockedRest);
        gates.push_back(e);
        continue;
      }
      bool bridge = false;
      for (const NavBridge& br : nav.bridges)
        if (br.turns && br.ent == e) {
          bridge = true;
          if (br.ramp) gates.push_back(e);  // at rest a wall or a hatch across his way too
          w.locked.push_back(e);
          w.locked_at.push_back(br.lies ? sh::Vec3f{} : br.spawn_angles);
          w.locked_turns.push_back(br.lies ? kLockedRest : uint8_t{1});
          for (const int32_t n : br.nodes) w.node_door[static_cast<size_t>(n)] = e;
        }
      // Any other is shut across the links through it till it turns (bunk1's hatch over the
      // ladder up to the top floor, turned open by a button up there: the climb from below met
      // it for minutes).
      // One that starts open (spawnflag 1, base3's) is turned open already: shut by a move.
      const char* rsf = sb::block_value(b, "spawnflags");
      if (!bridge && e >= 0 && !(rsf && (std::atoi(rsf) & 1) != 0)) {
        w.locked.push_back(e);
        w.locked_at.push_back({});
        w.locked_turns.push_back(1);
        gates.push_back(e);
      }
      continue;
    } else {
      continue;
    }
    if (!spec.models.empty()) {
      st.lo = spec.models[static_cast<size_t>(m)].mins;
      st.hi = spec.models[static_cast<size_t>(m)].maxs;
    } else {
      const ge::brush::Model& bm = spec.brushes->models[static_cast<size_t>(m)];
      st.lo = {bm.mins[0], bm.mins[1], bm.mins[2]};
      st.hi = {bm.maxs[0], bm.maxs[1], bm.maxs[2]};
    }
    st.node = way_node_in(g, st.lo, st.hi);
    // A trigger flush with the door it opens (base3's key lock, a strip before its door): its node
    // stands where his box meets the shut door, so every way there is through it. The nearest
    // node by the trigger clear of its doors instead.
    if (st.node >= 0 && !st.doors.empty()) {
      const auto meets_door = [&](sh::Vec3f o) { return in_own_door(st, s, o); };
      if (meets_door(g.nodes[static_cast<size_t>(st.node)].origin)) {
        const sh::Vec3f mid = (st.lo + st.hi) * 0.5f, grow{48, 48, 56};
        int32_t best = -1;
        float best_d = 0;
        for (size_t n = 0; n < g.nodes.size(); n++) {
          const sh::Vec3f o = g.nodes[n].origin;
          if (!touches(o, st.lo - grow, st.hi + grow) || meets_door(o)) continue;
          const float d = dist(o, mid);
          if (best < 0 || d < best_d) {
            best = static_cast<int32_t>(n);
            best_d = d;
          }
        }
        if (best >= 0) st.node = best;
      }
    }
    // One hung in a shaft under the floors round it opens nothing worth the fall (mine1's between
    // the rock crusher's lips: he went in after it, and stood under its rollers for good).
    constexpr float kSunk = 24 + 40;  // its top this far under his middle on the nearest floor
    if (st.kind == WayKind::trigger && !st.opens && st.node >= 0 &&
        st.hi.z < g.nodes[static_cast<size_t>(st.node)].origin.z - kSunk)
      continue;
    if (st.name.empty()) st.name = cn;
    w.steps.push_back(st);
  }
  for (WayStep& st : w.steps)
    if (st.kind == WayKind::key && st.key_bit != 0)
      for (const WayThrough::KeyDoor& kd : w.key_doors)
        if (kd.bit == st.key_bit) st.doors.push_back(kd.door);
  // (`complete`) A current a breakable switches off (`way_shot_currents`): the nodes in its push
  // are shut while the breakable stands (hangar1's duct pinned him against its fan for ten
  // minutes).
  for (const ButtonSpot& bs : f.button_spots) {
    if (bs.calm_lo.x == bs.calm_hi.x) continue;
    for (size_t n = 0; n < g.nodes.size(); n++) {
      const sh::Vec3f o = g.nodes[n].origin;
      if (o.x + 16 > bs.calm_lo.x && o.x - 16 < bs.calm_hi.x && o.y + 16 > bs.calm_lo.y &&
          o.y - 16 < bs.calm_hi.y && o.z + 32 > bs.calm_lo.z && o.z - 24 < bs.calm_hi.z)
        w.node_door[n] = bs.ent;
    }
  }
  std::vector<std::pair<size_t, int>> car_exits;  // the steps that send his car back, and the car
  for (size_t k = 0; k < f.button_spots.size(); k++) {
    const ButtonSpot& bs = f.button_spots[k];
    WayStep st;
    st.kind = WayKind::button;
    st.button = static_cast<int>(k);
    st.lo = st.hi = s.sv.edicts[static_cast<size_t>(bs.ent)].origin;  // where it rests
    st.node = bs.node;
    st.name = bs.shoot ? "shot button" : bs.key_bit != 0 ? "lock" : "button";
    st.need_bit = bs.key_bit;
    const sh::Edict& be = s.sv.edicts[static_cast<size_t>(bs.ent)];
    const char* target = nullptr;
    for (const sb::EntityBlock& b : blocks) {
      const char* model = sb::block_value(b, "model");
      if (model && ((be.modelindex > 0 && static_cast<size_t>(be.modelindex) < s.models.size() &&
                     s.models[static_cast<size_t>(be.modelindex)] == model) ||
                    (!bs.model.empty() && bs.model == model))) {
        st.lo = st.hi = spawned_at(b);  // a level kept from before may have it pressed already
        target = sb::block_value(b, "target");
        st.opens =
            opens(target, st.doors) || way_stops_push(blocks, sb::block_value(b, "killtarget"));
        for (const std::string& blown : way_blown_names(blocks, target))
          st.opens = opens(blown.c_str(), st.doors) || st.opens;
        for (const std::string& blown : way_charge_names(blocks, target))
          st.opens = opens(blown.c_str(), st.doors) || st.opens;
        way_draft_rides(w, g, spec, blocks, sb::block_value(b, "killtarget"), st.button);
        if (target) st.target = target;
        st.lock = way_lock_item(blocks, target);  // a card reader: jail4's
        st.keyed = !st.lock.empty() && !st.doors.empty();
        // (Pressed on a visit before, it has sent him back already.)
        st.sends_back = dist(be.origin, st.lo) < 1 && way_sends_back(blocks, target);
      }
    }
    // One behind doors something else opens waits for what opens them.
    for (const int d : bs.behind)
      for (const sb::EntityBlock& b : blocks) {
        const char* model = sb::block_value(b, "model");
        const char* name = sb::block_value(b, "targetname");
        const sh::Edict& de = s.sv.edicts[static_cast<size_t>(d)];
        if (model && name && de.modelindex > 0 &&
            static_cast<size_t>(de.modelindex) < s.models.size() &&
            s.models[static_cast<size_t>(de.modelindex)] == model)
          way_gate_names(st, name, blocks, s);
      }
    // One whose target, or a relay's it fires, changes the level is an exit pressed (base2's
    // lift down to bunk1: its button fires the level change through a relay).
    {
      const char* t = target;
      for (int hop = 0; t != nullptr && hop < 4 && !st.leaves; hop++) {
        if (const char* to = level_change(t)) {
          st.leaves = true;
          st.name = to;
          std::string_view goes(to);
          if (!goes.empty() && goes[0] == '*') goes.remove_prefix(1);
          goes = goes.substr(0, goes.find('$'));
          way_note_been(w.been, goes, st);
          way_note_other_door(w.used, to, st);
          break;
        }
        const char* next = nullptr;
        for (const sb::EntityBlock& d : blocks) {
          const char* dc = sb::block_value(d, "classname");
          const char* dn = sb::block_value(d, "targetname");
          if (dc && dn && std::strcmp(dn, t) == 0 && std::strcmp(dc, "trigger_relay") == 0)
            next = sb::block_value(d, "target");
        }
        t = next;
      }
    }
    // One that moves water (base3's on the bed of its pit floods it for minutes, opening a door
    // down there) takes the floor he came by from under him: pressed last.
    for (const sb::EntityBlock& b : blocks) {
      const char* name = sb::block_value(b, "targetname");
      const char* cls = sb::block_value(b, "classname");
      st.drains =
          st.drains || (target != nullptr && name != nullptr && cls != nullptr &&
                        std::strcmp(name, target) == 0 && std::strcmp(cls, "func_water") == 0);
    }
    // One whose target, or what that fires in turn, is a killbox or a blast no one lives through
    // (biggun's: two relays 22 s on, then the whole base): pressed last, and then out (`dooms`).
    st.dooms = button_dooms(blocks, target);
    if (st.doors.empty() && bs.doors.size() == 1 && bs.doors[0] == bs.ent) {  // a shot wall
      st.doors = bs.doors;
      st.opens = true;
      st.name = "secret wall";
    }
    // Arrived from another map in a car (base2's start: the lift down from base1), the car's
    // button sends him back up to the way back: pressed last, once nothing else is left (train's
    // only way on is the car he came by). The strip it carries him through is no step of its own:
    // nowhere he can stand is in it, and he jumped at it off the crates beside the shaft.
    // Come in by another door, the same holds of a car with its button over its floor and the
    // strip up its shaft (jail2's back up to jail1: he stood on its floor as on the way out itself
    // for ten minutes).
    std::vector<int> cars = w.been.empty() ? std::vector<int>{} : st.doors;
    for (const char* car :
         w.been.empty() ? std::vector<const char*>{} : way_open_cars(blocks, target))
      if (const int e = edict_of(s, car); e >= 0) cars.push_back(e);
    for (const int d : cars) {
      const sh::Edict& de = s.sv.edicts[static_cast<size_t>(d)];
      // Up its shaft: a lift goes as far as it is high, less its lip.
      const sh::Vec3f up{de.absmax.x, de.absmax.y, 2 * de.absmax.z - de.absmin.z};
      const bool rode_in = way_inside(s.sv.edicts[1].origin, de.absmin, de.absmax);
      if (!rode_in && !(way_inside((be.absmin + be.absmax) * 0.5f, de.absmin, up) &&
                        way_strip_in_car(w.steps, de.absmin, up)))
        continue;
      car_exits.push_back({w.steps.size(), d});
      st.leaves = st.revisit = true;
    }
    if (st.opens || !button_spins(blocks, target)) w.steps.push_back(st);
  }
  // So does a strip on a car's floor that sends it up (hangar1's teleporter to space, beside where
  // he comes back from there: met as any other trigger, he went to and fro between the two).
  for (size_t k = 0; k < w.steps.size() && !w.been.empty(); k++) {
    WayStep& st = w.steps[k];
    if (st.kind != WayKind::trigger || st.taken) continue;
    for (const int d : st.doors) {
      const sh::Edict& de = s.sv.edicts[static_cast<size_t>(d)];
      const sh::Vec3f up{de.absmax.x, de.absmax.y, 2 * de.absmax.z - de.absmin.z};
      if (!way_inside((st.lo + st.hi) * 0.5f, de.absmin, up) ||
          !way_strip_in_car(w.steps, de.absmin, up))
        continue;
      car_exits.push_back({k, d});
      st.leaves = st.revisit = true;
      break;
    }
  }
  for (auto& [k, d] : car_exits) {
    const sh::Edict& de = s.sv.edicts[static_cast<size_t>(d)];
    for (size_t e = w.steps.size(); e-- > 0;) {
      const WayStep& st = w.steps[e];
      if (st.kind != WayKind::exit || !st.revisit || st.hi.x < de.absmin.x ||
          st.lo.x > de.absmax.x || st.hi.y < de.absmin.y || st.lo.y > de.absmax.y)
        continue;
      w.steps[k].name = st.name;
      w.steps[k].been_at = st.been_at;
      w.steps.erase(w.steps.begin() + static_cast<std::ptrdiff_t>(e));
      for (auto& moved : car_exits)
        if (e < moved.first) moved.first--;
    }
  }
  // (`complete`) Quake's boss the lightning kills: the electrodes, the buttons that move them, the
  // button that fires the bolt and the doors his death opens.
  if (w.complete) way_bolt_init(w, f, s, blocks);
  if (w.complete) way_rift_init(w, nav, spec, blocks);
  // The turning doors a step opens that lie over an exit, within kHatchOver above it.
  for (const int h : w.turners) {
    const sh::Edict& he = s.sv.edicts[static_cast<size_t>(h)];
    for (const WayStep& st : w.steps)
      if (st.kind == WayKind::exit && he.absmin.x < st.hi.x && he.absmax.x > st.lo.x &&
          he.absmin.y < st.hi.y && he.absmax.y > st.lo.y && he.absmin.z >= st.hi.z - 8 &&
          he.absmin.z - st.hi.z < kHatchOver &&
          std::find(w.hatches.begin(), w.hatches.end(), h) == w.hatches.end())
        w.hatches.push_back(h);
  }
  // A key lying under or inside a door something else opens (base3's blue key, on a lift under a
  // floor plate that a button slides aside): out of reach until that door has moved.
  for (WayStep& st : w.steps) {
    if (st.kind != WayKind::key) continue;
    const float x = (st.lo.x + st.hi.x) / 2, y = (st.lo.y + st.hi.y) / 2;
    for (size_t k = 0; k < w.locked.size(); k++) {
      const sh::Edict& de = s.sv.edicts[static_cast<size_t>(w.locked[k])];
      if (x > de.absmin.x && x < de.absmax.x && y > de.absmin.y && y < de.absmax.y &&
          de.absmax.z > st.lo.z - kKeyCovered && de.absmin.z < st.hi.z + kKeyCovered)
        st.covers.push_back(static_cast<int>(k));
    }
  }
  // A shut door bars the links that pass through its shut box, not every node of its sweep: the
  // nav gives a sliding door's whole travel as its mover, and that barred the floor in front of
  // e1m2's exit doors where the trigger that opens them stands; a swim link through e4m1's shut
  // flood gates passed on no node of theirs. A lift keeps its mover's rule (its top is where its
  // button is pressed from).
  w.lifts.clear();
  for (const int e : w.locked)
    if (is_lift(w, f, e)) w.lifts.push_back(e);
  // (`complete`) A breakable lid over a way (`way_shot_currents`): shut to him till it is gone.
  for (const ButtonSpot& bs : f.button_spots)
    if (bs.lid) gates.push_back(bs.ent);
  for (const int e : gates) {
    if (is_lift(w, f, e)) continue;
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    // A player's box (feet 24 below his origin, head 32 above) overlapping the door's, a hair
    // inside; a killing field's (`hurt_gate`) `kHurtMargin` wider across, as the nav's harm is
    // (boss1's field before its wall button: the button's node stands 24 off it, the press goes
    // into it).
    const bool field = std::find(w.fields.begin(), w.fields.end(), e) != w.fields.end();
    const float across = field ? 15 + sb::kHurtMargin : 15;
    const sh::Vec3f lo = d.absmin + sh::Vec3f{-across, -across, -31},
                    hi = d.absmax + sh::Vec3f{across, across, 23};
    const bool rim_free = std::find(gone_walls.begin(), gone_walls.end(), e) != gone_walls.end();
    // Such a wall's own shape, alone in the world.
    sh::MoveWorld shape;
    const char* model = d.modelindex > 0 && static_cast<size_t>(d.modelindex) < s.models.size()
                            ? s.models[static_cast<size_t>(d.modelindex)].c_str()
                            : "";
    if (rim_free && !field && model[0] == '*')
      shape.solids[shape.count++] =
          map_nav_parts::model_solid(spec, nav.tracer.get(), std::atoi(model + 1), d.origin);
    const auto hits = [&](sh::Vec3f a, sh::Vec3f b) {
      return way_link_in_box(a, b, lo, hi, rim_free);
    };
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const sb::NavNode& n = g.nodes[a];
      for (int32_t k = 0; k < n.links; k++) {
        const int32_t li = n.first_link + k;
        const sb::NavLink& l = g.links[static_cast<size_t>(li)];
        const sh::Vec3f to = g.nodes[static_cast<size_t>(l.to)].origin;
        // A fall (a drop's, a jump's) runs out at its height and then down: the straight line
        // under its arc missed hip2m2's floor over the pit to the exit, shut till its button far
        // off drops it (a jump from the start's floor down past its lip to the exit below).
        const bool falls =
            (l.kind == sb::NavKind::drop || l.kind == sb::NavKind::jump) && to.z < n.origin.z;
        // A bridge still in is no floor: every link onto it is shut with it (e3m3's stair out of
        // the lava, taken for up when it had sunk again).
        // A jump up onto the sill the gate leaves itself, a hair wide, is none (e2m4's before the
        // silver key: its nodes ran along the sill and round the gate's end).
        const bool on_sill = l.kind == sb::NavKind::jump && l.mover == e && to.z > n.origin.z &&
                             way_link_in_box(to, to, lo - sh::Vec3f{kSillRoom, kSillRoom, 0},
                                             hi + sh::Vec3f{kSillRoom, kSillRoom, 0}, false);
        // A fall proven through it, from over it to under it: he steps off the rim beside it and
        // lands under the rim again, past its ends all the way (e2m7's grate over the zombies'
        // hall, danced on for ten minutes).
        const bool through = falls && l.mover == e && n.origin.z - 24 >= d.absmax.z - 4 &&
                             to.z + 32 <= d.absmin.z + 4;
        // A walk over a thin plate resting under him, its top a step at most over either end, is
        // over a floor (e4m4's grate before the sea, let down by the trigger on top of it).
        const float top = d.absmax.z - 18;
        if (l.kind == sb::NavKind::walk && !field && d.absmax.z - d.absmin.z <= kPlateThick &&
            n.origin.z - 24 >= top && to.z - 24 >= top &&
            w.node_door[static_cast<size_t>(l.to)] != e)
          continue;
        // The way over a ramp swung up is open just then (`MapNav::Hatch::span`).
        if (std::any_of(nav.hatches.begin(), nav.hatches.end(), [&](const MapNav::Hatch& h) {
              return h.span && h.door == e && h.link == li;
            }))
          continue;
        // Past a wall that goes, made of more than a box: only its box is in his way there
        // (strike's fuel pod: he stood ten feet from the console beside it with the airstrike
        // target in his hands, and took the way back).
        if (shape.count > 0 && l.kind == sb::NavKind::walk) {
          const sh::HullTrace past = sh::player_trace(shape, n.origin, to);
          if (past.fraction >= 1 && !past.startsolid) {
            w.clear_of.push_back({li, static_cast<int32_t>(a), e});
            continue;
          }
          // Nor is one he walks up onto and over, a step at a time: bunk1's sagging bridge, a train
          // that waits for its button and is the floor of the only way on till then.
          const sh::Vec3f step{0, 0, kStepOver};
          const sh::HullTrace over = sh::player_trace(shape, n.origin + step, to + step);
          if (over.fraction >= 1 && !over.startsolid) {
            w.clear_of.push_back({li, static_cast<int32_t>(a), e});
            continue;
          }
        }
        if (w.node_door[static_cast<size_t>(l.to)] == e || on_sill || through ||
            hits(n.origin, to) ||
            (l.kind == sb::NavKind::walk && l.mover == e &&  // past its edge, no room to go by
             sb::pilot_parts::slot_beside(nav.world, n.origin, to, d.absmin, d.absmax)) ||
            (falls &&
             (hits(n.origin, {to.x, to.y, n.origin.z}) || hits({to.x, to.y, n.origin.z}, to))))
          w.crossings.push_back({li, static_cast<int32_t>(a), e});
      }
    }
    w.walls.push_back(e);
  }
  for (WayThrough::Closer& c : w.closers)  // (its place is the open one, wherever he found it)
    for (const MapNav::FoundShut& d : nav.found_shut)
      if (d.ent == c.door) c.spawn = d.open;
  // How long each stands open: a sliding door's wait (3 s unless it says; under 0, or one that
  // toggles, it stays).
  // A door he rides as an elevator is no door in his way: its button is by whoever stands on it.
  for (const sb::NavMover& mv : g.movers)
    if (sb::elevator(mv))
      for (size_t k = w.locked.size(); k-- > 0;)
        if (w.locked[k] == mv.ent) {
          const auto at = static_cast<std::ptrdiff_t>(k);
          w.locked.erase(w.locked.begin() + at);
          w.locked_at.erase(w.locked_at.begin() + at);
          w.locked_turns.erase(w.locked_turns.begin() + at);
        }
  w.locked_back.assign(w.locked.size(), 0);
  // A Quake door his key opened stays open for good: taken for one that shuts again, e4m2's last
  // gate turned him round on its sill, back across the map for a step he had left on this side.
  const auto stays_open = [&](int32_t door) {
    return quake_keys &&
           std::any_of(w.key_doors.begin(), w.key_doors.end(),
                       [&](const WayThrough::KeyDoor& kd) { return kd.door == door; });
  };
  for (const EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    if (!cn || !model || std::strcmp(cn, "func_door") != 0) continue;
    constexpr int kToggles = 32;
    const char* wait = sb::block_value(b, "wait");
    const char* flags = sb::block_value(b, "spawnflags");
    const float back = wait ? static_cast<float>(std::atof(wait)) : 3.f;
    if (back <= 0 || (flags && (std::atoi(flags) & kToggles) != 0)) continue;
    const int e = edict_of(s, model);
    for (size_t k = 0; k < w.locked.size(); k++)
      if (w.locked[k] == e && !stays_open(e)) w.locked_back[k] = back;
  }
  way_one_sided(w, g);
  // A field each press turns off and on again: what fires it may be wanted twice.
  for (const EntityBlock& b : blocks) {
    constexpr int kToggle = 2;
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    const char* flags = sb::block_value(b, "spawnflags");
    if (!cn || !model || !flags || std::strcmp(cn, "func_wall") != 0 ||
        (std::atoi(flags) & kToggle) == 0)
      continue;
    const int e = edict_of(s, model);
    for (WayStep& st : w.steps)
      st.flips = st.flips || std::find(st.doors.begin(), st.doors.end(), e) != st.doors.end();
  }
  // The walls still to be put up, and the steps that do it.
  for (const EntityBlock& b : blocks) {
    const char* name = sb::block_value(b, "targetname");
    const char* model = sb::block_value(b, "model");
    if (!name || !model || edict_of(s, model) >= 0) continue;
    const int floor = way_wall_floor(w, nav, model);
    if (!toggled_wall(b) && floor < 0) continue;
    WayThrough::RaisedWall r{model, {}, floor};
    for (size_t k = 0; k < w.steps.size(); k++) {
      if (w.steps[k].target.empty()) continue;
      const std::vector<std::string> names = button_fires(blocks, w.steps[k].target.c_str());
      if (std::find(names.begin(), names.end(), name) != names.end())
        r.steps.push_back(static_cast<int>(k));
      if (floor >= 0 && !r.steps.empty() && r.steps.back() == static_cast<int>(k))
        w.steps[k].doors.push_back(floor);
    }
    w.raised.push_back(std::move(r));
  }
  w.wrecks = way_wrecks(nav, spec, blocks);
  way_blast_steps(w, f, nav, s);
  // A way out, and (`complete`) a trigger or a secret, whose node the start does not reach (e2m6's
  // exit under an arch, its node on top of the arch; a strip at the foot of a ledge over water, its
  // node on the ledge): a node he reaches that stands by its box instead.
  const int32_t start = sb::nav_nearest(g, s.sv.edicts[1].origin);
  ge::ai::Search reach;
  if (start >= 0) {
    sb::nav_reach(g, start, reach);
    for (WayStep& st : w.steps) {
      const bool asked =
          st.kind == WayKind::exit ||
          (w.complete && (st.kind == WayKind::trigger || st.kind == WayKind::secret));
      // (An exit's node beside its box is good enough only where none he reaches is in it: e2m6's
      // are on the gate before it, sunk by the time he comes.)
      if (!asked || (st.node >= 0 && reach.reached(st.node) &&
                     (st.kind != WayKind::exit ||
                      touches(g.nodes[static_cast<size_t>(st.node)].origin, st.lo, st.hi))))
        continue;
      const sh::Vec3f mid = (st.lo + st.hi) * 0.5f, grow{kWayTouchBy, kWayTouchBy, kWayTouchBy};
      int32_t best = -1;
      float best_d = 0;
      for (size_t n = 0; n < g.nodes.size(); n++) {
        const sh::Vec3f o = g.nodes[n].origin;
        const bool in = touches(o, st.lo, st.hi), near = touches(o, st.lo - grow, st.hi + grow);
        // In its box first, reached from the start or not (what opens on the way may lead there).
        if (!(in && st.kind == WayKind::exit) && !(near && reach.reached(static_cast<int32_t>(n))))
          continue;
        const float d = dist(o, mid) + (in ? 0.f : 2e6f) +
                        (reach.reached(static_cast<int32_t>(n)) ? 0.f : 1e6f);
        if (best < 0 || d < best_d) {
          best = static_cast<int32_t>(n);
          best_d = d;
        }
      }
      if (best < 0) continue;
      st.node = best;
      st.reach_in = !touches(g.nodes[static_cast<size_t>(best)].origin, st.lo, st.hi);
    }
  }
  if (start >= 0) way_fall_exits(w, g, reach);
  way_ride_triggers(w, g);
  if (w.complete) {
    // One no node stands by, in a crawl's cell (a nook under a floor): crawled to from the end of
    // that crawl he reaches, the nearest way.
    for (WayStep& st : w.steps) {
      if ((st.kind != WayKind::trigger && st.kind != WayKind::secret) || st.reach_in || start < 0 ||
          (st.node >= 0 && touches(g.nodes[static_cast<size_t>(st.node)].origin, st.lo, st.hi)))
        continue;
      for (const MapCrawl& cr : nav.crawls) {
        for (size_t c = 0; c < cr.cells.size(); c++) {
          if (!touches(cr.cells[c].at, st.lo, st.hi)) continue;
          for (const auto& [e, n] : cr.ends) {
            // (Not out of the door it opens: waste3's key lock lies along its foot, and he looked
            // for a way to its far side for the rest of the map.)
            if (!reach.reached(n) || in_own_door(st, s, g.nodes[static_cast<size_t>(n)].origin))
              continue;
            std::vector<sh::Vec3f> way = crawl_path(cr, e, static_cast<int>(c));
            if (!st.crawl.empty() && way.size() >= st.crawl.size()) continue;
            st.crawl = std::move(way);
            st.node = n;
          }
          break;
        }
      }
      st.reach_in = !st.crawl.empty();
    }
    if (start >= 0) way_fall_steps(w, nav, s, reach);
  }
  way_fall_opens(w, g, s);
  way_exit_links(w, g);  // an exit is walked into only as the step he is on
  way_key_monsters(w, s, blocks);
  way_key_bearers(w, s, blocks);
  way_charge_steps(w, blocks);
}

}  // namespace ge::shooterbots
