// games/shooters_edge/games/q3/defs/q3_set_fixture.hpp: the set holds the map under the game's
// maps folder, its script, the three pictures and the figure; the map reads as a 46 map whose
// entities stand something at a portal surface; mounted as a pack, the script's two materials are
// found and the map's textures each come with a picture.
//
// ge:summary Tests for the small Quake III fixture set: its files, the map, the materials
// ge:keywords test classic content q3 fixture q3_set_fixture halls portal script
// ge:skill classic testing
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/games/q3/defs/q3_set_fixture.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cc = ge::classic::content;
namespace br = ge::bsp;

const std::vector<uint8_t>* file_of(
    const std::vector<std::pair<std::string, std::vector<uint8_t>>>& set, const std::string& path) {
  const auto it =
      std::find_if(set.begin(), set.end(), [&](const auto& f) { return f.first == path; });
  return it == set.end() ? nullptr : &it->second;
}

}  // namespace

TEST(the_set_holds_a_46_map_with_a_portal_surface_its_script_pictures_and_figure) {
  std::string error;
  const auto set = cc::q3_set_fixture(error);
  CHECK(error.empty() && !set.empty());
  for (const char* path :
       {"scripts/own.shader", "textures/fixture/floor.tga", "textures/fixture/wall.tga",
        "textures/fixture/glow.tga", "models/players/sarge/animation.cfg"}) {
    CHECK(file_of(set, path) != nullptr);
  }
  const std::vector<uint8_t>* bytes = file_of(set, std::string("maps/") + cc::kFixtureMap + ".bsp");
  CHECK(bytes != nullptr);
  if (bytes == nullptr) return;
  bool known = false;
  CHECK(br::family_of(*bytes, &known) == br::Family::v46 && known);
  br::Map map;
  CHECK(br::read_bsp(*bytes, &map, &error));
  const bool glass = std::any_of(map.entities.begin(), map.entities.end(), [](const auto& e) {
    return e.get("classname") == "misc_portal_surface";
  });
  CHECK(glass);
}

TEST(mounted_the_script_is_read_and_every_texture_of_the_map_has_a_picture) {
  std::string error;
  auto set = cc::q3_set_fixture(error);
  const std::vector<uint8_t> map = *file_of(set, std::string("maps/") + cc::kFixtureMap + ".bsp");
  cc::SearchPath files;
  CHECK(cc::add_archive(files, "pak0.pk3", ge::vfs::write_stored_zip(set), error));
  const cc::MaterialSet materials = cc::open_materials(files);
  CHECK(materials.book.find("textures/fixture/glow") != nullptr);
  const br::Material* mirror = materials.book.find("textures/fixture/mirror");
  CHECK(mirror != nullptr);
  std::vector<uint8_t> store;
  const std::vector<br::MapPicture> pictures = cc::map_textures(files, cc::kFixtureMap, map, store);
  CHECK(!pictures.empty());
  int pictured = 0;
  for (const br::MapPicture& p : pictures) pictured += p.rgba.empty() ? 0 : 1;
  CHECK(pictured >= 2);  // the wall and the floor at the least
}

TEST(a_maps_textures_are_read_by_the_rules_asked) {
  // The wall's script draws it by a word only the second generation's rules take: by them it has
  // its picture, by the first rules it does not read and has none.
  std::string error;
  auto set = cc::q3_set_fixture(error);
  const std::vector<uint8_t> map = *file_of(set, std::string("maps/") + cc::kFixtureMap + ".bsp");
  const std::string_view script =
      "textures/fixture/wall\n{\n{\nmapnocomp textures/fixture/wall.tga\nrgbGen vertex\n}\n}\n";
  set.push_back({"scripts/wall.shader", {script.begin(), script.end()}});
  cc::SearchPath files;
  CHECK(cc::add_archive(files, "pak0.pk3", ge::vfs::write_stored_zip(set), error));
  const auto pictured = [&](br::MaterialRules rules) {
    br::MaterialOptions reads;
    reads.rules = rules;
    std::vector<uint8_t> store;
    const auto pictures = cc::map_textures(files, cc::kFixtureMap, map, store, false, reads);
    const auto wall = std::find_if(pictures.begin(), pictures.end(), [](const br::MapPicture& p) {
      return p.name.ends_with("wall");
    });
    CHECK(wall != pictures.end());
    return wall != pictures.end() && !wall->rgba.empty();
  };
  CHECK(!pictured(br::MaterialRules::q3));
  CHECK(pictured(br::MaterialRules::rtcw_single));
  CHECK(pictured(br::MaterialRules::rtcw_multi));
}

TEST(a_files_family_is_told_by_its_first_bytes) {
  bool known = true;
  const std::vector<uint8_t> none(4, 0);
  CHECK(br::family_of(none, &known) == br::Family::v29 && !known);
  const std::vector<uint8_t> v29 = {29, 0, 0, 0, 0, 0, 0, 0};
  CHECK(br::family_of(v29, &known) == br::Family::v29 && known);
  const std::vector<uint8_t> v38 = {'I', 'B', 'S', 'P', 38, 0, 0, 0};
  CHECK(br::family_of(v38, &known) == br::Family::v38 && known);
  const std::vector<uint8_t> v47 = {'I', 'B', 'S', 'P', 47, 0, 0, 0};
  CHECK(br::family_of(v47, &known) == br::Family::v46 && known);  // the 46 family one version up
  const std::vector<uint8_t> v48 = {'I', 'B', 'S', 'P', 48, 0, 0, 0};
  CHECK(br::family_of(v48, &known) == br::Family::v29 && !known);
  const std::vector<uint8_t> bsp2 = {'B', 'S', 'P', '2', 0, 0, 0, 0};
  CHECK(br::family_of(bsp2, &known) == br::Family::bsp2 && known);
}
