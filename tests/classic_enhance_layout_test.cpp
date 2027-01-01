// Where a pack's enhanced files lie (games/shooters_edge/classic/enhance/layout.hpp): under the
// names other clients look for, never out of the folder whatever a pack calls a thing; and a cache
// of the earlier layout moved over, a second program's too, its files the same bytes under their
// new names, read back as before.
//
// ge:summary Tests the upscaled cache's file names and the move from the earlier layout
// ge:keywords test layout texture_file skin_file
// ge:keywords picture_file sound_file settle_layout migrate ezquake
// ge:skill classic enhance testing
#include "shooters_edge/classic/enhance/layout.hpp"

#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace gc = ge::classic;

namespace {

void put(const fs::path& at, const std::string& text) {
  fs::create_directories(at.parent_path());
  std::ofstream(at, std::ios::binary) << text;
}

std::string text_of(const fs::path& at) {
  std::ifstream in(at, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

void picture(const fs::path& at, int w, int h, std::array<uint8_t, 4> v) {
  fs::create_directories(at.parent_path());
  ge::lab::Picture p{w, h, {}};
  p.rgba.resize(static_cast<size_t>(w) * static_cast<size_t>(h) * v.size());
  for (size_t i = 0; i < p.rgba.size(); ++i) p.rgba[i] = v[i % v.size()];
  CHECK(ge::lab::write_png(at.string(), p));
}

}  // namespace

TEST(files_lie_under_the_names_other_clients_look_for) {
  const auto is = [](const fs::path& at, const char* want) {
    CHECK_MSG(at.generic_string() == want, at.generic_string());
  };
  is(gc::texture_file("*Lava1"), "upscaled/textures/#lava1.png");
  is(gc::texture_file("+0slip"), "upscaled/textures/+0slip.png");
  is(gc::texture_file("e1u1/metal1_1"), "upscaled/textures/e1u1/metal1_1.png");
  is(gc::texture_file("textures/base/wall"), "upscaled/textures/base/wall.png");
  is(gc::luma_file(gc::texture_file("tlight02")), "upscaled/textures/tlight02_luma.png");
  is(gc::relief_file(gc::texture_file("city2_1")), "relief/textures/city2_1.png");
  is(gc::skin_file("player", 1), "upscaled/textures/models/player_1.png");
  is(gc::painted_file("models/monsters/tank/skin.pcx"), "upscaled/models/monsters/tank/skin.png");
  is(gc::picture_file("sbar"), "upscaled/textures/wad/sbar.png");
  is(gc::picture_file("conchars"), "upscaled/textures/charsets/conchars.png");
  is(gc::picture_file("gfx/pause"), "upscaled/gfx/pause.png");
  is(gc::sound_file("weapons/Rocket1i.wav"), "upscaled/sound/weapons/Rocket1i.wav");
}

TEST(no_name_leads_out_of_the_folder) {
  for (const char* name : {"../../x", "/etc/x", "a/../../../x", "..\\..\\x", "C:/x", ""})
    for (const fs::path& at :
         {gc::texture_file(name), gc::painted_file(name), gc::picture_file(name),
          gc::sound_file(name), gc::skin_file(name, 0)}) {
      CHECK_MSG(at.is_relative() && at.lexically_normal() == at &&
                    at.generic_string().starts_with("upscaled/"),
                at.generic_string());
    }
}

TEST(an_earlier_cache_is_moved_over_as_it_is) {
  const fs::path dir = fs::temp_directory_path() / "classic_enhance_layout";
  ge::test::clear_dir(dir);
  const fs::path second = dir / gc::kSecondProgram;
  CHECK(gc::write_record(dir, "textures", "key"));
  put(dir / "textures/index.txt",
      "*lava1 liq_lava1 64 64 liquid - e1m1\n+0slip anim_0slip 64 64 metal glows e1m1\n"
      "textures/base/wall textures_base_wall 64 64 stone - q3dm1\n"
      "wall second/wall 64 64 stone - mp_beach\n");
  // A run cut off: its journal says whose a folder is that no index names yet.
  put(dir / "textures.partial", "key k\ne1u1/pipe\t3 e1u1/pipe e1u1_pipe 64 64 metal - base1\n");
  put(dir / "skins/index.txt", "models/fig/coat models_fig_coat 8 8 cloth - -\n");
  put(dir / "textures/liq_lava1/albedo.png", "lava");
  put(dir / "textures/anim_0slip/albedo.png", "slip");
  put(dir / "textures/anim_0slip/emissive.png", "slip glows");
  put(dir / "textures/anim_0slip/relief.png", "slip's relief");
  put(dir / "textures/textures_base_wall/albedo.png", "base");
  put(dir / "textures/e1u1_pipe/albedo.png", "pipe");
  put(second / "textures/wall/albedo.png", "the second's");
  put(dir / "models/dog/skin0.png", "dog");
  put(dir / "models/dog/glow0.png", "dog glows");
  put(dir / "models/dog.glb", "the dog's shape");
  put(dir / "pictures/sbar.png", "small");
  put(dir / "pictures/enhanced/sbar.png", "bar");
  put(dir / "pictures/enhanced/conchars.png", "letters");
  put(dir / "pictures/enhanced/gfx/pause.png", "pause");
  put(dir / "sounds/index.txt", "sounds");
  put(dir / "sounds/weapons/Rocket1i.wav", "bang");
  // Two that are written anew: see-through kept apart, and a relief kept as three.
  picture(dir / "skins/models_fig_coat/albedo.png", 2, 2, {9, 8, 7, 0});
  picture(dir / "skins/models_fig_coat/alpha.png", 2, 2, {40, 40, 40, 255});
  picture(dir / "textures/old/albedo.png", 2, 2, {50, 60, 70, 255});
  picture(dir / "textures/old/normal.png", 2, 2, {1, 2, 3, 255});
  picture(dir / "textures/old/height.png", 2, 2, {4, 4, 4, 255});
  picture(dir / "textures/old/roughness.png", 2, 2, {5, 5, 5, 255});

  CHECK(gc::settle_layout(dir) == gc::Layout::moved);
  CHECK(text_of(dir / "upscaled/textures/#lava1.png") == "lava");
  CHECK(text_of(dir / "upscaled/textures/+0slip.png") == "slip");
  CHECK(text_of(dir / "upscaled/textures/+0slip_luma.png") == "slip glows");
  CHECK(text_of(dir / "relief/textures/+0slip.png") == "slip's relief");
  CHECK(text_of(dir / "upscaled/textures/base/wall.png") == "base");
  CHECK(text_of(dir / "upscaled/textures/e1u1/pipe.png") == "pipe");
  CHECK(text_of(second / "upscaled/textures/wall.png") == "the second's");
  CHECK(text_of(dir / "upscaled/textures/models/dog_0.png") == "dog");
  CHECK(text_of(dir / "upscaled/textures/models/dog_0_luma.png") == "dog glows");
  CHECK(text_of(dir / "upscaled/textures/wad/sbar.png") == "bar");
  CHECK(text_of(dir / "upscaled/textures/charsets/conchars.png") == "letters");
  CHECK(text_of(dir / "upscaled/gfx/pause.png") == "pause");
  CHECK(text_of(dir / "upscaled/sound/weapons/Rocket1i.wav") == "bang");
  // What is only ours stays where it was, and the emptied folders are gone.
  CHECK(text_of(dir / "models/dog.glb") == "the dog's shape");
  CHECK(text_of(dir / "pictures/sbar.png") == "small" && fs::exists(dir / "textures/index.txt"));
  CHECK(!fs::exists(dir / "models/dog") && !fs::exists(dir / "pictures/enhanced"));
  CHECK(!fs::exists(dir / "textures/anim_0slip") && !fs::exists(dir / "sounds/weapons"));
  CHECK(!fs::exists(second / "textures/wall"));

  ge::assets::Image coat;
  CHECK(gc::cached_skin(dir, "models/fig/coat.tga", 2, 2, &coat) == 1);
  CHECK(coat.rgba[0] == 9 && coat.rgba[3] == 40);
  std::vector<uint8_t> relief;
  CHECK(gc::cached_surface(dir, "old", 2, 2, &relief));
  CHECK(relief[0] == 1 && relief[1] == 2 && relief[2] == 4 && relief[3] == 5);

  // Moved once: until the pipeline has looked it over it says so, and then no more.
  CHECK(gc::settle_layout(second) == gc::Layout::moved);
  CHECK(gc::mark_settled(dir) && gc::settle_layout(dir) == gc::Layout::settled);
  ge::test::clear_dir(dir);
}

TEST(a_move_cut_short_goes_on_and_what_is_newer_stays) {
  const fs::path dir = fs::temp_directory_path() / "classic_enhance_layout_cut";
  ge::test::clear_dir(dir);
  put(dir / "upscaled/textures/done.png", "moved before");
  put(dir / "textures/done/albedo.png", "an older one");
  put(dir / "textures/done/relief.png", "its relief");
  CHECK(gc::settle_layout(dir) == gc::Layout::moved);
  CHECK(text_of(dir / "upscaled/textures/done.png") == "moved before");
  CHECK(text_of(dir / "relief/textures/done.png") == "its relief");
  CHECK(!fs::exists(dir / "textures/done"));
  CHECK(gc::settle_layout(dir / "none") == gc::Layout::none && !fs::exists(dir / "none"));
  ge::test::clear_dir(dir);
}
