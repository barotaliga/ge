// A real map's nav for the bots (map_nav.hpp).
//
// ge:summary A real map's nav: the doors and plats off the entity text, teleporters, the water
// ge:keywords build_map_nav map_movers teleport-links open-doors-as-floor swim-field
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_team_test.cpp
#include "bot/brain/map_nav.hpp"
#include "bot/brain/nav_breakout.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>

#include "bot/brain/buttons.hpp"
#include "bot/brain/entities.hpp"
#include "bot/brain/map_nav_parts.hpp"
#include "bot/brain/nav_script.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/hull.hpp"
#include "shooter/map_spec.hpp"
#include "shooter/pmove.hpp"
#include "shooter/trace.hpp"
#include "shooter/world.hpp"

namespace ge::shooterbots {

namespace map_nav_parts {

namespace sh = ge::shooter;

ModelBox model_box(const ge::shooter::MapSpec& spec, int m) {
  ModelBox b;
  const size_t count = spec.brushes ? spec.brushes->models.size() : spec.models.size();
  if (m < 0 || static_cast<size_t>(m) >= count) return b;
  b.ok = true;
  if (spec.brushes) {
    const ge::brush::Model& bm = spec.brushes->models[static_cast<size_t>(m)];
    b.mins = {bm.mins[0], bm.mins[1], bm.mins[2]};
    b.maxs = {bm.maxs[0], bm.maxs[1], bm.maxs[2]};
    // The world's box as the map's faces reach, a little out: a map may give its world a box far
    // past its walls (fact3's is 99999 every way), which would grow the walk and swim grids past
    // memory.
    const std::vector<ge::brush::Vertex>& vs = spec.brushes->vertices;
    if (m == 0 && !vs.empty()) {
      sh::Vec3f lo = {vs[0].pos[0], vs[0].pos[1], vs[0].pos[2]}, hi = lo;
      for (const ge::brush::Vertex& v : vs)
        for (int i = 0; i < 3; i++) {
          lo[i] = std::min(lo[i], v.pos[i]);
          hi[i] = std::max(hi[i], v.pos[i]);
        }
      for (int i = 0; i < 3; i++) {
        b.mins[i] = std::max(b.mins[i], lo[i] - 32);
        b.maxs[i] = std::min(b.maxs[i], hi[i] + 32);
      }
    }
  } else {
    b.mins = spec.models[static_cast<size_t>(m)].mins;
    b.maxs = spec.models[static_cast<size_t>(m)].maxs;
  }
  return b;
}

sh::Vec3f origin_of(const char* org) {
  char* end = nullptr;
  sh::Vec3f o;
  o.x = std::strtof(org, &end);
  o.y = std::strtof(end, &end);
  o.z = std::strtof(end, &end);
  return o;
}

}  // namespace map_nav_parts

namespace {

namespace sh = ge::shooter;

namespace sb = ge::shooterbots;

constexpr float kCampaignBreath =
    1400;  // a campaign swims this far from air: seven seconds under of twelve
constexpr float kHatchDrop = 64;    // a floor door's drop: the floor under it this far down or more
constexpr float kHatchAcross = 24;  // and the node under within this across, units
constexpr float kOwnDrop = 24;  // a bridge's own node: no floor of the map's within this under it

using map_nav_parts::belt_car;
using map_nav_parts::cut_draft_falls;
using map_nav_parts::model_box;
using map_nav_parts::ModelBox;
using map_nav_parts::origin_of;
using map_nav_parts::push_links;
using map_nav_parts::teleport_links;

size_t model_count(const ge::shooter::MapSpec& spec) {
  return spec.brushes ? spec.brushes->models.size() : spec.models.size();
}

// Inline model `m` as a solid of the nav's world standing at `origin`.
sh::Solid model_solid(const ge::shooter::MapSpec& spec, ge::brush::BrushTracer* tracer, int m,
                      sh::Vec3f origin) {
  const ModelBox box = model_box(spec, m);
  if (spec.brushes && tracer != nullptr)
    return sh::brushes_solid(*tracer, static_cast<uint32_t>(m), origin, box.mins, box.maxs);
  sh::Solid so;
  so.kind = sh::SolidKind::brush;
  so.origin = origin;
  if (spec.brushes) return so;  // no tracer: nothing to trace (never built so)
  const sh::BrushModel& bm = spec.models[static_cast<size_t>(m)];
  so.point_hull = bm.hulls[0];
  so.clip_hull = bm.hulls[1];
  so.mins = bm.mins;
  so.maxs = bm.maxs;
  return so;
}

// A door that starts open (spawnflags 1) stays where it spawned until a button moves it: a plate
// over a pit, a wall drawn aside.
bool start_open(const sb::EntityBlock& b) {
  const char* sf = sb::block_value(b, "spawnflags");
  return sf && (std::atoi(sf) & 1) != 0;
}

constexpr int kDoorToggle = 32;    // a door's flag: it stays where a press sends it
constexpr float kSinkWide = 64;    // a sinking floor's top this wide one way is stood on, units
constexpr float kSinkDeep = 56;    // and its shorter way at least this: in a niche (bunk1's)
constexpr float kSinkNarrow = 48;  // or this narrow, when it is `kSinkLong` the other way
constexpr float kSinkLong = 96;
constexpr float kPressDmg = 50;  // a door's `dmg` this much or more: made to crush who is under it
constexpr float kStepWide = 24;  // a sunk step's top this wide each way is stood on, units

// Whether door `b` (model box `bm`) is a floor that sinks or rises and comes back: named (a
// button or a trigger moves it), straight down or up, its top wide enough to stand on, not
// started open, not a toggle, and back after its wait. One that crushes is a press, no floor.
bool sink_lift(const sb::EntityBlock& b, const ModelBox& bm) {
  const char* an = sb::block_value(b, "angle");
  const char* wt = sb::block_value(b, "wait");
  if (sb::block_value(b, "targetname") == nullptr || an == nullptr || start_open(b)) return false;
  const int angle = std::atoi(an);
  if (angle != -1 && angle != -2) return false;
  if (wt != nullptr && std::atof(wt) < 0) return false;
  const char* dmg = sb::block_value(b, "dmg");
  if (dmg != nullptr && std::atof(dmg) >= kPressDmg) return false;  // e4m8's, over its floor pad
  const char* sf = sb::block_value(b, "spawnflags");
  if (sf && (std::atoi(sf) & kDoorToggle) != 0) return false;  // stays where it went
  const float x = bm.maxs.x - bm.mins.x, y = bm.maxs.y - bm.mins.y;
  return (std::max(x, y) >= kSinkWide && std::min(x, y) >= kSinkDeep) ||
         (std::min(x, y) >= kSinkNarrow && std::max(x, y) >= kSinkLong);
}

// Whether door `b` (model box `bm`) is a floor that sinks for good: named, straight down, never
// back, wide enough to stand on (e2m6's last hall, a slab 582 deep that sinks to the way out under
// whoever crosses it). A gate that sinks is one too; what tells them apart is what fires it
// (`trap_door`: a trigger on its top).
bool sinks_for_good(const sb::EntityBlock& b, const ModelBox& bm) {
  const char* cn = sb::block_value(b, "classname");
  const char* an = sb::block_value(b, "angle");
  const char* wt = sb::block_value(b, "wait");
  return cn != nullptr && std::strcmp(cn, "func_door") == 0 && an != nullptr &&
         std::atoi(an) == -2 && wt != nullptr && std::atof(wt) < 0 && !start_open(b) &&
         sb::block_value(b, "targetname") != nullptr && bm.maxs.x - bm.mins.x >= kSinkWide &&
         bm.maxs.y - bm.mins.y >= kSinkWide;
}

// A LIFT CALLED FROM ON IT: a named door drawn up its shaft that starts down in it (e1m3's last,
// up to the exit), rises when fired and comes back after its wait, with room to stand on it, and
// fired by a button in its shaft that a rider reaches (at one remove or two). Taken as a wall
// drawn aside, its floor was a pit he left with nothing found.
bool called_lift(const ge::shooter::MapSpec& spec, const std::vector<sb::EntityBlock>& blocks,
                 const sb::EntityBlock& b, const ModelBox& bm) {
  constexpr float kBeside = 16;  // a button this far outside the shaft's side is in its wall
  const char* cn = sb::block_value(b, "classname");
  const char* name = sb::block_value(b, "targetname");
  const char* an = sb::block_value(b, "angle");
  const char* wt = sb::block_value(b, "wait");
  if (cn == nullptr || std::strcmp(cn, "func_door") != 0 || name == nullptr || an == nullptr ||
      std::atoi(an) != -2 || !start_open(b) || (wt != nullptr && std::atof(wt) < 0) ||
      bm.maxs.x - bm.mins.x < kSinkWide || bm.maxs.y - bm.mins.y < kSinkWide)
    return false;
  const char* lp = sb::block_value(b, "lip");
  const float way = bm.maxs.z - bm.mins.z - (lp ? static_cast<float>(std::atof(lp)) : 8.f);
  const float feet = bm.maxs.z - way;
  const auto fires = [&](const sb::EntityBlock& t, const char* n) {
    const char* tg = sb::block_value(t, "target");
    return tg != nullptr && std::strcmp(tg, n) == 0;
  };
  const auto in_shaft = [&](const sb::EntityBlock& t) {
    const char* tc = sb::block_value(t, "classname");
    const char* tm = sb::block_value(t, "model");
    if (tc == nullptr || std::strcmp(tc, "func_button") != 0 || tm == nullptr || tm[0] != '*')
      return false;
    const int k = std::atoi(tm + 1);
    if (k <= 0 || static_cast<size_t>(k) >= model_count(spec)) return false;
    const ModelBox tb = model_box(spec, k);
    return tb.maxs.x > bm.mins.x - kBeside && tb.mins.x < bm.maxs.x + kBeside &&
           tb.maxs.y > bm.mins.y - kBeside && tb.mins.y < bm.maxs.y + kBeside && tb.maxs.z > feet &&
           tb.mins.z < feet + sh::kPlayerMaxs.z - sh::kPlayerMins.z;
  };
  // Or one a clock works (jail3's under the pyramid, up and down every 12 s): it comes by itself.
  const auto clock = [](const sb::EntityBlock& t) {
    const char* tc = sb::block_value(t, "classname");
    return tc != nullptr && std::strcmp(tc, "func_timer") == 0;
  };
  for (const sb::EntityBlock& t : blocks) {
    if (!fires(t, name)) continue;
    if (in_shaft(t) || clock(t)) return true;
    const char* by = sb::block_value(t, "targetname");
    for (const sb::EntityBlock& u : blocks)
      if (by != nullptr && fires(u, by) && (in_shaft(u) || clock(u))) return true;
  }
  return false;
}

// Whether sinking floor `b` (model box `bm`, its way down `way`) is called only from its top:
// every caller is a trigger over its car that a rider at the bottom stands under (e3m2's lift by
// the gold key's hall: its trigger fills the car at the top). A button, or a trigger anywhere
// else, may be reached from below.
bool called_from_top(const ge::shooter::MapSpec& spec, const std::vector<sb::EntityBlock>& blocks,
                     const sb::EntityBlock& b, const ModelBox& bm, float way) {
  constexpr float kFloor = 32;  // a car's floor within this over its box's bottom, units
  const char* name = sb::block_value(b, "targetname");
  if (name == nullptr) return false;
  const float zlo = bm.mins.z - way;
  const float reach =
      std::min(bm.maxs.z - way, zlo + kFloor) + (sh::kPlayerMaxs.z - sh::kPlayerMins.z);
  int callers = 0;
  for (const sb::EntityBlock& t : blocks) {
    const char* tg = sb::block_value(t, "target");
    if (tg == nullptr || std::strcmp(tg, name) != 0) continue;
    callers++;
    const char* cn = sb::block_value(t, "classname");
    const char* tm = sb::block_value(t, "model");
    if (cn == nullptr || tm == nullptr || tm[0] != '*' || sb::block_value(t, "targetname") ||
        (std::strcmp(cn, "trigger_multiple") != 0 && std::strcmp(cn, "trigger_once") != 0))
      return false;
    const int tk = std::atoi(tm + 1);
    if (tk <= 0 || static_cast<size_t>(tk) >= model_count(spec)) return false;
    const ModelBox tb = model_box(spec, tk);
    const bool over = tb.maxs.x > bm.mins.x && tb.mins.x < bm.maxs.x && tb.maxs.y > bm.mins.y &&
                      tb.mins.y < bm.maxs.y;
    if (!over || tb.mins.z <= reach) return false;
  }
  return callers > 0;
}

// The edict the mod made of inline model `model`, or -1.
int edict_of(const ge::shooterbots::BotView& s, const char* model) {
  for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (d.free || d.modelindex <= 0 || static_cast<size_t>(d.modelindex) >= s.models.size())
      continue;
    if (s.models[static_cast<size_t>(d.modelindex)] == model) return e;
  }
  return -1;
}

// Edict `e`'s box in the world: its own, else (a runner whose rows carry no box for a brush
// entity: Quake II's) inline model `model`'s box where the edict stands.
struct AbsBox {
  sh::Vec3f min, max;
};

AbsBox abs_box(const ge::shooterbots::BotView& s, const ge::shooter::MapSpec& spec, int e,
               const char* model) {
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
  if (d.absmax.x > d.absmin.x || d.absmax.y > d.absmin.y || d.absmax.z > d.absmin.z || !model ||
      model[0] != '*')
    return {d.absmin, d.absmax};
  const ModelBox m = model_box(spec, std::atoi(model + 1));
  if (!m.ok) return {d.absmin, d.absmax};
  return {d.origin + m.mins, d.origin + m.maxs};
}

// A turning plate this thick or less is a bridge (base2's is 40 units), units.
constexpr float kTurnPlate = 48;
// The start of a turning bridge met already turned down: angles no edict has.
constexpr sh::Vec3f kTurnedDown{1e9F, 1e9F, 1e9F};
constexpr float kSlabThick = 128;  // a slab that slides shut into a bridge, at most this thick

bool liquid(int contents) {
  return contents == sh::kContentsWater || contents == sh::kContentsSlime ||
         contents == sh::kContentsLava;
}

// A brush as big as a player every way.
bool big_block(const ModelBox& bm) {
  const sh::Vec3f d = bm.maxs - bm.mins;
  return d.x >= 32 && d.y >= 32 && d.z >= 32;
}

// The plain walls standing in the map (a func_wall nothing names: nothing turns it off or takes it
// away) as solids of the nav's world: left out, its links ran through them (bunk1's walls that seal
// its deathmatch shortcuts in single player sent him into one for minutes). A wall with a name is
// the way's to bar until it is gone (way_through's gates). Big buttons stand in it too.
void add_walls(const ge::shooterbots::BotView& s, const ge::shooter::MapSpec& spec,
               ge::brush::BrushTracer* tracer, const std::vector<sb::EntityBlock>& blocks,
               sh::MoveWorld& world) {
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    if (!cn || !model || model[0] != '*') continue;
    const bool wall = std::strcmp(cn, "func_wall") == 0 && !sb::block_value(b, "targetname");
    const bool button = std::strcmp(cn, "func_button") == 0;
    if (!wall && !button) continue;
    const int m = std::atoi(model + 1);
    if (m <= 0 || static_cast<size_t>(m) >= model_count(spec) || world.count >= sh::kMaxSolids)
      continue;
    // A button as big as a player every way is a block in his way, pressed or not (e3m4's pillar
    // by the ogres' door moves 2 units in): a wall to the nav. A small one in a wall or a plate
    // on the floor is left out, as before.
    if (button && !big_block(model_box(spec, m))) continue;
    const int e = edict_of(s, model);  // none when the mode leaves it out
    if (e < 0) continue;
    world.solids[world.count++] =
        model_solid(spec, tracer, m, s.sv.edicts[static_cast<size_t>(e)].origin);
  }
}

