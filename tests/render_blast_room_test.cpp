// engine/render/blast_nature.hpp and blast_room.hpp: twenty seeds make twenty different blasts and
// one seed always the same, a blast with no nature is its look; the seed made of what every viewer
// was sent tells two shots on one spot apart; a room's walls are found whichever way they face; and
// a ball among them never swells into one, gives what it loses to the sides with room, and in the
// open is as it was.
//
// ge:summary Tests for a blast's own nature and the room round it: seeds, walls, the fitted ball
// ge:keywords test render explosion blast nature seed room fit_ball feel_room corner roof body
// ge:skill render testing
#include <algorithm>
#include <cmath>
#include <vector>

#include "check.hpp"
#include "render/blast_nature.hpp"
#include "render/blast_room.hpp"
#include "render/explosion.hpp"

namespace {

namespace r = ge::render;

struct Plane {
  double n[3], d;  // n . p = d on it; the open side is where n . p > d
};

// A room of planes: the nearest one a ray meets from its open side.
struct Room {
  std::vector<Plane> planes;
  bool operator()(const double from[3], const double dir[3], double reach, r::RoomHit& hit) const {
    bool any = false;
    hit.dist = reach;
    for (const Plane& p : planes) {
      double at = -p.d, along = 0;
      for (int k = 0; k < 3; ++k) {
        at += p.n[k] * from[k];
        along += p.n[k] * dir[k];
      }
      if (along >= -1e-9 || at < 0 || at / -along >= hit.dist) continue;
      hit.dist = at / -along;
      for (int k = 0; k < 3; ++k) hit.normal[k] = p.n[k];
      any = true;
    }
    return any;
  }
};

constexpr double kUp[3] = {0, 1, 0}, kFloor[3] = {0, 0, 0};
constexpr double kRound[6] = {1, 1, 1, 1, 1, 1};
const Plane kGround{{0, 1, 0}, 0};

double volume(const r::BallFit& f) { return f.half[0] * f.half[1] * f.half[2]; }

}  // namespace

TEST(twenty_seeds_make_twenty_blasts_and_one_seed_one) {
  std::vector<r::BlastLook> made;
  for (uint32_t seed = 0; seed < 20; ++seed) {
    made.push_back(r::apply_nature(r::default_look(), r::nature_of(seed, 1)));
    const r::BlastLook again = r::apply_nature(r::default_look(), r::nature_of(seed, 1));
    CHECK_BITS(made.back().radius_m, again.radius_m);
    CHECK_BITS(made.back().smoke_albedo, again.smoke_albedo);
  }
  for (size_t i = 0; i < made.size(); ++i) {
    for (size_t j = 0; j < i; ++j) {
      CHECK(made[i].core_k != made[j].core_k && made[i].smoke != made[j].smoke);
    }
  }
  // Told apart: the blackest smoke half as pale as the palest, sizes a tenth apart and more.
  const auto [soot, pale] = std::minmax_element(
      made.begin(), made.end(), [](auto& a, auto& b) { return a.smoke_albedo < b.smoke_albedo; });
  CHECK(soot->smoke_albedo < 0.5 * pale->smoke_albedo);
  const auto [small, big] = std::minmax_element(
      made.begin(), made.end(), [](auto& a, auto& b) { return a.radius_m < b.radius_m; });
  CHECK(small->radius_m < 0.9 * big->radius_m);
}

TEST(a_blast_with_no_nature_is_its_look) {
  r::Blast b;
  b.seed = 77;
  b.vary = 0;
  const r::BlastLook k = r::made_look(b);
  CHECK_BITS(k.radius_m, r::default_look().radius_m);
  CHECK_BITS(k.core_k, r::default_look().core_k);
  CHECK(k.sparks == r::default_look().sparks);
}

TEST(whatever_its_nature_the_fire_fades_with_no_jump_and_throws_no_more_than_it_may) {
  for (uint32_t seed = 0; seed < 200; ++seed) {
    r::Blast b;
    b.seed = seed;
    b.on_surface = true;
    for (int frame = 9; frame < 24; ++frame) {
      const double now = r::flash_at(b, frame / 60.0).candela;
      const double next = r::flash_at(b, (frame + 1) / 60.0).candela;
      CHECK(next < now && next > 0.7 * now);
    }
    std::vector<r::Spark> out(4096);
    CHECK(r::blast_births(b, out) <= r::blast_births_max(r::look_of(b), b.scale));
  }
}

