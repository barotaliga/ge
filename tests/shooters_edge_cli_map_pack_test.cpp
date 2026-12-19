// `secli map pack` END TO END over an install made up here: a dry run writes nothing; one map is
// packed beside itself with its plan answered; `--all --remove-loose` packs every loose map and
// deletes the loose files the packs took, leaving what no map names; the packed map is still
// listed and read by the game's files.
//
// ge:summary Test: secli map pack's dry run, one map, --all with --remove-loose, the answer
// ge:keywords test secli map-pack map-pak repack remove-loose dry-run
// ge:skill agent-interface classic testing
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "brush/write.hpp"
#include "check.hpp"
#include "gamecli/gamecli.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

// It stages Quake's files: the test goes with Quake's module.
// needs-module: shooters_edge/q1

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace cc = ge::classic::content;

namespace {

int run(std::vector<std::string> args, std::string& out, const fs::path& root) {
  const std::string home = (root / "home").string();
#ifdef _WIN32
  _putenv_s("APPDATA", home.c_str());
#else
  setenv("HOME", home.c_str(), 1);
  setenv("XDG_DATA_HOME", home.c_str(), 1);
#endif
  args.insert(args.begin(),
              {"--fs_basegame=q1", "--fs_basedir_q1=" + root.string(),
               "--state=" + (root / "state").string(), "--logs=" + (root / "logs").string()});
  out.clear();
  return gc::run(shooters_edge::cli::spec(), args, out, (root / "bin").string());
}

std::vector<uint8_t> bytes_of(const std::string& s) { return {s.begin(), s.end()}; }

void write(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

std::vector<uint8_t> map_naming(const std::string& sound) {
  ge::brush::Fixture fx = ge::brush::sample_fixture();
  ge::brush::Entity e;
  e.pairs = {{"classname", "ambient"}, {"noise", sound}};
  fx.entities.push_back(e);
  ge::brush::Entity shared;
  shared.pairs = {{"classname", "ambient"}, {"noise", "shared/hum.wav"}};
  fx.entities.push_back(shared);
  std::vector<uint8_t> out;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(fx, ge::brush::Family::v29, &out, &error), error);
  return out;
}

}  // namespace

TEST(map_pack_plans_packs_one_map_and_repacks_a_folder) {
  const fs::path root = fs::temp_directory_path() / "ge_secli_map_pack";
  ge::test::clear_dir(root);
  const fs::path base = root / std::string(cc::q1_profile().base_dir);
  std::vector<uint8_t> pak;
  std::string error, out;
  CHECK(ge::vfs::write_pak({{"maps/start.bsp", map_naming("a.wav")}}, &pak, &error));
  write(base / "pak0.pak", pak);
  write(base / "maps" / "keep.bsp", map_naming("keep/wind.wav"));
  write(base / "maps" / "tower.bsp", map_naming("tower/bell.wav"));
  write(base / "sound" / "keep" / "wind.wav", bytes_of("wind"));
  write(base / "sound" / "tower" / "bell.wav", bytes_of("bell"));
  write(base / "sound" / "shared" / "hum.wav", bytes_of("hum"));
  write(base / "sound" / "unused.wav", bytes_of("nobody names this"));

  // A dry run answers the plan and writes nothing.
  CHECK_MSG(run({"map", "pack", "keep", "--dry-run", "--json"}, out, root) == 0, out);
  CHECK_MSG(out.find("\"packed\":3") != std::string::npos, out);
  CHECK_MSG(out.find("\"path\":\"sound/keep/wind.wav\"") != std::string::npos, out);
  CHECK(!fs::exists(base / "maps" / "keep.pak"));

  // One map, its own loose file removed: what it shares with another map stays loose.
  CHECK_MSG(run({"map", "pack", "keep", "--remove-loose"}, out, root) == 0, out);
  CHECK_MSG(out.find("packed  sound/keep/wind.wav") != std::string::npos, out);
  CHECK(fs::exists(base / "maps" / "keep.pak") && !fs::exists(base / "maps" / "keep.bsp"));
  CHECK(fs::exists(base / "sound" / "shared" / "hum.wav"));
  CHECK(fs::exists(base / "sound" / "keep" / "wind.wav"));

  // The folder: the loose map left is packed, and every loose file a pack took goes.
  CHECK_MSG(run({"map", "pack", "--all", "--remove-loose", "--json"}, out, root) == 0, out);
  CHECK_MSG(out.find("\"written\":1") != std::string::npos, out);
  CHECK(fs::exists(base / "maps" / "tower.pak") && !fs::exists(base / "maps" / "tower.bsp"));
  CHECK(!fs::exists(base / "sound" / "shared" / "hum.wav"));
  CHECK(!fs::exists(base / "sound" / "tower" / "bell.wav"));
  CHECK(fs::exists(base / "sound" / "unused.wav"));

  // Both maps are still the game's, each with its own copy of the shared sound.
  cc::SearchPath files;
  CHECK(cc::open_game_dir(root.string(), std::string(cc::q1_profile().base_dir), files, error));
  const std::vector<std::string> maps = {"start", "keep", "tower"};
  CHECK(cc::map_names(files, cc::q1_profile()) == maps);
  std::vector<uint8_t> store;
  CHECK(!cc::find_file(files, "maps/keep.bsp", store).empty());
  CHECK(cc::find_file(files, "sound/shared/hum.wav", store).size() == 3);
  CHECK(!cc::find_file(files, "maps/tower.bsp", store).empty());
  CHECK(cc::find_file(files, "sound/shared/hum.wav", store).size() == 3);

  CHECK(run({"map", "pack"}, out, root) == 2);
  CHECK(run({"map", "pack", "start"}, out, root) == 1);
  ge::test::clear_dir(root);
}
