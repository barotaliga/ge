// Quake III Arena's wall marks and shadows as the classic picture's meshes: q3_marks.hpp.
//
// ge:summary Quake III's marks drawn: a mark's colour by age, the shadow's place, pieces kept
// ge:summary and laid out as fans
// ge:keywords q3 q3-marks stamp mark-colour shadow fan pieces
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_marks_test.cpp
#include "shooters_edge/games/q3/client/q3_marks.hpp"

#include <algorithm>
#include <cstdint>

#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;
namespace ca = ge::classic::app;
namespace ba = ge::bsp::app;
namespace br = ge::bsp;
using ge::shooter::Vec3f;

constexpr int32_t kFadeMs = 1000;  // the end of a mark's life, over which it goes
// The plasma's mark starts this bright against 255 (what is over full shows as full) and has
// cooled to black by its third second.
constexpr float kGlowAtFirst = 450, kGlowMs = 3000;
constexpr float kShadowReach = 128, kShadowHalf = 24;
constexpr float kShadowMins[3] = {-15, -15, 0}, kShadowMaxs[3] = {15, 15, 2};
constexpr uint32_t kShadowPoints = 1536;  // the most points a frame's shadows come to
constexpr uint32_t kMostCorners = 9;
constexpr float kWakeAbove = 32, kWakeBelow = 24, kWakeHalf = 32;
constexpr uint32_t kMostWakes = 64;

// A mark's row: the scene's kind of it, with the shadow where the scene has none and a
// stain after the last.
constexpr uint8_t kShadowRow = 0, kStainRow = 5, kWakeRow = 6;
constexpr const char* kMaterialOf[kQ3MarkRows] = {
    "markShadow",               // the shadow under a figure
    "gfx/damage/hole_lg_mrk",   // Q3Mark::hole
    "gfx/damage/bullet_mrk",    // Q3Mark::bullet
    "gfx/damage/burn_med_mrk",  // Q3Mark::burn
    "gfx/damage/plasma_mrk",    // Q3Mark::energy
    "bloodMark",                // a stain of blood
    "wake",                     // the ring round a figure wading
};

static_assert(int(Q3Mark::none) == 0 && int(Q3Mark::hole) == 1 && int(Q3Mark::bullet) == 2 &&
              int(Q3Mark::burn) == 3 && int(Q3Mark::energy) == 4);

// How much of a mark is left to see `age_ms` into its life, 0 to 255; -1: it is not alive.
int32_t ending_of(int32_t age_ms) {
  const int32_t left = kQ3MarkLifeMs - age_ms;
  if (age_ms < 0 || left < 0) return -1;
  return left < kFadeMs ? 255 * left / kFadeMs : 255;
}

br::MarkRules rules() {
  br::MarkRules r;
  r.bare_flags = uint32_t(gc::kQ3SurfNoImpact | gc::kQ3SurfNoMarks);
  r.bare_contents = gc::kQ3Fog;
  return r;
}

}  // namespace

std::array<uint8_t, 4> q3_mark_colour(Q3Mark kind, int32_t age_ms,
                                      const std::array<float, 3>& colour) {
  const int32_t ending = ending_of(age_ms);
  if (ending < 0) return {0, 0, 0, 0};
  int32_t bright = ending, solid = 255;
  if (kind == Q3Mark::energy) {
    bright = std::clamp(int32_t(kGlowAtFirst - kGlowAtFirst * (float(age_ms) / kGlowMs)), 0, 255);
    solid = ending;
  }
  return {uint8_t(colour[0] * float(bright)), uint8_t(colour[1] * float(bright)),
          uint8_t(colour[2] * float(bright)), uint8_t(solid)};
}

std::array<uint8_t, 4> q3_stain_colour(int32_t age_ms) {
  const int32_t ending = ending_of(age_ms);
  if (ending < 0) return {0, 0, 0, 0};
  return {255, 255, 255, uint8_t(ending)};
}

bool q3_shadow_under(br::BrushTracer& world, const Vec3f& origin, Q3Shadow* out) {
  const float from[3] = {origin.x, origin.y, origin.z};
  const float to[3] = {origin.x, origin.y, origin.z - kShadowReach};
  const br::Trace hit = world.trace(from, to, kShadowMins, kShadowMaxs, gc::kQ3MaskPlayerSolid);
  if (!(hit.fraction < 1) || hit.start_solid || hit.all_solid) return false;
  out->at = {hit.end[0], hit.end[1], hit.end[2]};
  out->facing = {hit.plane.n[0], hit.plane.n[1], hit.plane.n[2]};
  out->dark = 1 - hit.fraction;
  return true;
}

