// The camera behind the player: view_behind.hpp.
//
// ge:summary The camera behind the player: back along the look, short of walls and movers
// ge:keywords view_behind behind-mover cam_chase third-person
// ge:skill shooter camera
// ge:test tests/shooters_edge_q2_session_test.cpp
#include "shooters_edge/client/view/view_behind.hpp"

#include <algorithm>
#include <cmath>

#include "bsp/map.hpp"
#include "shooter/hull.hpp"

namespace shooters_edge::client {

namespace {

constexpr double kDeg = 3.14159265358979323846 / 180;

}  // namespace

double view_behind(ge::render::FrameView& view, double units, double angle_deg,
                   const ge::shooter::BrushModel* world, std::span<const BehindMover> movers,
                   double up) {
  if (!(units > 0)) return 0;
  constexpr double kWallGap = 4;  // units the camera keeps off a wall
  const double unit = ge::bsp::kUnitM;
  if (up > 0) {  // raised first, short of a ceiling (map units: z up, the engine's y)
    double lift = up;
    if (world != nullptr && world->hulls[0].nodes != nullptr && world->hulls[0].planes != nullptr) {
      const ge::shooter::Vec3f from{float(view.eye[0] / unit), float(view.eye[2] / unit),
                                    float(view.eye[1] / unit)};
      const ge::shooter::HullTrace tr = ge::shooter::trace_hull(
          world->hulls[0], from, {from.x, from.y, float(from.z + up + kWallGap)});
      if (tr.startsolid) return 0;
      if (tr.fraction < 1) lift = std::max(0.0, tr.fraction * (up + kWallGap) - kWallGap);
    }
    view.eye[1] += lift * unit;
  }
  const double heading = view.heading - angle_deg * kDeg;
  // Back along the way it looks (engine axes: heading clockwise from +z, pitch up positive).
  const double back[3] = {-std::sin(heading) * std::cos(view.pitch), -std::sin(view.pitch),
                          -std::cos(heading) * std::cos(view.pitch)};
  double reach = units;
  if (world != nullptr) {
    const ge::shooter::Hull& hull = world->hulls[0];
    if (hull.nodes != nullptr && hull.planes != nullptr) {
      // Map units: x, y the plan, z up (the engine's x, z and y).
      const ge::shooter::Vec3f from{float(view.eye[0] / unit), float(view.eye[2] / unit),
                                    float(view.eye[1] / unit)};
      const double far = units + kWallGap;
      const ge::shooter::Vec3f to{float(from.x + back[0] * far), float(from.y + back[2] * far),
                                  float(from.z + back[1] * far)};
      const ge::shooter::HullTrace tr = ge::shooter::trace_hull(hull, from, to);
      if (tr.startsolid) return 0;
      double fraction = tr.fraction;
      for (const BehindMover& m : movers) {  // a door or a platform where it stands
        if (m.model == nullptr) continue;
        const ge::shooter::Hull& mh = m.model->hulls[0];
        if (mh.nodes == nullptr || mh.planes == nullptr) continue;
        const ge::shooter::Vec3f off{float(m.offset[0]), float(m.offset[1]), float(m.offset[2])};
        const ge::shooter::HullTrace mt =
            ge::shooter::trace_hull(mh, {from.x - off.x, from.y - off.y, from.z - off.z},
                                    {to.x - off.x, to.y - off.y, to.z - off.z});
        if (mt.startsolid) continue;  // the eye inside it (riding it): it does not stop the camera
        fraction = std::min(fraction, double(mt.fraction));
      }
      if (fraction < 1) reach = std::max(0.0, fraction * far - kWallGap);
    }
  }
  for (int k = 0; k < 3; ++k) view.eye[k] += back[k] * reach * unit;
  view.heading = heading;
  return reach;
}

double own_figure_alpha(double behind) {
  if (!(behind > kOwnFigureUnits)) return 0;
  return std::min(1.0, (behind - kOwnFigureUnits) / (kOwnSolidUnits - kOwnFigureUnits));
}

}  // namespace shooters_edge::client