// Those doors as solids of the nav's world, where they stand (the rest of the movers are left
// out of it and tagged on the links they close).
// A plate: no thicker than a step's height, wider than a player both ways.
bool plate(const ModelBox& bm) {
  const sh::Vec3f d = bm.maxs - bm.mins;
  return d.z <= 32 && d.x >= 48 && d.y >= 48;
}

// The doors (not starting open) whose chain a name or a shot moves: a door with no name of its own
// moves with every door its box touches (unless one of them keeps apart, spawnflags 4), and the
// chain opens only by its name when any door in it has one. Edicts, by edict number.
std::vector<uint8_t> named_doors(const ge::shooterbots::BotView& s,
                                 const ge::shooter::MapSpec& spec,
                                 const std::vector<sb::EntityBlock>& blocks) {
  struct D {
    int e;
    bool named, apart;
    AbsBox box;
  };
  std::vector<D> ds;
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    if (!cn || !model || model[0] != '*' || std::strcmp(cn, "func_door") != 0 || start_open(b))
      continue;
    const int e = edict_of(s, model);
    if (e < 0) continue;
    const char* sf = sb::block_value(b, "spawnflags");
    ds.push_back({e, sb::block_value(b, "targetname") != nullptr || sb::block_value(b, "health"),
                  sf && (std::atoi(sf) & 4) != 0, abs_box(s, spec, e, model)});
  }
  std::vector<uint8_t> out(static_cast<size_t>(s.sv.num_edicts), 0);
  // Spread the name along touching boxes until nothing changes (chains are a few doors long).
  for (bool grew = true; grew;) {
    grew = false;
    for (D& a : ds)
      for (const D& b : ds) {
        if (a.named || !b.named || a.apart || b.apart) continue;
        const AbsBox& x = a.box;
        const AbsBox& y = b.box;
        if (x.min.x <= y.max.x && y.min.x <= x.max.x && x.min.y <= y.max.y && y.min.y <= x.max.y &&
            x.min.z <= y.max.z && y.min.z <= x.max.z) {
          a.named = true;
          grew = true;
        }
      }
  }
  for (const D& d : ds)
    if (d.named) out[static_cast<size_t>(d.e)] = 1;
  return out;
}

// Whether a plat rises into plate `bm` (each plat is drawn raised): the plate is the lid of the
// plat's shaft (jail1's, slid away by the trigger on the way to the plat; taken as a floor, no
// ride up the shaft was found and the half of the map above it stayed unseen).
bool shaft_lid(const ge::shooter::MapSpec& spec, const std::vector<sb::EntityBlock>& blocks,
               const ModelBox& bm) {
  for (const sb::EntityBlock& p : blocks) {
    const char* cn = sb::block_value(p, "classname");
    const char* model = sb::block_value(p, "model");
    if (!cn || !model || model[0] != '*' || std::strcmp(cn, "func_plat") != 0) continue;
    const int m = std::atoi(model + 1);
    if (m <= 0 || static_cast<size_t>(m) >= model_count(spec)) continue;
    const ModelBox pb = model_box(spec, m);
    if (pb.maxs.x > bm.mins.x && pb.mins.x < bm.maxs.x && pb.maxs.y > bm.mins.y &&
        pb.mins.y < bm.maxs.y && pb.maxs.z > bm.mins.z && pb.mins.z < bm.mins.z)
      return true;
  }
  return false;
}

// A FLOOR DOOR: a plate resting shut that only a button (or a shot) moves: a floor to the nav at
// rest, its nodes shut while it is away (dm2's big room and its entries, slid out by t1). Not a
// plat's lid (`shaft_lid`).
bool floor_door(const ge::shooter::MapSpec& spec, const std::vector<sb::EntityBlock>& blocks,
                const sb::EntityBlock& b, const ModelBox& bm, const std::vector<uint8_t>& named,
                int e) {
  const char* cn = sb::block_value(b, "classname");
  return cn && std::strcmp(cn, "func_door") == 0 && !start_open(b) && plate(bm) && e >= 0 &&
         static_cast<size_t>(e) < named.size() && named[static_cast<size_t>(e)] &&
         !sink_lift(b, bm) && !shaft_lid(spec, blocks, bm);
}

// A TRAP DOOR: floor door `door` (its block) whose name a touch trigger lying on its top fires
// (e3m4's plate over the pit of water, slid away by the trigger over it): stepped on, it opens
// under whoever steps on, so the drop through it is always open to a walker. A HATCH FROM BELOW:
// one whose trigger lies under it (e3m4's second plate over the same pool, slid away by the
// trigger a swimmer under it touches): the way up through it opens to whoever comes from below.
// What fires its name through a trigger or a relay of its own counts too (e2m6's: the trigger on
// it wakes one that waits six seconds, and that one sinks it).
struct DoorTriggers {
  bool on_top = false, below = false;
  ModelBox top;  // the trigger on its top
  ModelBox low;  // the trigger under it
};
DoorTriggers trap_door(const ge::shooter::MapSpec& spec, const std::vector<sb::EntityBlock>& blocks,
                       const sb::EntityBlock& door) {
  DoorTriggers out;
  const char* name = sb::block_value(door, "targetname");
  const char* dm = sb::block_value(door, "model");
  if (name == nullptr || dm == nullptr || dm[0] != '*') return out;
  const int dk = std::atoi(dm + 1);
  if (dk <= 0 || static_cast<size_t>(dk) >= model_count(spec)) return out;
  const ModelBox db = model_box(spec, dk);
  constexpr float kOnTop = 56;   // the trigger's bottom at most this over the door's top, units
  constexpr float kBeside = 16;  // a trigger from below this far past the door's edge, units
  constexpr float kUnder = 16;   // and its top at most this under the door's bottom, units
  const auto fires = [&](const char* target) {
    if (std::strcmp(target, name) == 0) return true;
    for (const sb::EntityBlock& r : blocks) {
      const char* rc = sb::block_value(r, "classname");
      const char* rn = sb::block_value(r, "targetname");
      const char* rt = sb::block_value(r, "target");
      if (rc != nullptr && rn != nullptr && rt != nullptr && std::strcmp(rn, target) == 0 &&
          std::strcmp(rt, name) == 0 && std::strncmp(rc, "trigger_", 8) == 0)
        return true;
    }
    return false;
  };
  for (const sb::EntityBlock& t : blocks) {
    const char* cn = sb::block_value(t, "classname");
    const char* tg = sb::block_value(t, "target");
    const char* tm = sb::block_value(t, "model");
    if (cn == nullptr || tg == nullptr || tm == nullptr || tm[0] != '*' || !fires(tg) ||
        sb::block_value(t, "targetname") != nullptr || sb::block_value(t, "health") != nullptr ||
        (std::strcmp(cn, "trigger_multiple") != 0 && std::strcmp(cn, "trigger_once") != 0))
      continue;
    const int tk = std::atoi(tm + 1);
    if (tk <= 0 || static_cast<size_t>(tk) >= model_count(spec)) continue;
    const ModelBox tb = model_box(spec, tk);
    if (tb.maxs.x > db.mins.x && tb.mins.x < db.maxs.x && tb.maxs.y > db.mins.y &&
        tb.mins.y < db.maxs.y && tb.maxs.z >= db.maxs.z && tb.mins.z <= db.maxs.z + kOnTop) {
      out.on_top = true;
      out.top = tb;
    }
    if (tb.maxs.x > db.mins.x - kBeside && tb.mins.x < db.maxs.x + kBeside &&
        tb.maxs.y > db.mins.y - kBeside && tb.mins.y < db.maxs.y + kBeside &&
        tb.maxs.z < db.maxs.z && tb.maxs.z >= db.mins.z - kUnder) {
      out.below = true;
      out.low = tb;
    }
  }
  return out;
}

// A SLIDE-OUT BRIDGE: a named plate drawn resting in its slot (not started open), sliding level
// (an angle of 0, 90, 180 or 270) to where it spans a gap, with room to stand on it there and a
// floor under where it rests (bunk1's over the hole between its two floors, run out by the button
// on the walkway above). Its travel in `move` (a door's: across its own size less its lip).
bool slides_out(const sb::EntityBlock& b, const ModelBox& bm, const sh::MoveWorld& world,
                sh::Vec3f& move) {
  const char* cn = sb::block_value(b, "classname");
  const char* an = sb::block_value(b, "angle");
  if (!cn || std::strcmp(cn, "func_door") != 0 || start_open(b) || !an ||
      !sb::block_value(b, "targetname") || !plate(bm))
    return false;
  const int angle = std::atoi(an);
  const sh::Vec3f dir = angle == 0     ? sh::Vec3f{1, 0, 0}
                        : angle == 90  ? sh::Vec3f{0, 1, 0}
                        : angle == 180 ? sh::Vec3f{-1, 0, 0}
                        : angle == 270 ? sh::Vec3f{0, -1, 0}
                                       : sh::Vec3f{};
  if (dir.x == 0 && dir.y == 0) return false;
  const char* lp = sb::block_value(b, "lip");
  const float lip = lp ? static_cast<float>(std::atof(lp)) : 8;
  const sh::Vec3f size = bm.maxs - bm.mins;
  const float travel = std::fabs(dir.x) * size.x + std::fabs(dir.y) * size.y - lip;
  if (travel <= 0) return false;
  move = dir * travel;
  const sh::Vec3f rest{(bm.mins.x + bm.maxs.x) * 0.5f, (bm.mins.y + bm.maxs.y) * 0.5f, 0};
  const sh::Vec3f out = rest + move;
  return !sh::box_free(world, {rest.x, rest.y, bm.mins.z - 25}) &&
         sh::box_free(world, {out.x, out.y, bm.maxs.z + 25}) &&
         sh::box_free(world, {out.x, out.y, bm.mins.z - 25});
}