bool q3_wake_on(br::BrushTracer& world, const Vec3f& origin, Vec3f* at) {
  const float feet[3] = {origin.x, origin.y, origin.z - kWakeBelow};
  if ((world.contents(feet) & gc::kQ3MaskWater) == 0) return false;
  const float head[3] = {origin.x, origin.y, origin.z + kWakeAbove};
  if ((world.contents(head) & (gc::kQ3MaskWater | gc::kQ3Solid)) != 0) return false;
  const float point[3] = {0, 0, 0};
  const br::Trace down = world.trace(head, feet, point, point, gc::kQ3MaskWater);
  if (!(down.fraction < 1)) return false;
  *at = {down.end[0], down.end[1], down.end[2]};
  return true;
}

void Q3Marks::read(const ThingsRead& r) {
  for (size_t row = 0; row < kQ3MarkRows; ++row)
    materials_[row] = q3_material_of(r, kMaterialOf[row]);
}

Q3ThingSize Q3Marks::room() const {
  // A piece of n corners is a fan of n - 2 triangles.
  Q3ThingSize all{kQ3MarkRows, kQ3MarkPieces * kMostCorners,
                  kQ3MarkPieces * (kMostCorners - 2) * 3};
  all += {0, kShadowPoints + kMostWakes * 4, kShadowPoints * 3 + kMostWakes * 6};
  return all;
}

void Q3Marks::keep(const br::MarkCut& cut, const Piece& like) {
  const size_t more = cut.pieces.size();
  if (pieces_.size() + more > kQ3MarkPieces) {
    // The oldest make way.
    const size_t gone = std::min(pieces_.size(), pieces_.size() + more - kQ3MarkPieces);
    pieces_.erase(pieces_.begin(), pieces_.begin() + std::ptrdiff_t(gone));
  }
  for (const br::MarkPiece& from : cut.pieces) {
    Piece piece = like;
    piece.count = uint8_t(std::min(from.count, kMostCorners));
    std::copy_n(cut.points.begin() + from.first, piece.count, piece.points.begin());
    pieces_.push_back(piece);
  }
}

void Q3Marks::stamp(const br::Map& map, Q3Mark kind, const Vec3f& at, const Vec3f& facing,
                    float radius, float degrees, const std::array<float, 3>& colour,
                    int32_t now_ms) {
  if (kind == Q3Mark::none) return;
  press(map, uint8_t(kind), at, facing, radius, degrees, colour, now_ms);
}

void Q3Marks::stain(const br::Map& map, const Vec3f& at, const Vec3f& facing, float radius,
                    float degrees, int32_t now_ms) {
  press(map, kStainRow, at, facing, radius, degrees, {1, 1, 1}, now_ms);
}

void Q3Marks::press(const br::Map& map, uint8_t row, const Vec3f& at, const Vec3f& facing,
                    float radius, float degrees, const std::array<float, 3>& colour,
                    int32_t now_ms) {
  if (!(radius > 0)) return;
  const float place[3] = {at.x, at.y, at.z}, normal[3] = {facing.x, facing.y, facing.z};
  if (br::cut_mark(map, br::mark_square(place, normal, degrees, radius), rules(), &cut_) == 0) {
    return;
  }
  Piece like;
  like.born_ms = now_ms;
  like.row = row;
  like.colour = colour;
  like.facing = {facing.x, facing.y, facing.z};
  keep(cut_, like);
}

