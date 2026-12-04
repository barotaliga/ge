// A map's hot spots (genres/shooterbots/hotspots.hpp): the file written and read back the same, a
// bad line refused with its number, a recording merged once, the layers' points and weights, a
// thousand dots merged into the places they came from with the heaviest first, the time spent per
// cube and the rate it gives a spot, and the camping spot told by kills and speed.
//
// ge:summary Tests: the hot spot file's round trip, merge, layers, merged spots, rates, camps
// ge:keywords test hotspots hot-file round-trip merge cluster layers stay rate camp
// ge:skill shooterbots bots testing
#include <string>
#include <vector>

#include "check.hpp"
#include "core/prng.hpp"
#include "shooterbots/hotspots.hpp"

namespace sb = ge::shooterbots;

namespace {

sb::HotSpots sample() {
  sb::HotSpots h;
  h.map = "dm3";
  h.game = "quake";
  h.sources.push_back({"4on4 a vs b [dm3].mvd", 1200.5, 5});
  h.events.push_back({sb::HotKind::hit, {10, 20, 30}, {400, -20, 88}, 45, 310, "rl"});
  h.events.push_back({sb::HotKind::kill, {12, 22, 30}, {410, -25, 88}, 0, 15, "lg"});
  h.events.push_back({sb::HotKind::hurt, {}, {-300, 64, 24}, 10, 0, "lava"});
  h.events.push_back({sb::HotKind::death, {}, {-310, 60, 0}, 0, 0, "lava"});
  h.events.push_back({sb::HotKind::jump, {0, 0, 24}, {128, 64, 216}, 0, 0, "rocket"});
  sb::add_stay(h, {10, 20, 30}, 12.5f, 100);
  sb::add_stay(h, {20, 30, 40}, 7.5f, 300);  // the same cube: 20 s at 175
  sb::add_stay(h, {400, -20, 88}, 3, 320);
  return h;
}

}  // namespace

TEST(the_file_reads_back_as_written) {
  const sb::HotSpots h = sample();
  const std::string text = sb::write_hotspots(h);
  CHECK(text.rfind("ge-hotspots 1\nmap dm3\ngame quake\n", 0) == 0);
  CHECK(text.find("source 1200.5 5 4on4 a vs b [dm3].mvd\n") != std::string::npos);
  CHECK(text.find("hit 10 20 30 400 -20 88 45 rl 310\n") != std::string::npos);
  CHECK(text.find("death -310 60 0 lava\n") != std::string::npos);
  CHECK(text.find("stay 32 32 32 20.0 175\n") != std::string::npos);
  sb::HotSpots back;
  std::string error;
  CHECK_MSG(sb::read_hotspots(text, back, error), error);
  CHECK(back.map == "dm3" && back.game == "quake");
  CHECK(back.sources.size() == 1 && back.sources[0].name == "4on4 a vs b [dm3].mvd");
  CHECK(back.events.size() == 5 && back.stays.size() == 2);
  CHECK(sb::write_hotspots(back) == text);
}

TEST(a_bad_line_is_refused_with_its_number) {
  sb::HotSpots h;
  std::string error;
  CHECK(!sb::read_hotspots("ge-hotspots 1\nmap dm3\nfrob 1 2 3\n", h, error));
  CHECK_MSG(error.find("line 3") != std::string::npos && error.find("next:") != std::string::npos,
            error);
  CHECK(!sb::read_hotspots("ge-hotspots 9\n", h, error));
  CHECK(!sb::read_hotspots("", h, error));
  CHECK(!sb::read_hotspots("ge-hotspots 1\nhit 1 2 3 4 5 6\n", h, error));
}

TEST(a_recording_merges_once) {
  sb::HotSpots all = sample();
  sb::HotSpots more = sample();
  CHECK(!sb::merge_hotspots(all, more));
  CHECK(all.events.size() == 5);
  more.sources[0].name = "another.mvd";
  CHECK(sb::merge_hotspots(all, more));
  CHECK(all.events.size() == 10 && all.sources.size() == 2 && all.stays.size() == 2);
  CHECK(sb::stay_seconds(all, {32, 32, 32}, 8) == 40);
}

