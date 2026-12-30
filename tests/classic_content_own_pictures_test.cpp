// The player's own pictures (games/shooters_edge/classic/content/own_pictures.hpp) in folders
// written here: a texture's places, the most particular first; a texture pack lying in textures/
// read however it was packed (`textures/x`, `x`, a folder round everything, a map's folder), one
// named with a '_' off, a damaged one named and passed over; a loose file before a pack's; a
// `.link` followed; a file dropped in seen when the listing is refreshed. And for a game whose own
// pictures are full-colour files: a loose file and a pack in textures/ stand in, the game's own
// packs keep their order, a mod's changed picture stays changed, and a server that checks packs
// sees no player's file.
//
// ge:summary Tests the player's own textures and texture packs: places, packing, order, pure
// ge:keywords test own-pictures texture-pack wrapper-folder link refresh_own loose-files pure
// ge:skill classic testing
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "assets/tga.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/own_pictures.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "temp_dir.hpp"
#include "vfs/zip.hpp"

namespace ct = ge::classic::content;
namespace fs = std::filesystem;

namespace {

using Files = std::vector<std::pair<std::string, std::vector<uint8_t>>>;

std::vector<uint8_t> bytes_of(const std::string& s) { return {s.begin(), s.end()}; }

// A 2 by 2 picture of one grey, which tells the files apart.
std::vector<uint8_t> grey(uint8_t v) {
  return ge::assets::encode_tga({2, 2, std::vector<uint8_t>(16, v)}, true);
}

void write(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

void write_zip(const fs::path& p, const Files& files) {
  write(p, ge::vfs::write_stored_zip(files));
}

// An install opened: `<root>/<the game's base folder>`, and `mod` over it when named.
struct Install {
  fs::path root, base;
  const ct::Profile* game;
  ct::SearchPath files;
  Install(const char* name, const char* id) : game(ct::find_profile(id)) {
    root = fs::temp_directory_path() / name;
    ge::test::clear_dir(root);
    base = root / std::string(game->base_dir);
  }
  ~Install() { ge::test::clear_dir(root); }
  void open(const std::string& folder = {}) {
    std::string error;
    CHECK_MSG(ct::open_game_dir(root.string(), folder.empty() ? base.filename().string() : folder,
                                files, error, *game),
              error);
  }
  // The grey drawn for the texture `name` of map `map`; -1: none of the player's.
  int own(const char* map, const char* name) const {
    const auto got = ct::own_picture(files, ct::own_places(files, map, name), "none");
    return got ? got->image.rgba[0] : -1;
  }
  // The grey of the full-colour picture `name`, whoever's it is.
  int shown(const char* name, const char* map = "") const {
    const auto got = ct::open_picture(files, name, nullptr, nullptr, nullptr, map);
    return got ? got->rgba[0] : -1;
  }
};

}  // namespace

TEST(a_texture_packs_files_belong_where_their_paths_say) {
  CHECK(ct::own_place_of("textures/x.png") == "textures/x.png");
  CHECK(ct::own_place_of("x.png") == "textures/x.png");
  CHECK(ct::own_place_of("Pack\\Textures\\Wall.PNG") == "textures/wall.png");
  CHECK(ct::own_place_of("id1/textures/dm3/x.png") == "textures/dm3/x.png");
  CHECK(ct::own_place_of("dm3/x.png") == "textures/dm3/x.png");
  CHECK(ct::own_place_of("progs/player.mdl_0.png") == "progs/player.mdl_0.png");
  CHECK(ct::own_key("./Textures/*Lava1.tga") == "textures/#lava1.tga");
}

TEST(a_players_texture_is_found_loose_and_in_any_pack) {
  Install at("ge_own_pictures_q1", "q1");
  write(at.base / "maps" / "dm3.bsp", bytes_of("x"));
  write(at.base / "textures" / "loose.tga", grey(10));
  write(at.base / "textures" / "dm3" / "loose.tga", grey(11));
  write(at.base / "textures" / "#lava1.tga", grey(12));
  write(at.base / "textures" / "twin.link", bytes_of("textures/loose.tga\r\n"));
  // Named as a map: its own textures/ inside it does not become textures/dm3/textures/.
  write_zip(at.base / "textures" / "dm3.pk3", {{"textures/one.tga", grey(20)},
                                               {"two.tga", grey(21)},
                                               {"dm3/three.tga", grey(22)},
                                               {"loose.tga", grey(23)},
                                               {"progs/player.mdl_0.tga", grey(24)}});
  write_zip(at.base / "textures" / "wrapped.zip",
            {{"My Pack/four.tga", grey(30)}, {"My Pack/five.tga", grey(31)}});
  write_zip(at.base / "textures" / "allmap.zip", {{"dm3/six.tga", grey(32)}});
  write_zip(at.base / "textures" / "_off.pk3", {{"seven.tga", grey(33)}});
  write(at.base / "textures" / "bad.pk3", bytes_of("not an archive at all"));
  write_zip(at.base / "textures" / "zz.pk3", {{"two.tga", grey(40)}});
  at.open();
  CHECK(at.own("dm3", "loose") == 11 && at.own("dm4", "loose") == 10);  // the map's own first
  CHECK(at.own("dm3", "*lava1") == 12);
  CHECK(at.own("dm3", "twin") == 10);
  CHECK(at.own("dm4", "one") == 20);
  CHECK(at.own("dm4", "two") == 40);  // of two packs the later by name
  CHECK(at.own("dm3", "three") == 22 && at.own("dm4", "three") == -1);
  CHECK(at.own("dm4", "four") == 30 && at.own("dm4", "five") == 31);
  CHECK(at.own("dm3", "six") == 32 && at.own("dm4", "six") == -1);
  CHECK(at.own("dm3", "seven") == -1);
  const auto skin = ct::own_picture(at.files, std::vector<std::string>{"progs/player.mdl_0"}, "");
  CHECK(skin && skin->image.rgba[0] == 24);
  // Dropped in while the game runs: seen when the folders are listed again.
  write(at.base / "textures" / "new.tga", grey(50));
  ct::refresh_own(at.files);
  CHECK(at.own("dm3", "new") == 50);
}

TEST(a_full_colour_games_own_pictures_are_stood_in_for_by_the_players_alone) {
  Install at("ge_own_pictures_q3", "q3");
  write_zip(at.base / "pak0.pk3", {{"textures/base/a.tga", grey(1)},
                                   {"textures/base/b.tga", grey(2)},
                                   {"textures/base/c.tga", grey(3)},
                                   {"gfx/logo.tga", grey(4)}});
  write_zip(at.base / "pak1.pk3", {{"textures/base/b.tga", grey(5)}});
  write_zip(at.root / "mod" / "mod.pk3", {{"textures/base/c.tga", grey(6)}});
  at.open();
  CHECK(at.shown("textures/base/a.tga") == 1 && at.shown("textures/base/b.tga") == 5);
  CHECK(!ct::own_stands_in(at.files, "textures/base/b.tga"));  // the later pack's is the game's

  write(at.base / "textures" / "base" / "a.tga", grey(60));
  write(at.base / "textures" / "q3dm1" / "base" / "a.tga", grey(61));
  write(at.base / "gfx" / "logo.tga", grey(62));
  write_zip(at.base / "textures" / "hires.pk3",
            {{"textures/base/b.tga", grey(63)}, {"base/c.tga", grey(64)}});
  at.open();
  CHECK(at.shown("textures/base/a.tga") == 60);
  CHECK(at.shown("textures/base/a.tga", "q3dm1") == 61);
  CHECK(at.shown("gfx/logo.tga") == 62);
  CHECK(at.shown("textures/base/b.tga") == 63 && at.shown("textures/base/c") == 64);
  CHECK(ct::own_stands_in(at.files, "textures/base/b.tga"));
  bool own = false;
  CHECK(ct::open_picture(at.files, "textures/base/b.tga", nullptr, nullptr, &own) && own);
  // What a mod changed stays changed: the base folder's texture is for the base's picture.
  at.open("mod");
  CHECK(at.shown("textures/base/c.tga") == 6 && at.shown("textures/base/b.tga") == 63);
  // A server that checks packs: the game's own alone.
  at.open();
  at.files.pure = true;
  CHECK(at.shown("textures/base/b.tga") == 5);
}

TEST(a_menus_art_is_the_players_at_the_packs_size_with_his_sharp_one_to_wear) {
  Install at("ge_own_menu_art", "q3");
  const auto wide = [](int w, int h, uint8_t top, uint8_t rest) {
    ge::assets::Image img{w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4, rest)};
    std::fill_n(img.rgba.begin(), size_t(w) * size_t(h) * 2, top);
    return ge::assets::encode_tga(img, true);
  };
  write_zip(at.base / "pak0.pk3", {{"menu/art/fight.tga", wide(4, 4, 50, 50)},
                                   {"menu/art/back.tga", wide(4, 4, 60, 60)},
                                   {"levelshots/q3dm1.tga", wide(4, 4, 70, 70)}});
  write(at.base / "menu" / "art" / "fight.tga", wide(16, 16, 200, 100));
  write(at.base / "levelshots" / "q3dm1.tga", wide(16, 16, 200, 100));
  at.open();
  std::vector<uint8_t> store;
  // His fight button at the pack's size, the right way up whichever way a reader takes the rows.
  for (const auto rows : {ge::assets::TgaRows::as_said, ge::assets::TgaRows::from_bottom}) {
    const auto img =
        ge::assets::decode_tga(ct::find_art(at.files, "menu/art/fight.tga", store), nullptr, rows);
    CHECK(img && img->width == 4 && img->height == 4 && img->rgba[0] == 200 &&
          img->rgba[60] == 100);
  }
  const auto shot = ge::assets::decode_tga(ct::find_art(at.files, "levelshots/q3dm1.tga", store));
  CHECK(shot && shot->width == 16);
  const auto back = ge::assets::decode_tga(ct::find_art(at.files, "menu/art/back.tga", store));
  CHECK(back && back->rgba[0] == 60);
  CHECK(ct::find_art(at.files, "menu/art/none.tga", store).empty());
  ge::assets::Image sharp;
  CHECK(ct::own_larger(at.files, "menu/art/fight", 4, 4, &sharp) == 4);
  CHECK(sharp.width == 16 && sharp.height == 16 && sharp.rgba[0] == 200);
  CHECK(ct::own_larger(at.files, "menu/art/back", 4, 4, &sharp) == 0);
}
