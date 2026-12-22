// A LEVEL'S SEARCHLIGHTS AS MESHES: each lamp's sweep kept, its beam traced on the frame's map, the
// disc of light cut to what it strikes, and the light and the glare it gives.
//
// ge:summary Searchlights drawn: beams, the discs they throw, their light and their glare
// ge:keywords rtcw return-to-castle-wolfenstein searchlight spotlight beam RtcwBeamsDrawn client
// ge:skill render
// ge:test tests/rtcw_beams_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

#include "brush/mark_cut.hpp"
#include "brush/trace.hpp"
#include "gen3/app/model_meshes.hpp"
#include "shooters_edge/client/world_things.hpp"
#include "shooters_edge/rtcw/client/rtcw_scene.hpp"

namespace shooters_edge::client {

class RtcwBeamsDrawn {
 public:
  void read(const ThingsRead& r, ge::classic::RtcwRelease release);
  static ge::brush::app::MeshRoom room();
  void step(const RtcwScene& scene, const ge::brush::Map& map, ge::brush::BrushTracer& tracer,
            const RtcwGlowEye& eye);
  void add_discs(ge::gen3::MeshList& list) const;
  void add(ge::gen3::MeshList& list, const RtcwGlowEye& eye);

  std::span<const RtcwTrailLight> lights() const { return lights_; }
  // The frame's: one for each lamp that shines, sized 0 while no one looks into it.
  std::span<const RtcwSceneGlow> glares() const { return glares_; }
  uint32_t glare_material() const { return disc_material_; }

  struct Lamp {
    float origin[3] = {};
    bool broken = false;
    ge::gen3::FigureAxes head{}, foot{};  // the head tips, its foot only turns
  };
  std::span<const Lamp> lamps() const { return lamps_; }

 private:
  struct Disc {
    float way[3] = {};
    ge::brush::MarkCut cut;
  };
  std::map<std::string, ge::classic::RtcwCameraPath, std::less<>> paths_;
  std::unordered_map<int32_t, int32_t> since_;  // by entity: when it began to sweep
  uint32_t beam_material_ = 0, disc_material_ = 0;
  int32_t shot_ = 0;  // what stops a beam
  // The frame's.
  std::vector<Lamp> lamps_;
  std::vector<RtcwBeam> beams_;
  std::vector<Disc> discs_;
  std::vector<RtcwTrailLight> lights_;
  std::vector<RtcwSceneGlow> glares_;
  std::vector<RtcwBeamSheet> sheets_;
};

}  // namespace shooters_edge::client