// A SUNK STEP: a named door drawn flush in a floor that sinks straight down once and stays there
// (a wait of -1), with room to stand on its top both at rest and sunk (e1m6's staircase: eight
// pillars, each sunk by its own lip into one step of a stair down to the lower floor). A floor to
// the nav where it ends up, for good: left out of the movers, its nodes on its sunk top. Its drop
// in `way` (its height less its lip). A gate that sinks into the floor has a wall or a lintel over
// it at rest, and is no step.
bool sunk_step_of(const sb::EntityBlock& b, const ModelBox& bm, const sh::MoveWorld& world,
                  float& way) {
  const char* cn = sb::block_value(b, "classname");
  const char* an = sb::block_value(b, "angle");
  const char* wt = sb::block_value(b, "wait");
  if (!cn || std::strcmp(cn, "func_door") != 0 || start_open(b) || !an || std::atoi(an) != -2 ||
      !wt || std::atof(wt) >= 0 || !sb::block_value(b, "targetname"))
    return false;
  const sh::Vec3f size = bm.maxs - bm.mins;
  if (size.x < kStepWide || size.y < kStepWide) return false;
  const char* lp = sb::block_value(b, "lip");
  way = size.z - (lp ? static_cast<float>(std::atof(lp)) : 8.f);
  if (way <= 0) return false;
  const sh::Vec3f mid{(bm.mins.x + bm.maxs.x) * 0.5f, (bm.mins.y + bm.maxs.y) * 0.5f, 0};
  // Or a unit to a side: a step as wide as he is stands wall to wall with the floor it sinks
  // beside, and a box flush with that floor's face counts as in it (e3m7's three).
  const auto room = [&](float z) {
    constexpr float kAside[5][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    return std::any_of(std::begin(kAside), std::end(kAside), [&](const float(&at)[2]) {
      return sh::box_free(world, {mid.x + at[0], mid.y + at[1], z});
    });
  };
  return room(bm.maxs.z + 25) && room(bm.maxs.z - way + 25);
}

// Room to stand on a door's top where the map drew it: over its middle, or over the middle of any
// of its four quarters (e2m6's top step runs on under the ledge its stair climbs to, so its middle
// lies in that ledge).
bool room_on_top(const sh::MoveWorld& world, const ModelBox& bm) {
  constexpr float kAt[5][2] = {
      {0.5f, 0.5f}, {0.75f, 0.5f}, {0.25f, 0.5f}, {0.5f, 0.75f}, {0.5f, 0.25f}};
  for (const auto& at : kAt)
    if (sh::box_free(world, {bm.mins.x + (bm.maxs.x - bm.mins.x) * at[0],
                             bm.mins.y + (bm.maxs.y - bm.mins.y) * at[1], bm.maxs.z + 25}))
      return true;
  return false;
}

void open_doors_as_floor(const ge::shooterbots::BotView& s, const ge::shooter::MapSpec& spec,
                         ge::brush::BrushTracer* tracer, const std::vector<sb::EntityBlock>& blocks,
                         sh::MoveWorld& world, std::vector<NavBridge>& bridges,
                         std::vector<int>& sunk, std::vector<int>& covers) {
  const std::vector<uint8_t> named = named_doors(s, spec, blocks);
  sunk.clear();
  covers.clear();
  // The sunk steps, each checked in the map's own world, kept only as a stair (`sunk_stair`).
  std::vector<const sb::EntityBlock*> steps;
  for (const sb::EntityBlock& b : blocks) {
    const char* model = sb::block_value(b, "model");
    const int m = model && model[0] == '*' ? std::atoi(model + 1) : 0;
    float way = 0;
    if (m > 0 && static_cast<size_t>(m) < model_count(spec) &&
        sunk_step_of(b, model_box(spec, m), world, way))
      steps.push_back(&b);
  }
  const std::vector<uint8_t> stair = sb::sunk_stair(steps);
  // The steps folded out of a recess, looked at in that world too, before the others are out in it.
  std::vector<const sb::EntityBlock*> doors;
  std::vector<sh::Vec3f> lo, hi, out_by;
  for (const sb::EntityBlock& b : blocks) {
    const char* model = sb::block_value(b, "model");
    const int m = model && model[0] == '*' ? std::atoi(model + 1) : 0;
    if (m <= 0 || static_cast<size_t>(m) >= model_count(spec)) continue;
    const ModelBox bm = model_box(spec, m);
    doors.push_back(&b);
    lo.push_back(bm.mins);
    hi.push_back(bm.maxs);
  }
  const std::vector<uint8_t> folded = sb::folded_stair(doors, lo, hi, world, out_by);
  for (const sb::EntityBlock& b : blocks) {
    const char* model = sb::block_value(b, "model");
    if (!model || model[0] != '*') continue;
    const int m = std::atoi(model + 1);
    if (m <= 0 || static_cast<size_t>(m) >= model_count(spec) || world.count >= sh::kMaxSolids)
      continue;
    const int e = edict_of(s, model);
    const ModelBox bm = model_box(spec, m);
    float way = 0;
    const auto at = std::find(steps.begin(), steps.end(), &b);
    if (e >= 0 && at != steps.end() && stair[static_cast<size_t>(at - steps.begin())] &&
        sunk_step_of(b, bm, world, way)) {
      const sh::Vec3f rest = s.sv.edicts[static_cast<size_t>(e)].origin;
      world.solids[world.count++] = model_solid(spec, tracer, m, rest - sh::Vec3f{0, 0, way});
      sunk.push_back(e);
      continue;
    }
    sh::Vec3f move;
    const bool sinks = e >= 0 && sinks_for_good(b, bm) && trap_door(spec, blocks, b).on_top;
    const auto fold = std::find(doors.begin(), doors.end(), &b) - doors.begin();
    const bool folds =
        static_cast<size_t>(fold) < doors.size() && folded[static_cast<size_t>(fold)];
    if (folds) move = out_by[static_cast<size_t>(fold)];
    if (e >= 0 && !sinks &&
        (folds || slides_out(b, bm, world, move) ||
         sb::raised_step(b, bm.mins, bm.maxs, world, move) ||
         sb::lowered_span(b, bm.mins, bm.maxs, world, move))) {
      const sh::Vec3f rest = s.sv.edicts[static_cast<size_t>(e)].origin;
      world.solids[world.count++] = model_solid(spec, tracer, m, rest + move);  // out
      NavBridge br;
      br.ent = e;
      br.spawn = rest;
      br.out_at = rest + move;
      const char* wait = sb::block_value(b, "wait");
      br.wait = wait ? static_cast<float>(std::atof(wait)) : 3;  // a door's default
      bridges.push_back(br);
      continue;
    }
    // A bridge hung over a pit, let down by its button and back after its wait: no lift
    // (`movers_of`).
    const bool hung =
        e >= 0 && !sinks &&
        sb::hung_bridge(b, bm.mins, bm.maxs,
                        model_solid(spec, tracer, m, s.sv.edicts[static_cast<size_t>(e)].origin),
                        world);
    if (hung) sunk.push_back(e);
    if (!sinks && !hung && !floor_door(spec, blocks, b, bm, named, e)) continue;
    if (!sinks && !hung && sb::covers_stair(bm.mins, bm.maxs, world)) {
      covers.push_back(e);  // a door to the nav, not a floor
      continue;
    }
    sh::Solid& so = world.solids[world.count++];
    so = model_solid(spec, tracer, m, s.sv.edicts[static_cast<size_t>(e)].origin);  // at rest
    NavBridge br;
    br.ent = e;
    br.spawn = so.origin;
    br.floor = true;
    br.hung = hung;
    if (sinks) {
      const char* sp = sb::block_value(b, "speed");
      const float speed = sp ? static_cast<float>(std::atof(sp)) : 0.f;
      br.sink_s = (bm.maxs.z - bm.mins.z) / (speed > 0 ? speed : 100.f);
    }
    const char* wait = sb::block_value(b, "wait");
    br.for_good = wait != nullptr && std::atof(wait) < 0;
    br.floor_solid = world.count - 1;
    bridges.push_back(br);
  }
  // The turning doors that start open and are plates where the map drew them: a floor there,
  // turned up out of it until used.
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    if (!cn || !model || model[0] != '*' || std::strcmp(cn, "func_door_rotating") != 0 ||
        !start_open(b) || !sb::block_value(b, "targetname"))
      continue;
    const int m = std::atoi(model + 1);
    if (m <= 0 || static_cast<size_t>(m) >= model_count(spec) || world.count >= sh::kMaxSolids)
      continue;
    const int e = edict_of(s, model);
    if (e < 0) continue;
    const ModelBox bm = model_box(spec, m);
    const sh::Vec3f d = bm.maxs - bm.mins;
    if (d.z > kTurnPlate || d.x < 48 || d.y < 48) continue;
    const sh::Edict& de = s.sv.edicts[static_cast<size_t>(e)];
    world.solids[world.count++] = model_solid(spec, tracer, m, de.origin);  // as drawn
    NavBridge br;
    br.ent = e;
    br.spawn = de.origin;
    br.turns = true;
    // On a map come back to it may lie turned down already (jail3's over the lava, its button
    // pressed on his first visit): moved, then, for no place it can stand is where it started.
    br.spawn_angles = length(de.angles) < 1 ? kTurnedDown : de.angles;
    bridges.push_back(br);
  }
  // The walls a name switches on that start off and are plates: a floor where the map drew them,
  // shut till lit.
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    const char* sf = sb::block_value(b, "spawnflags");
    if (!cn || !model || model[0] != '*' || std::strcmp(cn, "func_togglewall") != 0 || !sf ||
        (std::atoi(sf) & 1) == 0 || !sb::block_value(b, "targetname"))
      continue;
    const int m = std::atoi(model + 1);
    if (m <= 0 || static_cast<size_t>(m) >= model_count(spec) || world.count >= sh::kMaxSolids)
      continue;
    const int e = edict_of(s, model);
    if (e < 0) continue;
    const ModelBox bm = model_box(spec, m);
    const sh::Vec3f d = bm.maxs - bm.mins;
    if (d.z > kTurnPlate || d.x < 48 || d.y < 48) continue;
    // Where the map drew it: off, it stands far out of the map, not drawn (hip1m2's at 8000).
    world.solids[world.count++] = model_solid(spec, tracer, m, {});
    NavBridge br;
    br.ent = e;
    br.lit = true;
    bridges.push_back(br);
  }
  // The doors that start open, by where the map drew them: a name spreads along touching boxes
  // (doors link as drawn: dm2's two plates over the lava move together off one button).
  std::vector<std::pair<ModelBox, bool>> open_doors;
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    if (!cn || !model || model[0] != '*' || std::strcmp(cn, "func_door") != 0 || !start_open(b))
      continue;
    const int m = std::atoi(model + 1);
    if (m <= 0 || static_cast<size_t>(m) >= model_count(spec)) continue;
    open_doors.push_back({model_box(spec, m), sb::block_value(b, "targetname") != nullptr});
  }
  for (bool grew = true; grew;) {
    grew = false;
    for (auto& [x, xn] : open_doors)
      for (const auto& [y, yn] : open_doors)
        if (!xn && yn && x.mins.x <= y.maxs.x + 2 && y.mins.x <= x.maxs.x + 2 &&
            x.mins.y <= y.maxs.y + 2 && y.mins.y <= x.maxs.y + 2 && x.mins.z <= y.maxs.z + 2 &&
            y.mins.z <= x.maxs.z + 2) {
          xn = true;
          grew = true;
        }
  }
  size_t open_k = 0;
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    if (!cn || !model || model[0] != '*' || std::strcmp(cn, "func_door") != 0 || !start_open(b))
      continue;
    const int m = std::atoi(model + 1);
    if (m > 0 && static_cast<size_t>(m) < model_count(spec)) open_k++;
    if (m <= 0 || static_cast<size_t>(m) >= model_count(spec) || world.count >= sh::kMaxSolids)
      continue;
    const int e = edict_of(s, model);
    if (e < 0) continue;
    const ModelBox bm = model_box(spec, m);
    if (called_lift(spec, blocks, b, bm)) continue;  // ridden (`movers_of`)
    sh::Solid& so = world.solids[world.count++];
    so = model_solid(spec, tracer, m, s.sv.edicts[static_cast<size_t>(e)].origin);
    // A pillar that sinks to open and rises to shut, with room to stand on its top where the map
    // drew it: a bridge raised out of a pit (e2m6's, raised by the trigger round the start room's
    // pillar), as a plate slid out is; or a step of a stair raised so, no deeper than he is
    // (e2m7's two to the ledge, up for five seconds).
    const char* angle = sb::block_value(b, "angle");
    const sh::Vec3f size = bm.maxs - bm.mins;
    const bool pillar = angle && std::atof(angle) == -2 && std::min(size.x, size.y) >= 24 &&
                        std::max(size.x, size.y) >= 48 && room_on_top(world, bm);
    // A slab that slides shut sideways over a gap (nothing under where the map drew it, or a
    // liquid), with room to stand on: a bridge closed over the lava (e1m7's, shut by the boss's
    // death, the only way on to the exit).
    const sh::Vec3f mid{(bm.mins.x + bm.maxs.x) * 0.5f, (bm.mins.y + bm.maxs.y) * 0.5f, 0};
    // Or a beam, as wide as he is (e4m5's, run out of the wall over the pool to its teleporter).
    const bool wide = size.x >= 48 && size.y >= 48;
    const bool beam = std::min(size.x, size.y) >= 24 && std::max(size.x, size.y) >= 128;
    const bool slab = angle && std::atof(angle) >= 0 && (wide || beam) && size.z <= kSlabThick &&
                      sh::box_free(world, {mid.x, mid.y, bm.maxs.z + 25}) &&
                      (sh::box_free(world, {mid.x, mid.y, bm.mins.z - 25}) ||
                       liquid(sh::water_contents(world, {mid.x, mid.y, bm.mins.z + 4})));
    if (plate(bm) || pillar || slab) {
      NavBridge br;
      br.ent = e;
      br.spawn = so.origin;
      br.touch = !open_doors[open_k - 1].second;  // no name of its own nor its group's
      const char* wait = sb::block_value(b, "wait");
      br.wait = wait ? static_cast<float>(std::atof(wait)) : 3;  // a door's default
      br.solid = world.count - 1;
      bridges.push_back(br);
      so.origin = {};  // out, where the map drew it
    }
  }
}

