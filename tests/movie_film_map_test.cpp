// A film from above (engine/movie/film_map.hpp).
//
// ge:summary Tests: movie_map's ways: actors, a recording's players, leaps, rockets, cameras, marks
// ge:keywords test movie film_map ways joined thing own-way camera mark_times above
// ge:skill movie testing
// ge:test tests/movie_film_map_test.cpp
#include <algorithm>
#include <cmath>
#include <string>

#include "check.hpp"
#include "movie/film_map.hpp"
#include "movie/practice.hpp"

namespace mv = ge::movie;
using Kind = mv::Route::Kind;

namespace {

struct Film {
  mv::Plan plan;
  explicit Film(std::string_view text) {
    mv::Script script;
    std::vector<mv::Problem> problems;
    CHECK_MSG(mv::read_script(std::string(text), script, problems) &&
                  mv::make_plan(script, mv::practice_stage(), plan, problems),
              mv::problem_text(problems));
  }
};

mv::FilmMap gone_through(const mv::Plan& plan, int scene, mv::DrawnAt drawn = {},
                         mv::MapFrom above = mv::practice_above) {
  mv::FilmMap map(plan, mv::span_of(plan, scene), "t", std::move(drawn), std::move(above));
  while (!map.finished()) map.next();
  return map;
}

const mv::Route* named(const mv::FilmMap& map, Kind kind, std::string_view name) {
  for (const mv::Route& w : map.ways(0))
    if (w.kind == kind && w.name == name) return &w;
  return nullptr;
}

}  // namespace

TEST(everyone_and_every_shot_has_a_way) {
  const Film film(mv::practice_film());
  const mv::FilmMap map = gone_through(film.plan, -1);
  CHECK(map.pictures() == 1 && map.map(0) == "hall");
  const mv::Route* rook = named(map, Kind::cast, "rook");
  CHECK(rook && named(map, Kind::cast, "knox"));
  if (!rook) return;
  for (size_t i = 1; i < rook->dots.size(); i++) {
    CHECK(rook->dots[i].joined);
    const ge::core::Vec3 at = mv::actor_place(film.plan, 0, rook->dots[i].t);
    CHECK(rook->dots[i].at.x == at.x && rook->dots[i].at.z == at.z);
  }
  const auto shots = std::ranges::count(map.ways(0), Kind::camera, &mv::Route::kind);
  CHECK(size_t(shots) == film.plan.shots.size());
  CHECK(map.picture(0).width > 800 && map.picture(0).height > 400);
}

TEST(a_recordings_scene_stops_at_a_cut) {
  const Film film(mv::practice_cuts());
  const mv::FilmMap map = gone_through(film.plan, -1);
  const mv::Route* ada = named(map, Kind::cast, "ada");
  CHECK(ada);
  if (!ada) return;
  // Three pieces of the recording: the line is broken where each begins, and nowhere else.
  CHECK(std::ranges::count(ada->dots, false, &mv::Route::Dot::joined) == 3);
}

TEST(a_rocket_has_a_way_and_what_a_body_wears_has_none) {
  const Film film(mv::practice_film());
  const auto drawn = [&](const mv::Moment& m, std::vector<mv::Drawn>& out) {
    mv::Drawn rocket, body, lamp;
    rocket.name = "rocket", rocket.pos = {100 + 60 * m.t, 40, 300};
    body.name = "body", body.pos = mv::actor_place(film.plan, 0, m.t);
    lamp.name = "lamp", lamp.pos = {600, 60, 380};
    out = {rocket, body, lamp};
  };
  const mv::FilmMap map = gone_through(film.plan, -1, drawn);
  CHECK(named(map, Kind::thing, "rocket"));
  CHECK(!named(map, Kind::thing, "body") && !named(map, Kind::thing, "lamp"));
}

TEST(it_draws_without_a_map_and_asks_for_the_part_it_needs) {
  const Film film(mv::practice_film());
  CHECK(gone_through(film.plan, 0, {}, {}).pictures() == 1);
  mv::MapAsk asked;
  gone_through(film.plan, 0, {}, [&](const mv::MapAsk& a, ge::overview::Picture&) {
    asked = a;
    return false;
  });
  CHECK(!asked.footage && asked.lo[0] < 80 && asked.hi[0] > 610 && asked.hi[2] > 80);
}

TEST(times_are_round_and_few) {
  const std::vector<double> t = mv::mark_times({3.2, 9.4});
  CHECK(t.size() == 6 && t.front() == 4 && t.back() == 9);
  CHECK(mv::mark_times({0, 240}).size() <= 8);
}
