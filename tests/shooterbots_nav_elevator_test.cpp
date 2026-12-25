// Lifts that are no plats in the nav (bot/brain/nav_elevator.cpp): a train sent from floor to floor
// by a `trigger_elevator`'s buttons has a stop a floor and only the buttons inside its walls send
// its rider (mine2's great lift), and the floor of a car that is hollow in the middle is the deck
// round the hole, not its rails.
//
// ge:summary Tests: a train a trigger_elevator sends as an elevator, a hollow car's floor
// ge:keywords test nav elevator train_elevator trigger_elevator pathtarget find_car_floor deck rim
// ge:keywords hollow-car mine2 path_corner
// ge:skill shooterbots testing
#include <string>
#include <vector>

#include "bot/brain/entities.hpp"
#include "bot/brain/map_nav.hpp"
#include "check.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/map_spec.hpp"
#include "shooterbots/nav.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;

namespace {

sh::Brush solid_box(sh::Vec3f lo, sh::Vec3f hi) {
  sh::Brush b;
  b.contents = sh::kContentsSolid;
  b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
              {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
  return b;
}

std::string corner(const char* name, const char* origin) {
  return std::string("{\n\"classname\" \"path_corner\"\n\"targetname\" \"") + name +
         "\"\n\"origin\" \"" + origin + "\"\n}\n";
}

std::string button(const char* model, const char* to) {
  return std::string("{\n\"classname\" \"func_button\"\n\"model\" \"") + model +
         "\"\n\"target\" \"lift\"\n\"pathtarget\" \"" + to + "\"\n}\n";
}

// A car 128 wide (its deck's top at 16), an up and a down button on its wall at the lower floor and
// one far off that calls it; the upper corner at `top`.
struct Shaft {
  sh::ModelData world = sh::build_brush_model({solid_box({-512, -512, -64}, {512, 512, -32})});
  sh::ModelData car = sh::build_brush_model({solid_box({-64, -64, 0}, {64, 64, 16})});
  sh::ModelData up = sh::build_brush_model({solid_box({64, -8, 48}, {68, 8, 64})});
  sh::ModelData down = sh::build_brush_model({solid_box({64, -8, 448}, {68, 8, 464})});
  sh::ModelData call = sh::build_brush_model({solid_box({300, -8, 48}, {304, 8, 64})});
  sh::MapSpec spec;
  std::vector<sb::EntityBlock> blocks;
  explicit Shaft(const char* top) {
    for (const sh::ModelData* m : {&world, &car, &up, &down, &call})
      spec.models.push_back(m->model());
    const std::string text =
        "{\n\"classname\" \"worldspawn\"\n}\n"
        "{\n\"classname\" \"func_train\"\n\"model\" \"*1\"\n\"targetname\" \"car\"\n"
        "\"speed\" \"200\"\n}\n"
        "{\n\"classname\" \"trigger_elevator\"\n\"targetname\" \"lift\"\n\"target\" \"car\"\n}\n" +
        corner("low", "-64 -64 0") + corner("high", top) + button("*2", "high") +
        button("*3", "low") + button("*4", "low");
    std::string error;
    CHECK_MSG(sb::parse_entity_text(text.c_str(), blocks, error), error);
  }
  sb::NavMover mover() const {
    sb::NavMover m;
    m.ent = 9;
    m.model = &spec.models[1];
    m.absmin = spec.models[1].mins;
    m.absmax = spec.models[1].maxs;
    return m;
  }
};

}  // namespace

TEST(a_train_sent_by_an_elevators_buttons_has_a_stop_a_floor) {
  const Shaft shaft("-64 -64 400");
  sb::NavMover m = shaft.mover();
  CHECK(sb::train_elevator(m, shaft.blocks[1], shaft.blocks, shaft.spec));
  CHECK(m.stops.size() == 2 && m.stops[0].z == 0 && m.stops[1].z == 400 && m.speed == 200);
  CHECK_MSG(m.calls.size() == 2, "the button across the hall is one of its rider's");
  CHECK(m.calls[0].stop == 0 && m.calls[0].up);
  CHECK(m.calls[1].stop == 1 && !m.calls[1].up);
  // A train that runs along the hall between its floors is ridden as a train.
  const Shaft slant("200 -64 400");
  sb::NavMover along = slant.mover();
  CHECK(!sb::train_elevator(along, slant.blocks[1], slant.blocks, slant.spec));
  CHECK(along.stops.empty() && along.calls.empty());
}

TEST(the_floor_of_a_car_with_a_hole_in_its_middle_is_its_deck) {
  // A deck 96 wide round a shaft 128 across, a rail 20 high along the shaft.
  const auto rim = [](bool rails) {
    std::vector<sh::Brush> brushes = {
        solid_box({-160, -160, 0}, {160, -64, 16}), solid_box({-160, 64, 0}, {160, 160, 16}),
        solid_box({-160, -64, 0}, {-64, 64, 16}), solid_box({64, -64, 0}, {160, 64, 16})};
    if (rails) {
      brushes.push_back(solid_box({-68, -68, 16}, {68, -64, 36}));
      brushes.push_back(solid_box({-68, 64, 16}, {68, 68, 36}));
    }
    const sh::ModelData data = sh::build_brush_model(brushes);
    const sh::BrushModel model = data.model();
    sb::NavMover m;
    m.ent = 9;
    m.model = &model;
    m.absmin = model.mins;
    m.absmax = model.maxs;
    sb::find_car_floor(m);
    return m.absmax.z;
  };
  CHECK_MSG(rim(true) == 16, "the floor at " + std::to_string(rim(true)));
  CHECK(rim(false) == 16);
}