std::vector<sb::NavMover> movers_of(const ge::shooterbots::BotView& s,
                                    const ge::shooter::MapSpec& spec,
                                    ge::brush::BrushTracer* tracer,
                                    const std::vector<sb::EntityBlock>& blocks,
                                    const std::vector<int>& sunk = {},
                                    const std::vector<int>& covers = {}) {
  std::vector<sb::NavMover> out;
  const std::vector<uint8_t> named = named_doors(s, spec, blocks);
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    if (!cn || !model || model[0] != '*') continue;
    const bool door = std::strcmp(cn, "func_door") == 0 || std::strcmp(cn, "func_door_secret") == 0;
    // Ground Zero's plat that goes either way rides like a plat: called up from the bottom by a
    // body on it, its height its whole way less its lip (rmine1's pillar up to the mine's upper
    // floors, sent down by the soldier who guards it; unknown to the nav, no ride up was found).
    const bool plat2 = spec.brushes && std::strcmp(cn, "func_plat2") == 0;
    // Dissolution of Eternity's plat ridden by touch (`new_plat_ride`).
    const int nm = std::atoi(model + 1);
    const float new_rise =
        nm > 0 && static_cast<size_t>(nm) < model_count(spec)
            ? sb::new_plat_ride(cn, sb::block_value(b, "spawnflags"), sb::block_value(b, "height"),
                                sb::block_value(b, "targetname"),
                                model_box(spec, nm).maxs.z - model_box(spec, nm).mins.z)
            : 0.f;
    const bool new_plat = new_rise > 0;
    const bool plat = std::strcmp(cn, "func_plat") == 0 || plat2 || new_plat;
    const bool train = std::strcmp(cn, "func_train") == 0;
    // Dissolution of Eternity's elevator (a func_new_plat in its elevator mode, 4;
    // `make_elevator`).
    const char* esf = sb::block_value(b, "spawnflags");
    const char* ecnt = sb::block_value(b, "cnt");
    const int eflags = esf ? std::atoi(esf) : 0, floors = ecnt ? std::atoi(ecnt) : 0;
    const bool lift_car = std::strcmp(cn, "func_new_plat") == 0 && (eflags & 7) == 4 &&
                          floors >= 2 && floors <= 16 && sb::block_value(b, "targetname");
    if (!door && !plat && !train && !lift_car) continue;
    const int m = std::atoi(model + 1);
    if (m <= 0 || static_cast<size_t>(m) >= model_count(spec)) continue;
    const bool from_on = door && called_lift(spec, blocks, b, model_box(spec, m));
    if (door && start_open(b) && !from_on) continue;  // a floor (open_doors_as_floor)
    const int ent = edict_of(s, model);
    const ModelBox bm = model_box(spec, m);
    if (door &&
        (floor_door(spec, blocks, b, bm, named, ent) ||
         (sinks_for_good(b, bm) && trap_door(spec, blocks, b).on_top)) &&
        std::find(covers.begin(), covers.end(), ent) == covers.end())
      continue;                                                            // too
    if (std::find(sunk.begin(), sunk.end(), ent) != sunk.end()) continue;  // a sunk step: too
    if (ent < 0) continue;
    if (train && belt_car(blocks, b)) continue;  // no ride: the ground under it is the way
    // Quake II measures a mover's box a unit past its brushes each way, so it goes two units
    // further than its height less its lip. Short of that, bunk1's sinking lift stood 2 under where
    // the nav had it down, which read as not down yet: he watched it wait for him and go up again.
    // (Not on one of Quake's maps.)
    const float skin = spec.brushes && spec.brushes->family != ge::brush::Family::v29 &&
                               spec.brushes->family != ge::brush::Family::bsp2
                           ? 2.f
                           : 0.f;
    sb::NavMover mv;
    mv.ent = ent;
    const AbsBox ab = abs_box(s, spec, ent, model);
    mv.absmin = ab.min;
    mv.absmax = ab.max;
    if (plat && (!spec.brushes || tracer != nullptr)) {
      // Drawn raised and lowered by its height (else its own height less its lip, 8 units unless
      // it says: base2's lift sets 132, and taken as 8 its top went past the floor above, so no
      // ride up was found); Quake II's default speed is 200 units/s, Quake's 150. Quake's plat
      // reads no lip (always 8 under its height: e2m5's pit lift says 2, and taken as 2 its top
      // stood 6 over the nook it rises to, its rider's head in the nook's ceiling, no way off).
      const char* h = sb::block_value(b, "height");
      const char* sp = sb::block_value(b, "speed");
      const char* lp = spec.brushes ? sb::block_value(b, "lip") : nullptr;
      const float lip = lp ? static_cast<float>(std::atof(lp)) : plat2 ? 0.f : 8.f;
      const float hv = h ? static_cast<float>(std::atof(h)) : 0.f;
      const float tall = bm.maxs.z - bm.mins.z + skin;
      const float rise = new_plat ? new_rise : plat2 ? (h ? hv : tall) - lip : h ? hv : tall - lip;
      const float fallback = spec.brushes ? 200.f : 150.f;
      const float speed = sp ? static_cast<float>(std::atof(sp)) : fallback;
      if (spec.brushes) {
        mv.tracer = tracer;
        mv.brush_model = static_cast<uint32_t>(m);
      } else {
        mv.model = &spec.models[static_cast<size_t>(m)];
      }
      mv.rest = s.sv.edicts[static_cast<size_t>(ent)].origin;  // lowered from where it was built
      // A named one waits raised until something fires it, then lowers and rides like any other
      // (bunk1's by its first buttons): its rest is down there, where it stands from then on.
      if (sb::block_value(b, "targetname") != nullptr && mv.rest.z > -rise / 2) {
        mv.rest.z -= rise;
        mv.absmin.z -= rise;
        mv.absmax.z -= rise;
      }
      mv.travel = {0, 0, rise};
      mv.by_touch = !spec.brushes;
      mv.ride_s = 1 + rise / (speed > 0 ? speed : fallback);
    }
    if (lift_car && !spec.brushes) {
      mv.rest = s.sv.edicts[static_cast<size_t>(ent)].origin;
      if (sb::elevator_of(mv, b, blocks, spec.models))
        mv.model = &spec.models[static_cast<size_t>(m)];
    }
    if (door && (!spec.brushes || tracer != nullptr)) {
      mv.rest = s.sv.edicts[static_cast<size_t>(ent)].origin;
      sb::NavMover up = mv;
      if (spec.brushes) {
        up.tracer = tracer;
        up.brush_model = static_cast<uint32_t>(m);
      } else {
        up.model = &spec.models[static_cast<size_t>(m)];
      }
      if (sb::door_elevator(up, b, blocks, spec)) mv = up;
    }
    // A car whose own button rides inside it (base1's exit) is a hollow door, not a floor.
    bool car = false;
    for (const sb::EntityBlock& o : blocks) {
      const char* ocn = sb::block_value(o, "classname");
      const char* om = sb::block_value(o, "model");
      if (!door || !ocn || !om || om[0] != '*' || std::strcmp(ocn, "func_button") != 0) continue;
      const int k = std::atoi(om + 1);
      if (k <= 0 || static_cast<size_t>(k) >= model_count(spec)) continue;
      const ModelBox ob = model_box(spec, k);
      constexpr float kIn = 16;
      car = car || (ob.mins.x > bm.mins.x - kIn && ob.maxs.x < bm.maxs.x + kIn &&
                    ob.mins.y > bm.mins.y - kIn && ob.maxs.y < bm.maxs.y + kIn &&
                    ob.mins.z > bm.mins.z - kIn && ob.maxs.z < bm.maxs.z + kIn);
    }
    if (door && ((!car && sink_lift(b, bm)) || from_on) && (!spec.brushes || tracer != nullptr)) {
      // A FLOOR THAT SINKS (or rises) when its button is pressed and comes back after its wait
      // (bunk1's by its first hall, two seconds after the button beside it): ridden like a plat,
      // its whole height less its lip, at its speed (100 units/s unless it says).
      const char* sp = sb::block_value(b, "speed");
      const char* lp = sb::block_value(b, "lip");
      const char* an = sb::block_value(b, "angle");
      const float lip = lp ? static_cast<float>(std::atof(lp)) : 8.f;
      const float way = bm.maxs.z - bm.mins.z + skin - lip;
      const float speed = sp ? static_cast<float>(std::atof(sp)) : 100.f;
      if (spec.brushes) {
        mv.tracer = tracer;
        mv.brush_model = static_cast<uint32_t>(m);
      } else {
        mv.model = &spec.models[static_cast<size_t>(m)];
      }
      // One that sinks is ridden up from where it sinks to (called down by its button, it
      // stands there its wait, then carries a rider back up): its rest is down there, like a
      // named plat's, so the nav boards it at the bottom and rides it to the top.
      mv.rest = s.sv.edicts[static_cast<size_t>(ent)].origin;
      if (an != nullptr && std::atoi(an) == -2 && !from_on) {
        mv.rest.z -= way;
        mv.absmin.z -= way;
        mv.absmax.z -= way;
      }
      mv.travel = {0, 0, way};
      mv.ride_s = 1 + way / (speed > 0 ? speed : 100.f);
      mv.sinks = !from_on;  // (called from on it, it stands down there)
      mv.top_called = mv.sinks && an != nullptr && std::atoi(an) == -2 &&
                      called_from_top(spec, blocks, b, bm, way);
    }
    if (train && (!spec.brushes || tracer != nullptr)) {
      // A MOVING PLATFORM: its path corners from its target round the chain, its model's lowest
      // corner set on each (as the rules place a train); 100 units/s unless it says, each
      // corner's wait.
      sh::Vec3f bmins = bm.mins;
      const char* tg = sb::block_value(b, "target");
      for (int guard = 0; tg != nullptr && guard < 32; guard++) {
        const sb::EntityBlock* corner = nullptr;
        for (const sb::EntityBlock& c : blocks) {
          const char* tn = sb::block_value(c, "targetname");
          if (tn != nullptr && std::strcmp(tn, tg) == 0) corner = &c;
        }
        if (corner == nullptr || sb::block_value(*corner, "origin") == nullptr) break;
        const sh::Vec3f at = origin_of(sb::block_value(*corner, "origin"));
        if (!mv.stops.empty() && guard > 0 && std::strcmp(tg, sb::block_value(b, "target")) == 0)
          break;  // round the chain
        mv.stops.push_back(at - bmins);
        const char* w = sb::block_value(*corner, "wait");
        mv.stop_wait_s.push_back(w ? std::max(0.f, static_cast<float>(std::atof(w))) : 0.f);
        if (w != nullptr && std::atof(w) < 0 && mv.end_stop < 0)
          mv.end_stop = static_cast<int32_t>(mv.stops.size()) - 1;
        tg = sb::block_value(*corner, "target");
      }
      if (mv.stops.size() >= 2) {
        if (spec.brushes) {
          mv.tracer = tracer;
          mv.brush_model = static_cast<uint32_t>(m);
        } else {
          mv.model = &spec.models[static_cast<size_t>(m)];
        }
        mv.rest = s.sv.edicts[static_cast<size_t>(ent)].origin;
        const char* sp = sb::block_value(b, "speed");
        mv.speed = sp ? static_cast<float>(std::atof(sp)) : 100.f;
        const char* dm = sb::block_value(b, "dmg");
        mv.dmg = dm ? static_cast<float>(std::atof(dm)) : 0.f;
        sb::find_car_floor(mv);
      } else {
        mv.stops.clear();
        mv.stop_wait_s.clear();
      }
    }
    out.push_back(mv);
  }
  return out;
}

// THE LADDERS (`ladder_links`): every brush of ladder contents, as the box its axial sides
// bound, joined with the ladder brushes it touches into one ladder. A node standing or swimming
// beside it (from `kLadderFoot` under its foot to `kLadderMin` under its top; a ladder often runs
// on down past the floor it is climbed from), beside one face and within `kLadderBeside` of it,
// gets a link up to the nearest node standing at its top (from a step under the top to
// `kLadderAbove` over it, within `kLadderTop` across of the ladder): the climb the move makes
// facing the ladder with the view up, unproven by the nav's move (which has no ladders), timed at
// the climb's 200 units/s.
constexpr int32_t kSealedStart = 8;  // a start spot reaching fewer nodes on foot is sealed in
constexpr float kLadderBeside = 40, kLadderTop = 64, kLadderAbove = 64, kLadderFoot = 64;
constexpr float kLadderMin = 48;  // a ladder this tall or more is climbed (a lower one is a step)
constexpr int32_t kLadderContents = 0x20000000;

struct LadderBox {
  sh::Vec3f mins, maxs;
  int32_t door = -1;  // the door it is on, once that is open (`door_ladders`), or -1
};

// The brushes of brush models `models` of map `m`, a byte each.
std::vector<uint8_t> brushes_of(const ge::brush::Map& m, const std::vector<size_t>& models) {
  std::vector<uint8_t> in(m.brushes.size(), 0);
  std::vector<int32_t> stack;
  for (const size_t k : models) {
    if (k >= m.models.size()) continue;
    stack.assign(1, m.models[k].head_node);
    while (!stack.empty()) {
      const int32_t at = stack.back();
      stack.pop_back();
      if (at >= 0) {
        if (static_cast<size_t>(at) >= m.nodes.size()) continue;
        stack.push_back(m.nodes[static_cast<size_t>(at)].child[0]);
        stack.push_back(m.nodes[static_cast<size_t>(at)].child[1]);
        continue;
      }
      const size_t li = static_cast<size_t>(-(at + 1));
      if (li >= m.leaves.size()) continue;
      const ge::brush::Leaf& lf = m.leaves[li];
      for (uint32_t j = 0; j < lf.brushes; j++) {
        const size_t bi = static_cast<size_t>(lf.first_brush) + j;
        if (bi < m.leaf_brushes.size() && m.leaf_brushes[bi] < in.size())
          in[m.leaf_brushes[bi]] = 1;
      }
    }
  }
  return in;
}

