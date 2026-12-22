// A MARK CUT OUT OF A MAP'S SURFACES on the brush plugin's fixture map: a square in the middle
// of a floor comes back whole, flat on the floor, with the picture's coordinates across it; one
// at a wall's foot loses what the wall hides and bends onto the wall only when it faces it; a
// curved vault takes one; textures a game calls bare take none; and the limits hold.
//
// ge:summary Test: a square mark trimmed to a fixture map's floor, wall foot and vault
// ge:keywords test brush mark-cut cut_mark mark_square pieces area limits bare-flags
// ge:skill brush testing
#include <cmath>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "brush/mark_cut.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"

namespace br = ge::brush;

namespace {

br::Map fixture_map(br::Family family) {
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_bsp(br::sample_fixture(), family, &bytes, &error));
  CHECK(br::read_bsp(bytes, &map, &error));
  return map;
}

float dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

bool near(float got, float want, float within) { return std::fabs(got - want) <= within; }

// A convex piece's area, by the triangles of its fan.
float area_of(const br::MarkCut& cut, const br::MarkPiece& piece) {
  float area = 0;
  const br::MarkPoint& a = cut.points[piece.first];
  for (uint32_t i = 1; i + 1 < piece.count; ++i) {
    const br::MarkPoint& b = cut.points[piece.first + i];
    const br::MarkPoint& c = cut.points[piece.first + i + 1];
    const float ab[3] = {b.pos[0] - a.pos[0], b.pos[1] - a.pos[1], b.pos[2] - a.pos[2]};
    const float ac[3] = {c.pos[0] - a.pos[0], c.pos[1] - a.pos[1], c.pos[2] - a.pos[2]};
    const float n[3] = {ab[1] * ac[2] - ab[2] * ac[1], ab[2] * ac[0] - ab[0] * ac[2],
                        ab[0] * ac[1] - ab[1] * ac[0]};
    area += 0.5f * std::sqrt(dot(n, n));
  }
  return area;
}

float area_of(const br::MarkCut& cut) {
  float area = 0;
  for (const br::MarkPiece& piece : cut.pieces) area += area_of(cut, piece);
  return area;
}

// The middle of the hall's floor.
void hall_floor(float at[3]) {
  const br::Fixture fx = br::sample_fixture();
  const br::FixtureRoom& hall = fx.rooms[0];
  at[0] = 0.5f * float(hall.min[0] + hall.max[0]);
  at[1] = 0.5f * float(hall.min[1] + hall.max[1]);
  at[2] = float(hall.min[2]);
}

constexpr float kUp[3] = {0, 0, 1};

}  // namespace

TEST(a_square_has_unit_axes_square_to_its_normal_and_turns_about_it) {
  const float at[3] = {1, 2, 3};
  const float leaning[3] = {0.3f, -2, 0.5f};
  const br::MarkSquare sq = br::mark_square(at, leaning, 30, 8);
  CHECK(near(dot(sq.into, sq.into), 1.0f, 1e-5f));
  CHECK(near(dot(sq.across, sq.across), 1.0f, 1e-5f));
  CHECK(near(dot(sq.down, sq.down), 1.0f, 1e-5f));
  CHECK(near(dot(sq.into, sq.across), 0.0f, 1e-5f));
  CHECK(near(dot(sq.into, sq.down), 0.0f, 1e-5f));
  CHECK(near(dot(sq.across, sq.down), 0.0f, 1e-5f));
  CHECK(dot(sq.into, leaning) < 0);  // pressed against the normal
  CHECK(sq.half == 8);
  // A quarter turn puts one axis where the other was.
  const br::MarkSquare flat = br::mark_square(at, kUp, 0, 8);
  const br::MarkSquare turned = br::mark_square(at, kUp, 90, 8);
  CHECK(near(dot(turned.across, flat.down), -1.0f, 1e-5f));
  CHECK(near(dot(turned.down, flat.across), 1.0f, 1e-5f));
  // The picture's hand: with `across` to the right, `down` runs down and `into` away. On a
  // floor that is across to +y and down to +x.
  CHECK(near(flat.across[1], 1.0f, 1e-5f));
  CHECK(near(flat.down[0], 1.0f, 1e-5f));
  const float hand[3] = {sq.across[1] * sq.down[2] - sq.across[2] * sq.down[1],
                         sq.across[2] * sq.down[0] - sq.across[0] * sq.down[2],
                         sq.across[0] * sq.down[1] - sq.across[1] * sq.down[0]};
  CHECK(near(dot(hand, sq.into), 1.0f, 1e-5f));
  // No normal, no square.
  const float none[3] = {0, 0, 0};
  br::MarkCut cut;
  CHECK(br::cut_mark(fixture_map(br::Family::v46), br::mark_square(at, none, 0, 8), {}, &cut) == 0);
}

