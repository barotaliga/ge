// The stage's lookups and the turn between a file's axes and the engine's (stage.hpp).
//
// ge:summary A film's axes turned into the engine's and back; figures and clips by name
// ge:keywords movie stage axes to_engine to_file yaw_of degrees_of figure clip
// ge:skill movie
// ge:test tests/movie_plan_test.cpp
#include "movie/stage.hpp"

#include "core/math.hpp"

namespace ge::movie {

Vec3 to_engine(Axes axes, const Vec3& f) { return axes == Axes::z_up ? Vec3{f.x, f.z, f.y} : f; }
Vec3 to_file(Axes axes, const Vec3& e) { return axes == Axes::z_up ? Vec3{e.x, e.z, e.y} : e; }

double yaw_of(Axes axes, double degrees) {
  const double r = degrees * core::kPi / 180;
  return axes == Axes::z_up ? core::kPi / 2 - r : r;
}
double degrees_of(Axes axes, double yaw) {
  const double r = axes == Axes::z_up ? core::kPi / 2 - yaw : yaw;
  return core::angle_diff(0, r) * 180 / core::kPi;
}

int Figure::clip(std::string_view named) const {
  for (size_t i = 0; i < clips.size(); i++)
    if (clips[i].name == named) return static_cast<int>(i);
  return -1;
}

const Figure* Stage::figure(std::string_view named) const {
  for (const Figure& f : figures)
    if (f.name == named) return &f;
  return nullptr;
}

const Effect* Stage::effect(std::string_view named) const {
  for (const Effect& e : effects)
    if (e.name == named) return &e;
  return nullptr;
}

}  // namespace ge::movie
