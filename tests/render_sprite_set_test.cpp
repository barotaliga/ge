// Sprites with sides (engine/render/sprite_set.hpp): the side an eye sees as it walks round a
// figure, at the exact angle one gives way to the next, whatever the heading; a mirrored side; a
// set's missing pictures told by frame and side; palette numbers coloured through a table.
//
// ge:summary Tests for sprites with sides: the side by angle, mirrors, gaps, recoloured pictures
// ge:keywords test sprite sides sprite_side half_side turn_units show_side sprite_gaps
// ge:keywords colour_picture mirrored recolour
// ge:skill render testing
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "core/libm/libm.hpp"
#include "render/sprite_set.hpp"

namespace {

using namespace ge::render;
namespace libm = ge::core::libm;
constexpr double kTau = 6.283185307179586;

}  // namespace

TEST(sides_go_round_by_the_figures_right_hand) {
  // Heading +z; its right hand is +x.
  const double at[3] = {10, 5, -4};
  const double front[3] = {10, 9, 0}, right[3] = {14, 0, -4}, back[3] = {10, 5, -9},
               left[3] = {2, 5, -4};
  CHECK(sprite_side(at, 0, front, 4) == 0);
  CHECK(sprite_side(at, 0, right, 4) == 1);
  CHECK(sprite_side(at, 0, back, 4) == 2);
  CHECK(sprite_side(at, 0, left, 4) == 3);
  CHECK(sprite_side(at, 0, left, 1) == 0);
}

TEST(a_side_is_centred_on_its_direction_at_any_heading) {
  const double at[3] = {3, 0, 7};
  for (uint32_t sides : {4u, 8u, 16u}) {
    for (double heading : {0.0, 1.1, -2.9, 40.0}) {
      for (uint32_t s = 0; s < sides; ++s) {
        for (double off : {-0.49, 0.0, 0.49}) {
          const double way = heading + (s + off) * kTau / sides;
          const double eye[3] = {at[0] + 6 * libm::sin(way), 2, at[2] + 6 * libm::cos(way)};
          const uint32_t seen = sprite_side(at, heading, eye, sides);
          CHECK_MSG(seen == s, std::to_string(sides) + " sides, side " + std::to_string(s) +
                                   " seen as " + std::to_string(seen));
        }
      }
    }
  }
}

TEST(one_side_gives_way_to_the_next_at_the_exact_unit) {
  const uint32_t lead = half_side(8);
  CHECK(lead == 0x10000000u);
  CHECK(sprite_side(0x0FFFFFFFu, 8, lead) == 0);
  CHECK(sprite_side(0x10000000u, 8, lead) == 1);
  CHECK(sprite_side(0xEFFFFFFFu, 8, lead) == 7);
  CHECK(sprite_side(0xF0000000u, 8, lead) == 0);
  // Another turn handed in: each side begins at its direction.
  CHECK(sprite_side(0x1FFFFFFFu, 8, 0) == 0 && sprite_side(0x20000000u, 8, 0) == 1);
  CHECK(turn_units(kTau / 4) == 0x40000000u && turn_units(-kTau / 4) == 0xC0000000u);
  CHECK(turn_units(-1e-15) == 0);
}

TEST(a_side_shows_its_picture_or_says_it_has_none) {
  SpriteSet set;
  set.frames.resize(1);
  set.frames[0].sides = 4;
  set.frames[0].side[0] = {5, false};
  set.frames[0].side[1] = {6, false};
  set.frames[0].side[3] = {6, true};
  SpriteDraw d;
  CHECK(show_side(set, 0, 1, d) && d.frame == 6 && !d.mirrored);
  CHECK(show_side(set, 0, 3, d) && d.frame == 6 && d.mirrored);
  CHECK(!show_side(set, 0, 2, d) && d.frame == 6 && d.mirrored);
  CHECK(!show_side(set, 0, 4, d) && !show_side(set, 1, 0, d));
}

TEST(the_check_names_each_frame_and_side_without_a_picture) {
  SpriteSet set;
  set.frames.resize(3);
  set.frames[0].side[0] = {0, false};
  set.frames[1].sides = 4;
  for (uint32_t s = 0; s < 4; ++s) set.frames[1].side[s] = {s, false};
  set.frames[1].side[2] = {};
  set.frames[2].sides = 5;
  std::vector<SpriteGap> gaps = sprite_gaps(set, 4);
  CHECK(gaps.size() == 2);
  CHECK(gaps[0].frame == 1 && gaps[0].side == 2);
  CHECK(gaps[1].frame == 2 && gaps[1].side == kNoPicture);
  gaps = sprite_gaps(set, 3);  // picture 3 is not there either
  CHECK(gaps.size() == 3 && gaps[1].frame == 1 && gaps[1].side == 3);
}

TEST(palette_numbers_are_coloured_through_the_table_with_their_holes) {
  std::vector<uint8_t> palette(768), table(256);
  for (size_t i = 0; i < 256; ++i) {
    table[i] = static_cast<uint8_t>(i);
    for (size_t k = 0; k < 3; ++k) palette[i * 3 + k] = static_cast<uint8_t>(i ^ (k * 85));
  }
  table[7] = 200;
  ge::vfs::HoledPicture p;
  p.picture.width = p.picture.height = 2;
  p.picture.indices = {7, 8, 0, 255};
  p.there = {1, 1, 0, 1};
  p.origin[0] = 1;
  p.origin[1] = 2;
  const SpriteFrame f = colour_picture(p, palette, table);
  CHECK(f.width == 2 && f.height == 2 && f.origin[1] == 2);
  CHECK(f.rgba[0] == 200 && f.rgba[1] == (200 ^ 85) && f.rgba[3] == 255);
  CHECK(f.rgba[4] == 8);
  CHECK(f.rgba[11] == 0);  // the hole
  CHECK(f.rgba[12] == 255 && f.rgba[15] == 255);
  const SpriteFrame n = number_frame(p);
  CHECK(n.numbers && n.rgba[0] == 7 && n.rgba[3] == 255 && n.rgba[11] == 0 && n.rgba[12] == 255);
  CHECK(n.origin[0] == 1 && n.origin[1] == 2);
  p.there.clear();
  CHECK(colour_picture(p, palette).rgba[0] == 7);
  p.picture.width = 3;
  CHECK(colour_picture(p, palette).rgba.empty() && number_frame(p).rgba.empty());
}