TEST(the_layers_weigh_damage_and_kills) {
  const sb::HotSpots h = sample();
  const std::vector<sb::HotPoint> attack = sb::layer_points(h, sb::HotLayer::attack);
  CHECK(attack.size() == 2 && attack[0].weight == 45 && attack[1].weight == sb::kKillWeight);
  CHECK(attack[1].kill && attack[1].speed == 15);
  const std::vector<sb::HotPoint> danger = sb::layer_points(h, sb::HotLayer::danger);
  CHECK(danger.size() == 4);
  CHECK(sb::layer_points(h, sb::HotLayer::liquid).size() == 1);
  CHECK(sb::layer_points(h, sb::HotLayer::deaths).size() == 2);
  CHECK(sb::layer_points(h, sb::HotLayer::jump_to)[0].at.z == 216);
}

TEST(a_thousand_dots_merge_into_their_places) {
  ge::core::Rng rng = ge::core::make_rng(7);
  std::vector<sb::HotPoint> points;
  // 700 round one place, 250 round another 600 units off, 50 on the floor above the first.
  const auto scatter = [&](int n, float x, float y, float z) {
    for (int i = 0; i < n; i++)
      points.push_back({{x + static_cast<float>(ge::core::range(rng, -30, 30)),
                         y + static_cast<float>(ge::core::range(rng, -30, 30)), z},
                        1,
                        0,
                        false});
  };
  scatter(700, 100, 100, 24);
  scatter(250, 700, 100, 24);
  scatter(50, 100, 100, 280);
  const std::vector<sb::HotSpot> spots = sb::cluster_points(points, 96);
  CHECK_MSG(spots.size() == 3, std::to_string(spots.size()));
  CHECK(spots[0].count == 700 && spots[1].count == 250 && spots[2].count == 50);
  CHECK(std::fabs(spots[0].at.x - 100) < 4 && std::fabs(spots[1].at.x - 700) < 4);
  CHECK(spots[2].at.z == 280);
  CHECK(spots[0].radius > 10 && spots[0].radius < 40);
}

TEST(the_time_spent_turns_weight_into_a_rate) {
  sb::HotSpots h;
  // A corridor everyone runs (600 s spent) and a corner few stand in (30 s), the same damage.
  for (int i = 0; i < 10; i++) {
    h.events.push_back({sb::HotKind::hurt, {}, {32, 32, 32}, 50, 0, "world"});
    h.events.push_back({sb::HotKind::hurt, {}, {1032, 32, 32}, 50, 0, "world"});
  }
  sb::add_stay(h, {32, 32, 32}, 600, 320);
  sb::add_stay(h, {1032, 32, 32}, 30, 40);
  std::vector<sb::HotSpot> spots =
      sb::cluster_points(sb::layer_points(h, sb::HotLayer::danger), 96);
  CHECK(spots.size() == 2 && spots[0].weight == spots[1].weight);
  sb::rate_spots(h, spots, 96, 20);
  CHECK(spots[0].at.x > 1000 && spots[0].seconds == 30 && spots[0].rate == 1000);
  CHECK(spots[1].rate == 50);
  sb::rate_spots(h, spots, 96, 60);  // the corner is under the least time asked: no rate
  CHECK(spots[0].at.x < 100 && spots[1].rate == 0);
}

TEST(many_kills_by_slow_attackers_is_a_camping_spot) {
  sb::HotSpots h;
  for (int i = 0; i < 4; i++) {
    h.events.push_back({sb::HotKind::kill, {0, 0, 24}, {500, 0, 24}, 0, 20, "rl"});
    h.events.push_back({sb::HotKind::kill, {2000, 0, 24}, {2500, 0, 24}, 0, 380, "rl"});
  }
  const std::vector<sb::HotSpot> spots =
      sb::cluster_points(sb::layer_points(h, sb::HotLayer::kills), 96);
  CHECK(spots.size() == 2);
  for (const sb::HotSpot& s : spots) CHECK(sb::is_camp(s) == (s.at.x < 1000));
}