TEST(a_square_on_an_open_floor_comes_back_whole_and_flat) {
  for (const br::Family family : {br::Family::v46, br::Family::v29, br::Family::v38}) {
    const br::Map map = fixture_map(family);
    float at[3];
    hall_floor(at);
    const float half = 12;
    const br::MarkSquare sq = br::mark_square(at, kUp, 25, half);
    br::MarkCut cut;
    const uint32_t pieces = br::cut_mark(map, sq, {}, &cut);
    CHECK(pieces > 0);
    CHECK(pieces == cut.pieces.size());
    CHECK(near(area_of(cut), 4 * half * half, 0.05f));
    for (const br::MarkPiece& piece : cut.pieces) {
      CHECK(piece.count >= 3);
      for (uint32_t i = 0; i < piece.count; ++i) {
        const br::MarkPoint& p = cut.points[piece.first + i];
        CHECK(near(p.pos[2], at[2], 1e-3f));
        CHECK(p.s >= -1e-4f && p.s <= 1 + 1e-4f);
        CHECK(p.t >= -1e-4f && p.t <= 1 + 1e-4f);
        // The picture's coordinates are the point's place across the square.
        const float from[3] = {p.pos[0] - at[0], p.pos[1] - at[1], p.pos[2] - at[2]};
        CHECK(near(p.s, 0.5f + dot(from, sq.across) / (2 * half), 1e-4f));
        CHECK(near(p.t, 0.5f + dot(from, sq.down) / (2 * half), 1e-4f));
      }
    }
  }
}

TEST(a_wall_hides_part_of_a_floor_mark_and_takes_only_one_that_faces_it) {
  const br::Map map = fixture_map(br::Family::v46);
  const br::Fixture fx = br::sample_fixture();
  const br::FixtureRoom& hall = fx.rooms[0];
  // On the floor, 4 units out from the hall's low-x wall, away from its corners.
  const float at[3] = {float(hall.min[0]) + 4, 0.5f * float(hall.min[1] + hall.max[1]),
                       float(hall.min[2])};
  const float half = 12;
  br::MarkCut cut;
  CHECK(br::cut_mark(map, br::mark_square(at, kUp, 0, half), {}, &cut) > 0);
  // The floor ends at the wall: 16 of the square's 24 units are on it, and none of it stands up
  // the wall, which faces a quarter turn away.
  CHECK(near(area_of(cut), 16.0f * 24.0f, 0.5f));
  for (const br::MarkPoint& p : cut.points) CHECK(near(p.pos[2], at[2], 1e-3f));

  // The same place pressed in halfway between the floor's normal and the wall's: both take it.
  const float between[3] = {1, 0, 1};
  CHECK(br::cut_mark(map, br::mark_square(at, between, 0, half), {}, &cut) > 0);
  bool on_floor = false, up_the_wall = false;
  for (const br::MarkPoint& p : cut.points) {
    on_floor = on_floor || std::fabs(p.pos[2] - at[2]) < 1e-3f;
    up_the_wall = up_the_wall || p.pos[2] > at[2] + 1;
  }
  CHECK(on_floor);
  CHECK(up_the_wall);
  // A game that asks its faces to meet the mark more squarely gets neither.
  br::MarkRules strict;
  strict.flat_facing = 0.9f;
  CHECK(br::cut_mark(map, br::mark_square(at, between, 0, half), strict, &cut) == 0);
}

