// The kinds' table: how far each joint of a body bends, how strong its muscles are and what tears
// it, and a skeleton's own small lookups. The ranges are a living adult's passive ranges, cut a
// little short because a limp body whose joints reach their last degree looks broken.
//
// ge:summary Each kind of joint's ranges, muscle and strength; a skeleton's parts by name
// ge:keywords ragdoll skeleton kind_def range table muscle strength flex twist find add
// ge:skill assets
// ge:test tests/ragdoll_corpse_test.cpp
#include "ragdoll/skeleton.hpp"

namespace ge::ragdoll {

namespace {

constexpr std::array<KindDef, kPartKinds> kKinds{{
    // name        flex          side         twist      stance muscle strength loose
    {"pelvis", {0, 0}, {0, 0}, {0, 0}, 0, 0, 1, 1},
    {"belly", {-38, 14}, {-16, 16}, {-14, 14}, 0, 0.20, 9.0, 0.5},
    {"chest", {-32, 14}, {-14, 14}, {-20, 20}, 0, 0.20, 10.0, 0.5},
    {"neck", {-32, 32}, {-24, 24}, {-34, 34}, 0, 0.03, 4.0, 0.8},
    {"head", {-28, 26}, {-20, 20}, {-34, 34}, 0, 0.03, 3.4, 0.8},
    {"jaw", {-4, 24}, {-3, 3}, {-3, 3}, 0, 0.005, 2.0, 0.7},
    {"upper_arm", {-52, 165}, {-28, 115}, {-60, 60}, 180, 0.050, 2.6, 1},
    {"forearm", {2, 142}, {-3, 3}, {-65, 65}, 180, 0.035, 2.0, 1},
    {"hand", {-62, 62}, {-22, 22}, {-8, 8}, 180, 0.010, 1.3, 0.8},
    {"thigh", {-18, 112}, {-22, 44}, {-34, 34}, 180, 0.17, 4.2, 1},
    {"shin", {-140, -2}, {-3, 3}, {-8, 8}, 180, 0.15, 3.0, 1},
    {"foot", {-42, 20}, {-28, 28}, {-10, 10}, 270, 0.07, 1.9, 0.7},
    {"toe", {-20, 45}, {-4, 4}, {-4, 4}, 270, 0.01, 1.2, 0.7},
    {"tail", {-34, 34}, {-34, 34}, {-12, 12}, 90, 0.02, 1.8, 0.8},
    {"wing", {-60, 60}, {-60, 60}, {-25, 25}, 180, 0.04, 1.8, 1},
    {"body", {-15, 15}, {-15, 15}, {-15, 15}, 0, 0.1, 8.0, 0.5},
    {"limb", {-60, 60}, {-30, 30}, {-25, 25}, 180, 0.05, 2.4, 1},
    {"gear", {-50, 50}, {-50, 50}, {-50, 50}, 180, 0.01, 0.5, 1},
}};

constexpr std::array<const char*, static_cast<size_t>(Tissue::kCount)> kTissues{"flesh", "bone",
                                                                                "machine", "gear"};

}  // namespace

const KindDef& kind_def(PartKind kind) { return kKinds[static_cast<size_t>(kind)]; }

PartKind kind_named(std::string_view name) {
  for (int32_t i = 0; i < kPartKinds; ++i)
    if (name == kKinds[static_cast<size_t>(i)].name) return static_cast<PartKind>(i);
  return PartKind::kCount;
}

Tissue tissue_named(std::string_view name) {
  for (size_t i = 0; i < kTissues.size(); ++i)
    if (name == kTissues[i]) return static_cast<Tissue>(i);
  return Tissue::kCount;
}

const char* tissue_name(Tissue tissue) {
  return tissue < Tissue::kCount ? kTissues[static_cast<size_t>(tissue)] : "?";
}

int32_t Skeleton::find(std::string_view part_name) const {
  for (int32_t i = 0; i < parts; ++i)
    if (part[static_cast<size_t>(i)].name == part_name) return i;
  return -1;
}

int32_t Skeleton::add(std::string_view part_name, int32_t parent, PartKind kind, int32_t side,
                      const Vec3& from, const Vec3& to) {
  if (parts >= kMostParts) return -1;
  const KindDef& k = kind_def(kind);
  Part& p = part[static_cast<size_t>(parts)];
  p = Part{};
  p.name = std::string(part_name);
  p.parent = parent;
  p.kind = kind;
  p.side = side;
  p.from = from;
  p.to = to;
  p.flex = k.flex;
  p.side_way = k.side;
  p.twist = k.twist;
  p.stance = k.stance;
  p.as_marked = !stands;
  p.tissue = kind == PartKind::gear ? Tissue::gear : Tissue::flesh;
  return parts++;
}

}  // namespace ge::ragdoll
