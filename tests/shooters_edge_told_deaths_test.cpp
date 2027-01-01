// A death as a film tells it (games/shooters_edge/client/figures/told_death.hpp): a made-up man
// thrown the way he is told, harder with more force, lying in the same place whether every moment
// before was drawn or none, gone when he is not asked for; torn apart, his parts fly that way too.
// A figure whose game throws its own pieces: they fly, bounce and lie still, the same after a jump
// in time. A whole film: who dies limp, who is blown apart, and nobody else takes his place.
//
// ge:summary Test: a film's dead thrown as told, limp or in pieces, the same after a jump in time
// ge:keywords test told death film limp gibbed push force lay_told step_told film_gibs seek
// ge:skill shooter movie testing
#include "shooters_edge/client/figures/told_death.hpp"

#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "movie/script.hpp"
#include "shooters_edge/client/figures/fallen.hpp"  // the GPU client library: not built without it
#include "shooters_edge/client/movie/film_gibs.hpp"
#include "shooters_edge/client/movie/movie_set.hpp"
#include "shooters_edge/client/movie/movie_studio.hpp"
#include "shooters_edge_fallen_support.hpp"

namespace cl = shooters_edge::client;
namespace gm = ge::movie;
using ge::core::Vec3;
using ge::shooter::Vec3f;

