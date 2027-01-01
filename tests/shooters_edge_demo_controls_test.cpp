// The players' controls read off a demo with no window open: everyone of a recording of a whole
// match, each where his own view of it has him and in the order of the clock; the one player of a
// player's own recording; the map's things by the names people call them; a way between two places
// found and cut.
//
// ge:summary Tests every player's moments read off a demo, the items' names, a way found and cut
// ge:keywords demo-controls read_demo_controls find_controls cut_controls item-places
// ge:skill input shooter replay
#include "shooters_edge/client/demos/demo_controls.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/compile/compile.hpp"
#include "bsp/compile/plan.hpp"
#include "check.hpp"
#include "shooters_edge/cli/controls_ways.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/watched_row.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace {

namespace br = ge::bsp;
namespace cl = shooters_edge::client;
namespace gi = ge::input;

constexpr const char* kPlan = R"(
room hall z=0..320 box 0,0 1024,512
spawn 64,64,24 class=info_player_start
entity item_armorInv 800,256,24
entity item_health 160,400,24 spawnflags=2
light 512,256,200 300
)";
constexpr float kFloor = 24;  // where an origin stands on it
constexpr float kRun = 320;   // units a second

std::unique_ptr<cl::LoadedMap> hall() {
  br::mapc::Source src;
  std::string error;
  std::vector<uint8_t> bytes;
  br::mapc::CompileReport rep;
  CHECK_MSG(br::mapc::read_plan(kPlan, &src, &error), error);
  CHECK_MSG(br::mapc::compile_map(src, {}, &bytes, &rep, &error), error);
  return cl::map_from_bytes(bytes, "halls", error);
}

// Two players running through the hall, one along each wall way, and one who only watches.
std::vector<uint8_t> match() {
  cl::MatchScript m;
  m.frames = 60;
  for (int i = 0; i < 2; i++) {
    cl::MatchPlayer p;
    p.name = i == 0 ? "ranger" : "grunt";
    for (int f = 0; f < m.frames; f++) {
      const float along = kRun * m.frame_s * static_cast<float>(f);
      p.origins.push_back(i == 0 ? ge::shooter::Vec3f{64 + along, 256, kFloor}
                                 : ge::shooter::Vec3f{960 - along, 128, kFloor});
    }
    p.health.assign(static_cast<size_t>(m.frames), 100);
    p.yaw = i == 0 ? 0.0F : 180.0F;
    m.players.push_back(p);
  }
  cl::MatchPlayer watcher;
  watcher.name = "crowd";
  watcher.watcher = true;
  m.players.push_back(watcher);
  return cl::write_multiview_match(m);
}

cl::DemoMapOf on_hall() {
  return [](const cl::DemoState&, std::string&) { return hall(); };
}

gi::ControlsDemoReader reader(const std::vector<uint8_t>& bytes) {
  return {".mvd", [bytes](const std::string&, gi::ControlsDemo& demo,
                          const gi::ControlsMoment& moment, std::string& error) {
            return cl::read_demo_controls(bytes, on_hall(), demo, moment, error);
          }};
}

}  // namespace

TEST(every_player_of_a_match_recording_is_told_in_the_order_of_the_clock) {
  gi::ControlsDemo demo;
  std::string error;
  std::map<std::string, std::vector<gi::Watched>> all;
  double last = -1;
  CHECK_MSG(cl::read_demo_controls(
                match(), on_hall(), demo,
                [&](const gi::Watched& w) {
                  CHECK(!demo.start.fact("map").empty());  // the head comes first
                  CHECK_MSG(w.t >= last - 0.06,
                            std::to_string(w.t) + " after " + std::to_string(last));
                  last = w.t;
                  all[w.name].push_back(w);
                  return true;
                },
                error),
            error);
  CHECK(demo.start.fact("game") == "q1" && demo.start.fact("map") == "halls");
  CHECK_MSG(all.size() == 2, std::to_string(all.size()));  // the watcher is nobody
  for (const auto& [name, moments] : all) {
    CHECK_MSG(moments.size() > 50, name + " " + std::to_string(moments.size()));
    const gi::Watched &a = moments[5], &b = moments[45];
    const double way = (b.place.at[0] - a.place.at[0]) / (b.t - a.t);
    CHECK_MSG(std::fabs(std::fabs(way) - 320) < 8 && (way > 0) == (name == "ranger"),
              name + " " + std::to_string(way));
    // A match's recording tells no speed: it is read off where he was.
    CHECK_MSG(std::fabs(b.place.velocity[0] - way) < 20, std::to_string(b.place.velocity[0]));
  }
}

TEST(reading_stops_when_enough_was_read) {
  gi::ControlsDemo demo;
  std::string error;
  int told = 0;
  CHECK(cl::read_demo_controls(
      match(), on_hall(), demo, [&](const gi::Watched&) { return ++told < 3; }, error));
  CHECK(told == 3);
}

