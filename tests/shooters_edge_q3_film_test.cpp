// Tests: a Quake III Arena figure as a film directs it
// (games/shooters_edge/games/q3/client/q3_film.cpp): with a weapon he holds it up, and with
// nothing in his hands they hang; and a recording cut into a film knows every player seen in it,
// though the game gives them no model number.
//
// ge:summary Tests: a film's Quake III Arena figure poses by what is in his hands
// ge:keywords test q3 film q3_film_cast holds-nothing empty-hands torso pose read_footage no-model
// ge:skill shooter testing movie
// ge:test tests/shooters_edge_q3_film_test.cpp
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/movie/film_cast.hpp"
#include "shooters_edge/client/movie/movie_reel.hpp"
#include "shooters_edge/games/q3/client/q3_adapter.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play_internal.hpp"
#include "shooters_edge/games/q3/client/q3_demo_script.hpp"
#include "shooters_edge/games/q3/client/q3_film.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

// The torso's animation of somebody holding `held`, who fired `fired_s` ago (-1: never).
int torso(const cl::FilmCast& cast, const cl::FilmShot* held, double fired_s) {
  cl::FilmFigure sarge;
  sarge.name = "sarge";
  cl::FilmScene scene;
  cl::FilmBody b;
  b.figure = &sarge;
  b.held = held;
  b.legs = b.upper = gc::kQ3LegsIdle;
  b.fired_s = fired_s;
  b.fires = fired_s >= 0 ? 2 : 0;
  scene.bodies.push_back(b);
  cl::DemoState s;
  s.format = cl::DemoFormat::q3, s.module = &cl::q3_client_module;
  s.module_view = std::make_shared<cl::Q3DemoView>();
  cast.put(scene, s);
  const cl::Q3DemoView* const view = cl::q3_demo_view(s);
  if (view == nullptr || view->scene.figures.size() != 1) return -1;
  return view->scene.figures[0].pose.torso_anim;
}

TEST(empty_hands_hang_and_a_weapon_is_held_up) {
  cl::FilmCast cast;
  cl::q3_film_cast(cast);
  const cl::FilmShot* const rail = cast.shot("railgun");
  const cl::FilmShot* const fist = cast.shot("gauntlet");
  CHECK(rail != nullptr && cast.put != nullptr);
  if (rail == nullptr || cast.put == nullptr) return;
  CHECK(torso(cast, rail, -1) == gc::kQ3TorsoStand);
  CHECK(torso(cast, rail, 0.1) == gc::kQ3TorsoAttack);
  if (fist != nullptr) CHECK(torso(cast, fist, -1) == gc::kQ3TorsoStand2);
  // With nothing he stands as ever, and the film lets his arms down for him.
  CHECK(torso(cast, nullptr, -1) == gc::kQ3TorsoStand);
  CHECK(torso(cast, nullptr, 0.1) == gc::kQ3TorsoStand);
}

TEST(a_recording_gives_a_film_the_players_nobody_watched) {
  cl::Q3DemoScript script;
  script.seats = true;
  const std::vector<uint8_t> bytes = cl::write_q3_demo(script);
  const std::filesystem::path file =
      std::filesystem::temp_directory_path() / "ge_q3_film_footage_test.dm_68";
  std::ofstream(file, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  const cl::SearchPath files;
  const cl::ReelGame game{.files = &files, .id = "q3", .adapter = &cl::q3_adapter()};
  ge::movie::Footage footage;
  std::vector<int> slots;
  std::string error;
  CHECK_MSG(cl::read_footage(game, file.string(), footage, slots, error), error);
  std::error_code gone;
  std::filesystem::remove(file, gone);
  CHECK_MSG(slots == (std::vector<int>{0, 1}), std::to_string(slots.size()));
  for (const ge::movie::FootagePlayer& p : footage.players)
    CHECK(!p.name.empty() && p.frames.size() > 10);
}

}  // namespace