void Q3Marks::add(const br::Map& map, br::BrushTracer* world, int32_t now_ms,
                  std::span<const Stands> standing, Q3MarksShown shown, ca::Q3MeshList& list,
                  const ba::MeshRoom& most) {
  std::erase_if(pieces_, [&](const Piece& p) {
    return p.born_ms > now_ms || now_ms - p.born_ms > kQ3MarkLifeMs;
  });

  shadows_.clear();
  uint32_t points = 0, wakes = 0;
  for (const Stands& figure : standing) {
    Vec3f surface;
    if (shown.wakes && world != nullptr && wakes < kMostWakes &&
        q3_wake_on(*world, figure.origin, &surface)) {
      // Laid flat, its corners in turn round the square as the picture's corners go.
      constexpr float kCorner[4][2] = {{-1, -1}, {-1, 1}, {1, 1}, {1, -1}};
      Piece piece;
      piece.row = kWakeRow;
      piece.colour = {1, 1, 1};
      piece.facing = {0, 0, 1};
      piece.count = 4;
      for (size_t c = 0; c < 4; ++c) {
        br::MarkPoint& point = piece.points[c];
        point.pos[0] = surface.x + kCorner[c][0] * kWakeHalf;
        point.pos[1] = surface.y + kCorner[c][1] * kWakeHalf;
        point.pos[2] = surface.z;
        point.s = kCorner[c][0] > 0 ? 1.0f : 0.0f;
        point.t = kCorner[c][1] > 0 ? 1.0f : 0.0f;
      }
      shadows_.push_back(piece);
      wakes++;
    }
    if (!shown.shadows) continue;
    Q3Shadow shadow;
    if (world == nullptr || !q3_shadow_under(*world, figure.origin, &shadow)) continue;
    const float place[3] = {shadow.at.x, shadow.at.y, shadow.at.z};
    const float normal[3] = {shadow.facing.x, shadow.facing.y, shadow.facing.z};
    br::cut_mark(map, br::mark_square(place, normal, figure.yaw, kShadowHalf), rules(), &cut_);
    for (const br::MarkPiece& from : cut_.pieces) {
      if (points + from.count > kShadowPoints) break;
      Piece piece;
      piece.row = kShadowRow;
      piece.colour = {shadow.dark, shadow.dark, shadow.dark};
      piece.facing = {normal[0], normal[1], normal[2]};
      piece.count = uint8_t(std::min(from.count, kMostCorners));
      std::copy_n(cut_.points.begin() + from.first, piece.count, piece.points.begin());
      shadows_.push_back(piece);
      points += piece.count;
    }
  }

  // A kind's pieces as one mesh: each a fan about its first point.
  for (uint8_t row = 0; row < kQ3MarkRows; ++row) {
    const bool made_now = row == kShadowRow || row == kWakeRow;
    if (!made_now && !shown.marks) continue;
    const std::vector<Piece>& from = made_now ? shadows_ : pieces_;
    uint32_t vertices = 0, indices = 0;
    for (const Piece& p : from) {
      if (p.row != row) continue;
      vertices += p.count;
      indices += 3u * (p.count - 2u);
    }
    const ba::MeshRoom now = list.room();
    if (vertices == 0 || materials_[row] < 0 || now.meshes + 1 > most.meshes ||
        now.vertices + vertices > most.vertices || now.indices + indices > most.indices) {
      continue;
    }
    ba::PlacedMesh mesh;
    mesh.material = uint32_t(materials_[row]);
    const ca::Q3MeshList::Open open = list.add(mesh, vertices, indices);
    uint32_t v = 0, i = 0;
    for (const Piece& p : from) {
      if (p.row != row) continue;
      const std::array<uint8_t, 4> rgba =
          row == kWakeRow     ? std::array<uint8_t, 4>{255, 255, 255, 255}
          : row == kShadowRow ? q3_mark_colour(Q3Mark::hole, 0, p.colour)
          : row == kStainRow  ? q3_stain_colour(now_ms - p.born_ms)
                              : q3_mark_colour(Q3Mark(row), now_ms - p.born_ms, p.colour);
      for (uint32_t c = 0; c < p.count; ++c) {
        ba::SceneVertex& out = open.vertices[v + c];
        const br::MarkPoint& point = p.points[c];
        for (size_t k = 0; k < 3; ++k) {
          out.pos[k] = point.pos[k];
          out.nrm[k] = p.facing[k];
        }
        out.st[0] = point.s;
        out.st[1] = point.t;
        out.lm[0] = out.lm[1] = 0;
        std::copy(rgba.begin(), rgba.end(), out.rgba);
      }
      for (uint32_t c = 1; c + 1 < p.count; ++c) {
        open.indices[i++] = v;
        open.indices[i++] = v + c;
        open.indices[i++] = v + c + 1;
      }
      v += p.count;
    }
  }
}

}  // namespace shooters_edge::client