TEST(a_puff_inside_a_blast_is_made_of_what_the_blast_is) {
  r::Blast big, puff;
  big.seed = 5;
  puff.seed = 77;
  puff.scale = 0.4;
  puff.born_s = 0.05;
  puff.at[0] = 0.3;
  const r::Blast both[2] = {big, puff};
  const r::BlastNature whole = r::nature_of(5, 1), part = r::nature_among(both, 1);
  CHECK(r::whole_of(both, 1) == &both[0] && r::whole_of(both, 0) == nullptr);
  CHECK(part.heat_k == whole.heat_k && part.warm == whole.warm && part.albedo < whole.albedo);
  CHECK(part.size == r::nature_of(77, 1).size);  // its shape is its own
}

TEST(a_seed_of_what_was_sent_tells_two_shots_on_one_spot_apart) {
  const int32_t first[5] = {800, -1200, 88, 4210, 31}, second[5] = {800, -1200, 88, 4980, 31};
  CHECK(r::blast_seed(first) == r::blast_seed(first));
  CHECK(r::blast_seed(first) != r::blast_seed(second));
}

TEST(a_room_finds_its_walls_whichever_way_they_face) {
  // A floor and a wall turned 30 degrees, 0.5 m away.
  const double a = 0.5235987755982988, at[3] = {0, 0, 0};
  const Plane wall{{std::cos(a), 0, std::sin(a)}, -0.5};
  const r::BlastRoom room = r::feel_room(at, kUp, 1.4, Room{{kGround, wall}});
  CHECK(room.felt);
  CHECK(std::abs(room.axis[1][0] - wall.n[0]) < 1e-9 &&
        std::abs(room.axis[1][2] - wall.n[2]) < 1e-9);
  CHECK(std::abs(room.wall[3] - 0.5) <
        1e-9);  // behind the second direction: the wall it faces from
  CHECK(room.wall[2] == r::kOpenM && room.wall[0] == r::kOpenM);
}

TEST(a_ball_bends_to_what_is_there) {
  const double c[3] = {0, 0.47, 0};
  const auto fitted = [&](std::vector<Plane> planes) {
    planes.push_back(kGround);
    return r::fit_ball(r::feel_room(kFloor, kUp, 1.4, Room{planes}), c, 1.4, kRound);
  };
  const r::BallFit open = fitted({});
  const r::BallFit corner = fitted({{{1, 0, 0}, -0.3}, {{0, 0, 1}, -0.3}});
  const r::BallFit roof = fitted({{{0, -1, 0}, -1.2}});  // 1.2 m up
  // On open floor: flat below, a little wider for it.
  CHECK(open.half[0] < 1.4 && open.half[1] > 1.4 && open.half[1] < 1.4 * 1.2);
  // In a corner it is thrown up and out of it.
  CHECK(corner.centre[0] > 0.2 && corner.centre[2] > 0.2 && corner.half[0] > open.half[0] * 1.1);
  // Under a low roof it is a pancake.
  CHECK(roof.half[0] < 0.65 * 1.4 && roof.half[1] > 1.3 * 1.4 && roof.half[2] > 1.3 * 1.4);
  // The gas is the same gas: its volume is kept where there is anywhere for it to go.
  for (const r::BallFit& f : {open, corner, roof}) {
    CHECK(volume(f) > 0.8 * 1.4 * 1.4 * 1.4 && volume(f) < 1.01 * 1.4 * 1.4 * 1.4);
  }
  // Nothing near: the ball it was.
  const r::BallFit air = r::fit_ball(r::feel_room(kFloor, nullptr, 1.4, Room{}), c, 1.4, kRound);
  for (int k = 0; k < 3; ++k) CHECK(air.half[k] == 1.4 && std::abs(air.centre[k] - c[k]) < 1e-12);
}

TEST(smoke_that_rises_to_a_roof_spreads_along_it) {
  r::Blast b;
  b.on_surface = true;
  b.vary = 0;
  b.room = r::feel_room(b.at, b.normal, 1.4, Room{{kGround, {{0, -1, 0}, -3.0}}});
  const r::Fireball early = r::fireball_at(b, 0.2), late = r::fireball_at(b, 2.5);
  CHECK(early.half[1] < 1.2 * early.radius_m);
  CHECK(late.centre[1] < 3.0 && late.half[1] > late.half[0]);
}

TEST(only_the_nearest_body_is_felt) {
  const r::BlastBody near{{1.2, 1, 0}, 0.4, 0.5}, far{{-1.6, 1, 0}, 0.4, 0.5},
      gone{{9, 1, 0}, 0.4, 0.5};
  const r::BlastBody all[3] = {far, near, gone}, one[1] = {gone};
  const r::BlastRoom room = r::feel_room(kFloor, kUp, 1.4, Room{{kGround}}, all);
  CHECK(room.body_r == 0.4 && room.body[0] == 1.2);
  CHECK(r::feel_room(kFloor, kUp, 1.4, Room{{kGround}}, one).body_r == 0);
}
