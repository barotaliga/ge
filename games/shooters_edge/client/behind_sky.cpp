// Quake II's things behind the sky left out (behind_sky.hpp).
//
// ge:summary The models and movers of a frame held to the map's sky screen
// ge:keywords behind-sky BehindSky models movers hidden
// ge:skill shooter render
// ge:test tests/brush_sky_screen_test.cpp
#include "shooters_edge/client/behind_sky.hpp"

#include <algorithm>
#include <cmath>

namespace shooters_edge::client {

namespace br = ge::brush;

namespace {
// A thing's box round its origin, map units: an item's or a standing figure's.
constexpr float kThingLow[3] = {-14, -14, -14}, kThingHigh[3] = {14, 14, 26};
// A place of the engine's (m, y up) in the map's units.
void map_place(const double at[3], float out[3]) {
  out[0] = static_cast<float>(at[0] / br::kUnitM);
  out[1] = static_cast<float>(at[2] / br::kUnitM);
  out[2] = static_cast<float>(at[1] / br::kUnitM);
}
constexpr double kBehindEyeM = 4;  // a thing this far behind the eye is in no picture
}  // namespace

void BehindSky::see(const br::Map& map, bool on) {
  if (screen_ == nullptr || &screen_->map() != &map) screen_ = std::make_unique<br::SkyScreen>(map);
  on_ = on && screen_->any();
}

bool BehindSky::hidden(const ge::render::FrameView& view, const float lo[3], const float hi[3]) {
  const float middle[3] = {(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2};
  double at[3];
  br::to_engine(middle, at);
  const double ahead = (at[0] - view.eye[0]) * std::sin(view.heading) +
                       (at[2] - view.eye[2]) * std::cos(view.heading);
  if (ahead < -kBehindEyeM && std::fabs(view.pitch) < 0.5) return false;
  float eye[3];
  map_place(view.eye, eye);
  return screen_->hides(eye, lo, hi);
}

const std::vector<ge::render::FogVolume>& BehindSky::fogs(
    const ge::render::FrameView& view, const std::vector<ge::render::FogVolume>& all) {
  if (screen_ == nullptr || !screen_->any() || all.empty()) return all;
  float eye[3];
  map_place(view.eye, eye);
  air_.clear();
  for (const ge::render::FogVolume& v : all) {
    // Its box along the world's axes, whichever way it is turned.
    const double c = std::fabs(std::cos(v.yaw)), s = std::fabs(std::sin(v.yaw));
    const double half[3] = {c * v.half[0] + s * v.half[2], v.half[1],
                            s * v.half[0] + c * v.half[2]};
    double low[3], high[3];
    for (int k = 0; k < 3; ++k) low[k] = v.centre[k] - half[k], high[k] = v.centre[k] + half[k];
    float lo[3], hi[3];
    map_place(low, lo);
    map_place(high, hi);
    if (!screen_->hides_air(eye, lo, hi)) air_.push_back(v);
  }
  return air_.size() == all.size() ? all : air_;
}

std::span<const Placed> BehindSky::models(const ge::render::FrameView& view,
                                          std::span<const Placed> placed) {
  if (!on_) return placed;
  bool cut = false;
  for (size_t i = 0; i < placed.size(); ++i) {
    const Placed& p = placed[i];
    const float o[3] = {p.origin.x, p.origin.y, p.origin.z};
    float lo[3], hi[3];
    for (int k = 0; k < 3; ++k) lo[k] = o[k] + kThingLow[k], hi[k] = o[k] + kThingHigh[k];
    const bool gone = !p.cut && hidden(view, lo, hi);
    if (gone && !cut) {
      cut = true;
      kept_.assign(placed.begin(), placed.begin() + std::ptrdiff_t(i));
    } else if (cut && !gone) {
      kept_.push_back(p);
    }
  }
  return cut ? std::span<const Placed>(kept_) : placed;
}

void BehindSky::movers(const ge::render::FrameView& view, std::span<br::app::Mover> movers) {
  if (!on_) return;
  const br::Map& map = screen_->map();
  for (br::app::Mover& m : movers) {
    const bool turned = m.rotation[3] < 0.9999f;  // its box is another's then: left as it is
    if (m.hidden || turned || m.model == 0 || m.model >= map.models.size()) continue;
    const br::Model& box = map.models[m.model];
    float moved[3];
    map_place(m.offset, moved);
    float lo[3], hi[3];
    for (int k = 0; k < 3; ++k) lo[k] = box.mins[k] + moved[k], hi[k] = box.maxs[k] + moved[k];
    m.hidden = hidden(view, lo, hi);
  }
}

}  // namespace shooters_edge::client