// The brushes in the game: the world's, and those of each brush model an edict of `s` wears (a
// ladder of a model the mode never spawns, base2's trench ladder for deathmatch only, is none).
std::vector<uint8_t> brushes_in_game(const ge::shooterbots::BotView& s, const ge::brush::Map& m) {
  std::vector<size_t> models{0};
  for (int e = 1; e < s.sv.num_edicts; e++) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (d.free || d.modelindex <= 0 || static_cast<size_t>(d.modelindex) >= s.models.size())
      continue;
    const std::string& name = s.models[static_cast<size_t>(d.modelindex)];
    if (name.size() < 2 || name[0] != '*') continue;
    const size_t k = static_cast<size_t>(std::atoi(name.c_str() + 1));
    models.push_back(k);
  }
  return brushes_of(m, models);
}

std::vector<LadderBox> ladder_boxes(const ge::brush::Map& m, const std::vector<uint8_t>& in) {
  std::vector<LadderBox> boxes;
  for (size_t bi = 0; bi < m.brushes.size(); bi++) {
    const ge::brush::Brush& b = m.brushes[bi];
    if (!(b.contents & kLadderContents) || !in[bi]) continue;
    LadderBox box{{-1e9f, -1e9f, -1e9f}, {1e9f, 1e9f, 1e9f}};
    for (uint32_t k = 0; k < b.sides; k++) {
      const size_t si = static_cast<size_t>(b.first_side) + k;
      if (si >= m.brush_sides.size()) break;
      const size_t pi = m.brush_sides[si].plane;
      if (pi >= m.planes.size()) continue;
      const ge::brush::Plane& pl = m.planes[pi];
      for (int i = 0; i < 3; i++) {
        if (pl.n[i] == 1) box.maxs[i] = std::min(box.maxs[i], pl.d);
        if (pl.n[i] == -1) box.mins[i] = std::max(box.mins[i], -pl.d);
      }
    }
    bool ok = true;
    for (int i = 0; i < 3; i++) ok = ok && box.mins[i] > -1e8f && box.maxs[i] < 1e8f;
    if (ok && box.mins.x < box.maxs.x && box.mins.y < box.maxs.y && box.mins.z < box.maxs.z)
      boxes.push_back(box);
  }
  // Brushes that touch are one ladder (a tall one is built of several).
  for (bool joined = true; joined;) {
    joined = false;
    for (size_t i = 0; i < boxes.size() && !joined; i++)
      for (size_t j = i + 1; j < boxes.size() && !joined; j++) {
        bool meet = true;
        for (int k = 0; k < 3; k++)
          meet = meet && boxes[i].mins[k] <= boxes[j].maxs[k] + 1 &&
                 boxes[j].mins[k] <= boxes[i].maxs[k] + 1;
        if (!meet) continue;
        for (int k = 0; k < 3; k++) {
          boxes[i].mins[k] = std::min(boxes[i].mins[k], boxes[j].mins[k]);
          boxes[i].maxs[k] = std::max(boxes[i].maxs[k], boxes[j].maxs[k]);
        }
        boxes.erase(boxes.begin() + static_cast<std::ptrdiff_t>(j));
        joined = true;
      }
  }
  return boxes;
}

// The ladders on doors that slide up out of the floor when they are opened (ware1's, out of the
// tracks' bed up to the hall over them), each where its door stands open: climbed once it is.
std::vector<LadderBox> door_ladders(const ge::shooterbots::BotView& s, const ge::brush::Map& m,
                                    const std::vector<sb::EntityBlock>& blocks) {
  constexpr float kLip = 8;  // a door's lip unless it says, units
  std::vector<LadderBox> out;
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* an = sb::block_value(b, "angle");
    const char* model = sb::block_value(b, "model");
    if (!cn || std::strcmp(cn, "func_door") != 0 || start_open(b) || !an || std::atoi(an) != -1 ||
        !model || model[0] != '*')
      continue;
    const size_t k = static_cast<size_t>(std::atoi(model + 1));
    const int e = edict_of(s, model);
    if (e < 0 || k == 0 || k >= m.models.size()) continue;
    const ge::brush::Model& bm = m.models[k];
    const char* lp = sb::block_value(b, "lip");
    const float lip = lp ? static_cast<float>(std::atof(lp)) : kLip;
    const float up = s.sv.edicts[static_cast<size_t>(e)].origin.z + bm.maxs[2] - bm.mins[2] - lip;
    for (LadderBox L : ladder_boxes(m, brushes_of(m, {k}))) {
      L.mins.z += up;
      L.maxs.z += up;
      L.door = e;
      out.push_back(L);
    }
  }
  return out;
}

std::vector<sb::NavExtraLink> ladder_links(const ge::shooterbots::BotView& s, const sb::NavGraph& g,
                                           const ge::brush::Map& m,
                                           const std::vector<sb::EntityBlock>& blocks) {
  constexpr float kOverhead = 64;  // a door's ladder reaches at most this over the floor it goes to
  std::vector<sb::NavExtraLink> out;
  std::vector<LadderBox> all = ladder_boxes(m, brushes_in_game(s, m));
  const std::vector<LadderBox> on_doors = door_ladders(s, m, blocks);
  all.insert(all.end(), on_doors.begin(), on_doors.end());
  for (const LadderBox& L : all) {
    if (L.maxs.z - L.mins.z < kLadderMin) continue;
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const sh::Vec3f o = g.nodes[a].origin;
      if (o.z < L.mins.z - kLadderFoot || o.z > L.maxs.z - kLadderMin) continue;
      // Beside one face, and which way it faces (the heading into the ladder).
      const float ox = o.x < L.mins.x ? L.mins.x - o.x : o.x > L.maxs.x ? o.x - L.maxs.x : 0;
      const float oy = o.y < L.mins.y ? L.mins.y - o.y : o.y > L.maxs.y ? o.y - L.maxs.y : 0;
      if ((ox > 0) == (oy > 0) || ox + oy > kLadderBeside) continue;
      const float face = ox > 0 ? (o.x < L.mins.x ? 0.f : 180.f) : (o.y < L.mins.y ? 90.f : 270.f);
      if (!ladder_climb_clear(s.sv, L.mins, L.maxs, o, face)) continue;
      int32_t best = -1;
      float best_d = 1e30f;
      for (size_t b = 0; b < g.nodes.size(); b++) {
        const sb::NavNode& nb = g.nodes[b];
        const sh::Vec3f t = nb.origin;
        const float under = L.door >= 0 ? kOverhead : 18;
        if (nb.swim || t.z < L.maxs.z - under || t.z > L.maxs.z + kLadderAbove) continue;
        if (L.door >= 0) {  // over it and on, the way he faces on it
          const float on = face == 0.f     ? t.x - L.maxs.x
                           : face == 90.f  ? t.y - L.maxs.y
                           : face == 180.f ? L.mins.x - t.x
                                           : L.mins.y - t.y;
          if (on < -sh::kPlayerMaxs.x) continue;
        }
        const float tx = t.x < L.mins.x ? L.mins.x - t.x : t.x > L.maxs.x ? t.x - L.maxs.x : 0;
        const float ty = t.y < L.mins.y ? L.mins.y - t.y : t.y > L.maxs.y ? t.y - L.maxs.y : 0;
        if (tx > kLadderTop || ty > kLadderTop) continue;
        const float d = (t.x - o.x) * (t.x - o.x) + (t.y - o.y) * (t.y - o.y);
        if (d < best_d) {
          best_d = d;
          best = static_cast<int32_t>(b);
        }
      }
      if (best < 0) continue;
      const float rise = g.nodes[static_cast<size_t>(best)].origin.z - o.z;
      sb::NavExtraLink e{static_cast<int32_t>(a), best, sb::NavKind::walk, 0.5f + rise / 200.f};
      e.ladder = true;
      e.face = face;
      e.mover = L.door;
      out.push_back(e);
    }
  }
  return out;
}

// The map's entity blocks: its text (the first family), else the version 38 map's own entities.
std::vector<sb::EntityBlock> entity_blocks(const ge::shooter::MapSpec& spec) {
  std::vector<sb::EntityBlock> blocks;
  if (!spec.entities.empty() || !spec.brushes) {
    std::string error;
    if (!sb::parse_entity_text(spec.entities.c_str(), blocks, error)) blocks.clear();
    return blocks;
  }
  blocks.reserve(spec.brushes->entities.size());
  for (const ge::brush::Entity& e : spec.brushes->entities) {
    sb::EntityBlock b;
    b.pairs = e.pairs;
    blocks.push_back(std::move(b));
  }
  return blocks;
}

}  // namespace

bool sunk_step(const EntityBlock& b, sh::Vec3f mins, sh::Vec3f maxs, const MoveWorld& world,
               float& way) {
  ModelBox bm;
  bm.ok = true;
  bm.mins = mins;
  bm.maxs = maxs;
  return sunk_step_of(b, bm, world, way);
}

std::vector<sb::NavMover> map_movers(const ge::shooterbots::BotView& s,
                                     const ge::shooter::MapSpec& spec,
                                     ge::brush::BrushTracer* tracer) {
  return movers_of(s, spec, tracer, entity_blocks(spec));
}

float new_plat_ride(const char* classname, const char* spawnflags, const char* height,
                    const char* targetname, float built_height) {
  if (classname == nullptr || std::strcmp(classname, "func_new_plat") != 0 || targetname != nullptr)
    return 0;
  const int flags = spawnflags ? std::atoi(spawnflags) : 0;
  if ((flags & 7) != 0 || (flags & 16) == 0) return 0;  // a mode of its own picked first
  const float h = height ? static_cast<float>(std::atof(height)) : 0.f;
  // One resting at the top (a positive height) is ridden down, and called from below only by a
  // walk under it into its shaft: r2m5's, a pillar on the floor, is called from nowhere below.
  return h > 0 ? 0 : h < 0 ? -h : built_height - 8;
}

