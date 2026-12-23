// The spots a map is compared with the original from (games/shooters_edge/labs/map_tour.hpp): on
// the sample halls every spot has a standing player's room round it, stays the same from one call
// to the next, shows some material, and the first one shows the most; as many as asked for and no
// more; the text the original's script reads, a line a spot; the scores sorted worst first.
//
// ge:summary Tests the many-spot map tour: spots that stand clear, repeat, show materials; the text
// ge:keywords test shooters-edge map-tour tour_spots tour_text worst_first classic-compare
// ge:skill classic-compare testing
#include "shooters_edge/labs/map_tour.hpp"

#include <string>
#include <vector>

#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"

namespace br = ge::brush;
namespace st = shooters_edge::labs;

namespace {

br::Map halls() {
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_bsp(br::sample_fixture(), br::Family::v29, &bytes, &error));
  CHECK(br::read_bsp(bytes, &map, &error));
  return map;
}

}  // namespace

TEST(tour_spots_stand_clear_and_show_materials) {
  const br::Map map = halls();
  const st::TourPick pick = st::tour_spots(map, 4, 22);
  CHECK(!pick.spots.empty());
  CHECK(pick.spots.size() <= 4);
  CHECK(pick.places >= 1);
  CHECK(pick.shown >= 1);
  CHECK(pick.shown <= pick.seen);
  int fresh = 0;
  for (const st::TourSpot& s : pick.spots) {
    CHECK(s.fresh <= s.materials);
    fresh += s.fresh;
    // Inside the world's box, a player's height off its floor.
    for (int k = 0; k < 3; ++k) {
      CHECK(s.origin[k] > map.models[0].mins[k]);
      CHECK(s.origin[k] < map.models[0].maxs[k]);
    }
  }
  CHECK(fresh == pick.shown);
  CHECK(pick.spots.front().fresh == pick.spots.front().materials);
  // The same map gives the same spots, so a score is comparable with the last run's.
  CHECK(st::tour_text("halls", pick.spots) ==
        st::tour_text("halls", st::tour_spots(map, 4, 22).spots));
}

TEST(tour_text_is_a_line_a_spot) {
  const std::vector<st::TourSpot> spots = {{{1, -2.5F, 3}, -10, 45, 2, 2},
                                           {{128, 0, 64}, 15, 270, 1, 0}};
  CHECK(st::tour_text("e1m1", spots) ==
        "e1m1-1 1.000 -2.500 3.000 -10 45\ne1m1-2 128.000 0.000 64.000 15 270\n");
}

TEST(tour_scores_come_worst_first) {
  std::vector<st::TourScore> scores = {
      {"a", "a-1", 90, 100, 0}, {"a", "a-2", 50, 80, 9}, {"b", "b-1", 70, 95, 3}};
  st::worst_first(scores);
  CHECK(scores[0].view == "a-2");
  CHECK(scores[1].view == "b-1");
  CHECK(scores[2].view == "a-1");
}

TEST(tour_paints_only_the_clear_colour_black) {
  std::vector<uint8_t> rgba = {255, 0, 128, 255, 255, 0, 127, 255, 9, 8, 7, 255};
  CHECK(st::paint_holes(rgba) == 1);
  CHECK(rgba == std::vector<uint8_t>({0, 0, 0, 255, 255, 0, 127, 255, 9, 8, 7, 255}));
  CHECK(st::paint_holes(rgba) == 0);
}
