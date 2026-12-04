// The hot map (games/shooters_edge/livemap/hot_map.hpp) on a compiled map with a lava pool: a
// death in the pool is named lava and one on the hall's floor is left the world's; many points
// in one place draw as one circle, redder at its middle than the plate; the rate view leaves out
// a place nobody spent time at; the picture keeps the plate's size.
//
// ge:summary Tests: the hot map names a death's liquid and draws merged circles over the plate
// ge:keywords test hot-map hotspots name_liquids draw_hot_map lava circles rate
// ge:skill map-design bots testing
#include <string>
#include <vector>

#include "brush/compile/compile.hpp"
#include "brush/compile/plan.hpp"
#include "check.hpp"
#include "shooters_edge/livemap/hot_map.hpp"

namespace lv = shooters_edge::livemap;
namespace mc = ge::brush::mapc;
namespace sb = ge::shooterbots;

namespace {

constexpr const char* kPlan = R"(# a hall and a lava pool
room hall z=0..256 box 0,0 640,512
room pool z=-64..256 box 640,0 1024,512
liquid z=-64..-8 box 640,0 1024,512 kind=lava tex=*lava1
light 512,256,200 300
entity info_player_deathmatch 64,64,24 angle=0
)";

const lv::Plate& plate() {
  static const lv::Plate made = [] {
    mc::Source src;
    std::string error;
    CHECK_MSG(mc::read_plan(kPlan, &src, &error), error);
    std::vector<uint8_t> bytes;
    mc::CompileReport rep;
    CHECK_MSG(mc::compile_map(src, {}, &bytes, &rep, &error), error);
    std::vector<uint8_t> pal(768);
    for (size_t i = 0; i < 768; ++i) pal[i] = static_cast<uint8_t>(i / 3);
    lv::Plate p;
    CHECK_MSG(lv::build_plate(bytes, "pool", pal, 512, &p, &error), error);
    return p;
  }();
  return made;
}

const uint8_t* pixel(const ge::ui::Image& img, float x, float y) {
  return &img.rgba[(static_cast<size_t>(y) * static_cast<size_t>(img.width) +
                    static_cast<size_t>(x)) *
                   4];
}

}  // namespace

TEST(a_death_in_the_pool_is_named_lava) {
  sb::HotSpots h;
  h.events.push_back({sb::HotKind::death, {}, {832, 256, -30}, 0, 0, "world"});
  h.events.push_back({sb::HotKind::death, {}, {100, 100, 24}, 0, 0, "world"});
  h.events.push_back({sb::HotKind::death, {}, {832, 256, 200}, 0, 0, "world"});  // high over it
  CHECK(lv::name_liquids(h, plate()) == 1);
  CHECK(h.events[0].what == "lava" && h.events[1].what == "world" && h.events[2].what == "world");
}

TEST(many_points_draw_as_one_circle_over_the_plate) {
  sb::HotSpots h;
  for (int i = 0; i < 40; i++)
    h.events.push_back(
        {sb::HotKind::hurt,
         {},
         {300.0f + static_cast<float>(i % 5), 250.0f + static_cast<float>(i % 7), 24},
         20,
         0,
         "world"});
  lv::HotMapView v;
  CHECK(lv::hot_map_spots(h, sb::HotLayer::danger, v).size() == 1);
  const ge::ui::Image img = lv::draw_hot_map(plate(), h, v);
  CHECK(img.width == plate().image.width && img.height == plate().image.height);
  const float x = plate().frame.px(302), y = plate().frame.py(253);
  const uint8_t* was = pixel(plate().image, x + 12, y);
  const uint8_t* now = pixel(img, x + 12, y);
  CHECK_MSG(
      now[0] > was[0] && now[0] > now[2],
      std::to_string(now[0]) + " " + std::to_string(now[2]) + " was " + std::to_string(was[0]));
  // By rate: nobody is known to have spent time there, so the place is left out.
  v.rate = true;
  CHECK(lv::hot_map_spots(h, sb::HotLayer::danger, v).empty());
  sb::add_stay(h, {300, 250, 24}, 60, 200);
  CHECK(lv::hot_map_spots(h, sb::HotLayer::danger, v).size() == 1);
}
