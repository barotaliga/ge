// A CREATURE'S SKELETON AS ITS MARKS GIVE IT: its parts (pelvis, chest, thigh, shin...), each a
// bone from one point to another in one pose of the creature's mesh, hung on its parent at its
// first point, with what kind of joint that is and what the part is made of (flesh, bare bone,
// machine, or gear it carries). Everything else (where the skin goes, how heavy a part is, how it
// falls) is worked out from these few points and the mesh (engine/ragdoll/physique.hpp).
//
// THE JOINT'S OWN AXES. A part's frame has y along its bone and x along the axis the joint above
// it bends round. Standing straight, every x is the body's right. A turn of + round the right
// takes a hanging arm forward, so an elbow and a hip flex by +, a knee, a spine and a neck by -.
// z is what is left: the axis the part swings sideways round. `flex` is the turn round x, `side`
// round z and `twist` round y, each held between two angles in degrees; a side is given for the
// body's left limb and mirrored for the right one.
//
// A joint's angles count from its NEUTRAL: for a body that stands like a man, a man's stance with
// the arms hanging (`Part::stance`, degrees from up round the right axis); for anything else the
// marked pose itself.
//
// ge:summary A creature's skeleton: named parts, joints with ranges, and what each is made of
// ge:keywords ragdoll skeleton part joint range flex twist hinge tissue flesh bone machine gear
// ge:keywords marks anatomy stance neutral knee elbow spine
// ge:skill assets
// ge:test tests/ragdoll_corpse_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "detail/vec.hpp"

namespace ge::ragdoll {

using detail::Vec3;

inline constexpr int32_t kMostParts = 28;

enum class PartKind : uint8_t {
  pelvis,  // the root
  belly,
  chest,
  neck,
  head,
  jaw,
  upper_arm,
  forearm,
  hand,
  thigh,
  shin,
  foot,
  toe,
  tail,      // also a tentacle, a trunk
  wing,
  body,      // a creature with no spine to speak of: a blob, a machine's hull
  limb,      // any other joint: ranges come from the marks
  gear,      // carried or worn: a gun, a shield
  kCount,
};
inline constexpr int32_t kPartKinds = static_cast<int32_t>(PartKind::kCount);

enum class Tissue : uint8_t {
  flesh,    // skin, fat and muscle round a bone: bleeds, twitches, tears ragged
  bone,     // bare bone or horn: no muscle, breaks clean
  machine,  // metal: heavy, stiff joints, breaks with no blood
  gear,     // not the creature at all: falls from it when its grip goes
  kCount,
};

// Degrees; `lo` <= 0 <= `hi` as a rule.
struct Range {
  double lo = 0, hi = 0;
};

// What a kind of part is by default.
struct KindDef {
  const char* name;
  Range flex, side, twist;
  double stance;    // degrees from up round the body's right: 0 up, 180 hanging, 270 forward
  double muscle;    // the most its joint's muscles turn it with, share of weight x height
  double strength;  // the blow its joint takes before it tears, body heights/s x body mass
  double loose;     // how freely the slack joint turns: 1 a hip; less is stiffer flesh
};
const KindDef& kind_def(PartKind kind);

struct Part {
  std::string name;
  int32_t parent = -1;
  PartKind kind = PartKind::body;
  Tissue tissue = Tissue::flesh;
  int32_t side = 0;     // +1 the body's left, -1 its right, 0 the middle
  Vec3 from, to;        // the bone in the marked pose; `from` is the joint to the parent
  double thick = 0;     // the part's radius round the bone; 0: measured off the mesh
  Range flex, side_way, twist;
  double stance = 0;
  bool as_marked = false;  // its neutral is the marked pose, not the stance
  double strength = 1;     // times the kind's
  std::vector<Vec3> pieces;  // loose pieces of the mesh that are all its own, by their middles
};

struct Skeleton {
  std::string name;
  std::string pose;    // the mesh's frame the points were marked in; empty: its first
  double height = 0;   // the mesh's height in that frame, in the marks' own units
  Vec3 forward{1, 0, 0};
  bool stands = true;  // a body that stands like a man (stances); false: the marked pose
  int32_t parts = 0;
  std::array<Part, kMostParts> part;

  int32_t find(std::string_view part_name) const;
  // Adds a part of `kind` with the kind's ranges and stance, and answers its index (-1: full).
  int32_t add(std::string_view part_name, int32_t parent, PartKind kind, int32_t side,
              const Vec3& from, const Vec3& to);
};

// The kind called `name`; kCount when there is none. The same for a tissue.
PartKind kind_named(std::string_view name);
Tissue tissue_named(std::string_view name);
const char* tissue_name(Tissue tissue);

}  // namespace ge::ragdoll
