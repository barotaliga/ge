// games/shooters_edge/client/world_materials.hpp: a map of another family asks nothing of its
// materials; a 46 map read for either look gives a picture for each of its textures and its
// scene reads; the loaded game's things are made with the scene of either look; a frame's eye is
// turned into a map's (units, degrees, both fields of view).
//
// ge:summary Tests for the window's 46 maps: the read for each look, the eye's conversion
// ge:keywords test shooters-edge world-materials read_materials materials_view v46 classic-picture
// ge:skill render brush testing
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "brush/app/bsp_sky.hpp"
#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/q3_set_fixture.hpp"
#include "shooters_edge/client/world_materials.hpp"
#include "shooters_edge/client/world_things.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cc = ge::classic::content;
namespace br = ge::brush;
namespace sc = shooters_edge::client;

struct Set {
  cc::SearchPath files;
  std::vector<uint8_t> map_file;
  br::Map map;
};

bool open(Set& set) {
  std::string error;
  auto files = cc::q3_set_fixture(error);
  for (const auto& f : files)
    if (f.first == std::string("maps/") + cc::kFixtureMap + ".bsp") set.map_file = f.second;
  return !set.map_file.empty() &&
         cc::add_archive(set.files, "pak0.pk3", ge::vfs::write_stored_zip(files), error) &&
         br::read_bsp(set.map_file, &set.map, &error);
}

// A game's things that draw nothing, and what the read handed them.
int things_made = 0;
bool things_whole = false;

class NoThings final : public sc::WorldThings {
 public:
  ge::brush::app::MeshRoom room() const override { return {}; }
  sc::ThingsDrawn frame(const sc::ThingsFrame&) override { return {}; }
  bool stood_in() const override { return false; }
};

std::unique_ptr<sc::WorldThings> make_no_things(const sc::ThingsRead& read) {
  ++things_made;
  things_whole = read.files != nullptr && read.scene != nullptr && read.book != nullptr &&
                 read.pictures != nullptr && read.map != nullptr && read.figures.size() == 2;
  return std::make_unique<NoThings>();
}

}  // namespace

TEST(a_map_of_another_family_asks_nothing_of_its_materials) {
  std::vector<uint8_t> file;
  std::string error;
  CHECK(br::write_bsp(br::sample_fixture(), br::Family::v38, &file, &error));
  const cc::SearchPath files;
  CHECK(sc::read_materials(files, "halls", file, true) == nullptr);
  CHECK(sc::read_materials(files, "halls", file, false) == nullptr);
}

TEST(a_46_map_is_read_for_either_look) {
  Set set;
  CHECK(open(set));
  for (const bool classic : {true, false}) {
    sc::MaterialsReadPtr read =
        sc::read_materials(set.files, cc::kFixtureMap, set.map_file, classic);
    CHECK(read != nullptr);
    if (!read) continue;
    CHECK(sc::materials_pictures(*read).size() == set.map.textures.size());
    ge::brush::app::SkyPick sky;
    std::string error;
    CHECK(sc::read_materials_scene(*read, set.files, set.map, sky, error));
    CHECK(error.empty());
  }
}

TEST(the_games_things_are_made_with_the_scene_of_either_look) {
  Set set;
  CHECK(open(set));
  const std::vector<std::string> figures = {"sarge/default", ""};
  for (const bool classic : {true, false}) {
    sc::MaterialsReadPtr read =
        sc::read_materials(set.files, cc::kFixtureMap, set.map_file, classic);
    CHECK(read != nullptr);
    if (!read) continue;
    things_made = 0;
    things_whole = false;
    ge::brush::app::SkyPick sky;
    std::string error;
    CHECK(sc::read_materials_scene(*read, set.files, set.map, sky, error, make_no_things, figures));
    CHECK(things_made == 1);
    CHECK(things_whole);
  }
}

TEST(a_frames_eye_is_a_maps_in_units_and_degrees) {
  ge::render::FrameView view;
  view.eye[0] = 1.0;   // 40 units along the map's x
  view.eye[1] = 0.5;   // 20 units up
  view.eye[2] = -2.0;  // 80 units back along the map's y
  view.heading = 0;    // toward the world's +z: the map's +y, a yaw of 90
  view.pitch = 0.1;    // up: a map's pitch is positive down
  view.fov_y = 2.0 * std::atan(0.75);
  view.time_s = 3.5;
  view.near_m = 0.1;
  const ge::brush::app::MaterialView eye = sc::materials_view(view, 640, 480);
  CHECK(std::fabs(eye.eye[0] - 40) < 1e-3f && std::fabs(eye.eye[1] + 80) < 1e-3f &&
        std::fabs(eye.eye[2] - 20) < 1e-3f);
  CHECK(std::fabs(eye.yaw - 90) < 1e-3f);
  CHECK(std::fabs(eye.pitch + 0.1f * 57.29578f) < 1e-3f);
  CHECK(std::fabs(eye.fov_y - 73.7398f) < 1e-2f && std::fabs(eye.fov_x - 90) < 1e-2f);
  CHECK(eye.seconds == 3.5f && std::fabs(eye.near_units - 4) < 1e-4f);
}
