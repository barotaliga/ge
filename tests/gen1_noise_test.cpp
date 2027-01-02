// Who hears a shot (kits/gen1/noise.hpp), on a row of rooms joined by lines: open, shut, and
// marked to stop sound.
//
// ge:summary Tests noise spreading through rooms: open lines, shut doors, lines that stop sound
// ge:keywords test gen1 noise hear alert rooms door sound-block
// ge:skill gen1 testing
#include <utility>
#include <vector>

#include "check.hpp"
#include "gen1/noise.hpp"

namespace g1 = ge::gen1;
namespace sc = ge::sectors;

namespace {

struct Join {
  int a = 0, b = 0;
  bool stops = false;
};

// Rooms 128 high, joined by the lines given. Only what noise asks is there.
g1::Level rooms(int count, const std::vector<Join>& joins) {
  g1::Map map;
  sc::Form& form = map.form;
  form.corners.resize(2);
  form.corners[1].x = g1::from_units(64);
  for (int i = 0; i < count; ++i) {
    form.rooms.emplace_back().ceiling.height = g1::from_units(128);
    form.sides.emplace_back().room = i;
  }
  for (const Join& j : joins) {
    sc::Line& line = form.lines.emplace_back();
    line.to = 1;
    line.front = j.a;
    line.back = j.b;
    line.flags = sc::kTwoSided | (j.stops ? sc::kStopsSound : 0);
  }
  sc::finish_form(&form);
  return g1::make_level(std::move(map));
}

using Heard = std::vector<int>;
constexpr int kNo = g1::kNone;

}  // namespace

TEST(noise_goes_through_open_lines_and_not_through_a_shut_door) {
  g1::Level level = rooms(4, {{0, 1}, {2, 1}, {2, 3}});
  level.map.form.rooms[3].ceiling.height = {};
  g1::Noise noise;
  CHECK(noise.heard_in(1) == kNo);
  g1::spread_noise(level, noise, 0, 7);
  CHECK((noise.heard == Heard{7, 7, 7, kNo}));
  level.map.form.rooms[3].ceiling.height = g1::from_units(1);
  level.map.form.rooms[1].ceiling.height = {};
  g1::spread_noise(level, noise, 3, 9);
  CHECK((noise.heard == Heard{7, 7, 9, 9}));  // the others remember the last they heard
}

TEST(the_second_line_that_stops_sound_ends_it) {
  const g1::Level level = rooms(5, {{0, 1, true}, {1, 2}, {2, 3, true}, {3, 4}});
  g1::Noise noise;
  g1::spread_noise(level, noise, 0, 1);
  CHECK((noise.heard == Heard{1, 1, 1, kNo, kNo}));
}

TEST(a_way_round_without_a_stopping_line_carries_it_on) {
  // Room 1 is next door through a stopping line, and loud by way of 4 and 5: so 2 hears it.
  for (const bool way_round : {false, true}) {
    std::vector<Join> joins{{0, 1, true}, {1, 2, true}, {2, 3}, {0, 4}};
    if (way_round) joins.insert(joins.end(), {{4, 5}, {5, 1}});
    const g1::Level level = rooms(6, joins);
    g1::Noise noise;
    g1::spread_noise(level, noise, 0, 1);
    CHECK((noise.heard == (way_round ? Heard{1, 1, 1, 1, 1, 1} : Heard{1, 1, kNo, kNo, 1, kNo})));
  }
}
