// `secli files` and its which, check, add and remove (games/shooters_edge/cli/files.hpp) through
// the CLI's own front, over a small game written here in a player's folder made for the test: the
// sources listed, a picture told to be the game's own, a pack's plan that writes nothing, the pack
// put in and then named as what is drawn, one of the player's that hides it said, and taken out.
//
// ge:summary Tests secli files, files which, check, add and remove on a small game
// ge:keywords test secli files which check add remove texture-pack charset hidden
// ge:skill shooter agent-interface testing
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "assets/tga.hpp"
#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/wad.hpp"
#include "vfs/zip.hpp"

namespace gc = ge::gamecli;
namespace fs = std::filesystem;

namespace {

using Bytes = std::vector<uint8_t>;

void write(const fs::path& p, const Bytes& b) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
}
Bytes picture(int w) {
  return ge::assets::encode_tga({w, w, Bytes(size_t(w) * size_t(w) * 4, 9)}, true);
}

struct Player {
  fs::path root;
  std::string out;
  explicit Player(const char* name) : root(fs::temp_directory_path() / name) {
    ge::test::clear_dir(root);
    fs::create_directories(root);
    root = fs::canonical(root);
    Bytes wad, pak, map(200);
    map[0] = 29;
    const std::string things = R"({"classname" "worldspawn" "sounds" "6"})";
    map[4] = 128;
    map[8] = uint8_t(things.size());
    map.insert(map.begin() + 128, things.begin(), things.end());
    std::string error;
    CHECK(ge::vfs::write_wad({{"CONCHARS", 'D', Bytes(size_t{128} * 128)}}, &wad, &error));
    CHECK(ge::vfs::write_pak({{"gfx.wad", wad},
                              {"maps/start.bsp", map},
                              {"progs.dat", Bytes(8)},
                              {"sound/a.wav", Bytes(8)}},
                             &pak, &error));
    write(root / "Quake/id1/pak0.pak", pak);
    write(root / "dl/set.zip",
          ge::vfs::write_stored_zip({{"fine.tga", picture(512)}, {"bold.tga", picture(256)}}));
  }
  ~Player() { ge::test::clear_dir(root); }
  int run(std::vector<std::string> args) {
    args.push_back("--fs_data=" + (root / "data").string());
    args.push_back("--fs_basedir_q1=" + (root / "Quake").string());
    return gc::run(shooters_edge::cli::spec(), args, out, root.string());
  }
  bool says(const std::string& words) const {
    if (out.find(words) != std::string::npos) return true;
    std::fprintf(stderr, "not said: %s\nin: %s\n", words.c_str(), out.c_str());
    return false;
  }
};

}  // namespace

// An OGG of a sound's name is put in as it is, and is then what the game plays for it.
TEST(a_compressed_sound_is_put_in_over_the_games_wav) {
  Player p("ge_cli_files_test");
  fs::create_directories(p.root / "dl");
  const fs::path mine = p.root / "dl/a.ogg";
  fs::copy_file(fs::path(GE_SOURCE_DIR) / "tests/golden/sound_files/two_tones.ogg", mine);
  CHECK(p.run({"files", "add", "quake", mine.string(), "--yes"}) == 0);
  CHECK(p.says("a was put in"));
  CHECK(p.run({"files", "which", "quake", "sound/a.wav"}) == 0);
  CHECK(p.says("Used: sound/a.ogg") && p.says("Behind it: sound/a.wav"));
  CHECK(p.says("sound/a.ogg comes from "));
}

TEST(a_pack_is_checked_added_named_and_removed) {
  Player p("ge_cli_files_test");
  const std::string set = (p.root / "dl/set.zip").string();
  CHECK(p.run({"files", "quake"}) == 0);
  CHECK(p.says("pak0.pak") && p.says("Your own files go in"));
  CHECK(p.run({"files", "which", "quake", "charset"}) == 0);
  CHECK(p.says("is the game's own") || p.says("the game's own"));
  CHECK(p.run({"files", "which", "quake", "sound/a.wav"}) == 0 && p.says("Used: sound/a.wav"));
  CHECK(p.run({"files", "which", "quake", "nowall"}) == 1 && p.says("has nothing named nowall"));
  CHECK(p.run({"files", "which", "quake", "a.wa"}) == 0 && p.says("Yours must be: .wav"));
  CHECK(p.run({"files", "list", "quake"}) == 0 && p.says("sounds: every sound"));
  CHECK(p.run({"files", "list", "quake", "sounds"}) == 0 && p.says("sound/a.wav"));
  CHECK(p.run({"files", "list", "quake", "music", "start"}) == 0);
  CHECK(p.says("music/track06.flac: start"));
  CHECK(p.run({"files", "list", "quake", "hats"}) == 2 && p.says("there is no kind hats"));
  CHECK(p.run({"files"}) == 2 && p.says("which game"));

  CHECK(p.run({"files", "check", "quake", set, "--json"}) == 0);
  CHECK(p.says("\"charsets\":[\"bold\",\"fine\"]") && p.says("\"known\":0"));
  CHECK(p.run({"files", "add", "quake", set, "--yes"}) == 1 && p.says("--charset="));
  CHECK(p.run({"files", "add", "quake", set, "--charset=fine"}) == 0);
  CHECK(p.says("nothing was put in yet"));
  const fs::path keeps = p.root / "Quake/id1";
  CHECK(!fs::exists(keeps / "textures"));

  CHECK(p.run({"files", "add", "quake", set, "--charset=fine", "--yes"}) == 0);
  CHECK(p.says("fine was put in") && fs::exists(keeps / "textures/fine.pk3"));
  CHECK(p.run({"files", "which", "quake", "charset", "--json"}) == 0);
  CHECK(p.says("\"yours_is_drawn\":true") && p.says("fine.pk3") && p.says("\"width\":512"));
  // A second set is put in behind the loose file a player has.
  write(keeps / "textures/charsets/conchars.tga", picture(128));
  CHECK(p.run({"files", "add", "quake", set, "--charset=bold", "--yes"}) == 0);
  CHECK(p.says("another file of yours wins"));
  CHECK(p.run({"files", "quake"}) == 0 && p.says("fine (from set.zip)"));

  // A picture for every map, where one for a map alone goes before it.
  write(keeps / "textures/start/wall.tga", picture(64));
  write(p.root / "dl/wall.tga", picture(64));
  const std::string wall = (p.root / "dl/wall.tga").string();
  CHECK(p.run({"files", "add", "quake", wall}) == 1 && p.says("--as=textures/"));
  CHECK(p.run({"files", "add", "quake", wall, "--as=textures/wall", "--anyway", "--yes"}) == 0);
  CHECK(p.says("for that map alone is drawn instead: start"));
  CHECK(p.run({"files", "which", "quake", "textures/wall", "--json"}) == 0);
  CHECK(p.says("\"other_on_maps\":[\"start\"]"));

  CHECK(p.run({"files", "remove", "quake", "fine"}) == 0);
  CHECK(!fs::exists(keeps / "textures/fine.pk3") && fs::exists(keeps / "textures/bold.pk3"));
  CHECK(p.run({"files", "remove", "quake", "fine"}) == 1);
  CHECK(fs::file_size(p.root / "Quake/id1/pak0.pak") > 0);
}
