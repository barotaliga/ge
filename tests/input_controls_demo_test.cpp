// Ways cut out of a demo and found in it (engine/input/controls_demo.hpp), over a demo of three
// players made here.
//
// ge:summary Tests: a player's stretch cut by name and time, ways from place to place, the refusals
// ge:keywords test controls-demo cut_controls find_controls stretch named-places
// ge:skill input testing
#include <cmath>
#include <string>

#include "check.hpp"
#include "input/controls_demo.hpp"

namespace gi = ge::input;

namespace {

// Fifi runs along x at 100 a second and is back at 0 every 10 seconds; Fido does at 200 every 5;
// Rex stands at 300 and dies at 4 s.
gi::ControlsDemoReader demo(bool commands = true) {
  return {".demo", [commands](const std::string& path, gi::ControlsDemo& d,
                              const gi::ControlsMoment& moment, std::string& error) {
            if (path != "a.demo") {
              error = "it is no demo";
              return false;
            }
            d.start.set_fact("map", "dm3");
            d.hands.degrees_a_count = {0.1, 0.1};
            d.places = {{"Quad Damage", {0, 0, 0}},
                        {"Red Armor", {400, 0, 0}},
                        {"Green Armor", {900, 0, 0}}};
            for (int i = 0; i <= 2000; i++) {
              const double t = i * 0.01;
              for (int p = 1; p <= 3; p++) {
                gi::Watched w;
                w.player = p;
                w.name = p == 1 ? "Fifi" : p == 2 ? "Fido" : "Rex";
                w.t = t;
                const double speed = p == 1 ? 100 : 200;
                w.place.at[0] = p == 3 ? 300 : std::fmod(speed * t, 1000);
                w.place.velocity[0] = p == 3 ? 0 : speed;
                w.at_once = w.place.at[0] < 1;
                w.dead = p == 3 && t > 4;
                w.has_commands = commands;
                if (commands) w.commands = {{.seconds = 0.01, .forward = 1, .also = {}}};
                if (!moment(w)) return true;
              }
            }
            return true;
          }};
}

}  // namespace

TEST(a_players_stretch_is_cut_by_name_and_time) {
  gi::ControlsCutResult r;
  std::string error;
  CHECK_MSG(gi::cut_controls(demo(), "a.demo", {"FIFI", 2, 4.5}, r, error), error);
  CHECK(r.exact && r.name == "Fifi" && r.ended.empty());
  CHECK(std::abs(r.seconds - 2.5) < 1e-6 && r.players.size() == 3);
  const auto start = r.file.start.place.value_or(gi::ControlsPlace{});
  CHECK(r.file.start.fact("map") == "dm3" && std::abs(start.at[0] - 200) < 1e-6);
  CHECK(r.file.frames.size() == 251);
  // A part of a name, a number, and one that ends early.
  CHECK(gi::cut_controls(demo(), "a.demo", {"fid", 1, 2}, r, error) && r.name == "Fido");
  CHECK(gi::cut_controls(demo(), "a.demo", {"3", 3, 6}, r, error));
  CHECK(r.name == "Rex" && !r.ended.empty() && r.seconds < 1.1);
}

TEST(what_cannot_be_cut_says_why) {
  gi::ControlsCutResult r;
  std::string error;
  const auto why = [&](const gi::ControlsCut& cut, bool commands = true) {
    CHECK(!gi::cut_controls(demo(commands), "a.demo", cut, r, error));
    return error;
  };
  CHECK(why({"fi", 1, 2}).find("1 Fifi, 2 Fido, 3 Rex") != std::string::npos);
  CHECK(why({"rex", 10, 12}).find("did not play") != std::string::npos);
  CHECK(why({"rex", 100, 120}).find("ends at 20.0") != std::string::npos);
  CHECK(why({"rex", 1, 2}, false).find("cannot work them out") != std::string::npos);
  CHECK(!gi::cut_controls(demo(), "b.demo", {"1", 1, 2}, r, error) && error == "it is no demo");
}

TEST(ways_from_place_to_place_come_quickest_first) {
  std::vector<gi::ControlsStretch> found;
  std::string error;
  CHECK_MSG(gi::find_controls(demo(), "a.demo", {.start = "quad", .end = "400,0,0", .player = {}},
                              found, error),
            error);
  CHECK(found.size() == 6 && found[0].name == "Fido" && found.back().name == "Fifi");
  CHECK(std::abs(found[0].to - found[0].from - 1.36) < 0.03 && found[0].speed == 200);
  CHECK(gi::find_controls(demo(), "a.demo",
                          {.start = "quad", .end = "red armor", .player = "fifi", .within = 2},
                          found, error));
  CHECK(found.empty());
  CHECK(!gi::find_controls(demo(), "a.demo", {.start = "quad", .end = "lava", .player = {}}, found,
                           error));
  CHECK_MSG(error.find("Green Armor, Quad Damage, Red Armor") != std::string::npos, error);
}
