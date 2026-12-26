// THE FLOORS THAT SINK OR RISE OFF THE ENTITY TEXT (map_nav.cpp): which doors are lifts, which go
// down for good, which are called from on them, and whether a mover has a top to stand on.
//
// ge:summary The map nav's sinking floors: which doors are ridden as lifts, and who calls them
// ge:keywords map_nav_sinks sink_lift sinks_for_good called_lift called_from_top
// ge:keywords held_down room_on_top
// ge:skill shooterbots bots
// ge:test tests/shooterbots_map_nav_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "bot/brain/buttons.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/map_nav_parts.hpp"
#include "shooter/hull.hpp"
#include "shooter/map_spec.hpp"
#include "shooter/pmove.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace sh = ge::shooter;

bool room_on_top(const sh::Hull& points, sh::Vec3f mins, sh::Vec3f maxs) {
  constexpr float kHalf = 12, kGrid = 8, kUnder = 4;  // under half his box each way, units
  const float z = maxs.z - kUnder;
  const auto solid = [&](float x, float y) {
    return sh::point_contents(points, {x, y, z}) == sh::kContentsSolid;
  };
  const float x0 = mins.x + kHalf + 1, y0 = mins.y + kHalf + 1;
  const int across = static_cast<int>(std::floor((maxs.x - kHalf - 1 - x0) / kGrid));
  const int along = static_cast<int>(std::floor((maxs.y - kHalf - 1 - y0) / kGrid));
  for (int i = 0; i <= across; i++)
    for (int j = 0; j <= along; j++) {
      const float x = x0 + static_cast<float>(i) * kGrid, y = y0 + static_cast<float>(j) * kGrid;
      if (solid(x, y) && solid(x - kHalf, y - kHalf) && solid(x + kHalf, y - kHalf) &&
          solid(x - kHalf, y + kHalf) && solid(x + kHalf, y + kHalf))
        return true;
    }
  return false;
}

