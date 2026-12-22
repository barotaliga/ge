// THINGS THAT THIN OUT BEFORE THEY GO, whatever they are made of: a bit of debris or of a body
// lies a while, then darkens and lets what is behind it through until nothing is left. The material
// a thing wears cannot do that, so its picture is drawn by one of ours, told how much is left.
//
//   RtcwFading fading;
//   g3::ModelLook thin = fading.look_of(r, lod);   // at load: a model's own surfaces
//   uint32_t row = fading.row_of(r, name);         // or one material's name
//   on.look = &thin;                               // each frame,
//   on.colour = rtcw_fading_colour(left);          // `left` by rtcw_hits.hpp's rtcw_piece_left
//
// ge:summary Materials that let debris and body pieces thin out, made from the pictures they wear
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_fading fade-out debris gib piece
// ge:keywords blend material
// ge:keywords client
// ge:skill render
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

#include "gen3/app/model_meshes.hpp"
#include "gen3/lod_model.hpp"
#include "morph/skin_file.hpp"
#include "shooters_edge/client/world_things.hpp"

namespace shooters_edge::client {

// A thing's own colour as its fading material reads it: how much of what is behind it shows, and
// how much of its own light is gone (by the square, so it darkens as it thins).
using RtcwFadingColour = std::array<uint8_t, 4>;
RtcwFadingColour rtcw_fading_colour(float left);

class RtcwFading {
 public:
  // `kNoMaterial` where the material shows no picture of a file.
  uint32_t row_of(const ThingsRead& r, std::string_view material);
  ge::gen3::ModelLook look_of(const ThingsRead& r, const ge::gen3::LodModel& model,
                              const ge::morph::SkinFile* skin = nullptr);

 private:
  std::map<std::string, uint32_t, std::less<>> made_;  // by picture
};

}  // namespace shooters_edge::client
