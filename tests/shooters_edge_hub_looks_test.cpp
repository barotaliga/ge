// games/shooters_edge/hub/looks.hpp: a game's own look for the hub's pages. Pictures are read by
// the three ways a row can name them (in a wad, a palette picture of its own, a picture file); a
// game with no row, or whose packs are not there, has no look and says why. And cards.hpp's
// `open_hub_map`: a map the packs lack is found in the folder of the hub's fetched maps, also one
// that came after the first ask, and never in place of the packs' own of the same name.
//
// ge:summary Test: the hub's look per game read from packs, and maps from the hub's fetched folder
// ge:keywords test hub skin look per-game wad lmp palette letters fetched-maps hub_also_reads
// ge:skill net classic testing
#include "shooters_edge/hub/looks.hpp"

#include <filesystem>
#include <fstream>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "check.hpp"
#include "shooters_edge/hub/cards.hpp"
#include "vfs/wad.hpp"

namespace fs = std::filesystem;
namespace hub = shooters_edge::hub;
using Bytes = std::vector<uint8_t>;

namespace {

// Colour i of the palette is (i, 255 - i, 7).
Bytes palette() {
  Bytes out;
  for (int i = 0; i < 256; i++)
    for (const int c : {i, 255 - i, 7}) out.push_back(static_cast<uint8_t>(c));
  return out;
}

Bytes text(const std::string& s) { return {s.begin(), s.end()}; }

void write(const fs::path& at, const Bytes& bytes) {
  fs::create_directories(at.parent_path());
  std::ofstream(at, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}

struct Folder {
  fs::path at;
  explicit Folder(const char* name) : at(fs::temp_directory_path() / name) { fs::remove_all(at); }
  ~Folder() { fs::remove_all(at); }
};

}  // namespace

TEST(a_look_s_pictures_are_read_from_a_wad_a_palette_file_and_a_picture_file) {
  Folder dir("ge_hub_looks_pictures");
  const fs::path id1 = dir.at / "q1" / "id1";
  Bytes wad;
  std::string error;
  CHECK(ge::vfs::write_wad(
      {{"backtile", ge::vfs::kPictureLump, ge::vfs::write_picture({2, 1, {3, 200}})}}, &wad,
      &error));
  write(id1 / "gfx.wad", wad);
  write(id1 / "gfx" / "palette.lmp", palette());
  write(id1 / "gfx" / "conback.lmp", ge::vfs::write_picture({1, 2, {9, 10}}));
  write(id1 / "gfx" / "own.tga", ge::assets::encode_tga({1, 1, {40, 50, 60, 128}}));
  hub::SearchPath files;
  CHECK_MSG(hub::open_hub_content(dir.at.string(), "q1", files, error), error);
  ge::hub::CardPicture p;
  CHECK(hub::hub_picture(files, "gfx.wad:backtile", p));
  CHECK(p.width == 2 && p.height == 1 && p.rgba == Bytes({3, 252, 7, 255, 200, 55, 7, 255}));
  CHECK(hub::hub_picture(files, "gfx/conback.lmp", p));
  CHECK(p.width == 1 && p.height == 2 && p.rgba == Bytes({9, 246, 7, 255, 10, 245, 7, 255}));
  CHECK(hub::hub_picture(files, "gfx/own.tga", p) && p.rgba == Bytes({40, 50, 60, 128}));
  CHECK(!hub::hub_picture(files, "gfx.wad:none", p) && !hub::hub_picture(files, "none.tga", p));
  // No letters in them: no look, and the reason said.
  ge::hub::GameSkin skin;
  CHECK(!hub::hub_skin(dir.at.string(), "q1", skin, error) && !error.empty());
}

TEST(a_game_with_no_row_or_no_packs_has_no_look) {
  ge::hub::GameSkin skin;
  std::string error;
  CHECK(hub::hub_look("q9") == nullptr && !hub::hub_skin("/none", "q9", skin, error));
  error.clear();
  CHECK(!hub::hub_skin("/none", "q2", skin, error) && !error.empty());
  for (const hub::HubLook& l : hub::kHubLooks) {
    CHECK(!l.name.empty() && !l.banner.empty() && !l.tile.empty());
    CHECK(l.ink != l.ground && l.accent != l.panel);
  }
}

TEST(a_map_the_packs_lack_is_found_where_the_hub_fetched_it) {
  Folder dir("ge_hub_looks_maps");
  const std::string content = (dir.at / "content").string();
  const fs::path fetched = dir.at / "fetched-q1";
  write(dir.at / "content" / "q1" / "id1" / "maps" / "own.bsp", text("the packs' own"));
  hub::hub_also_reads("q1", fetched.string());
  hub::SearchPath files;
  std::string error;
  const auto open = [&](const char* map) {
    files = {};
    const Bytes b = hub::open_hub_map(content, "q1", map, files, error);
    return std::string(b.begin(), b.end());
  };
  CHECK(open("late").empty() && error.find("late") != std::string::npos);
  write(fetched / "maps" / "late.bsp", text("came later"));
  write(fetched / "maps" / "own.bsp", text("another of its name"));
  CHECK(open("late") == "came later");
  CHECK(open("own") == "the packs' own");
}