namespace map_nav_parts {

namespace {

constexpr float kSinkWide = 64;    // a sinking floor's top this wide one way is stood on, units
constexpr float kSinkDeep = 56;    // and its shorter way at least this: in a niche (bunk1's)
constexpr float kSinkNarrow = 48;  // or this narrow, when it is `kSinkLong` the other way
constexpr float kSinkLong = 96;
constexpr float kPressDmg = 50;  // a door's `dmg` this much or more: made to crush who is under it

// Whether model `m`'s top has room to stand on (`room_on_top`); a brush map's is taken at its box.
bool wide_top(const sh::MapSpec& spec, int m, const ModelBox& bm) {
  if (spec.brushes || m <= 0 || static_cast<size_t>(m) >= spec.models.size()) return true;
  return room_on_top(spec.models[static_cast<size_t>(m)].hulls[0], bm.mins, bm.maxs);
}

}  // namespace

size_t model_count(const ge::shooter::MapSpec& spec) {
  return spec.brushes ? spec.brushes->models.size() : spec.models.size();
}

bool start_open(const EntityBlock& b) {
  const char* sf = block_value(b, "spawnflags");
  return sf && (std::atoi(sf) & 1) != 0;
}

std::vector<LiftCar> rising_doors(const BotView& s, const sh::MapSpec& spec,
                                  ge::brush::BrushTracer* tracer,
                                  const std::vector<EntityBlock>& blocks) {
  constexpr float kLift = 128;  // a car's walls and what it goes up by, units
  std::vector<LiftCar> out;
  if (!spec.brushes || tracer == nullptr) return out;
  for (const EntityBlock& b : blocks) {
    const char* cn = block_value(b, "classname");
    const char* an = block_value(b, "angle");
    const char* model = block_value(b, "model");
    if (!cn || std::strcmp(cn, "func_door") != 0 || !an || std::atoi(an) != -1 || !model ||
        model[0] != '*' || start_open(b))
      continue;
    const int m = std::atoi(model + 1);
    if (m <= 0 || static_cast<size_t>(m) >= model_count(spec)) continue;
    const ModelBox bm = model_box(spec, m);
    const int e = edict_of(s, model);
    if (e < 0 || bm.maxs.z - bm.mins.z < kLift) continue;
    if (sh::length(s.sv.edicts[static_cast<size_t>(e)].origin) < 1)
      out.push_back({e, model_solid(spec, tracer, m, {})});
  }
  return out;
}

sh::Vec3f door_open_place(const EntityBlock& b, sh::Vec3f lo, sh::Vec3f hi, sh::Vec3f at,
                          float spread) {
  if (!start_open(b) || sh::length(at) >= 1) return at;
  return door_fired_move(b, lo, hi + sh::Vec3f{spread, spread, spread}) * -1.f;
}

bool sink_lift(const sh::MapSpec& spec, const EntityBlock& b, const ModelBox& bm) {
  const char* an = block_value(b, "angle");
  const char* wt = block_value(b, "wait");
  if (block_value(b, "targetname") == nullptr || an == nullptr || start_open(b)) return false;
  const int angle = std::atoi(an);
  if (angle != -1 && angle != -2) return false;
  if (wt != nullptr && std::atof(wt) < 0) return false;
  const char* dmg = block_value(b, "dmg");
  if (dmg != nullptr && std::atof(dmg) >= kPressDmg) return false;  // e4m8's, over its floor pad
  const char* sf = block_value(b, "spawnflags");
  if (sf && (std::atoi(sf) & kDoorToggle) != 0) return false;  // stays where it went
  const float x = bm.maxs.x - bm.mins.x, y = bm.maxs.y - bm.mins.y;
  const bool wide = (std::max(x, y) >= kSinkWide && std::min(x, y) >= kSinkDeep) ||
                    (std::min(x, y) >= kSinkNarrow && std::max(x, y) >= kSinkLong);
  const char* model = block_value(b, "model");
  return wide && (model == nullptr || wide_top(spec, std::atoi(model + 1), bm));
}

bool sinks_for_good(const EntityBlock& b, const ModelBox& bm) {
  const char* cn = block_value(b, "classname");
  const char* an = block_value(b, "angle");
  const char* wt = block_value(b, "wait");
  return cn != nullptr && std::strcmp(cn, "func_door") == 0 && an != nullptr &&
         std::atoi(an) == -2 && wt != nullptr && std::atof(wt) < 0 && !start_open(b) &&
         block_value(b, "targetname") != nullptr && bm.maxs.x - bm.mins.x >= kSinkWide &&
         bm.maxs.y - bm.mins.y >= kSinkWide;
}

bool called_lift(const ge::shooter::MapSpec& spec, const std::vector<EntityBlock>& blocks,
                 const EntityBlock& b, const ModelBox& bm) {
  constexpr float kBeside = 16;  // a button this far outside the shaft's side is in its wall,
  // and one that waits before it calls leaves the time to walk on at this speed, units a second
  // (city3's to the upper hall, 36 off the car, a second and a half).
  constexpr float kWalkOn = 100;
  const char* cn = block_value(b, "classname");
  const char* name = block_value(b, "targetname");
  const char* an = block_value(b, "angle");
  const char* wt = block_value(b, "wait");
  if (cn == nullptr || std::strcmp(cn, "func_door") != 0 || name == nullptr || an == nullptr ||
      std::atoi(an) != -2 || !start_open(b) || (wt != nullptr && std::atof(wt) < 0) ||
      bm.maxs.x - bm.mins.x < kSinkWide || bm.maxs.y - bm.mins.y < kSinkWide)
    return false;
  const char* lp = block_value(b, "lip");
  const float way = bm.maxs.z - bm.mins.z - (lp ? static_cast<float>(std::atof(lp)) : 8.f);
  const float feet = bm.maxs.z - way;
  const auto fires = [&](const EntityBlock& t, const char* n) {
    const char* tg = block_value(t, "target");
    return tg != nullptr && std::strcmp(tg, n) == 0;
  };
  const auto in_shaft = [&](const EntityBlock& t) {
    const char* tc = block_value(t, "classname");
    const char* tm = block_value(t, "model");
    if (tc == nullptr || std::strcmp(tc, "func_button") != 0 || tm == nullptr || tm[0] != '*')
      return false;
    const int k = std::atoi(tm + 1);
    if (k <= 0 || static_cast<size_t>(k) >= model_count(spec)) return false;
    const ModelBox tb = model_box(spec, k);
    const char* late = block_value(t, "delay");
    const float near =
        kBeside + (late ? std::max(0.f, static_cast<float>(std::atof(late))) * kWalkOn : 0.f);
    return tb.maxs.x > bm.mins.x - near && tb.mins.x < bm.maxs.x + near &&
           tb.maxs.y > bm.mins.y - near && tb.mins.y < bm.maxs.y + near && tb.maxs.z > feet &&
           tb.mins.z < feet + sh::kPlayerMaxs.z - sh::kPlayerMins.z;
  };
  // Or one a clock works (jail3's under the pyramid, up and down every 12 s): it comes by itself.
  const auto clock = [](const EntityBlock& t) {
    const char* tc = block_value(t, "classname");
    return tc != nullptr && std::strcmp(tc, "func_timer") == 0;
  };
  for (const EntityBlock& t : blocks) {
    if (!fires(t, name)) continue;
    if (in_shaft(t) || clock(t)) return true;
    const char* by = block_value(t, "targetname");
    for (const EntityBlock& u : blocks)
      if (by != nullptr && fires(u, by) && (in_shaft(u) || clock(u))) return true;
  }
  return false;
}

bool called_from_top(const ge::shooter::MapSpec& spec, const std::vector<EntityBlock>& blocks,
                     const EntityBlock& b, const ModelBox& bm, float way) {
  constexpr float kFloor = 32;  // a car's floor within this over its box's bottom, units
  const char* name = block_value(b, "targetname");
  if (name == nullptr) return false;
  const float zlo = bm.mins.z - way;
  const float reach =
      std::min(bm.maxs.z - way, zlo + kFloor) + (sh::kPlayerMaxs.z - sh::kPlayerMins.z);
  int callers = 0;
  for (const EntityBlock& t : blocks) {
    const char* tg = block_value(t, "target");
    if (tg == nullptr || std::strcmp(tg, name) != 0) continue;
    callers++;
    const char* cn = block_value(t, "classname");
    const char* tm = block_value(t, "model");
    if (cn == nullptr || tm == nullptr || tm[0] != '*' || block_value(t, "targetname") ||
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

bool call_field(const ge::shooter::MapSpec& spec, const std::vector<EntityBlock>& blocks,
                const EntityBlock& b, ModelBox& out) {
  constexpr int kNoTouch = 7;  // the flags of one shot at, or that monsters alone or nobody wakes
  const char* name = block_value(b, "targetname");
  for (const EntityBlock& t : blocks) {
    const char* tg = block_value(t, "target");
    const char* cn = block_value(t, "classname");
    const char* tm = block_value(t, "model");
    const char* flags = block_value(t, "spawnflags");
    if (name == nullptr || tg == nullptr || std::strcmp(tg, name) != 0 || cn == nullptr ||
        std::strcmp(cn, "trigger_multiple") != 0 || block_value(t, "targetname") ||
        block_value(t, "health") || (flags != nullptr && (std::atoi(flags) & kNoTouch) != 0) ||
        tm == nullptr || tm[0] != '*')
      continue;
    const int tk = std::atoi(tm + 1);
    if (tk <= 0 || static_cast<size_t>(tk) >= model_count(spec)) continue;
    out = model_box(spec, tk);
    return true;
  }
  return false;
}

bool held_down(const ge::shooter::MapSpec& spec, const std::vector<EntityBlock>& blocks,
               const EntityBlock& b, const ModelBox& bm, float way) {
  constexpr float kRim = 32;  // a field this far in from the car's sides still touches all on it
  constexpr double kDoorWait = 3, kFieldWait = 0.2;  // what each waits unless it says, seconds
  const char* name = block_value(b, "targetname");
  if (name == nullptr) return false;
  const auto waits = [](const EntityBlock& e, double usual) {
    const char* w = block_value(e, "wait");
    return w != nullptr && std::atof(w) != 0 ? std::atof(w) : usual;
  };
  const float feet = bm.maxs.z - way;
  for (const EntityBlock& t : blocks) {
    const char* tg = block_value(t, "target");
    const char* cn = block_value(t, "classname");
    const char* tm = block_value(t, "model");
    if (tg == nullptr || std::strcmp(tg, name) != 0 || cn == nullptr ||
        std::strcmp(cn, "trigger_multiple") != 0 || block_value(t, "targetname") ||
        block_value(t, "health") || tm == nullptr || tm[0] != '*')
      continue;
    const int tk = std::atoi(tm + 1);
    const double again = waits(t, kFieldWait);
    if (tk <= 0 || static_cast<size_t>(tk) >= model_count(spec) || again < 0 ||
        again >= waits(b, kDoorWait))
      continue;
    const ModelBox tb = model_box(spec, tk);
    if (tb.mins.x <= bm.mins.x + kRim && tb.maxs.x >= bm.maxs.x - kRim &&
        tb.mins.y <= bm.mins.y + kRim && tb.maxs.y >= bm.maxs.y - kRim &&
        tb.mins.z < feet + sh::kPlayerMaxs.z - sh::kPlayerMins.z && tb.maxs.z > feet)
      return true;
  }
  return false;
}

}  // namespace map_nav_parts

}  // namespace ge::shooterbots