namespace {

// How far apart boxes `alo`..`ahi` and `blo`..`bhi` stand: the longest gap along an axis, 0 when
// they meet.
float box_gap(sh::Vec3f alo, sh::Vec3f ahi, sh::Vec3f blo, sh::Vec3f bhi) {
  const auto gap = [](float al, float ah, float bl, float bh) {
    return std::fmax(0.f, std::fmax(bl - ah, al - bh));
  };
  return std::fmax(gap(alo.x, ahi.x, blo.x, bhi.x),
                   std::fmax(gap(alo.y, ahi.y, blo.y, bhi.y), gap(alo.z, ahi.z, blo.z, bhi.z)));
}

// Brush model `m` of entity `b` where it stands: moved by its `origin`, which a wheel or a door
// that turns has (the box is round its axis then, not in the world).
ModelBox placed_box(const ge::shooter::MapSpec& spec, const sb::EntityBlock& b, int m) {
  ModelBox box = model_box(spec, m);
  sh::Vec3f at{};
  const char* org = sb::block_value(b, "origin");
  if (org && std::sscanf(org, "%f %f %f", &at.x, &at.y, &at.z) == 3) {
    box.mins = box.mins + at;
    box.maxs = box.maxs + at;
  }
  return box;
}

// The killing triggers' boxes (`HurtBox`): a `trigger_hurt` brush whose `dmg` reaches
// `kHurtKills`, not one that starts off (flag 1) waiting for its name.
// Those something takes away (`hurt_gate`) go into `gates` instead.
std::vector<sb::HurtBox> hurt_boxes(const ge::shooter::MapSpec& spec,
                                    const std::vector<sb::EntityBlock>& blocks,
                                    std::vector<sb::HurtBox>& gates) {
  std::vector<sb::HurtBox> out;
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    if (!cn || std::strcmp(cn, "trigger_hurt") != 0) continue;
    const char* dmg = sb::block_value(b, "dmg");
    if (!dmg || std::atof(dmg) < sb::kHurtKills) continue;
    const char* sf = sb::block_value(b, "spawnflags");
    if (sf && (std::atoi(sf) & 1) && sb::block_value(b, "targetname")) continue;
    const char* model = sb::block_value(b, "model");
    if (!model || model[0] != '*' || std::atoi(model + 1) <= 0) continue;
    const ModelBox box = model_box(spec, std::atoi(model + 1));
    // One something removes is the way through's to shut while it stands, the lip guard's too.
    if (box.ok) (sb::hurt_gate(blocks, b) ? gates : out).push_back({box.mins, box.maxs});
  }
  // (`hurtbox`) A wheel that turns from the start (a `func_rotating` on, flag 1) is no floor: it
  // throws whoever stands on it (rboss's grinders, turning over the strips in their pits). A node
  // on its box at rest, which it never leaves, harms; one beside it does not (a fan in a wall).
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    if (!cn || std::strcmp(cn, "func_rotating") != 0) continue;
    const char* sf = sb::block_value(b, "spawnflags");
    const char* model = sb::block_value(b, "model");
    if (!sf || !(std::atoi(sf) & 1) || !model || model[0] != '*' || std::atoi(model + 1) <= 0)
      continue;
    const ModelBox box = placed_box(spec, b, std::atoi(model + 1));
    // A roller lying down (turning round x or y, flags 4 and 8) that hurts is a grinder, harm from
    // beside it too: its pit is no way down (mine1's rock crusher, no way out from between them).
    const char* dmg = sb::block_value(b, "dmg");
    const bool grinds = (std::atoi(sf) & 12) != 0 && dmg != nullptr && std::atof(dmg) > 0;
    if (box.ok) out.push_back({box.mins, box.maxs, grinds});
  }
  // (`hurtbox`) A blade a button starts (a `func_rotating` off, named): the disc it sweeps once
  // turning, round its axis (flag 4 x, 8 y, else z). boss2's gallery blade turns across a doorway
  // from a floor plate in front of it, walked over on the way past; he walked on into the turning
  // blade and stood in it, held, for the rest of the map.
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    if (!cn || std::strcmp(cn, "func_rotating") != 0 || !sb::block_value(b, "targetname")) continue;
    const char* sf = sb::block_value(b, "spawnflags");
    const int flags = sf ? std::atoi(sf) : 0;
    const char* model = sb::block_value(b, "model");
    if ((flags & 1) || !model || model[0] != '*' || std::atoi(model + 1) <= 0) continue;
    const ModelBox box = model_box(spec, std::atoi(model + 1));
    if (!box.ok) continue;
    sh::Vec3f at{};
    const char* org = sb::block_value(b, "origin");
    const bool has = org && std::sscanf(org, "%f %f %f", &at.x, &at.y, &at.z) == 3;
    const sb::HurtBox h = sb::blade_sweep(box.mins, box.maxs, has ? &at : nullptr, flags);
    out.push_back(h);
  }
  // (`hurtbox`) The floor plate that starts such a blade (a touched `func_button` whose relays
  // reach it, `button_spins`), and a player's half width round it: boss2's in front of the
  // gallery's doorway, walked over on the way in, started the blade that then shut him in.
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    const char* health = sb::block_value(b, "health");
    if (!cn || std::strcmp(cn, "func_button") != 0 || !model || model[0] != '*' ||
        std::atoi(model + 1) <= 0 || (health && std::atof(health) > 0) ||
        !sb::button_spins(blocks, sb::block_value(b, "target")))
      continue;
    const ModelBox box = model_box(spec, std::atoi(model + 1));
    // Only one by its blade: boss1's plates also set fans turning high over the hall, far from
    // them, and remove the killing fields before its wall buttons (the only way to the exit).
    bool near = false;
    for (const sb::EntityBlock& d : blocks) {
      const char* dc = sb::block_value(d, "classname");
      const char* dm = sb::block_value(d, "model");
      if (!dc || std::strcmp(dc, "func_rotating") != 0 || !dm || dm[0] != '*' ||
          std::atoi(dm + 1) <= 0)
        continue;
      const ModelBox blade = placed_box(spec, d, std::atoi(dm + 1));
      near = near || (blade.ok && box_gap(box.mins, box.maxs, blade.mins, blade.maxs) < kBladeNear);
    }
    if (box.ok && near)
      out.push_back({{box.mins.x - 16, box.mins.y - 16, box.mins.z},
                     {box.maxs.x + 16, box.maxs.y + 16, box.maxs.z},
                     false});
  }
  // (`hurtbox`) A current that carries whoever stands in it into one (rboss's: a `trigger_push`
  // running 700 units south into its pit at the end): a level push, always on, at a right angle,
  // whose box moved on along its push by its own length meets a killing box, kills as well.
  const size_t kills = out.size();
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    if (!cn || std::strcmp(cn, "trigger_push") != 0 || sb::block_value(b, "targetname")) continue;
    const char* angle = sb::block_value(b, "angle");
    const char* model = sb::block_value(b, "model");
    if (!angle || !model || model[0] != '*' || std::atoi(model + 1) <= 0) continue;
    const ModelBox box = model_box(spec, std::atoi(model + 1));
    if (!box.ok) continue;
    const sb::HurtBox push{box.mins, box.maxs};
    for (size_t k = 0; k < kills; k++)
      if (out[k].near && sb::push_carries_into(push, std::atoi(angle), out[k])) {
        out.push_back(push);
        break;
      }
  }
  return out;
}

}  // namespace

