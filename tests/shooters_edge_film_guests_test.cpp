// games/shooters_edge/client/movie/film_guests.hpp and client/figures/guest_model.hpp: another
// game's people in this game's film: a guest's model named with its game, its skin and what it
// holds; a guest stood as an entity of its own game, never in one of the window's player slots; its
// weapon in its hand; its rocket flown and burst as its own game's; names with and without the
// game.
//
// ge:summary Test: figures, weapons and rockets of one game in another game's film
// ge:keywords test movie guest cross-game film figure weapon rocket remix trailer
// ge:skill movie shooter testing
#include "shooters_edge/client/movie/film_guests.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "movie/script.hpp"
#include "shooters_edge/client/figures/guest_model.hpp"
#include "shooters_edge/client/movie/film_cast.hpp"
#include "shooters_edge/client/movie/movie_studio.hpp"

namespace cl = shooters_edge::client;
namespace gm = ge::movie;

namespace {

cl::DemoEffect burst(int count) {
  cl::DemoEffect e;
  e.kind = cl::DemoEffectKind::explosion;
  e.count = count;
  return e;
}

// The window's own game has a player and a rocket launcher; Quake II lends a player and his.
cl::ReadCast cast() {
  cl::ReadCast c;
  c.cast.figures = {
      {.name = "player", .model = "progs/player.mdl", .player = true},
      {.name = "quake2:player", .home = "q2", .model = "players/male/tris.md2", .player = true},
      {.name = "quake2:tank", .home = "q2", .model = "models/monsters/tank/tris.md2"}};
  const std::vector<cl::FilmClip> stand = {
      {.name = "stand", .first = 0, .count = 5, .loops = true}};
  c.cast.figures[1].limp = c.cast.figures[1].gibs = true;
  c.cast.guests = {{.home = "q2", .pieces = [](const cl::FilmFigure&, uint32_t) {
                      return std::vector<cl::FilmPiece>{{.model = "models/objects/gibs/skull.md2"}};
                    }}};
  c.clips = {stand, stand, stand};
  c.cast.shots = {
      {.name = "rocketlauncher", .missile = "progs/missile.mdl", .speed = 500, .lands = burst(1)},
      {.name = "quake2:rocketlauncher",
       .home = "q2",
       .carried = "#w_rlauncher.md2",
       .missile = "models/objects/rocket/tris.md2",
       .speed = 650,
       .lands = burst(2)}};
  return c;
}

void plan_of(const cl::ReadCast& c, gm::Plan& plan,
             const std::string& does = "  bo fires at ann\n  wait 3\n",
             const std::string& holds = "holds rocketlauncher ") {
  gm::Stage stage;
  stage.axes = gm::Axes::z_up;
  stage.unit_m = 0.025;
  cl::stage_cast(c, stage);
  gm::Script script;
  std::vector<gm::Problem> problems;
  const bool ok = gm::read_script(std::string("map halls\n"
                                              "actor ann figure player at 0 0 24 facing 0\n"
                                              "actor bo figure quake2:player skin male/grunt " +
                                              holds +
                                              "at 300 0 24 facing 180\n"
                                              "actor big figure tank at 500 0 24 facing 180\n"
                                              "camera c at -200 0 60 looks at ann\n"
                                              "scene \"s\"\n  cut to c\n  wait 1\n") +
                                      does,
                                  script, problems) &&
                  gm::make_plan(std::move(script), std::move(stage), plan, problems);
  CHECK_MSG(ok, gm::problem_text(problems));
}

cl::DemoState level() {
  cl::DemoState s;
  s.format = cl::DemoFormat::client;
  s.map = "halls";
  s.models = {"", "maps/halls.bsp"};
  return s;
}

// The entity of another game whose model is the file `file`; null: none.
const cl::DemoEntity* guest_with(const cl::DemoState& s, std::string_view file) {
  for (const cl::DemoEntity& e : s.entities)
    if (e.present && !e.guest.empty() && e.model > 0 &&
        cl::guest_file(s.models[static_cast<size_t>(e.model)]) == file)
      return &e;
  return nullptr;
}

}  // namespace

