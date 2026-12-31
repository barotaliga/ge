// RtCW's things that hang on another's tag (rtcw_hung.hpp): the list read from a level's texts,
// a wheel that stands at its truck's tag and turns with it, one that hangs on a hung thing, one
// whose owner is not in the frame, and a tag the model lacks.
//
// ge:summary Tests RtCW's hung things: the list, the tag's place and turn, chains, a missing owner
// ge:keywords test rtcw hung tag wheel attach-to-tag tag-connect scene
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/client/rtcw_hung.hpp"

#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "morph/write.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

namespace {

constexpr int32_t kMover = 4, kHangs = 0x80000, kTruck = 90, kWheel = 91, kNut = 92;

// A truck with a wheel's tag 10 ahead, and a second frame where it is 20 ahead.
std::string truck_file() {
  ge::morph::Model m;
  m.st = {0, 0, 1, 0, 0, 1};
  m.indices = {0, 1, 2};
  m.source_vertex = {0, 1, 2};
  m.skin_paths = {"skin.tga"};
  m.tag_names = {"tag_wheel"};
  ge::morph::Frame f;
  f.positions = {0, 0, 0, 8, 0, 0, 0, 8, 0};
  f.tags.resize(1);
  f.tags[0].origin = {10, 0, 0};
  m.frames = {f, f};
  m.frames[1].tags[0].origin = {20, 0, 0};
  const std::vector<uint8_t> bytes = ge::morph::write_model3(m);
  return {bytes.begin(), bytes.end()};
}

std::vector<std::string> level_texts(const char* tag) {
  std::vector<std::string> t(2048);
  t[32 + 1] = "truck.md3";
  t[32 + 2] = "wheel.md3";
  t[1136 + 1] = std::string("91 90 ") + tag;
  t[1136 + 2] = "92 91 tag_wheel";
  return t;
}

gc::RtcwEntityState told(int32_t number, int32_t model) {
  gc::RtcwEntityState s{};
  s.number = number;
  s.type = kMover;
  s.model2 = model;
  return s;
}

std::vector<gc::RtcwEntityState> truck_and_wheel() {
  std::vector<gc::RtcwEntityState> all = {told(kTruck, 1), told(kWheel, 2)};
  all[0].pos.base[0] = 100;
  all[0].apos.base[1] = 90;
  all[1].flags = kHangs;
  all[1].apos.base[0] = 30;
  return all;
}

const cl::RtcwSceneModel* drawn(const cl::RtcwScene& scene, int32_t entity) {
  for (const cl::RtcwSceneModel& m : scene.models)
    if (m.entity == entity) return &m;
  return nullptr;
}

cl::RtcwScene seen(const std::vector<gc::RtcwEntityState>& all, const char* tag = "tag_wheel") {
  int opened = 0;
  cl::RtcwTagModels tags([&opened](const std::string& name, std::string& text) {
    if (name != "truck.md3") return false;
    ++opened;
    text = truck_file();
    return true;
  });
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(level_texts(tag), gc::RtcwRelease::kSingle, 0);
  cl::RtcwSceneIn in;
  in.entities = all;
  in.time_ms = 1000;
  in.tags = &tags;
  cl::RtcwScene out;
  cl::rtcw_scene(book, in, &out);
  cl::rtcw_scene(book, in, &out);
  CHECK(opened <= 1);
  return out;
}

bool near(float a, float b) { return std::fabs(a - b) < 0.001f; }

}  // namespace

TEST(the_list_is_read_in_each_releases_numbers) {
  const std::vector<cl::RtcwHung> one =
      cl::rtcw_hung_list(level_texts("tag_wheel"), gc::RtcwRelease::kSingle);
  CHECK(one.size() == 2 && one[0].entity == kWheel && one[0].on == kTruck);
  CHECK(one[0].tag == "tag_wheel");
  std::vector<std::string> match(2048);
  match[size_t(gc::rtcw_mp_text(1136)) + 1] = "5 6 tag_a";
  CHECK(cl::rtcw_hung_list(match, gc::RtcwRelease::kMulti).size() == 1);
}

TEST(a_wheel_stands_at_its_trucks_tag_and_turns_with_it) {
  std::vector<gc::RtcwEntityState> all = truck_and_wheel();
  const cl::RtcwScene scene = seen(all);
  const cl::RtcwSceneModel* wheel = drawn(scene, kWheel);
  CHECK(wheel != nullptr);
  if (wheel == nullptr) return;
  // The truck looks along +y; the wheel tips on its own by 30 degrees.
  CHECK(near(wheel->origin[0], 100) && near(wheel->origin[1], 10));
  CHECK(near(wheel->axes[0][1], 0.8660254f) && near(wheel->axes[0][2], -0.5f));
  // In the truck's second frame the tag is further on.
  all[0].frame = 1;
  const cl::RtcwScene later = seen(all);
  const cl::RtcwSceneModel* moved = drawn(later, kWheel);
  CHECK(moved != nullptr && near(moved->origin[1], 20));
}

TEST(what_hangs_on_a_hung_thing_follows_both) {
  std::vector<gc::RtcwEntityState> all = truck_and_wheel();
  all[1].model2 = 1;  // the wheel is a truck too, so it has the tag
  all[1].apos.base[0] = 0;
  all.push_back(told(kNut, 2));
  all[2].flags = kHangs;
  const cl::RtcwScene scene = seen(all);
  const cl::RtcwSceneModel* nut = drawn(scene, kNut);
  CHECK(nut != nullptr && near(nut->origin[0], 100) && near(nut->origin[1], 20));
}

TEST(nothing_hangs_on_what_is_not_in_the_frame) {
  std::vector<gc::RtcwEntityState> all = truck_and_wheel();
  all.erase(all.begin());
  CHECK(drawn(seen(all), kWheel) == nullptr);
}

TEST(a_tag_the_model_lacks_is_its_owners_middle) {
  const cl::RtcwScene scene = seen(truck_and_wheel(), "tag_none");
  const cl::RtcwSceneModel* wheel = drawn(scene, kWheel);
  CHECK(wheel != nullptr && near(wheel->origin[0], 100) && near(wheel->origin[1], 0));
}
