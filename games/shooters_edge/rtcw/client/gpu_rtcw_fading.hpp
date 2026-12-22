// THINGS THAT THIN OUT BEFORE THEY GO, whatever they are made of: a bit of debris or of a body lies
// a while, then darkens and lets what is behind it through until nothing is left. The material a
// thing wears cannot do that, so its picture is drawn by two of ours, one over the other: the first
// takes from what is behind it as much as the thing still covers, the second adds the thing's own
// lit picture, by the square of that (it darkens as it thins).
//
//   RtcwFadingLook look = fading.look_of(r, lod);     // at load: a model's own surfaces
//   RtcwFadingRows rows = fading.rows_of(r, name);    // one material's name
//   // each frame, `left` of it to be seen (rtcw_hits.hpp's rtcw_piece_left):
//   draw(look.under, rtcw_fading_cover(left)), draw(look.over, rtcw_fading_glow(left));
//
// ge:summary Materials that let debris and body pieces thin out: what is behind, then the picture
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_fading fade-out debris gib piece blend material
// ge:keywords client
// ge:skill render
#pragma once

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

struct RtcwFadingRows {
  uint32_t under = ge::gen3::kNoMaterial, over = ge::gen3::kNoMaterial;
};
struct RtcwFadingLook {
  ge::gen3::ModelLook under, over;
};

class RtcwFading {
 public:
  RtcwFadingRows rows_of(const ThingsRead& r, std::string_view material);
  RtcwFadingLook look_of(const ThingsRead& r, const ge::gen3::LodModel& model,
                         const ge::morph::SkinFile* skin = nullptr);

 private:
  std::map<std::string, RtcwFadingRows, std::less<>> made_;  // by picture
};

// The strength each of the two is drawn at with `left` (0 to 1) of the thing still there.
uint8_t rtcw_fading_cover(float left);
uint8_t rtcw_fading_glow(float left);

}  // namespace shooters_edge::client