TEST(a_curved_vault_takes_a_mark) {
  br::Map map = fixture_map(br::Family::v46);
  CHECK(!map.patch_grids.empty());
  const uint32_t surface = map.patch_grids[0].surface;
  const br::Surface vault = map.surfaces[surface];
  CHECK(vault.kind == br::SurfaceKind::patch);
  // On a triangle from the vault's middle, pressed against that triangle's own facing.
  const uint32_t first = vault.first + (vault.count / 6) * 3;
  const br::Vertex& a = map.vertices[map.indices[first]];
  const br::Vertex& b = map.vertices[map.indices[first + 1]];
  const br::Vertex& c = map.vertices[map.indices[first + 2]];
  float at[3], ab[3], ac[3];
  for (int k = 0; k < 3; ++k) {
    at[k] = (a.pos[k] + b.pos[k] + c.pos[k]) / 3;
    ab[k] = b.pos[k] - a.pos[k];
    ac[k] = c.pos[k] - a.pos[k];
  }
  // A compiled map lists a patch in every leaf it passes through; the fixture's writer lists its
  // vault in none, so it is listed here in the leaf that holds the place, after the leaf's own.
  br::Leaf& leaf = map.leaves[br::leaf_at(map, at)];
  const auto listed = uint32_t(map.marks.size());
  for (uint32_t m = 0; m < leaf.marks; ++m) {
    const uint32_t own = map.marks[leaf.first_mark + m];
    map.marks.push_back(own);
  }
  map.marks.push_back(surface);
  leaf.first_mark = listed;
  leaf.marks += 1;
  const float facing[3] = {ab[1] * ac[2] - ab[2] * ac[1], ab[2] * ac[0] - ab[0] * ac[2],
                           ab[0] * ac[1] - ab[1] * ac[0]};
  const br::MarkSquare sq = br::mark_square(at, facing, 0, 16);
  br::MarkCut cut;
  CHECK(br::cut_mark(map, sq, {}, &cut) > 0);
  CHECK(area_of(cut) > 16.0f * 16.0f);  // more than a quarter of the square lies on it
  for (const br::MarkPoint& p : cut.points) {
    // Every point is inside the square's box.
    const float from[3] = {p.pos[0] - at[0], p.pos[1] - at[1], p.pos[2] - at[2]};
    CHECK(std::fabs(dot(from, sq.across)) <= sq.half + 1e-3f);
    CHECK(std::fabs(dot(from, sq.down)) <= sq.half + 1e-3f);
    CHECK(dot(from, sq.into) >= -sq.before - 1e-3f);
    CHECK(dot(from, sq.into) <= sq.behind + 1e-3f);
  }
}

TEST(a_bare_texture_takes_no_mark_and_the_limits_hold) {
  br::Map map = fixture_map(br::Family::v46);
  float at[3];
  hall_floor(at);
  const br::MarkSquare sq = br::mark_square(at, kUp, 0, 200);
  br::MarkCut cut;
  const uint32_t all = br::cut_mark(map, sq, {}, &cut);
  CHECK(all > 1);

  br::MarkRules few;
  few.most_pieces = 1;
  CHECK(br::cut_mark(map, sq, few, &cut) == 1);
  br::MarkRules small;
  small.most_points = 3;
  for (uint32_t n = br::cut_mark(map, sq, small, &cut), i = 0; i < n; ++i) {
    CHECK(cut.points.size() <= 3);
  }
  br::MarkRules none;
  none.most_surfaces = 0;
  CHECK(br::cut_mark(map, sq, none, &cut) == 0);

  // Surfaces that only share a leaf with the box do not use up the count.
  const br::MarkSquare dot = br::mark_square(at, kUp, 0, 1);
  br::MarkRules one;
  one.most_surfaces = 1;
  CHECK(br::cut_mark(map, dot, one, &cut) == br::cut_mark(map, dot, {}, &cut));
  CHECK(!cut.pieces.empty());

  // Every texture flagged, and the game's rules call that flag bare.
  for (br::Texture& tex : map.textures) tex.flags |= 0x20;
  br::MarkRules bare;
  bare.bare_flags = 0x20;
  CHECK(br::cut_mark(map, sq, bare, &cut) == 0);
  CHECK(cut.points.empty());
  bare.bare_flags = 0x40;
  CHECK(br::cut_mark(map, sq, bare, &cut) == all);
}
