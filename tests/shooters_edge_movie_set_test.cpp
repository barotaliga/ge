// games/shooters_edge/client/movie/movie_set.hpp: a level with nobody in it and a film's figures
// put on it: a player in a player's slot, a monster as an entity, both where the film has them; the
// figure whose eyes the camera is left out; a rocket on its way between two hands, then its blast
// once; the clips a model's frame names make.
//
// ge:summary Test: a film's figures, shots and effects written into an empty level's frame
// ge:keywords test movie set film actors movie_set film_clips missile blast eyes
// ge:skill shooter testing
#include "shooters_edge/client/demos/demo_players.hpp"
#include "shooters_edge/client/movie/movie_set.hpp"
#include "shooters_edge/client/movie/movie_studio.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "movie/script.hpp"
#include "shooters_edge/client/figures/moved_body.hpp"
#include "shooters_edge/client/movie/film_cast.hpp"
#include "shooters_edge/client/movie/movie_trace.hpp"
#include "shooters_edge/games/q1/client/qw_adapter.hpp"

namespace cl = shooters_edge::client;
namespace gm = ge::movie;
namespace sh = ge::shooter;

namespace {

cl::ReadCast cast() {
  cl::ReadCast c;
  c.cast.figures = {{.name = "player", .model = "progs/player.mdl", .player = true},
                    {.name = "ogre", .model = "progs/ogre.mdl"}};
  c.clips = {{{.name = "stand", .first = 12, .count = 5, .loops = true},
              {.name = "rockatt", .first = 107, .count = 6}},
             {{.name = "stand", .first = 0, .count = 9, .loops = true}}};
  cl::DemoEffect blast;
  blast.kind = cl::DemoEffectKind::explosion;
  blast.count = 1;
  c.cast.shots = {{.name = "rocketlauncher",
                   .clip = "rockatt",
                   .missile = "progs/missile.mdl",
                   .speed = 500,
                   .lands = blast,
                   .sound = "weapons/sgun1.wav",
                   .lands_sound = "weapons/r_exp3.wav"}};
  return c;
}

// The film works out on the cast's stage; the plan points into it.
void plan_of(const cl::ReadCast& c, const char* cameras, gm::Plan& plan) {
  gm::Stage stage;
  stage.axes = gm::Axes::z_up;
  stage.unit_m = 0.025;
  cl::stage_cast(c, stage);
  gm::Script script;
  std::vector<gm::Problem> problems;
  const std::string text = std::string(
                               "map halls\n"
                               "actor ann figure player at 0 0 24 facing 0\n"
                               "actor og figure ogre at 500 0 24 facing 180\n") +
                           cameras;
  const bool ok = gm::read_script(text, script, problems) &&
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

int players(const cl::DemoState& s) {
  int n = 0;
  for (const cl::DemoEntity& p : s.players) n += p.present ? 1 : 0;
  return n;
}
const cl::DemoEntity* with_model(const cl::DemoState& s, const std::string& name) {
  for (const cl::DemoEntity& e : s.entities)
    if (e.present && e.model > 0 && s.models[static_cast<size_t>(e.model)] == name) return &e;
  return nullptr;
}

constexpr const char* kFight =
    "camera c at -200 0 60 looks at ann\n"
    "scene \"s\"\n  cut to c\n  ann holds rocketlauncher\n  wait 1\n  ann fires at og\n  wait 3\n";

}  // namespace

TEST(figures_stand_where_the_film_has_them) {
  const cl::ReadCast c = cast();
  gm::Plan plan;
  plan_of(c, kFight, plan);
  cl::MovieSet set(c, level(), true);
  set.prepare(plan);
  CHECK(players(set.level()) == 0);
  std::vector<cl::DemoSound> heard;
  const cl::DemoState& now = set.frame(plan, gm::moment_at(plan, 0.5), 0.4, -1, {}, heard);
  CHECK(players(now) == 1);
  const cl::DemoEntity& ann = now.players[0];
  CHECK(std::fabs(ann.origin.x) < 0.1f && std::fabs(ann.origin.z - 24) < 0.1f);
  CHECK(ann.frame >= 12 && ann.frame < 17);  // her own standing frames
  const cl::DemoEntity* const og = with_model(now, "progs/ogre.mdl");
  CHECK(og != nullptr);
  if (og != nullptr) CHECK(std::fabs(og->origin.x - 500) < 0.1f);
  CHECK(heard.empty() && with_model(now, "progs/missile.mdl") == nullptr);
  // Through her eyes she is not in the picture.
  CHECK(players(set.frame(plan, gm::moment_at(plan, 0.5), 0.4, 0, {}, heard)) == 0);
}

TEST(a_staged_player_leans_with_the_look) {
  const cl::ReadCast c = cast();
  gm::Plan plan;
  plan_of(
      c,
      "camera c at -200 0 60 looks at ann\nscene \"s\"\n  cut to c\n  ann looks up 30\n  wait 3\n",
      plan);
  cl::MovieSet set(c, level(), true);
  set.prepare(plan);
  std::vector<cl::DemoSound> heard;
  const cl::DemoState& now = set.frame(plan, gm::moment_at(plan, 2), 1.9, -1, {}, heard);
  const sh::Vec3f turn = cl::player_turn(now, 0, now.players[0]);
  CHECK(std::fabs(turn.x - 10) < 0.1f);  // a third of it, a model's pitch up positive
  CHECK(std::fabs(cl::player_look(now, 0, now.players[0]).x + 30) < 0.1f);
}

TEST(a_staged_figure_wears_the_films_face_and_limbs) {
  const cl::ReadCast c = cast();
  gm::Plan plan;
  plan_of(c,
          "camera c at -200 0 60 looks at ann\nscene \"s\"\n  cut to c\n  wait 1\n"
          "  ann smiles 1\n  ann bends left elbow 60\n  wait 3\n",
          plan);
  cl::MovieSet set(c, level(), true);
  set.prepare(plan);
  std::vector<cl::DemoSound> heard;
  const cl::DemoState& before = set.frame(plan, gm::moment_at(plan, 0.5), 0.4, -1, {}, heard);
  CHECK(before.players[0].face.moved == nullptr);
  const cl::DemoState& now =
      set.frame(plan, gm::moment_at(plan, plan.seconds - 0.1), 0.5, -1, {}, heard);
  const cl::ToldFace& told = now.players[0].face;
  CHECK(told.told && told.moved != nullptr);
  if (told.moved == nullptr) return;
  CHECK(told.moved->face.corner[0] > 0.9 && told.moved->face.corner[1] > 0.9);
  CHECK(told.moved->limbs.size() == 1 && told.moved->limbs[0].side == 1);
}

TEST(a_player_holds_his_games_first_weapon_until_the_film_says_otherwise) {
  cl::ReadCast c = cast();
  c.cast.figures[0].holds = "shotgun";
  c.cast.figures[0].arms_hang = true;
  c.clips[0].push_back({.name = "rockrun", .first = 6, .count = 6, .loops = true});
  c.clips[0].push_back({.name = "axstnd", .first = 17, .count = 6, .loops = true});
  c.cast.shots.push_back({.name = "axe", .vwep = 1, .stands = "axstnd", .runs = "axrun"});
  c.cast.shots.push_back({.name = "shotgun", .vwep = 2});
  gm::Plan plan;
  plan_of(c,
          "camera c at -200 0 60 looks at ann\nscene \"s\"\n  cut to c\n  wait 1\n"
          "  ann holds axe\n  wait 1\n  ann holds nothing\n  wait 1\n",
          plan);
  cl::MovieSet set(c, level(), true);
  set.prepare(plan);
  std::vector<cl::DemoSound> heard;
  const auto at = [&](double t) {
    return set.frame(plan, gm::moment_at(plan, t), t - 0.1, -1, {}, heard).players[0];
  };
  const std::vector<std::string>& list = set.level().vweps;
  const cl::DemoEntity first = at(0.5), axe = at(1.5), none = at(2.5);
  CHECK(list[static_cast<size_t>(first.vwep)] == "w_shot" && first.face.moved == nullptr);
  CHECK(first.frame >= 12 && first.frame < 17);
  CHECK(list[static_cast<size_t>(axe.vwep)] == "w_axe");
  CHECK(axe.frame >= 17 && axe.frame < 23);  // as an axe is carried
  CHECK_MSG(list[static_cast<size_t>(none.vwep)] == "-", list[static_cast<size_t>(none.vwep)]);
  CHECK(none.face.moved != nullptr && none.face.moved->arms_hang);
}

TEST(a_rocket_flies_then_bursts_once) {
  const cl::ReadCast c = cast();
  gm::Plan plan;
  plan_of(c, kFight, plan);
  cl::MovieSet set(c, level(), true);
  set.prepare(plan);
  double before = 0;
  float last = -1;
  int flying = 0, blasts = 0, shots = 0, bursts = 0;
  for (int k = 1; k * 0.05 < plan.seconds; k++) {
    const double t = k * 0.05;
    std::vector<cl::DemoSound> heard;
    const cl::DemoState& now = set.frame(plan, gm::moment_at(plan, t), before, -1, {}, heard);
    before = t;
    if (const cl::DemoEntity* const m = with_model(now, "progs/missile.mdl"); m != nullptr) {
      flying++;
      CHECK(m->origin.x > last);  // on its way, never back
      last = m->origin.x;
    }
    blasts += static_cast<int>(now.effects.size());
    for (const cl::DemoSound& s : heard) {
      shots += std::string_view(s.name) == "weapons/sgun1.wav";
      bursts += std::string_view(s.name) == "weapons/r_exp3.wav";
    }
  }
  CHECK(flying >= 15 && flying <= 21);  // about 480 units at 500 a second
  CHECK(blasts == 1 && shots == 1 && bursts == 1);
}

TEST(what_is_thrown_leaves_each_hand_in_its_turn) {
  cl::ReadCast c = cast();
  c.cast.shots[0].thrown = {{.at_s = 0.5, .from = {10, -50, 90}},
                            {.at_s = 1.5, .from = {10, 50, 90}}};
  gm::Plan plan;
  plan_of(c, kFight, plan);
  cl::MovieSet set(c, level(), true);
  set.prepare(plan);
  std::vector<cl::DemoSound> heard;
  // Fired at 1 s: nothing has left him at 1.4, one ball at 1.55 from his right, one at 2.55 from
  // his left, each from its own height.
  const auto ball = [&](double t) {
    return with_model(set.frame(plan, gm::moment_at(plan, t), t - 0.01, -1, {}, heard),
                      "progs/missile.mdl");
  };
  CHECK(ball(1.4) == nullptr);
  const cl::DemoEntity* const right = ball(1.52);
  CHECK(right != nullptr && right->origin.y < -40 && right->origin.z > 105);
  const cl::DemoEntity* const left = ball(2.52);
  CHECK(left != nullptr && left->origin.y > 40 && left->origin.z > 105);
}

TEST(what_lies_about_is_gone_once_walked_over) {
  cl::ReadCast c = cast();
  c.cast.taken = [](std::string_view m) { return m == "progs/end1.mdl"; };
  gm::Plan plan;
  plan_of(c,
          "camera c at -200 0 60 looks at ann\nmark far 300 0 24\nscene \"s\"\n  cut to c\n"
          "  ann walks to far\n",
          plan);
  cl::DemoState s = level();
  s.models.emplace_back("progs/end1.mdl");
  s.entities.resize(3);
  s.entities[1].present = s.entities[2].present = true;
  s.entities[1].model = s.entities[2].model = 2;
  s.entities[1].origin = {150, 10, 24};
  s.entities[2].origin = {150, 90, 24};  // beside her way
  cl::MovieSet set(c, s, true);
  set.prepare(plan);
  std::vector<cl::DemoSound> heard;
  const cl::DemoState& before = set.frame(plan, gm::moment_at(plan, 0.1), 0, -1, {}, heard);
  CHECK(before.entities[1].present && before.entities[2].present);
  const cl::DemoState& after =
      set.frame(plan, gm::moment_at(plan, plan.seconds - 0.01), 0.1, -1, {}, heard);
  CHECK(!after.entities[1].present && after.entities[2].present);
}

TEST(a_speaker_has_a_mouth_and_a_head_that_looks) {
  const cl::ReadCast c = cast();
  gm::Plan plan;
  plan_of(c,
          "camera c at -200 0 60 looks at ann\nscene \"s\"\n  cut to c\n  wait 1\n"
          "  ann looks left 40\n  ann says \"It is open\"\n",
          plan);
  cl::MovieSet set(c, level(), true);
  set.prepare(plan);
  std::vector<cl::DemoSound> heard;
  CHECK(!set.frame(plan, gm::moment_at(plan, 0.5), 0.4, -1, {}, heard).players[0].face.told);
  float widest = 0, turned = 0;
  for (int i = 0; 1.1 + i * 0.05 < plan.seconds; i++) {
    const double t = 1.1 + i * 0.05;
    const cl::ToldFace f =
        set.frame(plan, gm::moment_at(plan, t), t - 0.05, -1, {}, heard).players[0].face;
    widest = std::max(widest, f.mouth), turned = std::max(turned, f.yaw);
  }
  CHECK(widest > 0.3f && std::fabs(turned - 40) < 0.5f);
}

TEST(slow_motion_slows_a_rocket_and_what_it_leaves) {
  const cl::ReadCast c = cast();
  gm::Plan plan;
  plan_of(c,
          "camera c at -200 0 60 looks at ann\n"
          "scene \"s\"\n  cut to c\n  ann holds rocketlauncher\n  speed to 0.5 over 0\n  wait 1\n"
          "  ann fires at og\n  wait 5\n",
          plan);
  cl::MovieSet set(c, level(), true);
  set.prepare(plan);
  double before = 0;
  int flying = 0, blasts = 0;
  for (int k = 1; k * 0.05 < plan.seconds; k++) {
    const gm::Moment m = gm::moment_at(plan, k * 0.05);
    std::vector<cl::DemoSound> heard;
    const cl::DemoState& now = set.frame(plan, m, before, -1, {}, heard);
    before = m.world_s;
    flying += with_model(now, "progs/missile.mdl") != nullptr;
    blasts += static_cast<int>(now.effects.size());
  }
  CHECK(flying >= 30 && flying <= 42);  // twice the pictures of the same flight
  CHECK(blasts == 1);
}

TEST(a_cut_back_shows_the_same_picture) {
  const cl::ReadCast c = cast();
  gm::Plan plan;
  plan_of(c, kFight, plan);
  cl::MovieSet set(c, level(), true);
  set.prepare(plan);
  std::vector<cl::DemoSound> heard;
  const int first = set.frame(plan, gm::moment_at(plan, 1.4), 1.3, -1, {}, heard).players[0].frame;
  set.frame(plan, gm::moment_at(plan, 3.0), 2.9, -1, {}, heard);
  CHECK(set.frame(plan, gm::moment_at(plan, 1.4), 1.3, -1, {}, heard).players[0].frame == first);
}

// A picture's things as numbers: a teleporter's jump told apart from a jump of the drawing's own,
// and a frame mixed out of the one before it.
TEST(a_trace_tells_a_teleporter_from_a_jump_of_the_picture) {
  cl::DemoState read = level();
  read.players.resize(32);
  read.names[2] = "ann";
  read.players[2].present = true, read.players[2].model = 1;
  const cl::GameAdapter game;
  const cl::SearchPath files;
  cl::ThingsTrace trace;
  std::vector<gm::Drawn> now;
  cl::DemoState drawn = read;
  const auto take = [&](double t) {
    now.clear();
    trace.take(drawn, read, t, -1, {}, game, files, now);
    CHECK(now.size() == 1 && now[0].name == "player 3 ann");
    return now.empty() ? gm::Drawn{} : now[0];
  };
  CHECK(take(1.0).moved);           // there was no picture before
  drawn.players[2].origin.x = 400;  // the recording has him where he was
  CHECK(!take(1.02).moved && now[0].pos.x == 400);
  read.players[2].origin.x = 900, drawn = read;
  drawn.players[2].frame = 7;
  const gm::Drawn there = take(1.04);
  CHECK(there.moved && there.frame == 7 && there.last_frame == 0 && there.mix > 0.99);
  const gm::Drawn after = take(1.09);
  CHECK(!after.moved && std::fabs(after.mix - 0.5) < 0.01);
  CHECK(take(1.2).last_frame == 7 && now[0].mix == 0);
}

// Quake III Arena's and Wolfenstein's recordings give their players no model number.
TEST(a_trace_tells_a_player_without_a_model_number) {
  cl::DemoState s = level();
  s.players.resize(3);
  s.names[2] = "ann";
  s.players[2].present = true;
  cl::ThingsTrace trace;
  std::vector<gm::Drawn> now;
  trace.take(s, s, 1, -1, {}, {}, {}, now);
  CHECK(now.size() == 1 && now[0].name == "player 3 ann");
  // A game that tells his figure's parts itself has told him.
  cl::FilmCast telling;
  telling.tell = [](const cl::DemoState&, const cl::SearchPath&, std::shared_ptr<void>&,
                    std::vector<cl::FilmPart>& out) {
    out.emplace_back();
    out.back().name = "player 3 ann legs";
  };
  now.clear();
  trace.take(s, s, 1.1, -1, telling, {}, {}, now);
  CHECK(now.size() == 1 && now[0].name == "player 3 ann legs");
}

// A missile's tail starts where it is drawn and points along its way, up as well.
TEST(a_trace_tells_where_a_missile_trails) {
  cl::ThingsTrace trace;
  std::vector<gm::Drawn> out;
  cl::ThingsTrace::Flying m{.entity = 7, .at = {}};
  for (int i = 0; i < 3; i++) {
    m.at = {float(i) * 6, 0, float(i) * 8};
    out.assign(1, {});
    out[0].name = "#7 missile";
    trace.tails(std::span(&m, 1), out);
    CHECK(out[0].tail.has_value() == (i > 0));
  }
  const auto last = out[0].tail;
  if (!last.has_value()) return;
  CHECK(last->pos.x == 12 && last->pos.y == 16);
  CHECK(std::fabs(last->yaw - ge::core::kPi / 2) < 1e-5);
  CHECK(std::fabs(std::sin(last->pitch) - 0.8) < 1e-5);
  trace.cut();
  trace.tails(std::span(&m, 1), out);
}

TEST(a_games_own_missiles_trail_too) {
  cl::FilmCast cast;
  cast.tell = [](const cl::DemoState&, const cl::SearchPath&, std::shared_ptr<void>&,
                 std::vector<cl::FilmPart>& out) { out.push_back({.name = "#7 shot"}); };
  cl::ThingsTrace trace;
  const cl::DemoState s;
  const cl::SearchPath files;
  std::vector<gm::Drawn> out;
  for (int i = 0; i < 2; i++) {
    out.clear();
    trace.take(s, s, i * 0.1, -1, cast, cl::qw_adapter(), files, out);
    const cl::ThingsTrace::Flying m{.entity = 7, .at = {float(i) * 50, 0, 0}};
    trace.tails(std::span(&m, 1), out);
  }
  CHECK(out.size() == 1 && out[0].tail.value_or(ge::movie::Tail{}).pos.x == 50);
}

TEST(a_trace_knows_what_has_feet) {
  cl::DemoState s = level();
  s.models.insert(s.models.end(), {"progs/ogre.mdl", "progs/missile.mdl"});
  s.entities.resize(3);
  for (int k : {1, 2}) {
    s.entities[static_cast<size_t>(k)].present = true;
    s.entities[static_cast<size_t>(k)].model = k + 1;
  }
  cl::ThingsTrace trace;
  std::vector<gm::Drawn> now;
  trace.take(s, s, 1, -1, cast().cast, {}, {}, now);
  CHECK(now.size() == 2 && !now[0].carried && now[1].carried);
}

TEST(a_figure_is_looked_at_in_the_face) {
  constexpr cl::FilmFace kFaces[] = {{"dog", 1}, {"fish", -4}};
  CHECK(cl::film_eyes(kFaces, "fish", 25) == -4 && cl::film_eyes(kFaces, "ogre", 25) == 25);
}

TEST(a_page_has_a_room_in_every_family_with_nobody_in_it) {
  for (const ge::bsp::Family family :
       {ge::bsp::Family::v29, ge::bsp::Family::v38, ge::bsp::Family::v46}) {
    std::string error;
    const std::unique_ptr<cl::LoadedMap> room = cl::page_map(family, "maps/page.bsp", error);
    CHECK_MSG(room != nullptr, error);
    if (room != nullptr) CHECK(room->bsp.map.family == family && !room->bsp.map.surfaces.empty());
  }
}
