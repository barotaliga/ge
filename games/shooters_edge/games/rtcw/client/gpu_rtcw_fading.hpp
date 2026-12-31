// THINGS THAT THIN OUT BEFORE THEY GO, whatever they are made of: a bit of debris or of a body
// lies a while, then darkens and lets what is behind it through until nothing is left. How much is
// left, its two shares and the picture it then wears are the engine's (detail/thinning.hpp); here
// that picture becomes a material of the map's scene, told the shares by the thing's own colour.
//
//   RtcwFading fading;
//   g3::ModelLook thin = fading.look_of(r, lod);   // at load: a model's own surfaces
//   uint32_t row = fading.row_of(r, name);         // or one material's name
//   on.look = &thin;                               // each frame,
//   on.colour = rtcw_fading_colour(shares);        // the piece's law, at rtcw_piece_left
//
// ge:summary Materials that let debris and body pieces thin out, made from the pictures they wear
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_fading fade-out debris gib piece
// ge:keywords blend material
// ge:keywords client
// ge:skill render
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "detail/thinning.hpp"
#include "gen3/app/model_meshes.hpp"
#include "gen3/lod_model.hpp"
#include "morph/skin_file.hpp"
#include "shooters_edge/client/world/world_things.hpp"

namespace shooters_edge::client {

// A thing's own colour as its fading material reads it: how much of what is behind it shows, and
// how much of its own light is gone.
using RtcwFadingColour = std::array<uint8_t, 4>;
RtcwFadingColour rtcw_fading_colour(const ge::detail::ThinShares& shares);

class RtcwFading {
 public:
  // `kNoMaterial` where the material shows no picture of a file.
  uint32_t row_of(const ThingsRead& r, std::string_view material);
  ge::gen3::ModelLook look_of(const ThingsRead& r, const ge::gen3::LodModel& model,
                              const ge::morph::SkinFile* skin = nullptr);

 private:
  std::vector<uint32_t> rows_of(const ThingsRead& r, std::span<const std::string> materials);
  int32_t picture(std::string_view name);
  uint32_t skin(const ThingsRead& r, int32_t picture);

  std::vector<std::string> pictures_;
  std::map<int32_t, uint32_t> made_;  // by picture: its material's row
};

}  // namespace shooters_edge::client