TEST(a_maps_things_go_by_the_names_people_call_them) {
  gi::ControlsDemo demo;
  std::string error;
  CHECK(cl::read_demo_controls(
      match(), on_hall(), demo, [](const gi::Watched&) { return false; }, error));
  CHECK_MSG(demo.places.size() == 2, std::to_string(demo.places.size()));
  CHECK(demo.places[0].first == "Red Armor" && demo.places[1].first == "Megahealth");
  CHECK(std::fabs(demo.places[0].second[0] - 800) < 1);
  CHECK(std::fabs(demo.places[0].second[2] - kFloor) < 1);
  // Each game's armours answer to their colours.
  for (const cl::ClientModule* const m : cl::client_modules()) {
    if (m->watched == nullptr || m->watched->item == nullptr) continue;
    CHECK_MSG(m->watched->item("item_nothing", 0).empty(), std::string(m->id));
    if (const std::string id = m->id; id == "q2" || id == "q3")
      CHECK(m->watched->item("item_armor_body", 0).find("red armor") != std::string::npos);
  }
}

TEST(a_way_between_two_places_is_found_and_cut) {
  const gi::ControlsDemoReader r = reader(match());
  std::vector<gi::ControlsStretch> found;
  std::string error;
  gi::ControlsSearch s;
  s.start = "160,256,24";
  s.end = "red armor";
  CHECK_MSG(gi::find_controls(r, "a.mvd", s, found, error), error);
  CHECK_MSG(found.size() == 1 && found[0].name == "ranger", std::to_string(found.size()));
  CHECK_MSG(std::fabs(found[0].to - found[0].from - 2) < 0.5,
            std::to_string(found[0].to - found[0].from));
  gi::ControlsCutResult cut;
  CHECK_MSG(gi::cut_controls(r, "a.mvd", {"ranger", found[0].from, found[0].to}, cut, error),
            error);
  CHECK(cut.name == "ranger" && cut.seconds > 1.5 && !cut.exact);
}

TEST(each_games_own_recording_is_read) {
  for (const cl::ClientModule* const m : cl::client_modules()) {
    if (m->watched == nullptr || m->sample_recording == nullptr) continue;
    gi::ControlsDemo demo;
    std::string error;
    int told = 0;
    const bool read = cl::read_demo_controls(
        m->sample_recording(), [](const cl::DemoState&, std::string&) { return nullptr; }, demo,
        [&](const gi::Watched& w) {
          CHECK(!w.name.empty());
          told++;
          return true;
        },
        error);
    CHECK_MSG(read && told > 5, std::string(m->id) + " " + std::to_string(told) + " " + error);
    CHECK(demo.start.fact("game") == std::string(m->id) && demo.places.empty());
  }
}

// A game whose matches are its own server's: its match's settings are the words its host line
// takes.
TEST(a_served_games_match_settings_are_on_its_host_line) {
  const cl::ClientModule* const q3 = cl::client_module("q3");
  if (q3 == nullptr || q3->watched == nullptr) return;
  cl::WatchedRow row = *q3->watched;
  row.rules = [](const cl::Demo&) { return std::string("g_gametype \"3\""); };
  cl::ClientModule m = *q3;
  m.watched = &row;
  cl::Demo d;
  d.state.module = &m;
  gi::ControlsStart s;
  cl::watched_facts(d, "", s);
  CHECK(s.fact("host") == "hostdedicated g_gametype \"3\"" && s.fact("rules").empty());
  d.state.module = q3;
  cl::watched_facts(d, "", s);
  CHECK(s.fact("host") == "hostdedicated");
}

// A game gives each player his own settings (a side, a class): what is told and cut of a player has
// his, whoever the recording showed first; one opened without picking a player has the shown one's.
TEST(the_match_settings_are_the_followed_players_own) {
  static cl::WatchedRow row;
  static cl::ClientModule m;
  m = *cl::client_module("q1");
  row = *m.watched;
  row.rules = [](const cl::Demo& d) { return "class " + std::to_string(d.track); };
  m.watched = &row;
  const cl::DemoMapOf ours = [](const cl::DemoState& s, std::string&) {
    const_cast<cl::DemoState&>(s).module = &m;
    return hall();
  };
  const gi::ControlsDemoReader r{
      ".mvd", [&](const std::string&, gi::ControlsDemo& demo, const gi::ControlsMoment& moment,
                  std::string& error) {
        return cl::read_demo_controls(
            match(), ours, demo,
            [&](const gi::Watched& w) {
              CHECK_MSG(demo.start.fact("rules") == "class " + std::to_string(w.player),
                        w.name + ": " + std::string(demo.start.fact("rules")));
              return moment(w);
            },
            error);
      }};
  for (const auto& [name, rules] :
       {std::pair{"ranger", "class 0"}, std::pair{"grunt", "class 1"}}) {
    gi::ControlsCutResult cut;
    std::string error;
    CHECK_MSG(gi::cut_controls(r, "a.mvd", {name, 0.5, 1.5}, cut, error), error);
    CHECK_MSG(cut.file.start.fact("rules") == rules, std::string(cut.file.start.fact("rules")));
  }

  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(match(), d, error), error);
  for (int i = 0; i < 10; i++) CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  d.state.module = &m;
  gi::ControlsStart s;
  cl::watched_facts(d, "", s);
  CHECK_MSG(s.fact("rules") == "class " + std::to_string(d.state.player), s.fact("rules").data());
  CHECK(d.track == -1);  // the view itself still rides nobody in particular
}

TEST(every_games_recordings_have_a_controls_reader) {
  const std::vector<std::string_view> all = shooters_edge::cli::controls_demo_endings();
  for (const std::string_view e :
       {".ged", ".qwd", ".dem", ".mvd2", ".dm_68", ".dm_60", ".dm_49", ".mvdz", ".gz"})
    CHECK_MSG(std::ranges::find(all, e) != all.end(), std::string(e));
}
