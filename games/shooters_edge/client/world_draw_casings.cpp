// THE GUNS' SPENT CASES IN THE WORLD'S FRAME (world_draw_internal.hpp): the cases thrown this frame
// (FxFrame::cases, world_fx_shells.cpp: solved whole as they left their guns) handed to the
// engine's ring (render/casings.hpp), which draws them from the clock alone; each lit as the place
// it comes to lie is, by the map's own light there and from its lamps.
//
// ge:summary The frame's spent cases handed to the engine's casings, lit where they come to lie
// ge:keywords shells casings prepare_world_casings spent-case brass hull late-pass floor-light
// ge:skill render shooter
// ge:test games/shooters_edge/labs/gpu_se_weapon_fx_lab.cpp
#include <algorithm>
#include <cmath>

#include "brush/light_probe.hpp"
#include "gpu/device.hpp"
#include "prof/zones.hpp"
#include "render/casings.hpp"
#include "shooters_edge/client/world_draw_internal.hpp"

namespace shooters_edge::client::detail::world_draw {

namespace gr = ge::render;

namespace {

constexpr double kRewindS = 1;  // a clock run back this far is another moment
constexpr float kLeastLight = 0.25f;
constexpr double kLieAboveM = 0.05;  // the light read this far over where a case lies
constexpr double kUp[3] = {0, 1, 0};
// The rooms' painted floors are several times darker than what they are painted as, and the living
// light is as much brighter to show them: brass and a red hull have their own true colours, and at
// all of that light they glowed on the floor they lay on.
constexpr float kLivingShare = 0.25f, kLeastLiving = 0.05f;

// The map's light on what is under `at` (engine metres); in the living light, on a thing that lies
// there (`lies`: as the floor takes it) or flies there (from all sides).
void light_under(WorldDraw& f, const double at[3], bool lies, float rgb[3]) {
  if (lit_living(f)) {
    living_light_at(f, at, lies ? kUp : nullptr, rgb);
    for (int k = 0; k < 3; ++k) rgb[k] *= kLivingShare;
    return;
  }
  const float p[3] = {float(at[0] / ge::brush::kUnitM), float(at[2] / ge::brush::kUnitM),
                      float(at[1] / ge::brush::kUnitM)};
  ge::brush::light_below(f.probe, f.scene.map, p, rgb);
}

void light_case(WorldDraw& f, gr::CasingFlight& flight) {
  double at[3], way[3];
  gr::casing_at(flight.record, 1e3, at, way);  // where it lies for good
  if (flight.landing_count > 0 && (flight.record.arc_count & gr::kCasingFalls) != 0)
    for (int k = 0; k < 3; ++k) at[k] = flight.landings[flight.landing_count - 1].at[k];
  at[1] += kLieAboveM;
  // The light there and where it was thrown, the brighter side kept: it is seen best as it leaves
  // the gun, and one thrown from a lit place into a dark corner is no black thing in the air.
  double thrown[3];
  gr::casing_at(flight.record, 0, thrown, way);
  float rgb[3] = {0.5f, 0.5f, 0.5f}, near[3] = {0.5f, 0.5f, 0.5f};
  if (f.has_map) {
    light_under(f, at, true, rgb);
    light_under(f, thrown, false, near);
    for (int k = 0; k < 3; ++k) rgb[k] = std::max(rgb[k], (rgb[k] + 2 * near[k]) / 3);
  }
  constexpr float kBrassColour[3] = {0.5f, 0.4f, 0.2f};
  const bool living = lit_living(f);
  for (int k = 0; k < 3; ++k) flight.record.light[k] = living ? rgb[k] : 2 * rgb[k];
  if (!living) as_faces_lit(f, kBrassColour, flight.record.light);
  // Never less than a figure is lit by at the least: a case is seen against walls lit from
  // elsewhere, and brass in the dark is a shape cut out of them.
  const float* lit = flight.record.light;
  const float least = living ? kLeastLiving : kLeastLight;
  const float lack = least - (0.2126f * lit[0] + 0.7152f * lit[1] + 0.0722f * lit[2]);
  if (lack > 0)
    for (float& c : flight.record.light) c += lack;
  float toward[3] = {0, 0, 0};
  lamps_from(f, at, kUp, toward);
  const double share = std::sqrt(double(toward[0]) * toward[0] + double(toward[1]) * toward[1] +
                                 double(toward[2]) * toward[2]);
  if (share < 0.35) return;  // no lamp to speak of: from above, as the flight was solved
  for (int k = 0; k < 3; ++k) flight.record.to[k] = float(toward[k] / share);
  flight.record.share = float(share);
}

}  // namespace

void prepare_world_casings(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                           const gr::FrameView& view) {
  if (f.cases_later) {
    if (fx.cases.empty()) return;
    GE_ZONE("load.casings");
    const bool in_load = d.loading;
    if (!in_load) ge::gpu::begin_load(d);
    gr::create_casings(d, f.pipelines, f.casings, f.layout, {.capacity = kCasesDrawn});
    f.pipelines.finish(d);  // a pipeline that fails is said by the set
    if (!in_load) ge::gpu::end_load(d);
    f.cases_later = false;
    gr::bind_casing_targets(d, f.casings, f.targets);
  }
  if (view.time_s < f.casings_at - kRewindS) gr::clear_casings(f.casings);
  f.casings_at = view.time_s;
  for (const FlownCase& c : fx.cases) {
    gr::CasingFlight lit = c.flight;
    light_case(f, lit);
    gr::keep_casing(f.casings, lit, c.born_s);
  }
  gr::prepare_casings(d, f.casings, view);
}

}  // namespace shooters_edge::client::detail::world_draw
