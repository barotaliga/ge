// Sprites with sides: the side an eye sees, the picture shown for it, the check for missing ones
// and a palette picture coloured through a table.
//
// ge:summary Sprites with sides: the side picked, its picture shown, gaps found, numbers coloured
// ge:keywords render sprite sides side heading turn mirrored gap palette table recolour
// ge:skill render
// ge:test tests/render_sprite_set_test.cpp
#include "render/sprite_set.hpp"

#include <cmath>

#include "core/libm/libm.hpp"

namespace ge::render {

namespace {

constexpr double kTurn = 6.283185307179586;
constexpr double kUnits = 4294967296.0;  // a whole turn

}  // namespace

uint32_t turn_units(double rad) {
  const double turns = rad / kTurn;
  // A hair under a whole turn rounds up to 2^32, which is 0 again.
  return static_cast<uint32_t>(
      static_cast<uint64_t>(std::floor((turns - std::floor(turns)) * kUnits + 0.5)));
}

uint32_t half_side(uint32_t sides) { return sides < 2 ? 0 : 0x80000000u / sides; }

uint32_t sprite_side(uint32_t way, uint32_t sides, uint32_t lead) {
  return static_cast<uint32_t>((uint64_t{way + lead} * sides) >> 32);
}

uint32_t sprite_side(const double at[3], double heading, const double eye[3], uint32_t sides) {
  const double bearing = core::libm::atan2(eye[0] - at[0], eye[2] - at[2]);
  return sprite_side(turn_units(bearing - heading), sides, half_side(sides));
}

bool show_side(const SpriteSet& set, uint32_t frame, uint32_t side, SpriteDraw& draw) {
  if (frame >= set.frames.size()) return false;
  const SpriteView& v = set.frames[frame];
  if (side >= v.sides || side >= kMaxSides || v.side[side].picture == kNoPicture) return false;
  draw.frame = v.side[side].picture;
  draw.mirrored = v.side[side].mirrored;
  return true;
}

std::vector<SpriteGap> sprite_gaps(const SpriteSet& set, size_t pictures) {
  std::vector<SpriteGap> gaps;
  for (uint32_t f = 0; f < set.frames.size(); ++f) {
    const SpriteView& v = set.frames[f];
    if (v.sides != 1 && v.sides != 4 && v.sides != 8 && v.sides != 16) {
      gaps.push_back({f, kNoPicture});
      continue;
    }
    for (uint32_t s = 0; s < v.sides; ++s) {
      if (v.side[s].picture >= pictures) gaps.push_back({f, s});
    }
  }
  return gaps;
}

SpriteFrame colour_picture(uint32_t width, uint32_t height, std::span<const uint8_t> numbers,
                           std::span<const uint8_t> there, std::span<const uint8_t> palette,
                           std::span<const uint8_t> table, const float origin[2]) {
  const size_t texels = size_t{width} * height;
  if (numbers.size() != texels || (!there.empty() && there.size() != texels) ||
      palette.size() != 768 || (!table.empty() && table.size() != 256)) {
    return {};
  }
  SpriteFrame f;
  f.width = width;
  f.height = height;
  f.origin[0] = origin[0];
  f.origin[1] = origin[1];
  f.rgba.assign(texels * 4, 0);
  for (size_t i = 0; i < texels; ++i) {
    if (!there.empty() && there[i] == 0) continue;
    const size_t n = table.empty() ? numbers[i] : table[numbers[i]];
    for (size_t k = 0; k < 3; ++k) f.rgba[i * 4 + k] = palette[n * 3 + k];
    f.rgba[i * 4 + 3] = 255;
  }
  return f;
}

}  // namespace ge::render
