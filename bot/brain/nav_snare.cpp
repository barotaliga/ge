// The places a map's own traps strike (map_nav.hpp `nav_snares`): the line a trap in a wall fires
// its nails down, and the plate that sends a crusher up or down where he stands on it. A person who
// knows the map walks round both while there is a way round, and crosses them when there is none:
// the links there are marked (`NavLink::snare`) and cost more (`NavJumper::snare_s`), never shut.
//
// ge:summary The links across a trap's line of fire or onto a crusher's plate marked, to walk round
// ge:keywords nav_snares snare trap trap_spikeshooter trap_shooter crusher plate line-of-fire e1m5
// ge:skill shooterbots bots
// ge:test tests/shooterbots_nav_snare_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "bot/brain/map_nav.hpp"
#include "bot/brain/map_nav_parts.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/hull.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;

constexpr float kLineRoom = 24;    // his box's half and a nail's width off the line, units
constexpr float kLineFar = 1024;   // the line is followed this far, units
constexpr float kPlateBeside = 7;  // a trap's plate is walked round this near its line, units
constexpr float kCrushDmg = 10;    // a mover that hurts this much where it blocks is a crusher
constexpr float kHalf = 16;        // his box about his origin: half its width,
constexpr float kFeet = 24;        // its feet under it
constexpr float kHead = 32;        // and its head over it, units

struct Box {
  sh::Vec3f lo, hi;
};

bool meet(const Box& a, const Box& b) {
  return a.lo.x <= b.hi.x && a.hi.x >= b.lo.x && a.lo.y <= b.hi.y && a.hi.y >= b.lo.y &&
         a.lo.z <= b.hi.z && a.hi.z >= b.lo.z;
}

float number(const EntityBlock& b, const char* key, float other) {
  const char* v = block_value(b, key);
  return v != nullptr ? static_cast<float>(std::atof(v)) : other;
}

// The way an entity faces or moves: its `angle`, -1 up and -2 down.
sh::Vec3f way_of(const EntityBlock& b) {
  const float angle = number(b, "angle", 0);
  if (angle == -1) return {0, 0, 1};
  if (angle == -2) return {0, 0, -1};
  const double yaw = static_cast<double>(angle) * (ge::core::kPi / 180);
  return {static_cast<float>(ge::core::libm::cos(yaw)),
          static_cast<float>(ge::core::libm::sin(yaw)), 0};
}

bool named(const EntityBlock& b, const char* key, const char* name) {
  const char* v = block_value(b, key);
  return v != nullptr && name != nullptr && std::strcmp(v, name) == 0;
}

// Brush model `b`'s box; false: it has none.
bool box_of(const EntityBlock& b, const sh::MapSpec& spec, Box& out) {
  const char* model = block_value(b, "model");
  if (model == nullptr || model[0] != '*') return false;
  const map_nav_parts::ModelBox m = map_nav_parts::model_box(spec, std::atoi(model + 1));
  out = {m.mins, m.maxs};
  return m.ok;
}

// The plates that fire `name` with `harm` coming to whoever stands on them, added to `out`: as much
// of each as lies within `beside` of it.
void plates_under(const std::vector<EntityBlock>& blocks, const sh::MapSpec& spec, const char* name,
                  const Box& harm, float beside, std::vector<Box>& out) {
  for (const EntityBlock& p : blocks) {
    Box plate;
    const char* pn = block_value(p, "classname");
    if (pn == nullptr || std::strncmp(pn, "trigger_", 8) != 0 || !named(p, "target", name) ||
        !box_of(p, spec, plate))
      continue;
    const Box stood{{plate.lo.x - kHalf, plate.lo.y - kHalf, plate.lo.z},
                    {plate.hi.x + kHalf, plate.hi.y + kHalf, plate.hi.z + kFeet + kHead}};
    if (!meet(harm, stood)) continue;
    plate.lo.x = std::max(plate.lo.x, harm.lo.x - beside);
    plate.lo.y = std::max(plate.lo.y, harm.lo.y - beside);
    plate.hi.x = std::min(plate.hi.x, harm.hi.x + beside);
    plate.hi.y = std::min(plate.hi.y, harm.hi.y + beside);
    out.push_back(plate);
  }
}

}  // namespace

