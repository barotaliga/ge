// A game's upscaled files taken out (games/shooters_edge/enhance/share.hpp), on the fixture pack:
// one .pak, one .pk3 and a folder hold the same files under the names other clients look for,
// small, and nothing else: none of the pack's own bytes, no notes and no path of this computer.
// What is there is not written over unasked, and a second run makes nothing again.
//
// ge:summary Tests a game's upscaled files taken out as a pack, a zip pack and a folder
// ge:keywords test share export upscale pak pk3 folder replace private names
// ge:skill enhance testing
#include "shooters_edge/enhance/share.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "assets/sha256.hpp"
#include "check.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge_fixture_pack.hpp"
#include "shooters_edge_quick_drawer.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/zip.hpp"

namespace ce = ge::enhance;
namespace fs = std::filesystem;

namespace {

std::vector<uint8_t> bytes_of(const fs::path& at) {
  std::ifstream in(at, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

}  // namespace

TEST(a_game_s_upscaled_files_go_into_one_pack_a_friend_can_use) {
  ce::Source src;
  src.path = "/home/somebody/games/fixture";
  src.pack = ge::test::fixture_pack();
  const std::string sha = ge::assets::sha256_hex(src.pack);
  const ce::KnownFile known[] = {{sha.c_str(), uint32_t(src.pack.size()), "the fixture pack"}};
  std::string error;
  CHECK_MSG(ce::verify_pack(&src, &error, known), error);
  const fs::path root = fs::temp_directory_path() / "shooters_edge_enhance_share";
  ge::test::clear_dir(root);
  ce::ShareOptions o;
  o.run.textures.draw = ge::test::quick_drawer;
  o.run.textures.scale = 2;
  o.run.sounds.extend = 0;
  o.out = root / "up.pak";
  ce::ShareReport report;
  CHECK_MSG(ce::share_upscaled(src, root / "cache", o, &report, &error), error);

  const std::vector<uint8_t> pack = bytes_of(o.out);
  CHECK(report.bytes == pack.size() && report.files > 5);
  ge::vfs::Pak pak;
  CHECK_MSG(ge::vfs::read_pak(pack, &pak, &error), error);
  std::vector<std::string> names;
  for (const ge::vfs::PakEntry& e : pak.entries) names.push_back(e.path);
  std::ranges::sort(names);
  const auto has = [&](const char* name) { return std::ranges::binary_search(names, name); };
  CHECK(has("textures/wad/sbar.png") && has("textures/charsets/conchars.png"));
  CHECK(has("gfx/ranking.png") && has("textures/models/thing_0.png"));
  CHECK(has("sound/ambience/hum1.wav"));
  CHECK(std::ranges::any_of(names, [](const std::string& n) {
    return n.starts_with("textures/") && n.ends_with(".jpg");  // a wall
  }));
  for (const std::string& n : names) {
    const bool there =
        n.starts_with("textures/") || n.starts_with("gfx/") || n.starts_with("sound/");
    CHECK_MSG(there && (n.ends_with(".png") || n.ends_with(".jpg") || n.ends_with(".wav")), n);
  }
  // Nothing of this computer's in it.
  const std::string text(pack.begin(), pack.end());
  CHECK(text.find("somebody") == std::string::npos &&
        text.find(root.string()) == std::string::npos);
  CHECK(ce::share_words(*src.profile, o.out).find("up.pak into the qw folder") !=
        std::string::npos);

  // Not over what is there, unless asked to; and nothing is upscaled twice.
  CHECK(!ce::share_upscaled(src, root / "cache", o, &report, &error));
  CHECK_MSG(error.find("is there already") != std::string::npos, error);
  size_t made = 0;
  o.run.progress = [&made](const ce::Progress& p) {
    made += p.kind == ce::Progress::Kind::item ? 1 : 0;
  };
  o.replace = true;
  CHECK_MSG(ce::share_upscaled(src, root / "cache", o, &report, &error), error);
  CHECK(made == 0 && bytes_of(o.out) == pack);

  // The same files in a zip pack and a folder, the sounds left out of the second.
  o.replace = false;
  o.out = root / "up.pk3";
  CHECK_MSG(ce::share_upscaled(src, root / "cache", o, &report, &error), error);
  ge::vfs::Zip zip;
  const std::vector<uint8_t> zipped = bytes_of(o.out);
  CHECK_MSG(ge::vfs::read_zip(zipped, &zip, &error), error);
  CHECK(zip.entries.size() == names.size());
  o.out = root / "folder";
  o.sounds = false;
  CHECK_MSG(ce::share_upscaled(src, root / "cache", o, &report, &error), error);
  const auto bar = ge::lab::read_png((o.out / "textures/wad/sbar.png").string());
  CHECK(bar && bar->width == 8 && bar->rgba[4 * 4 + 3] < 128);  // its see-through kept
  CHECK(!fs::exists(o.out / "sound"));

  // Again into the same folder is no trouble; a file of somebody's own there is.
  CHECK_MSG(ce::share_upscaled(src, root / "cache", o, &report, &error), error);
  std::ofstream(o.out / "textures/wad/sbar.png") << "my own";
  CHECK(!ce::share_upscaled(src, root / "cache", o, &report, &error));
  CHECK_MSG(error.find("sbar.png") != std::string::npos, error);
  CHECK(bytes_of(o.out / "textures/wad/sbar.png").size() == 6);
  ge::test::clear_dir(root);
}

TEST(one_map_s_textures_go_alone_into_a_pack_of_any_ending) {
  ce::Source src;
  src.pack = ge::test::fixture_pack();
  const std::string sha = ge::assets::sha256_hex(src.pack);
  const ce::KnownFile known[] = {{sha.c_str(), uint32_t(src.pack.size()), "the fixture pack"}};
  std::string error;
  CHECK_MSG(ce::verify_pack(&src, &error, known), error);
  const fs::path root = fs::temp_directory_path() / "shooters_edge_enhance_share_map";
  ge::test::clear_dir(root);
  ce::ShareOptions o;
  o.run.textures.draw = ge::test::quick_drawer;
  o.run.textures.scale = 2;
  o.map = "b_hall";
  ce::ShareReport report;
  std::vector<uint8_t> first;
  for (const char* name : {"b_hall.pk3", "b_hall.PK4", "b_hall.pkz", "b_hall.zip"}) {
    o.out = root / name;
    CHECK_MSG(ce::share_upscaled(src, root / "cache", o, &report, &error), error);
    const std::vector<uint8_t> bytes = bytes_of(o.out);
    if (first.empty()) first = bytes;
    CHECK(!bytes.empty() && bytes == first);
  }
  ge::vfs::Zip zip;
  CHECK_MSG(ge::vfs::read_zip(first, &zip, &error), error);
  CHECK(!zip.entries.empty());
  bool sky = false;
  for (const auto& e : zip.entries) {
    CHECK_MSG(e.name.starts_with("textures/b_hall/"), e.name);
    sky = sky || e.name.find("_solid.") != std::string::npos;
  }
  CHECK(sky && report.files == zip.entries.size());
  // Only its textures were made: the sounds are left to a whole run.
  for (const fs::directory_entry& e : fs::directory_iterator(root / "cache"))
    CHECK(!fs::exists(e.path() / "upscaled/sound") && fs::exists(e.path() / "upscaled/textures"));
  o.map = "nowhere";
  o.out = root / "nowhere.pak";
  CHECK(!ce::share_upscaled(src, root / "cache", o, &report, &error));
  CHECK_MSG(error.find("no map called nowhere") != std::string::npos, error);
  CHECK(ce::share_words(*src.profile, "a.zip").find("name the file .pk3") != std::string::npos);
  CHECK(ce::share_words(*src.profile, "a.pk4").find("name the file") == std::string::npos);
  ge::test::clear_dir(root);
}