TEST(a_guests_model_says_its_game_and_its_look) {
  const cl::GuestLook look{.skin = "female/athena", .colours = "4 13", .held = "models/gun.md3"};
  const std::string name = cl::guest_model("q2", look, "players/male/tris.md2");
  CHECK(cl::names_guest(name));
  std::string game, file;
  cl::GuestLook back;
  CHECK(cl::guest_parts(name, game, back, file));
  CHECK(game == "q2" && file == "players/male/tris.md2" && back == look);
  CHECK(cl::guest_file(name) == "players/male/tris.md2");
  CHECK(cl::guest_file("progs/ogre.mdl") == "progs/ogre.mdl");
  CHECK(!cl::guest_parts("progs/ogre.mdl", game, back, file));
}

TEST(a_name_finds_the_windows_own_first_then_a_guest) {
  const cl::FilmCast c = cast().cast;
  CHECK(c.figure("player") != nullptr && c.figure("player")->home.empty());
  CHECK(c.figure("quake2:player") != nullptr && c.figure("quake2:player")->home == "q2");
  CHECK(c.figure("tank") != nullptr && c.figure("tank")->home == "q2");
  CHECK(c.shot("rocketlauncher", "") != nullptr && c.shot("rocketlauncher", "")->home.empty());
  CHECK(c.shot("rocketlauncher", "q2") != nullptr && c.shot("rocketlauncher", "q2")->home == "q2");
  CHECK(c.figure("nobody") == nullptr);
}

TEST(a_guest_stands_as_an_entity_of_his_own_game_with_his_weapon) {
  const cl::ReadCast c = cast();
  gm::Plan plan;
  plan_of(c, plan);
  cl::MovieSet set(c, level(), true);
  set.prepare(plan);
  std::vector<cl::DemoSound> heard;
  const cl::DemoState& now = set.frame(plan, gm::moment_at(plan, 0.5), 0.4, -1, {}, heard);
  int players = 0;
  for (const cl::DemoEntity& p : now.players) players += p.present ? 1 : 0;
  CHECK(players == 1);  // the window's own
  const cl::DemoEntity* const bo = guest_with(now, "players/male/tris.md2");
  const cl::DemoEntity* const gun = guest_with(now, "players/male/w_rlauncher.md2");
  const cl::DemoEntity* const big = guest_with(now, "models/monsters/tank/tris.md2");
  CHECK(bo != nullptr && gun != nullptr && big != nullptr);
  if (bo == nullptr || gun == nullptr || big == nullptr) return;
  CHECK(bo->guest == "q2" && gun->guest == "q2" && big->guest == "q2");
  CHECK(gun->origin.x == bo->origin.x);
  CHECK(gun->frame == bo->frame);
}

TEST(a_guest_the_film_gives_nothing_holds_his_games_first_weapon) {
  cl::ReadCast c = cast();
  c.cast.figures[1].holds = "blaster";
  c.cast.shots.push_back({.name = "blaster", .carried = "#weapon.mdl"});
  c.cast.shots.push_back({.name = "quake2:blaster", .home = "q2", .carried = "#w_blaster.md2"});
  gm::Plan plan;
  plan_of(c, plan, "  wait 1\n", "");
  cl::MovieSet set(c, level(), true);
  set.prepare(plan);
  std::vector<cl::DemoSound> heard;
  const cl::DemoState& now = set.frame(plan, gm::moment_at(plan, 0.5), 0.4, -1, {}, heard);
  CHECK(guest_with(now, "players/male/w_blaster.md2") != nullptr);
}

