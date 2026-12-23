// The gun range (genres/shooter/gun_range.hpp) on a gun made up here, whose numbers are known: a
// gun that fires as its row says has no fault; one that spreads twice as wide, fires slower, hits
// softer or leaves from the wrong side is named for exactly that; a missile is read by its line;
// a gun that never fires says so; and the range's map reads back with its wall where it says.
//
// ge:summary Tests: the gun range: a gun as its row, one twice as wide, slow, soft or off its side
// ge:keywords test gun-range spread rate-of-fire damage muzzle fault range_map
// ge:skill shooter testing
#include <memory>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "brush/trace.hpp"
#include "check.hpp"
#include "core/prng.hpp"
#include "shooter/gun_range.hpp"

namespace sh = ge::shooter;

namespace {

// Five pellets each 0.5 s, 100 thousandths either way, from 4 right and 6 below the eye, 4 each.
const sh::RangeGun kGun = {
    "Scatter", {45, 5, 0.5f, 4, -6, 100, 100, 57.7f, 57.7f, 20, 20}, "rules"};

struct Made {
  double wide = 0.1, gap = 0.5, right = 4;
  float damage = 20;
  bool missile = false, dead = false;
};

std::vector<std::string> faults(const Made& gun) {
  double now = 0, ready = 0;
  bool body = false;
  ge::core::Rng rng = ge::core::make_rng(5);
  sh::RangeHost host;
  host.wall = 1000;
  host.step_time = 0.01;
  host.arm = [&](int, bool near) {
    body = near;
    return true;
  };
  host.step = [&](bool held, sh::RangeStep& out) {
    now += 0.01;
    out.time = now;
    if (!held || gun.dead || now < ready - 1e-9) return;
    ready = now + gun.gap;
    if (body) out.damage = gun.damage;
    for (int i = 0; i < 5; i++) {
      // Looking along +x, right is -y.
      const auto across = static_cast<float>(ge::core::range(rng, -gun.wide, gun.wide));
      const auto up = static_cast<float>(ge::core::range(rng, -gun.wide, gun.wide));
      const sh::Vec3f from{8, -static_cast<float>(gun.right), -6}, way{1, -across, up};
      if (gun.missile)
        out.rounds.push_back({from, way * 600});
      else
        out.rounds.push_back({sh::mad(from, 992, way), {}});
    }
  };
  const sh::RangeRead read = sh::range_fire(host, 0);
  return sh::range_faults(kGun, read, host);
}

std::string all(const std::vector<std::string>& lines) {
  std::string out;
  for (const std::string& l : lines) out += l + "\n";
  return out;
}

}  // namespace

TEST(a_gun_that_fires_as_its_row_says_has_no_fault_by_marks_or_by_flight) {
  CHECK_MSG(faults({}).empty(), all(faults({})));
  Made thrown;
  thrown.missile = true;
  CHECK_MSG(faults(thrown).empty(), all(faults(thrown)));
}

TEST(each_fault_is_named_for_what_is_off) {
  Made wide;
  wide.wide = 0.2;
  const std::string said = all(faults(wide));
  CHECK_MSG(said.find("spread right") != std::string::npos, said);
  CHECK_MSG(said.find("farthest up") != std::string::npos, said);
  CHECK_MSG(said.find("seconds") == std::string::npos, said);
  Made slow;
  slow.gap = 0.6;
  CHECK_MSG(faults(slow).size() == 2, all(faults(slow)));  // the wait, and the rounds in the hold
  Made soft;
  soft.damage = 16;
  CHECK_MSG(faults(soft).size() == 1, all(faults(soft)));
  Made left;
  left.right = -30;
  CHECK_MSG(faults(left).size() == 1, all(faults(left)));
  Made dead;
  dead.dead = true;
  CHECK(all(faults(dead)) == "Scatter never fired\n");
}

TEST(the_ranges_map_has_its_wall_where_it_says_and_a_ledge_to_stand_on) {
  std::string error;
  const std::shared_ptr<const ge::brush::Map> map = sh::range_map(&error);
  CHECK_MSG(map != nullptr, error);
  if (map == nullptr) return;
  CHECK(map->entities.size() == 5);  // the world, and each start under both names
  ge::brush::BrushTracer tracer(*map);
  const float eye[3] = {0, 0, 46}, far[3] = {4000, 0, 46}, down[3] = {0, 0, -100};
  const float low[3] = {4000, 0, -700};
  const float point[3] = {};
  const auto along = [&](const float to[3]) {
    return tracer.trace(eye, to, point, point, 1);  // a solid
  };
  CHECK(along(far).fraction * 4000 > sh::kRangeWall - 1);
  CHECK(along(far).fraction * 4000 < sh::kRangeWall + 1);
  CHECK(along(low).fraction * 4000 > sh::kRangeWall - 1);  // nothing under the line
  CHECK(along(down).fraction < 0.5f);
}
