// THE PICTURE ON A MODEL OF OUR OWN (a player figure, own_figure.hpp; an item, own_items.hpp;
// a weapon, own_weapons.hpp): read
// from the model's file with each texel's mark in its alpha, and halved again and again for a model
// so far off that a pixel covers many texels: drawn from the whole picture it would sparkle as it
// moves.
//
// - **The marks** (render/morph.hpp's, kept here without the renderer): alpha 255 is plain, 254
//   glowing, 64 + step the shirt's colour and 128 + step the pants', step 0 the ramp's darkest; 0
//   where no triangle reads the texel.
//
// ge:summary A model of our own's picture: its texels' marks, and its halved copies by distance
// ge:keywords own-picture marked_picture own_picture_step glow dye marks halved mip far sparkle
// ge:keywords smaller_pictures texels_over
// ge:skill classic assets
// ge:test tests/classic_own_figure_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "assets/image.hpp"
#include "morph/model.hpp"

namespace ge::classic {

// A texel's mark (render/morph.hpp's values).
inline constexpr uint8_t kOwnPlain = 0, kOwnGlow = 1, kOwnShirt = 0x40, kOwnPants = 0x80;

struct OwnPicture {
  assets::Image image;         // sRGB; alpha 255
  std::vector<uint8_t> marks;  // one a texel
};
inline constexpr size_t kOwnSmaller = 3;  // the halved copies kept

struct MarkedPicture {
  OwnPicture whole;
  std::array<OwnPicture, kOwnSmaller> smaller;
};

// The file's picture with its marks taken out of its alpha, and its halved copies.
MarkedPicture marked_picture(const assets::Image& in);
// `whole` halved again and again; `used` says which texels a triangle reads (one byte a texel).
std::array<OwnPicture, kOwnSmaller> smaller_pictures(const OwnPicture& whole,
                                                     std::vector<uint8_t> used);
// How many of `picture`'s texels a metre of `m`'s skin takes in `frame`, on the whole.
double texels_over(const morph::Model& m, size_t frame, const assets::Image& picture,
                   double units_a_metre);

// Which picture a model is drawn from where a metre of it covers `px_a_metre` pixels: 0 the whole
// one, 1 to kOwnSmaller the halved ones, the one with about a texel a pixel (a little finer).
int own_picture_step(double texels_a_metre, double px_a_metre);

}  // namespace ge::classic