TEST(a_guest_with_nothing_in_his_hands_lets_them_hang) {
  cl::ReadCast c = cast();
  c.clips[1].push_back({.name = "emptystand", .first = 40, .count = 5, .loops = true});
  gm::Plan plan;
  plan_of(c, plan, "  bo holds nothing\n  wait 2\n");
  cl::MovieSet set(c, level(), true);
  set.prepare(plan);
  std::vector<cl::DemoSound> heard;
  const auto frame = [&](double t) {
    const cl::DemoState& now = set.frame(plan, gm::moment_at(plan, t), t - 0.1, -1, {}, heard);
    const cl::DemoEntity* const bo = guest_with(now, "players/male/tris.md2");
    return bo != nullptr ? bo->frame : -1;
  };
  const int armed = frame(0.5), empty = frame(2);
  CHECK(armed >= 0 && armed < 5);
  CHECK(empty >= 40 && empty < 45);
}

TEST(a_guests_rocket_is_his_own_games) {
  const cl::ReadCast c = cast();
  gm::Plan plan;
  plan_of(c, plan);
  cl::MovieSet set(c, level(), true);
  set.prepare(plan);
  std::vector<cl::DemoSound> heard;
  bool flew = false;
  int bursts = 0;
  for (int k = 1; k <= 60; k++) {
    const double t = k * 0.05;
    const cl::DemoState& now = set.frame(plan, gm::moment_at(plan, t), t - 0.05, -1, {}, heard);
    for (const cl::DemoEntity& e : now.entities)
      if (e.present && e.model > 0 &&
          now.models[static_cast<size_t>(e.model)].find("rocket/tris.md2") != std::string::npos)
        flew = flew || (e.guest == "q2" && e.origin.x < 300 && e.origin.x > 0);
    for (const cl::DemoEffect& e : now.effects)
      bursts += e.kind == cl::DemoEffectKind::explosion ? 1 : 0;
  }
  CHECK(flew);
  CHECK(bursts == 1);
}

TEST(a_guest_dies_as_his_own_game_has_it) {
  const cl::ReadCast c = cast();
  for (const std::string how : {"gibbed", "limp"}) {
    gm::Plan plan;
    plan_of(c, plan, "  bo dies " + how + " from ann force 400\n  wait 3\n");
    for (const bool ragdolls : {true, false}) {
      cl::MovieSet set(c, level(), true);
      set.bodies(ragdolls);
      set.prepare(plan);
      std::vector<cl::DemoSound> heard;
      const cl::DemoState& now = set.frame(plan, gm::moment_at(plan, 1.5), 1.45, -1, {}, heard);
      const cl::DemoEntity* const bo = guest_with(now, "players/male/tris.md2");
      const bool pieces = guest_with(now, "models/objects/gibs/skull.md2") != nullptr;
      // Without bodies that tear, his own game's pieces fly in his place.
      const bool apart = how == "gibbed" && !ragdolls;
      CHECK_MSG(pieces == apart && (bo == nullptr) == apart, how);
      if (bo != nullptr) CHECK(bo->death.told() && bo->death.gibbed == (how == "gibbed"));
      CHECK(guest_with(now, "players/male/w_rlauncher.md2") == nullptr);  // let go of
    }
  }
}

TEST(a_page_is_sized_for_a_figure_of_parts_by_its_own_box) {
  cl::ReadCast c = cast();
  const size_t home = size_t(
      std::ranges::find_if(c.cast.figures, [](const cl::FilmFigure& f) { return f.home.empty(); }) -
      c.cast.figures.begin());
  CHECK(home < c.cast.figures.size());
  c.cast.figures[home].hi.z = 48;  // taller than a player of 56 units
  c.cast.read = [](const cl::SearchPath&, std::vector<cl::FilmFigure>&,
                   std::vector<std::vector<cl::FilmClip>>&) {};
  const cl::SearchPath files;
  const cl::GameAdapter game;
  cl::ModelSpans spans(files, game);
  CHECK(spans.of(c, c.cast.figures[home].name, "").tall() == 72.0f);
  CHECK(spans.of(c, "", "").tall() == 56.0f);
}