bool build_map_nav(const ge::shooterbots::BotView& s, const ge::shooter::MapSpec& spec,
                   const sb::MapBook& book, const char* start_class, MapNav& out,
                   std::string& error, const sb::NavSettings& asked) {
  if (model_count(spec) == 0) {
    error = "the map " + spec.name + " has no world for bots to walk on";
    return false;
  }
  const std::vector<sb::EntityBlock> blocks = entity_blocks(spec);
  // A map whose worldspawn sets its own gravity (space's is an eighth of the usual): walked, fallen
  // and jumped under it, a flight given as much longer as it lasts.
  sb::NavSettings set = asked;
  const char* own = blocks.empty() ? nullptr : sb::block_value(blocks[0], "gravity");
  const float gravity = own != nullptr ? static_cast<float>(std::atof(own)) : 0.f;
  if (gravity > 0 && out.move.gravity > 0) {
    constexpr float kUpDown = 2 * 270;  // a jump's speed up, and as much again down, units/s
    if (gravity < out.move.gravity) set.limit_s += kUpDown / gravity - kUpDown / out.move.gravity;
    out.move.gravity = gravity;
  }
  const auto t0 = std::chrono::steady_clock::now();
  out.tracer.reset();
  out.brushes = spec.brushes;
  if (spec.brushes) {
    out.tracer = std::make_unique<ge::brush::BrushTracer>(*spec.brushes);
    const ModelBox world = model_box(spec, 0);
    out.world.count = 1;
    out.world.solids[0] = sh::brushes_solid(*out.tracer, 0, {}, world.mins, world.maxs);
  } else {
    sb::map_world(spec.models[0], out.world);
  }
  out.bridges.clear();
  std::vector<int> sunk, covers;
  open_doors_as_floor(s, spec, out.tracer.get(), blocks, out.world, out.bridges, sunk, covers);
  map_nav_parts::turned_floors(s, spec, out.tracer.get(), blocks, out.world, out.bridges,
                               out.rest_ramps, out.trap_lips);
  map_nav_parts::walls_put_up(s, spec, out.tracer.get(), blocks, out.world, out.bridges);
  add_walls(s, spec, out.tracer.get(), blocks, out.world);
  out.movers = movers_of(s, spec, out.tracer.get(), blocks, sunk, covers);
  sb::nav_trap_floors(out.movers, out.world, out.bridges);
  const auto stopped = [&] {
    if (!sb::nav_stopped(set)) return false;
    error = "its build was stopped";
    return true;
  };
  sb::build_nav(out.world, out.movers, out.move, set, out.graph);
  out.graph.set.stop = nullptr;  // the caller's, gone once this returns
  if (stopped()) return false;
  out.movers = out.graph.movers;  // (a platform's stops at the floors it passes)
  std::vector<sb::NavExtraLink> teleports =
      teleport_links(s, out.graph, spec, blocks, out.world, set.client_view);
  const std::vector<sb::NavExtraLink> pushes =
      push_links(out.graph, spec, blocks, out.world, out.move);
  teleports.insert(teleports.end(), pushes.begin(), pushes.end());
  sb::nav_add_links(out.graph, teleports);
  if (spec.brushes) {
    const std::vector<sb::NavExtraLink> ladders = ladder_links(s, out.graph, *spec.brushes, blocks);
    sb::nav_add_links(out.graph, ladders);
    out.ladder_links = static_cast<int64_t>(ladders.size());
  }
  nav_bridge_under(out.world, out.move, set, out.bridges, out.graph);
  for (NavBridge& br : out.bridges) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(br.ent)];
    const int mi = d.modelindex;
    const char* model = mi > 0 && static_cast<size_t>(mi) < s.models.size()
                            ? s.models[static_cast<size_t>(mi)].c_str()
                            : nullptr;
    AbsBox ab = abs_box(s, spec, br.ent, model);
    if (br.wall > 0 || ((br.turns || br.lit) && model != nullptr)) {
      // Turned up or off now: as the map drew it.
      const ModelBox mb = model_box(spec, br.wall > 0 ? br.wall : std::atoi(model + 1));
      ab = {br.spawn + mb.mins, br.spawn + mb.maxs};
    }
    // Out, and a player's half-width beyond its edge (a node there stands on it too).
    // A floor door's nodes stand on it where it rests (a turning one's too); a bridge's where the
    // map drew it.
    const sh::Vec3f shift = br.floor || br.turns ? sh::Vec3f{} : br.spawn - br.out_at;
    const sh::Vec3f lo = ab.min - shift - sh::Vec3f{16, 16, 0},
                    hi = ab.max - shift + sh::Vec3f{16, 16, 0};
    if (br.ramp) map_nav_parts::turned_floor_nodes(out.world, out.graph, br);
    for (size_t n = 0; n < out.graph.nodes.size() && !br.ramp; n++) {
      const sh::Vec3f o = out.graph.nodes[n].origin;
      if (o.x >= lo.x && o.x <= hi.x && o.y >= lo.y && o.y <= hi.y && o.z >= hi.z &&
          o.z <= hi.z + 40 && !map_nav_parts::stands_over(out.world, o, hi.z))
        br.nodes.push_back(static_cast<int32_t>(n));
    }
    // The ones it alone holds up: the box traced down in the map's own solids (the world, solid
    // 0, alone) meets no floor within a step.
    const int32_t count = out.world.count;
    out.world.count = 1;
    for (const int32_t n : br.nodes) {
      const sh::Vec3f o = out.graph.nodes[static_cast<size_t>(n)].origin;
      const sh::HullTrace down = sh::player_trace(out.world, o, {o.x, o.y, o.z - kOwnDrop});
      if (down.startsolid || down.fraction >= 1) br.own.push_back(n);
    }
    out.world.count = count;
  }
  nav_floor_gone(out.world, out.move, set, out.bridges, out.graph);
  sb::nav_snares(blocks, spec, out.world, out.graph);
  out.graph.crushers.clear();
  for (const char* model : sb::crusher_models(blocks))
    if (const int e = edict_of(s, model); e >= 0) out.graph.crushers.push_back(e);
  out.teleport_links = static_cast<int64_t>(teleports.size());
  // SCRIPTED ROUTES to key items (the book's, shooterbots/map_book.hpp): each proven by the move
  // from the node at its entry to the node at its end and added as one link; one that does not hold
  // is left out.
  {
    std::string base = spec.name;
    if (const size_t slash = base.find_last_of('/'); slash != std::string::npos)
      base = base.substr(slash + 1);
    if (const size_t dot = base.rfind(".bsp"); dot != std::string::npos) base.resize(dot);
    out.scripts_made.clear();
    std::vector<sb::NavExtraLink> scripted;
    for (const sb::ItemRoute& r : sb::item_routes(book, base)) {
      MapNav::ScriptMade made;
      made.name = r.name;
      if (r.n < 2) continue;
      const sb::ItemRouteStep& first = r.steps[0];
      const sb::ItemRouteStep& last = r.steps[r.n - 1];
      made.from = sb::nav_nearest(out.graph, {first.x, first.y, first.z + 24});
      made.to = sb::nav_nearest(out.graph, {last.x, last.y, last.z + 24});
      if (made.from >= 0 && made.to >= 0 && made.from != made.to) {
        sb::NavScript sc;
        for (size_t k = 0; k < r.n; k++)
          sc.steps.push_back({{r.steps[k].x, r.steps[k].y, r.steps[k].z + 24}, r.steps[k].hop});
        sc.steps.back().at = out.graph.nodes[static_cast<size_t>(made.to)].origin;
        const sb::NavProof pr = sb::prove_script(
            out.world, out.move, out.graph.nodes[static_cast<size_t>(made.from)].origin, sc,
            out.graph.set);
        if (pr.reached) {
          made.held = true;
          made.time_s = pr.time_s;
          for (const sb::NavMover& m : out.movers)
            if (pr.lo.x <= m.absmax.x && pr.lo.y <= m.absmax.y && pr.lo.z <= m.absmax.z &&
                m.absmin.x <= pr.hi.x && m.absmin.y <= pr.hi.y && m.absmin.z <= pr.hi.z) {
              made.mover = m.ent;
              break;
            }
          sb::NavExtraLink e{made.from, made.to, sb::NavKind::script, pr.time_s};
          e.mover = made.mover;
          e.script = static_cast<int32_t>(out.graph.scripts.size());
          out.graph.scripts.push_back(std::move(sc));
          scripted.push_back(e);
        }
      }
      out.scripts_made.push_back(made);
    }
    sb::nav_add_links(out.graph, scripted);
  }
  // CRAWLWAYS (Quake II's: a roof too low to stand under, walked ducked; base1's way east is one,
  // "Crouch here"). From each node a step out to where a ducked box fits and a standing one does
  // not, the crawl is followed cell by cell (a step up, across ducked, down to a floor) to where
  // he stands again by another node: a scripted way each way, its steps ducked.
  if (spec.brushes && out.tracer != nullptr && out.world.count > 0)
    out.crawlways = add_crawlways(out.world, out.graph, &out.crawls);
  // LAVA AND SLIME: a floor node standing in either (a shallow pool at the feet too: it burns
  // there as well) harms whoever goes there; no way leads into one (the links out are kept: a
  // player knocked in walks out).
  {
    sb::NavGraph& g = out.graph;
    out.harm.assign(g.nodes.size(), 0);
    out.shallow.assign(g.nodes.size(), 0);
    for (size_t n = 0; n < g.nodes.size(); n++) {
      const sh::Vec3f o = g.nodes[n].origin;
      for (const float dz : {-22.f, -10.f, 4.f}) {
        const int c = sh::water_contents(out.world, {o.x, o.y, o.z + dz});
        if (c == sh::kContentsSlime || c == sh::kContentsLava) out.harm[n] = 1;
        if (c == sh::kContentsSlime) out.shallow[n] = dz < 0 ? 1 : 0;
      }
    }
    sb::clear_covered_harm(g, out.movers, out.world, out.harm);
    if (out.hatch_drops) sb::shy_of_tips(g, out.world);
    // A bridge that moves when touched pulls out from under whoever steps onto it: its nodes
    // harm as the pit under them does.
    for (const NavBridge& br : out.bridges)
      if (br.touch)
        for (const int32_t n : br.nodes) out.harm[static_cast<size_t>(n)] = 1;
    // (`crusher`) e1m4's crusher, shot down by two buttons, stays on its pit's floor: a bot that
    // cannot die stood pinned under it the rest of the map. e1m3's ceiling comes down and goes
    // back up, and harms nothing here.
    sb::mark_crusher_harm(g, out.movers, out.harm);
    std::vector<sb::HurtBox> gates;
    const std::vector<sb::HurtBox> hurts = hurt_boxes(spec, blocks, gates);
    // Harm that is there anyway (lava at a lip) is never cleared with a lip's.
    const std::vector<uint8_t> before = out.harm;
    out.hurt_nodes = sb::mark_hurt_harm(g, hurts, out.harm);
    out.hurt_nodes -= sb::clear_take_offs(g, hurts, out.harm);
    for (size_t n = 0; n < before.size(); n++) out.harm[n] = out.harm[n] || before[n] ? 1 : 0;
    // The guard at a lip keeps off the killing boxes themselves (a wheel is no pit).
    for (const sb::HurtBox& h : hurts)
      if (h.near) out.hurt_boxes.push_back({h.mins, h.maxs});
    for (const sb::HurtBox& h : gates) out.hurt_boxes.push_back({h.mins, h.maxs});
    out.hurt_links = sb::cut_hurt_links(g, hurts);
    out.lift_falls = sb::cut_lift_falls(g, out.movers);
    out.draft_falls = cut_draft_falls(g, spec, blocks, out.move);
    out.wade_links = sb::nav_wade_links(g, out.harm, out.shallow);
    out.harm_links = sb::nav_close_harm(g, out.harm);
  }
  if (stopped()) return false;
  // Water: part of the graph (shooterbots/swim.hpp `nav_add_swim`): its cells are swim nodes, a
  // pool's floor joined to the water over it, a dry edge to the water under it by the climb out the
  // move proves. One route search goes through it as through any room.
  sb::NavGraph& graph = out.graph;
  const size_t floor_nodes = graph.nodes.size();  // the swim's nodes come after these
  out.wet.assign(graph.nodes.size(), 0);
  for (size_t n = 0; n < graph.nodes.size(); n++) {
    const sh::Vec3f o = graph.nodes[n].origin;
    out.wet[n] = sh::water_contents(out.world, {o.x, o.y, o.z - 10}) == sh::kContentsWater ? 1 : 0;
  }
  sb::SwimNavSettings swim_set;
  swim_set.move = out.move;  // climbs out proven on the game's own water jump
  // A campaign's flooded tunnel is the way on and is swum in one breath (e4m1's, under its hatch).
  if (out.hatch_drops) swim_set.breath_reach = kCampaignBreath;
  const std::unique_ptr<sh::MoveWorld> down = sb::pillars_down(out.world, out.bridges);
  swim_set.down = down.get();
  out.swim_nav = sb::nav_add_swim(out.world, graph, out.wet, swim_set);
  out.wet.resize(graph.nodes.size(), 1);   // every swim node is wet
  out.harm.resize(graph.nodes.size(), 0);  // and none harms
  sb::nav_add_lifted(graph);               // the platforms that come up through a floor or water
  // The drops through each floor door, from the nodes that walk onto the ones it alone holds up
  // to the highest node under each (a straight fall in the map's own solids, the door left out),
  // after the water's nodes: under e3m4's trap door lies a pool, its cells the only nodes there.
  out.hatches.clear();
  if (out.hatch_drops) {
    std::vector<sb::NavExtraLink> drops;
    std::vector<int> door_of;
    std::vector<sh::Vec3f> rest_of;
    std::vector<uint8_t> trap_of;
    const int32_t count = out.world.count;
    out.world.count = 1;
    for (const NavBridge& br : out.bridges) {
      if (!br.floor) continue;
      DoorTriggers by;
      for (const sb::EntityBlock& b : blocks) {
        const char* bmodel = sb::block_value(b, "model");
        if (bmodel != nullptr && edict_of(s, bmodel) == br.ent) by = trap_door(spec, blocks, b);
      }
      const bool trap = by.on_top;
      std::vector<uint8_t> on(out.graph.nodes.size(), 0);
      for (const int32_t n : br.own) on[static_cast<size_t>(n)] = 1;  // its rim stands without it
      // The floor beside it (dry, or under shallow water): off it, walked onto from it.
      std::vector<int32_t> beside;
      for (size_t a = 0; by.below && a < out.graph.nodes.size(); a++) {
        if (!on[a]) continue;
        const sb::NavNode& na = out.graph.nodes[a];
        for (int32_t k = 0; k < na.links; k++) {
          const sb::NavLink& l =
              out.graph.links[static_cast<size_t>(na.first_link) + static_cast<size_t>(k)];
          const size_t to = static_cast<size_t>(l.to);
          if (l.kind == sb::NavKind::walk && !on[to] && to < floor_nodes &&
              std::find(beside.begin(), beside.end(), l.to) == beside.end())
            beside.push_back(l.to);
        }
      }
      for (const int32_t n : br.own) {
        const sh::Vec3f o = out.graph.nodes[static_cast<size_t>(n)].origin;
        int32_t under = -1;
        for (size_t m = 0; m < out.graph.nodes.size(); m++) {
          const sh::Vec3f u = out.graph.nodes[m].origin;
          if (on[m] || out.harm[m] || u.z > o.z - kHatchDrop ||
              std::fabs(u.x - o.x) > kHatchAcross || std::fabs(u.y - o.y) > kHatchAcross)
            continue;
          if (under >= 0 && u.z <= out.graph.nodes[static_cast<size_t>(under)].origin.z) continue;
          if (sh::player_trace(out.world, o, u).fraction < 1) continue;
          under = static_cast<int32_t>(m);
        }
        if (under < 0) continue;
        const float fall = o.z - out.graph.nodes[static_cast<size_t>(under)].origin.z;
        // From below: the swim up through it and out onto the nearest floor beside, open once it
        // is.
        if (by.below && out.wet[static_cast<size_t>(under)]) {
          constexpr float kOutAcross = 96;  // the floor beside at most this far across, units
          int32_t out_to = -1;
          float best = kOutAcross;
          for (const int32_t a : beside) {
            const sh::Vec3f p = out.graph.nodes[static_cast<size_t>(a)].origin;
            const float d = std::sqrt((p.x - o.x) * (p.x - o.x) + (p.y - o.y) * (p.y - o.y));
            if (d <= best && std::fabs(p.z - o.z) <= 24) {
              best = d;
              out_to = a;
            }
          }
          if (out_to >= 0) {
            // One he waits under IN its trigger opens over him, as a trap door does under him.
            const sh::Vec3f u = out.graph.nodes[static_cast<size_t>(under)].origin;
            const bool in_it = u.x > by.low.mins.x && u.x < by.low.maxs.x && u.y > by.low.mins.y &&
                               u.y < by.low.maxs.y && u.z > by.low.mins.z && u.z < by.low.maxs.z;
            drops.push_back({under, out_to, sb::NavKind::swim, 1.0f + fall / 200 + best / 200});
            door_of.push_back(br.ent);
            rest_of.push_back(br.spawn);
            trap_of.push_back(in_it ? 1 : 0);
          }
        }
        // A floor door over water opened from elsewhere (the last map's lid, its trigger deep in
        // the tunnel): the climb out onto a floor beside it, proven on the move with the door gone.
        if (!by.below && out.wet[static_cast<size_t>(under)]) {
          constexpr float kLidAcross = 96, kLidUp = 40, kLidDown = 24, kLidProve_s = 4;
          const sh::Vec3f u = out.graph.nodes[static_cast<size_t>(under)].origin;
          int32_t out_to = -1;
          float best = kLidAcross;
          for (size_t a = 0; a < floor_nodes; a++) {
            const sh::Vec3f p = out.graph.nodes[a].origin;
            if (on[a] || out.wet[a] || out.harm[a] || p.z > o.z + kLidUp || p.z < o.z - kLidDown)
              continue;
            const float d = std::sqrt((p.x - o.x) * (p.x - o.x) + (p.y - o.y) * (p.y - o.y));
            if (d < best) {
              best = d;
              out_to = static_cast<int32_t>(a);
            }
          }
          const float took =
              out_to < 0 ? -1
                         : sb::swim_out_time(out.world, out.move, u,
                                             out.graph.nodes[static_cast<size_t>(out_to)].origin,
                                             kLidProve_s);
          if (took >= 0) {
            drops.push_back({under, out_to, sb::NavKind::swim, took});
            door_of.push_back(br.ent);
            rest_of.push_back(br.spawn);
            trap_of.push_back(0);
          }
        }
        // A trap door's own node drops on its own: stood on, the door goes out from under it.
        // One that sinks carries him down where he stands on its trigger.
        const float r = sh::kPlayerMaxs.x;
        const bool on_it = br.sink_s <= 0 || (o.x + r > by.top.mins.x && o.x - r < by.top.maxs.x &&
                                              o.y + r > by.top.mins.y && o.y - r < by.top.maxs.y);
        if (trap && on_it) {
          drops.push_back({n, under, sb::NavKind::drop, 0.5f + fall / 800 + br.sink_s});
          door_of.push_back(br.ent);
          rest_of.push_back(br.spawn);
          trap_of.push_back(1);
        }
        for (size_t a = 0; br.sink_s <= 0 && a < out.graph.nodes.size(); a++) {
          if (on[a]) continue;
          const sb::NavNode& na = out.graph.nodes[a];
          for (int32_t k = 0; k < na.links; k++) {
            const sb::NavLink& l =
                out.graph.links[static_cast<size_t>(na.first_link) + static_cast<size_t>(k)];
            // Walked onto, or dropped onto (e4m8's, at the foot of a well with no way in but down).
            if (l.to != n || (l.kind != sb::NavKind::walk && l.kind != sb::NavKind::drop)) continue;
            drops.push_back(
                {static_cast<int32_t>(a), under, sb::NavKind::drop, l.time_s + 0.2f + fall / 800});
            door_of.push_back(br.ent);
            rest_of.push_back(br.spawn);
            trap_of.push_back(trap ? 1 : 0);
          }
        }
      }
    }
    out.world.count = count;
    sb::nav_add_links(out.graph, drops);
    for (size_t k = 0; k < drops.size(); k++) {
      const sb::NavNode& na = out.graph.nodes[static_cast<size_t>(drops[k].from)];
      for (int32_t j = na.links - 1; j >= 0; j--) {
        const size_t li = static_cast<size_t>(na.first_link) + static_cast<size_t>(j);
        const sb::NavLink& l = out.graph.links[li];
        if (l.to == drops[k].to && l.kind == drops[k].kind) {
          out.hatches.push_back({static_cast<int32_t>(li), drops[k].from, drops[k].to, door_of[k],
                                 rest_of[k], trap_of[k] != 0, drops[k].kind});
          break;
        }
      }
    }
  }
  if (out.hatch_drops && !out.rest_ramps.empty()) {
    std::vector<sb::NavExtraLink> over;
    for (const MapNav::Hatch& h : map_nav_parts::swung_spans(
             s, spec, out.tracer.get(), blocks, out.world, out.rest_ramps, out.graph, over))
      out.hatches.push_back(h);
    sb::nav_add_links(out.graph, over);
  }
  // The map's main part: the most a start spot reaches.
  const auto find_main = [&] {
    out.main_n = 0;
    ge::ai::Search sr;
    for (const sb::EntityBlock& b : blocks) {
      const char* cn = sb::block_value(b, "classname");
      const char* org = sb::block_value(b, "origin");
      if (!cn || !org || std::strcmp(cn, start_class) != 0) continue;
      const int32_t at = sb::nav_nearest(graph, origin_of(org));
      int32_t k = sb::nav_reach(graph, at, sr);
      // A start sealed in (xship's pod, left by a hatch shot and a rocket jump): what it reaches
      // with rocket jumps, or its traps are reckoned from the pod and the whole map is one.
      if (k > 0 && k < kSealedStart) {
        sb::NavJumper rj;
        rj.rockets = true;
        k = sb::nav_reach(graph, at, sr, rj);
      }
      if (k > out.main_n) {
        out.main_n = k;
        std::swap(out.main, sr);
      }
    }
  };
  find_main();
  // The pockets it does not reach, and those that reach none of it back, bridged by the links the
  // build never tries (shooterbots/nav.hpp `nav_bridge_pockets`); the main part found again.
  if (out.main_n > 0) {
    std::vector<uint8_t> main(graph.nodes.size());
    for (size_t n = 0; n < main.size(); n++)
      main[n] = out.main.reached(static_cast<int32_t>(n)) ? 1 : 0;
    // A rocket jump only into a pocket that holds an item.
    std::vector<uint8_t> wanted(graph.nodes.size(), 0);
    for (const sb::EntityBlock& b : blocks) {
      const char* cn = sb::block_value(b, "classname");
      const char* org = sb::block_value(b, "origin");
      if (!cn || !org || (std::strncmp(cn, "item_", 5) != 0 && std::strncmp(cn, "weapon_", 7) != 0))
        continue;
      const sh::Vec3f at = origin_of(org);
      const int32_t n = sb::nav_nearest(graph, {at.x, at.y, at.z + 24});
      if (n >= 0) wanted[static_cast<size_t>(n)] = 1;
    }
    sb::NavBridgeSettings bs;
    bs.wanted = wanted;
    bs.avoid = out.harm;
    out.bridges_made = sb::nav_bridge_pockets(out.world, out.move, graph, main, bs);
    find_main();
  }
  // The map's tricks: rocket links people's jumps prove, landing where a way back on foot leads
  // to the main part.
  {
    std::string base = spec.name;
    if (const size_t slash = base.find_last_of('/'); slash != std::string::npos)
      base = base.substr(slash + 1);
    if (const size_t dot = base.rfind(".bsp"); dot != std::string::npos) base.resize(dot);
    const std::vector<sb::NavTrick> tricks = sb::nav_tricks(sb::rocket_tricks(book, base));
    if ((!tricks.empty() || !out.hot_tricks.empty()) && out.main_n > 0) {
      std::vector<uint8_t> main(graph.nodes.size());
      for (size_t n = 0; n < main.size(); n++)
        main[n] = out.main.reached(static_cast<int32_t>(n)) && !out.wet[n] ? 1 : 0;
      std::vector<uint8_t> back = sb::nav_back(graph, main);
      for (size_t n = 0; n < back.size(); n++)
        back[n] = (back[n] || out.one_way_tricks) && !out.harm[n] ? 1 : 0;
      // The tricks as rocket jumps and as grenade jumps; then a grenade jump for each rocket
      // jump the pockets were bridged by (the way into a pocket for a player with no launcher).
      std::vector<sb::NavTrick> bridged;
      for (const sb::NavNode& n : graph.nodes)
        for (int32_t k = 0; k < n.links; k++) {
          const sb::NavLink& l =
              graph.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
          if (l.kind != sb::NavKind::rocket) continue;
          sb::NavTrick t;
          t.from = n.origin;
          t.to = graph.nodes[static_cast<size_t>(l.to)].origin;
          bridged.push_back(t);
        }
      sb::NavTrickSettings ts;
      ts.grenades = true;
      ts.combos = out.one_way_tricks;  // a record run's grenade and rocket together
      if (out.one_way_tricks) {
        // A record run's jump flown its own way (air control, another run-up): a takeoff and a
        // landing further from the runner's still make the same way past what blocks the floor.
        ts.near = 96;
        ts.land = 160;
        ts.takeoffs = 8;
      }
      if (!tricks.empty()) {
        out.tricks_made = sb::nav_add_tricks(out.world, out.move, graph, tricks, back, ts);
        ts.rockets = false;
        ts.combos = false;
        ts.near = 8;  // from the bridge's own takeoff
        out.bridged_grenades = sb::nav_add_tricks(out.world, out.move, graph, bridged, back, ts);
      }
      // The hot file's: rocket jumps only (a grenade jump is the book's bridges' way in).
      sb::NavTrickSettings hs;
      out.hot_tricks_made =
          sb::nav_add_tricks(out.world, out.move, graph, out.hot_tricks, back, hs);
    }
  }
  // The traps: nodes no way on foot leads back from to the main part's core (a room a rocket jump
  // or a drop leads into and nothing out of): no goal of a bot's. The core, not the main part
  // itself: a pocket a drop leads into is reached from a start too (base1's east pool, where his
  // exploring dropped him and nothing reached the exit's button again).
  {
    std::vector<uint8_t> main(graph.nodes.size());
    const bool found = out.main.nodes() == graph.nodes.size();
    for (size_t n = 0; n < main.size(); n++)
      main[n] = found && out.main.reached(static_cast<int32_t>(n)) && !out.wet[n] ? 1 : 0;
    out.core = sb::nav_core(graph, main);
    const std::vector<uint8_t> back = sb::nav_back(graph, out.core);
    out.trap.assign(graph.nodes.size(), 0);
    for (size_t n = 0; n < back.size() && found; n++) out.trap[n] = back[n] && !out.harm[n] ? 0 : 1;
  }
  // The jumps a miss of kills (over lava or slime, or landing at an edge over it): flown again
  // past the target and from a slower run, kept only when both hold, and dearer (dm2's lava room
  // took half the bots' deaths: a jump down onto its ramp carried them off the edge).
  // A miss into a trap (base1's river under a rail a jump lands on) is as final as one into lava:
  // the jumps over or beside one are hardened alike.
  {
    std::vector<uint8_t> risk(graph.nodes.size(), 0);
    for (size_t n = 0; n < risk.size(); n++)
      risk[n] =
          (n < out.harm.size() && out.harm[n]) || (n < out.trap.size() && out.trap[n]) ? 1 : 0;
    out.hardened =
        sb::nav_harden_jumps(out.world, out.move, graph, risk, 0.9f, 2, 192, 48, out.movers);
  }
  sb::nav_mark_tight_jumps(out.world, graph);
  sb::nav_cut_shafts(out.world, out.move, graph, out.movers);
  sb::tag_sunk_falls(graph, out.movers);
  // THE GAP TRICKS (the book's): people's speed jumps over a pit as jump links at a hopper's
  // speed, landing where a way back on foot leads to the main part; after the hardening, which
  // would price a jump over lava as a run's miss.
  {
    std::string base = spec.name;
    if (const size_t slash = base.find_last_of('/'); slash != std::string::npos)
      base = base.substr(slash + 1);
    if (const size_t dot = base.rfind(".bsp"); dot != std::string::npos) base.resize(dot);
    const std::vector<sb::NavGapTrick> gaps = sb::nav_gap_tricks(sb::gap_tricks(book, base));
    if (!gaps.empty() && out.main_n > 0) {
      std::vector<uint8_t> back(graph.nodes.size());
      for (size_t n = 0; n < back.size(); n++)
        back[n] =
            out.main.reached(static_cast<int32_t>(n)) && !out.wet[n] && !out.harm[n] && !out.trap[n]
                ? 1
                : 0;
      out.gaps_made = sb::nav_add_gap_tricks(out.world, out.move, graph, gaps, back);
    }
  }
  if (out.hatch_drops) {
    sb::nav_pit_jumps(out.world, out.move, set, out.harm, graph);
    sb::nav_pocket_jumps(out.world, out.move, set, out.harm, graph);
  }
  // OUT OF A PIT BY ROCKET (shooterbots/escape.hpp): from every liquid at least waist deep, a
  // rocket fired down at the surface throws a swimmer backed against the wall onto the ledge behind
  // him (dm2's lava under the red armour has no other way out); landing on the main part's dry
  // floor.
  {
    std::vector<uint8_t> land(graph.nodes.size(), 0);
    for (size_t n = 0; n < land.size(); n++)
      land[n] = out.main_n > 0 && out.main.reached(static_cast<int32_t>(n)) && !out.wet[n] &&
                        !out.harm[n] && !out.trap[n]
                    ? 1
                    : 0;
    // Never onto a bridge: the nav's world holds one where the map drew it, in or not.
    for (const NavBridge& br : out.bridges)
      for (const int32_t n : br.nodes)
        if (n >= 0 && static_cast<size_t>(n) < land.size()) land[static_cast<size_t>(n)] = 0;
    out.escapes_made = sb::nav_add_escapes(out.world, out.move, graph, land);
  }
  std::vector<uint8_t> exits(graph.nodes.size(), 0);
  for (size_t n = 0; n < graph.nodes.size(); n++)
    exits[n] = out.main_n > 0 && out.main.reached(static_cast<int32_t>(n)) && !out.wet[n] ? 1 : 0;
  sb::SwimSettings field_set;
  field_set.move = out.move;
  sb::build_swim(out.world, graph, exits, field_set, out.swim);
  // THE BRINK (shooterbots/brink.hpp): the harm kept on the graph, the walks along its lips marked.
  out.brink_links = sb::nav_mark_harm(graph, out.harm);
  graph.hurt_boxes = out.hurt_boxes;
  if (!graph.hurt_boxes.empty())
    graph.hurt_off = std::make_shared<std::vector<std::atomic<uint8_t>>>(graph.hurt_boxes.size());
  out.side_brink_links = sb::nav_mark_side_harm(graph, out.world);
  if (set.beams) out.side_brink_links += sb::nav_mark_beams(graph, out.world);
  sb::nav_room(graph);  // the room either side a walker strays into (pilot.hpp's lane)
  // The hatches' links found again: every later `nav_add_links` rebuilt the link table, so the
  // index each was given when it was added names some other link by now.
  for (MapNav::Hatch& h : out.hatches) {
    const sb::NavNode& na = graph.nodes[static_cast<size_t>(h.from)];
    h.link = -1;
    for (int32_t k = 0; k < na.links && h.link < 0; k++) {
      const int32_t li = na.first_link + k;
      const sb::NavLink& l = graph.links[static_cast<size_t>(li)];
      if (l.to == h.to && l.kind == h.kind) h.link = li;
    }
  }
  std::erase_if(out.hatches, [](const MapNav::Hatch& h) { return h.link < 0; });
  out.build_ms =
      std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  if (graph.nodes.empty()) {
    error = "Bots can't play on " + spec.name + ": there is no floor they can walk on.";
    return false;
  }
  return true;
}

