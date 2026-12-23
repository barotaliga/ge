// THE FRAME'S SHADES AND RIPPLES AS MESHES. The engine lays them (detail/shades.hpp, wading.hpp) by
// this game's numbers (rtcw_shade.hpp); here are the floor under a body, the cut to the map, made
// afresh each frame since the bodies move, and the materials.
//
//   drawn.read(read);
//   drawn.begin();
//   drawn.shade(body);                 // each body of the frame that may have a shade
//   drawn.wade(entity, at);            // and each that may stand in water
//   drawn.lay(tracer, map, eye, now_ms);
//   drawn.add(list);                   // under everything that shines or smokes
//
// ge:summary Shadows under Return to Castle Wolfenstein's bodies and waders' ripples, as meshes
// ge:keywords rtcw return-to-castle-wolfenstein shadow blob-shadow ripple wake client gpu
// ge:skill render
// ge:test tests/rtcw_shade_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "brush/mark_cut.hpp"
#include "brush/trace.hpp"
#include "detail/shades.hpp"
#include "detail/wading.hpp"
#include "gen3/app/model_meshes.hpp"
#include "shooters_edge/client/world_things.hpp"
#include "shooters_edge/rtcw/client/rtcw_shade.hpp"

namespace shooters_edge::client {

class RtcwShadesDrawn {
 public:
  void read(const ThingsRead& r);
  static ge::brush::app::MeshRoom room();
  void begin();
  void shade(const RtcwShadeBody& body) { bodies_.push_back(body); }
  void wade(int32_t entity, const std::array<float, 3>& at) {
    waders_.push_back(rtcw_wader(entity, at));
  }
  void lay(ge::brush::BrushTracer& tracer, const ge::brush::Map& map, const RtcwShadeEye& eye,
           int32_t now_ms);
  void add(ge::gen3::MeshList& list) const;

 private:
  using Parts = std::array<ge::detail::ShadePart, kRtcwShadeParts>;
  std::vector<RtcwShadeBody> bodies_;  // the frame's
  std::vector<Parts> parts_;
  std::vector<ge::detail::ShadeBody> casting_;
  ge::detail::ShadeLaw law_;
  ge::detail::Shades shades_;
  ge::brush::MarkCut cut_;
  std::vector<ge::detail::Wader> waders_;  // the frame's
  ge::detail::WadeLaw wade_law_ = rtcw_wade_law();
  ge::detail::WadeRings rings_;
  std::vector<ge::detail::WadeQuad> ripples_;
  std::array<uint32_t, 2> materials_{};  // a foot's, a body's
  uint32_t ripple_material_ = 0;
  ge::classic::RtcwRelease release_ = ge::classic::RtcwRelease::kSingle;
};

}  // namespace shooters_edge::client
