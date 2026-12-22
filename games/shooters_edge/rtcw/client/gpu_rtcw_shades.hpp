// THE FRAME'S SHADES AND RIPPLES AS MESHES (rtcw_shade.hpp says where each lies and how dark):
// cut to the map afresh each frame, since the bodies over them move.
//
//   drawn.read(read);
//   drawn.begin();
//   drawn.step(body, tracer, map, eye);   // each body of the frame
//   drawn.add(list);                      // under everything that shines or smokes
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
#include "gen3/app/model_meshes.hpp"
#include "shooters_edge/client/world_things.hpp"
#include "shooters_edge/rtcw/client/rtcw_shade.hpp"

namespace shooters_edge::client {

class RtcwShadesDrawn {
 public:
  void read(const ThingsRead& r);
  static ge::brush::app::MeshRoom room();
  void begin();
  void step(const RtcwShadeBody& body, ge::brush::BrushTracer& tracer, const ge::brush::Map& map,
            const RtcwShadeEye& eye);
  void add(ge::gen3::MeshList& list) const;

 private:
  struct Cut {
    RtcwShade shade;
    ge::brush::MarkCut cut;
  };
  std::vector<Cut> cuts_;  // the first `used_` are the frame's
  size_t used_ = 0, points_ = 0;
  std::vector<RtcwShade> asked_;
  std::vector<std::array<float, 3>> ripples_;
  std::array<uint32_t, kRtcwShadeKinds> materials_{};
  uint32_t ripple_material_ = 0;
};

}  // namespace shooters_edge::client
