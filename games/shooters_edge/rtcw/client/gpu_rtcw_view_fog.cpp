// Return to Castle Wolfenstein's fog handed to the picture (gpu_rtcw_view_fog.hpp).
//
// ge:summary Return to Castle Wolfenstein's view fog as the classic picture's frame fog
// ge:keywords rtcw rtcw_view_fog rtcw_map_fogs rtcw_frame_fog distance-fog
// ge:skill render classic
// ge:test tests/rtcw_view_fog_test.cpp
#include "shooters_edge/rtcw/client/gpu_rtcw_view_fog.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <span>
#include <string>
#include <vector>

namespace shooters_edge::client {

namespace br = ge::brush;
namespace gc = ge::classic;

namespace {

void name(const br::FogVars& words, gc::RtcwNamedFog& out) {
  if (!words.set) return;
  out.set = true;
  out.by_distance = words.linear;
  out.value = words.value;
  std::copy_n(words.colour, 3, out.colour);
}

// The numbers of a key's text, those missing left as they were.
void numbers(const std::string& text, std::span<float> out) {
  const char* at = text.c_str();
  for (float& v : out) {
    char* end = nullptr;
    const float read = std::strtof(at, &end);
    if (end == at) return;
    v = read;
    at = end;
  }
}

constexpr float kSceneFar = 300;  // map units: a fogged scene's far distance when it names none

}  // namespace

RtcwMapFogs rtcw_map_fogs(const br::Map& map, const br::MaterialBook& book) {
  RtcwMapFogs out;
  std::vector<bool> read(map.textures.size(), false);
  for (const br::Surface& face : map.surfaces) {
    if (face.texture >= read.size() || read[face.texture]) continue;
    read[face.texture] = true;
    const br::Material* m = book.find(map.textures[face.texture].name);
    if (m == nullptr) continue;
    name(m->map_fog, out.air);
    name(m->water_fog, out.water);
    if (m->sky_fog.set) out.sky = m->sky_fog;
  }
  return out;
}

br::app::FrameFog rtcw_frame_fog(const gc::RtcwFog& air, const br::FogVars& sky,
                                 gc::RtcwRelease release) {
  br::app::FrameFog out;
  out.measure = release == gc::RtcwRelease::kSingle ? br::app::FogMeasure::from_eye
                                                    : br::app::FogMeasure::ahead;
  if (!air.on) return out;
  out.air.form = air.by_distance ? br::app::FogForm::linear : br::app::FogForm::exponential;
  std::copy_n(air.colour, 3, out.air.colour);
  out.air.start = air.start;
  out.air.end = air.end;
  out.air.density = air.density;
  out.sky = br::app::distance_fog(sky);
  return out;
}

br::app::SkyScene rtcw_sky_scene(const br::Map& map) {
  br::app::SkyScene out;
  for (const br::Entity& e : map.entities) {
    if (e.get("classname") != "props_skyportal") continue;
    out = {};
    out.on = true;
    numbers(e.get("origin"), out.eye);
    const std::string& colour = e.get("fogcolor");
    const std::string& near = e.get("fognear");
    const std::string& far = e.get("fogfar");
    if (colour.empty() && near.empty() && far.empty()) continue;
    float start = 0, end = kSceneFar;
    numbers(near, {&start, 1});
    numbers(far, {&end, 1});
    out.fog.start = std::trunc(start);
    out.fog.end = std::trunc(end);
    if (out.fog.start == 0 && out.fog.end == 0) continue;
    out.fog.form = br::app::FogForm::linear;
    numbers(colour, out.fog.colour);
  }
  return out;
}

}  // namespace shooters_edge::client