sh::MoveSettings q2_nav_move(float air_accelerate) {
  sh::MoveSettings m;
  m.maxspeed = 300;
  m.friction = 6;
  // In the water: half the wish swum, and a water jump that clears a lower lip higher.
  m.swimscale = 0.5;
  m.waterjump = 350;
  m.waterjump_reach = 30;
  m.waterjump_lip = 4;
  m.waterjump_open = 20;
  m.water_waist = -1;  // a swimmer's middle read just under the origin: it floats higher
  if (air_accelerate == 0) {
    m.air_accel = 1;
    m.air_wish_cap = 0;
  }
  return m;
}

bool ladder_climb_clear(const ge::shooter::Server& sv, ge::shooter::Vec3f lmins,
                        ge::shooter::Vec3f lmaxs, ge::shooter::Vec3f o, float face) {
  constexpr float kHalf = 16.25f;  // the box's half width, and a little: pressed to the face
  sh::Vec3f at = o;
  const auto across = [&](float v, float lo, float hi) {
    return hi - lo >= 2 * kHalf ? std::clamp(v, lo + kHalf, hi - kHalf) : (lo + hi) * 0.5f;
  };
  if (face == 0.f || face == 180.f) {
    at.x = face == 0.f ? lmins.x - kHalf : lmaxs.x + kHalf;
    at.y = across(o.y, lmins.y, lmaxs.y);
  } else {
    at.y = face == 90.f ? lmins.y - kHalf : lmaxs.y + kHalf;
    at.x = across(o.x, lmins.x, lmaxs.x);
  }
  const float top = lmaxs.z - kLadderClimbClear;
  if (top <= at.z) return true;
  const sh::HullTrace tr = sh::trace_move(sv, at, sh::kPlayerMins, sh::kPlayerMaxs,
                                          {at.x, at.y, top}, sh::kTraceNoMonsters, -1);
  return !tr.startsolid && !tr.allsolid && tr.fraction >= 1;
}

ge::shooterbots::HurtBox blade_sweep(ge::shooter::Vec3f mins, ge::shooter::Vec3f maxs,
                                     const ge::shooter::Vec3f* origin, int flags) {
  sh::Vec3f o{(mins.x + maxs.x) * 0.5f, (mins.y + maxs.y) * 0.5f, (mins.z + maxs.z) * 0.5f};
  if (origin != nullptr) {
    const sh::Vec3f at = *origin;
    const bool in = at.x >= mins.x && at.x <= maxs.x && at.y >= mins.y && at.y <= maxs.y &&
                    at.z >= mins.z && at.z <= maxs.z;
    if (!in) {  // a brush model turned round an origin is built round it: its box is then off it
      mins = {mins.x + at.x, mins.y + at.y, mins.z + at.z};
      maxs = {maxs.x + at.x, maxs.y + at.y, maxs.z + at.z};
    }
    o = at;
  }
  const int axis = (flags & 4) ? 0 : (flags & 8) ? 1 : 2;
  float r2 = 0;  // the farthest corner off the axis, squared
  for (int c = 0; c < 8; c++) {
    const float p[3] = {(c & 1) ? maxs.x : mins.x, (c & 2) ? maxs.y : mins.y,
                        (c & 4) ? maxs.z : mins.z};
    const float q[3] = {p[0] - o.x, p[1] - o.y, p[2] - o.z};
    float d = 0;
    for (int k = 0; k < 3; k++) d += k == axis ? 0 : q[k] * q[k];
    r2 = std::max(r2, d);
  }
  const float r = std::sqrt(r2);
  HurtBox h{{o.x - r, o.y - r, o.z - r}, {o.x + r, o.y + r, o.z + r}, false};
  if (axis == 0) h.mins.x = mins.x, h.maxs.x = maxs.x;
  if (axis == 1) h.mins.y = mins.y, h.maxs.y = maxs.y;
  if (axis == 2) h.mins.z = mins.z, h.maxs.z = maxs.z;
  return h;
}

}  // namespace ge::shooterbots