std::vector<const char*> crusher_models(const std::vector<EntityBlock>& blocks) {
  std::vector<const char*> out;
  for (const EntityBlock& b : blocks) {
    const char* model = block_value(b, "model");
    const bool moves = named(b, "classname", "func_train") || named(b, "classname", "func_door");
    if (model != nullptr && moves && number(b, "dmg", 2) >= kCrushDmg) out.push_back(model);
  }
  return out;
}

int64_t nav_snares(const std::vector<EntityBlock>& blocks, const sh::MapSpec& spec,
                   const MoveWorld& world, NavGraph& g) {
  std::vector<Box> struck;  // where his box is in the way of one
  for (const EntityBlock& b : blocks) {
    const char* cn = block_value(b, "classname");
    if (cn == nullptr) continue;
    if (std::strcmp(cn, "trap_spikeshooter") == 0 || std::strcmp(cn, "trap_shooter") == 0) {
      const char* org = block_value(b, "origin");
      if (org == nullptr) continue;
      const sh::Vec3f from = map_nav_parts::origin_of(org), way = way_of(b);
      // The trap is set in the wall: its line starts at the wall's face.
      const sh::HullTrace tr =
          sh::point_trace(world, from + way * kLineRoom, from + way * kLineFar);
      const sh::Vec3f to = tr.startsolid ? from + way * kLineFar : tr.endpos;
      const Box line{
          {std::min(from.x, to.x) - 8, std::min(from.y, to.y) - 8, std::min(from.z, to.z)},
          {std::max(from.x, to.x) + 8, std::max(from.y, to.y) + 8, std::max(from.z, to.z)}};
      struck.push_back(line);
      // The plate that fires it at whoever steps there is walked round, by the line: a foot on the
      // edge of a small one is in it by the time the nail comes down. A strip the length of a
      // hall is walked along its side (e1m5's: down its middle he ran in the beam all the way).
      if (const char* fired_by = block_value(b, "targetname"))
        plates_under(blocks, spec, fired_by, line, kPlateBeside, struck);
      continue;
    }
    Box crusher;
    const char* name = block_value(b, "targetname");
    if (std::strcmp(cn, "func_door") != 0 || name == nullptr || number(b, "dmg", 2) < kCrushDmg ||
        !box_of(b, spec, crusher))
      continue;
    const sh::Vec3f way = way_of(b), size = crusher.hi - crusher.lo;
    const float far = std::fabs(way.x * size.x) + std::fabs(way.y * size.y) +
                      std::fabs(way.z * size.z) - number(b, "lip", 8);
    const sh::Vec3f moved = way * far;
    Box sweep{{std::min(crusher.lo.x, crusher.lo.x + moved.x),
               std::min(crusher.lo.y, crusher.lo.y + moved.y),
               std::min(crusher.lo.z, crusher.lo.z + moved.z)},
              {std::max(crusher.hi.x, crusher.hi.x + moved.x),
               std::max(crusher.hi.y, crusher.hi.y + moved.y),
               std::max(crusher.hi.z, crusher.hi.z + moved.z)}};
    plates_under(blocks, spec, name, sweep, 1e6f, struck);
  }
  if (struck.empty()) return 0;
  int64_t marked = 0;
  std::vector<uint8_t> at(g.nodes.size(), 0);
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const sh::Vec3f o = g.nodes[n].origin;
    const Box him{{o.x - kHalf, o.y - kHalf, o.z - kFeet}, {o.x + kHalf, o.y + kHalf, o.z + kHead}};
    at[n] = std::any_of(struck.begin(), struck.end(), [&](const Box& b) { return meet(him, b); });
  }
  for (NavLink& l : g.links) {
    l.snare = at[static_cast<size_t>(l.to)] != 0;
    marked += l.snare;
  }
  return marked;
}

}  // namespace ge::shooterbots
