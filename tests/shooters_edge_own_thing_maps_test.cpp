// games/shooters_edge/client/world/own_thing_maps.hpp: a player's bumps, shine and glow beside a
// model's picture are laid on the material the model is drawn by, with his picture or with the
// game's; a picture with none leaves its material as it was, and so does one that begins with a
// reflection.
//
// ge:summary Tests a player's bumps and glow laid on the models of a game drawn by materials
// ge:keywords test own-textures own-maps models dress_things luma normal-map wear_surface
// ge:skill classic bsp testing
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "assets/tga.hpp"
#include "bsp/app/material_scene.hpp"
#include "bsp/app/material_surface.hpp"
#include "bsp/map.hpp"
#include "bsp/material.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/world/own_thing_maps.hpp"
#include "temp_dir.hpp"
#include "vfs/zip.hpp"

namespace ba = ge::bsp::app;
namespace br = ge::bsp;
namespace ct = ge::classic::content;
namespace fs = std::filesystem;
namespace sc = shooters_edge::client;

namespace {

std::vector<uint8_t> flat(const std::vector<uint8_t>& texel) {
  ge::assets::Image img{4, 4, {}};
  for (int i = 0; i < 16; ++i) img.rgba.insert(img.rgba.end(), texel.begin(), texel.end());
  return ge::assets::encode_tga(img, true);
}

void write(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

}  // namespace

TEST(a_things_material_wears_the_maps_a_player_puts_beside_its_picture) {
  const ct::Profile* q3 = ct::find_profile("q3");
  const fs::path root = fs::temp_directory_path() / "ge_own_thing_maps";
  ge::test::clear_dir(root);
  const fs::path base = root / std::string(q3->base_dir), worn = base / "models" / "p";
  std::vector<std::pair<std::string, std::vector<uint8_t>>> theirs;
  for (const char* name : {"blue", "red", "plain", "shiny"})
    theirs.emplace_back(std::string("models/p/") + name + ".tga", flat({80, 80, 80, 40}));
  write(base / "pak0.pk3", ge::vfs::write_stored_zip(theirs));
  // His own blue with everything beside it; bumps and a glow alone beside the game's red.
  write(worn / "blue.tga", flat({200, 10, 10, 255}));
  write(worn / "blue_norm.tga", flat({200, 128, 200, 90}));
  write(worn / "blue_rough.tga", flat({60, 60, 60, 255}));
  write(worn / "red_norm.tga", flat({40, 128, 200, 255}));
  write(worn / "red_luma.tga", flat({0, 250, 0, 255}));
  write(worn / "shiny_norm.tga", flat({40, 128, 200, 255}));
  ct::SearchPath files;
  std::string error;
  CHECK_MSG(ct::open_game_dir(root.string(), base.filename().string(), files, error, *q3), error);

  const br::ScriptFile script{"p.shader",
                              "models/p/shiny\n{\n{\nmap models/p/plain.tga\ntcGen environment\n}\n"
                              "{\nmap models/p/shiny.tga\nblendFunc blend\n}\n}\n"
                              // The red skin again, its alpha a mask: the picture is shared.
                              "models/p/masked\n{\n{\nmap models/p/plain.tga\n}\n"
                              "{\nmap models/p/red.tga\nblendFunc blend\n}\n}\n"};
  const br::MaterialBook book = br::read_materials({&script, 1});
  const ba::PictureSource source = [&](std::string_view name, ge::assets::Image* out) {
    auto img = ct::open_picture(files, name);
    if (img) *out = std::move(*img);
    return img.has_value();
  };
  ba::MaterialScene scene = ba::things_scene(br::Map{}, {});
  const uint32_t blue = ba::add_entity_material(scene, book, source, "models/p/blue"),
                 red = ba::add_entity_material(scene, book, source, "models/p/red"),
                 plain = ba::add_entity_material(scene, book, source, "models/p/plain"),
                 shiny = ba::add_entity_material(scene, book, source, "models/p/shiny"),
                 masked = ba::add_entity_material(scene, book, source, "models/p/masked");
  CHECK(sc::dress_things(scene, files, "q3dm1") == 2);

  const auto picture = [&](uint32_t row, int stage) -> const ba::ScenePicture& {
    return scene.pictures[scene.materials[row].pictures[size_t(stage)][0][0]];
  };
  CHECK(scene.materials[blue].surface >= 0);
  const std::vector<uint8_t>& feel =
      scene.pictures[size_t(scene.materials[blue].surface)].levels[0];
  CHECK(feel[0] == 200 && feel[1] == 128 && feel[2] == 60 && feel[3] == 0);
  CHECK(picture(blue, 0).levels[0][0] == 200 && scene.materials[blue].pictures.size() == 1);

  // Red glows by a stage of its own, and the mask the other material reads is as it was.
  CHECK(scene.materials[red].surface >= 0 && scene.materials[red].material.drawn() == 2);
  CHECK(picture(red, 1).levels[0][1] == 250);
  CHECK(picture(red, 0).levels[0][3] == 255 && picture(masked, 1).levels[0][3] == 40);

  for (const uint32_t row : {plain, shiny, masked}) CHECK(scene.materials[row].surface < 0);
  ge::test::clear_dir(root);
}
