// ge:summary Searchlights' camera paths read, their beams traced, and beams and discs as meshes
// ge:keywords rtcw searchlight spotlight beam RtcwBeamsDrawn lightBeam misc_spotlight client
// ge:skill render
// ge:test tests/rtcw_beams_test.cpp
#include "shooters_edge/rtcw/client/gpu_rtcw_beams.hpp"

#include <algorithm>

#include "core/libm/libm.hpp"
#include "shooters_edge/classic/content/search.hpp"
#include "shooters_edge/rtcw/client/gpu_rtcw_air.hpp"
#include "shooters_edge/rtcw/client/gpu_rtcw_hits.hpp"
#include "shooters_edge/rtcw/client/rtcw_mark.hpp"
#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"

namespace shooters_edge::client {

namespace {

namespace ba = ge::brush::app;
namespace gc = ge::classic;
namespace g3 = ge::gen3;

constexpr size_t kLamps = 8;
constexpr uint32_t kDiscPoints = 4096;

// Forward along `way`, level across.
g3::FigureAxes axes_along(const std::array<float, 3>& way, bool level) {
  constexpr double kDegrees = 57.29577951308232;
  const auto x = static_cast<double>(way[0]), y = static_cast<double>(way[1]);
  const float yaw = static_cast<float>(ge::core::libm::atan2(y, x) * kDegrees);
  const double flat = std::sqrt(x * x + y * y);
  const float pitch =
      static_cast<float>(-ge::core::libm::atan2(static_cast<double>(way[2]), flat) * kDegrees);
  const float angles[3] = {level ? 0 : pitch, yaw, 0};
  return g3::figure_axes(angles);
}

}  // namespace

void RtcwBeamsDrawn::read(const ThingsRead& r, gc::RtcwRelease release) {
  beam_material_ = ba::add_entity_material(*r.scene, *r.book, *r.pictures, "lightBeam");
  disc_material_ = ba::add_entity_material(*r.scene, *r.book, *r.pictures, "spotLight");
  // A body passes through the light.
  shot_ = gc::rtcw_mask_shot(release == gc::RtcwRelease::kSingle) & ~gc::kRtcwBody;
  for (const ge::brush::Entity& e : r.map->entities) {
    if (e.get("classname") != "misc_spotlight" || e.get("target").empty()) continue;
    std::vector<uint8_t> store;
    const std::span<const uint8_t> file =
        gc::content::find_file(*r.files, gc::rtcw_camera_file(e.get("target")), store);
    gc::RtcwCameraPath path;
    std::string why;
    // A name that is no path's leaves the lamp to its aim.
    if (gc::rtcw_camera_read({reinterpret_cast<const char*>(file.data()), file.size()}, path, why))
      paths_.insert_or_assign(e.get("target"), std::move(path));
  }
}

ba::MeshRoom RtcwBeamsDrawn::room() {
  constexpr auto kSheets = static_cast<uint32_t>(kLamps * kRtcwBeamSheets);
  return {2, kSheets * 4 + kDiscPoints, kSheets * 6 + kDiscPoints * 3, 0};
}

void RtcwBeamsDrawn::step(const RtcwScene& scene, const ge::brush::Map& map,
                          ge::brush::BrushTracer& tracer, const RtcwGlowEye& eye) {
  lamps_.clear(), beams_.clear(), discs_.clear(), lights_.clear(), glares_.clear();
  for (const RtcwSceneBeam& told : scene.beams) {
    if (lamps_.size() == kLamps) break;
    int32_t& since = since_.try_emplace(told.entity, scene.time_ms).first->second;
    if (since > scene.time_ms) since = scene.time_ms;
    const auto path = paths_.find(told.path);
    const RtcwBeamWay aim = rtcw_beam_way(told, path == paths_.end() ? nullptr : &path->second,
                                          since, scene.time_ms);
    if (!aim.points) continue;
    Lamp& lamp = lamps_.emplace_back();
    std::copy_n(told.origin, 3, lamp.origin);
    lamp.broken = told.broken_ms >= 0;
    lamp.head = axes_along(aim.way, false), lamp.foot = axes_along(aim.way, true);
    if (lamp.broken) continue;

    constexpr float kPoint[3] = {};
    float end[3];
    for (size_t i = 0; i < 3; ++i) end[i] = told.origin[i] + kRtcwBeamTraced * aim.way[i];
    const ge::brush::Trace met = tracer.trace(told.origin, end, kPoint, kPoint, shot_);
    const bool struck = met.fraction < 1;
    const RtcwBeam& beam =
        beams_.emplace_back(rtcw_beam_of(told, aim, struck ? kRtcwBeamTraced * met.fraction : -1));

    RtcwSceneGlow& glare = glares_.emplace_back(RtcwSceneGlow{
        .entity = told.entity, .colour = {255, 255, 255}, .size = rtcw_beam_dazzle(beam, eye)});
    std::ranges::copy(beam.from, glare.origin);
    if (!struck) continue;
    RtcwTrailLight& light = lights_.emplace_back();
    std::ranges::copy(beam.hit, light.at);
    std::fill_n(light.colour, 3, 0.3f);
    light.reach = 2 * beam.disc;
    Disc disc;
    float at[3];
    std::ranges::copy(beam.at, at);
    for (size_t i = 0; i < 3; ++i) disc.way[i] = -aim.way[i];
    if (cut_rtcw_mark(map, at, disc.way, 0, beam.disc, &disc.cut) > 0)
      discs_.push_back(std::move(disc));
  }
}

void RtcwBeamsDrawn::add_discs(g3::MeshList& list) const {
  if (disc_material_ == g3::kNoMaterial) return;
  size_t points = 0, corners = 0, shown = 0;
  for (; shown < discs_.size(); ++shown) {
    if (points + discs_[shown].cut.points.size() > kDiscPoints) break;
    points += discs_[shown].cut.points.size();
    corners += rtcw_cut_corners(discs_[shown].cut);
  }
  if (points == 0) return;
  ba::PlacedMesh mesh;
  mesh.material = disc_material_;
  const g3::MeshList::Open open =
      list.add(mesh, static_cast<uint32_t>(points), static_cast<uint32_t>(corners));
  uint32_t vertex = 0;
  size_t corner = 0;
  constexpr uint8_t kPale[4] = {255, 255, 255, 76};
  for (const Disc& d : std::span(discs_).first(shown))
    put_rtcw_cut(open, d.cut, d.way, kPale, &vertex, &corner);
}

void RtcwBeamsDrawn::add(g3::MeshList& list, const RtcwGlowEye& eye) {
  sheets_.clear();
  for (const RtcwBeam& beam : beams_) rtcw_beam_sheets(beam, eye, &sheets_);
  if (sheets_.empty() || beam_material_ == g3::kNoMaterial) return;
  ba::PlacedMesh mesh;
  mesh.material = beam_material_;
  mesh.shown = 1;
  const auto count = static_cast<uint32_t>(sheets_.size());
  const g3::MeshList::Open open = list.add(mesh, count * 4, count * 6);
  for (size_t n = 0; n < count; ++n) {
    const RtcwBeamSheet& s = sheets_[n];
    put_rtcw_flat(open, n * 4, s.corners, eye);
    for (size_t v = 0; v < 4; ++v) {
      ba::SceneVertex& to = open.vertices[n * 4 + v];
      std::copy_n(s.st[v], 2, to.st);
      std::fill_n(to.rgba, 3, s.grey);
      to.rgba[3] = s.strength[v];
    }
  }
}

}  // namespace shooters_edge::client