namespace {

constexpr int kWho = 5;

// The middle of the dead man's parts `since` s after he died as `d` says, each of `frames` moments
// on the way drawn.
Vec3 lies(const cl::ToldDeath& d, double since, int frames) {
  const ge::test::Floor floor;
  cl::FallenWorld world;
  world.hull = &floor.hull;
  cl::FallenBodies f;
  Vec3 middle{};
  for (int n = 1; n <= frames; ++n) {
    cl::ToldDeath now = d;
    now.since_s = since * n / frames;
    const double t = 10 + now.since_s;
    cl::begin_told(f, t);
    int32_t place = cl::told_body(f, kWho, now, t);
    if (place < 0) {
      cl::Born born;
      born.figure.entity = kWho;
      born.figure.dead = true;
      born.figure.at[1] = 0.6;
      born.makeup = ge::test::man().makeup;
      born.scale = ge::test::kManScale;
      const std::vector<Vec3> verts = ge::test::man().stand({0, 0, 0});
      born.verts = verts;
      place = cl::lay_told(f, world, born, now, t);
    }
    CHECK(place >= 0);
    if (place < 0) return {};
    cl::step_told(f, world, place, t);
    cl::end_told(f);
    middle = cl::fallen_middle(f.bodies[size_t(place)]);
  }
  return middle;
}

double apart(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }

cl::ToldDeath thrown(float x, float y, float z) {
  cl::ToldDeath d;
  d.push = d.velocity = {x, y, z};
  d.seed = 7;
  return d;
}

cl::ReadCast cast() {
  cl::ReadCast c;
  c.cast.figures = {{.name = "player",
                     .model = "progs/player.mdl",
                     .player = true,
                     .limp = true,
                     .gibs = true,
                     .torn = "player/gib.wav"}};
  c.clips = {{{.name = "stand", .first = 12, .count = 5, .loops = true},
              {.name = "deatha", .first = 50, .count = 11}}};
  c.cast.pieces = [](const cl::FilmFigure&, uint32_t seed) {
    return std::vector<cl::FilmPiece>{
        {.model = "progs/gib1.mdl", .velocity = {float(seed % 50), 0, 200}, .bounces = true},
        {.model = "progs/gib2.mdl", .velocity = {0, float(seed % 40), 250}, .bounces = true}};
  };
  return c;
}

void plan_of(const cl::ReadCast& c, const std::string& lines, gm::Plan& plan) {
  gm::Stage stage;
  stage.axes = gm::Axes::z_up;
  stage.unit_m = 0.025;
  cl::stage_cast(c, stage);
  gm::Script script;
  std::vector<gm::Problem> problems;
  const std::string text =
      "map halls\nactor ann figure player at 0 0 24 facing 0\n"
      "actor bo figure player at 90 0 24 facing 180\ncamera c at -200 0 60 looks at 0 0 24\n"
      "scene \"s\"\n  cut to c\n  wait 1\n" +
      lines + "  wait 3\n";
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

std::vector<Vec3f> pieces_of(const cl::DemoState& s) {
  std::vector<Vec3f> out;
  for (const cl::DemoEntity& e : s.entities)
    if (e.present && e.model > 0 && s.models[size_t(e.model)].find("gib") != std::string::npos)
      out.push_back(e.origin);
  return out;
}

// A floor at height 0, answered as a film's map answers: 8 units short of it.
double floor_only(const Vec3& from, const Vec3& to) {
  return to.y >= 8 || from.y <= to.y ? 1 : std::max(0.0, (from.y - 8) / (from.y - to.y));
}

}  // namespace

TEST(a_body_goes_the_way_it_is_told) {
  const Vec3 east = lies(thrown(300, 0, 150), 2, 60), far = lies(thrown(600, 0, 300), 2, 60);
  const Vec3 west = lies(thrown(-300, 0, 150), 2, 60);
  CHECK_MSG(east.x > 1 && west.x < -1, std::to_string(east.x) + " " + std::to_string(west.x));
  CHECK_MSG(far.x > east.x + 1, std::to_string(far.x));
  CHECK(east.y < 0.6 && west.y < 0.6);  // on the floor
}

TEST(the_same_however_the_moment_is_come_to) {
  const cl::ToldDeath d = thrown(200, 120, 180);
  for (const double since : {0.31, 1.7}) {
    const Vec3 drawn = lies(d, since, 97), jumped = lies(d, since, 1);
    CHECK_MSG(apart(drawn, jumped) < 1e-9, std::to_string(apart(drawn, jumped)));
  }
  cl::ToldDeath torn = d;
  torn.gibbed = true;
  CHECK(apart(lies(torn, 0.8, 41), lies(torn, 0.8, 1)) < 1e-9);
}

TEST(a_torn_body_flies_the_way_it_is_told) {
  cl::ToldDeath d = thrown(400, 0, 200);
  d.gibbed = true;
  CHECK(lies(d, 0.5, 30).x > 1);
}

TEST(a_body_not_asked_for_is_gone) {
  const ge::test::Floor floor;
  cl::FallenWorld world;
  world.hull = &floor.hull;
  cl::FallenBodies f;
  CHECK(lies(thrown(0, 0, 0), 0.5, 3).y < 1.5);
  cl::begin_told(f, 1);
  cl::ToldDeath d = thrown(0, 0, 0);
  d.since_s = 0;
  CHECK(cl::told_body(f, kWho, d, 1) < 0);
}

TEST(the_games_own_pieces_fly_and_lie_still) {
  const cl::ReadCast c = cast();
  cl::ToldDeath d = thrown(300, 0, 0);
  d.gibbed = true, d.body = false;
  const Vec3f place{0, 0, 24};
  cl::FilmGibs steady, jumped;
  const std::vector<cl::FilmGib>* now = nullptr;
  for (int n = 1; n <= 600; ++n) {
    d.since_s = n / 60.0;
    now = &steady.of(c.cast, c.cast.figures[0], 0, d, place, floor_only);
  }
  const std::vector<cl::FilmGib>& then =
      jumped.of(c.cast, c.cast.figures[0], 0, d, place, floor_only);
  CHECK(now->size() == 2 && then.size() == 2);
  for (size_t i = 0; i < now->size() && i < then.size(); ++i) {
    const cl::FilmGib& g = (*now)[i];
    CHECK_MSG(g.still && g.at.x > 50 && std::fabs(g.at.z) < 4,
              std::to_string(g.at.x) + " " + std::to_string(g.at.z) + " still " +
                  std::to_string(g.still));
    CHECK((*now)[i].at.x == then[i].at.x && (*now)[i].at.y == then[i].at.y);
  }
}

TEST(a_film_tells_who_dies_limp_and_who_in_pieces) {
  const cl::ReadCast c = cast();
  gm::Plan plan;
  plan_of(c, "  ann dies limp toward 90 force 400 up 30 meanwhile\n  bo dies gibbed meanwhile\n",
          plan);
  for (const bool bodies : {true, false}) {
    cl::MovieSet set(c, level(), true);
    set.bodies(bodies);
    set.prepare(plan);
    std::vector<cl::DemoSound> heard;
    CHECK(pieces_of(set.frame(plan, gm::moment_at(plan, 0.9), 0.8, -1, floor_only, heard)).empty());
    CHECK(heard.empty());
    const cl::DemoState now = set.frame(plan, gm::moment_at(plan, 1.5), 0.9, -1, floor_only, heard);
    const cl::ToldDeath& ann = now.players[0].death;
    CHECK(ann.told() && !ann.gibbed && ann.body && std::fabs(ann.since_s - 0.5) < 1e-6);
    CHECK(ann.push.y > 300 && std::fabs(ann.push.x) < 1 && ann.push.z > 150);
    int torn = 0;
    for (const cl::DemoSound& s : heard) torn += std::string(s.name) == "player/gib.wav";
    CHECK(torn == 1);
    if (bodies) {  // his own body tears
      CHECK(now.players[1].death.told() && now.players[1].death.gibbed && pieces_of(now).empty());
    } else {  // his game's pieces are all there is of him
      CHECK(!now.players[1].present && pieces_of(now).size() == 2);
    }
    // The same pieces after a jump in time.
    cl::MovieSet other(c, level(), true);
    other.bodies(bodies);
    other.prepare(plan);
    const std::vector<Vec3f> a = pieces_of(now),
                             b = pieces_of(other.frame(plan, gm::moment_at(plan, 1.5), -1, -1,
                                                       floor_only, heard));
    CHECK(a.size() == b.size());
    for (size_t i = 0; i < a.size() && i < b.size(); ++i)
      CHECK(a[i].x == b[i].x && a[i].z == b[i].z);
  }
}
