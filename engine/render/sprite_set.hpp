// SPRITES WITH SIDES (docs/rendering.md § Sprites with sides): a figure made of flat pictures, a
// picture for each way it is seen from, as plain data any reader of a game's files fills.
//
// - THE SET (`SpriteSet`): a figure's frames (a step, a shot, a fall), each with one picture for
//   every way round (1 side) or 4, 8 or 16 of them (`SpriteView`). A side names a picture by its
//   number in the list handed to `create_sprites`, and may be another side's picture MIRRORED:
//   turned over about its origin, so the figure stands where it stood.
// - WHICH SIDE IS SEEN (`sprite_side`): side 0 is the figure's front (it faces the eye), and the
//   numbers go up as the eye walks round to the figure's RIGHT hand: of 4, side 1 is seen from its
//   right, 2 from behind, 3 from its left. A game whose files count the other way lays its
//   pictures in this order when it fills the set. The angle is a whole number of 2^32nds of a turn
//   (`turn_units`), so a game that keeps whole-number angles picks a side with no rounding.
// - WHERE ONE SIDE GIVES WAY TO THE NEXT (`lead`): how long before its own direction a side
//   begins. Half a side (`half_side`) centres every side on its direction.
// - THE CHECK (`sprite_gaps`): the frames and sides with no picture, so a reader tells the player
//   which of his files' pictures is missing instead of drawing nothing.
// - RECOLOURED (`colour_picture`): a picture of palette numbers made a full-colour frame, through a
//   table that maps numbers to others (a team's colour) when one is given.
//
// Everything here is a pure function of its inputs and asks for no GPU.
//
// ge:summary Sprites with sides: a figure's pictures by frame and side, the side seen, the gaps
// ge:keywords render sprite sides rotations angles eight-way mirrored flip figure set billboard
// ge:keywords sprite_side turn_units half_side sprite_gaps show_side colour_picture recolour
// ge:keywords translation team-colour palette
// ge:skill render
// ge:test tests/render_sprite_set_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "render/sprites.hpp"

namespace ge::render {

inline constexpr uint32_t kNoPicture = ~0u;
inline constexpr uint32_t kMaxSides = 16;

struct SpriteSide {
  uint32_t picture = kNoPicture;  // its number in the list given to create_sprites
  bool mirrored = false;          // turned over about its origin
};
struct SpriteView {
  uint32_t sides = 1;  // 1, 4, 8 or 16
  std::array<SpriteSide, kMaxSides> side{};
};
struct SpriteSet {
  std::vector<SpriteView> frames;
};

// An angle in 2^32nds of a turn, whole turns dropped.
uint32_t turn_units(double rad);
// Half of one of `sides` sides, in the same units.
uint32_t half_side(uint32_t sides);
// The side seen when the way from the figure to the eye lies `way` past the figure's heading
// (turn_units), each side beginning `lead` before its own direction.
uint32_t sprite_side(uint32_t way, uint32_t sides, uint32_t lead);
// The same from the world: the figure at `at` heading `heading` (rad, the world's convention), the
// eye at `eye`, every side centred on its direction. An eye straight above sees the side it would
// see from along +z.
uint32_t sprite_side(const double at[3], double heading, const double eye[3], uint32_t sides);

// `draw` set to show the set's `frame` from `side`: the picture and whether it is mirrored. False,
// the draw untouched, when the set has no such frame or the side no picture.
bool show_side(const SpriteSet& set, uint32_t frame, uint32_t side, SpriteDraw& draw);

// A side with no picture, or with a number past the `pictures` there are. A frame whose count of
// sides is not 1, 4, 8 or 16 is one gap with `side` kNoPicture.
struct SpriteGap {
  uint32_t frame = 0, side = 0;
};
std::vector<SpriteGap> sprite_gaps(const SpriteSet& set, size_t pictures);

// A picture of palette numbers, row by row from the top, in full colour. `there` says which texels
// are part of it (a byte each, 0 a hole; empty: all of them), `palette` holds 256 colours of red,
// green and blue, `table` maps each number to the one drawn for it (256 bytes; empty: itself).
// An empty frame when a list is not the size it must be.
SpriteFrame colour_picture(uint32_t width, uint32_t height, std::span<const uint8_t> numbers,
                           std::span<const uint8_t> there, std::span<const uint8_t> palette,
                           std::span<const uint8_t> table, const float origin[2]);

}  // namespace ge::render
