// A MAP PACK PLANNED OFF A GAME'S FILES: a loose map's loose sounds, models and light are packed,
// what the game's own archive holds is installed and left out, what no place holds is missing; the
// pack written from the plan plays with the loose files gone; a packed map is planned again from
// its own pack; an installed map is refused; and the loose maps of a folder are listed.
//
// ge:summary Test: plan_map_pack's packed, installed and missing; the pack played; loose_maps
// ge:keywords test classic content map-pack plan_map_pack loose_maps repack
// ge:skill classic vfs brush testing
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "brush/write.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/map_pack_build.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "temp_dir.hpp"
#include "vfs/map_pack.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cc = ge::classic::content;
namespace fs = std::filesystem;

std::vector<uint8_t> bytes_of(const std::string& s) { return {s.begin(), s.end()}; }

void write(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

ge::brush::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  ge::brush::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

// A map whose entities name a loose sound, a sound of the game's own pack, a loose model under a
// key of a mod's own, and a sound nobody has.
std::vector<uint8_t> the_map() {
  ge::brush::Fixture fx = ge::brush::sample_fixture();
  fx.entities.push_back(entity({{"classname", "ambient"}, {"noise", "keep/wind.wav"}}));
  fx.entities.push_back(entity({{"classname", "ambient"}, {"noise", "misc/base.wav"}}));
  fx.entities.push_back(entity({{"classname", "goal"}, {"mdl", "progs/flag.mdl"}}));
  fx.entities.push_back(entity({{"classname", "ambient"}, {"noise", "keep/lost.wav"}}));
  std::vector<uint8_t> out;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(fx, ge::brush::Family::v29, &out, &error), error);
  return out;
}

fs::path make_tree(const char* name) {
  const fs::path root = fs::temp_directory_path() / name;
  ge::test::clear_dir(root);
  const fs::path base = root / std::string(cc::q1_profile().base_dir);
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak({{"maps/start.bsp", the_map()}, {"sound/misc/base.wav", bytes_of("b")}},
                           &pak, &error));
  write(base / "pak0.pak", pak);
  write(base / "maps" / "keep.bsp", the_map());
  write(base / "maps" / "keep.lit", bytes_of("light"));
  write(base / "sound" / "keep" / "Wind.wav", bytes_of("wind"));
  write(base / "progs" / "flag.mdl", bytes_of("flag"));
  write(base / "sound" / "unused.wav", bytes_of("nobody names this"));
  return root;
}

const cc::MapPackLine* line(const cc::MapPackPlan& plan, const std::string& path) {
  for (const cc::MapPackLine& l : plan.lines)
    if (l.path == path) return &l;
  return nullptr;
}

}  // namespace

TEST(a_loose_map_packs_its_loose_files_and_leaves_the_games_own) {
  const cc::Profile& q1 = cc::q1_profile();
  const fs::path root = make_tree("ge_se_map_pack_build");
  const fs::path base = root / std::string(q1.base_dir);
  cc::SearchPath files;
  std::string error;
  CHECK_MSG(cc::open_game_dir(root.string(), std::string(q1.base_dir), files, error), error);
  const std::vector<std::string> loose = {"keep"};
  CHECK(cc::loose_maps(files, q1) == loose);

  cc::MapPackPlan plan;
  CHECK_MSG(cc::plan_map_pack(files, q1, "Keep", plan, error), error);
  CHECK(plan.map_file == "maps/keep.bsp" && fs::path(plan.folder) == base);
  CHECK(plan.packed == 4 && plan.installed == 1 && plan.missing == 1);
  CHECK(plan.files.size() == 4 && plan.files.front().first == "maps/keep.bsp");
  const cc::MapPackLine* wind = line(plan, "sound/keep/wind.wav");
  CHECK(wind != nullptr && wind->state == cc::NeedState::packed && wind->size == 4);
  CHECK(wind != nullptr && wind->from == "ambient.noise");
  const cc::MapPackLine* own = line(plan, "sound/misc/base.wav");
  CHECK(own != nullptr && own->state == cc::NeedState::installed);
  const cc::MapPackLine* lost = line(plan, "sound/keep/lost.wav");
  CHECK(lost != nullptr && lost->state == cc::NeedState::missing && !lost->optional);
  CHECK(line(plan, "maps/keep.lit") != nullptr && line(plan, "maps/keep.txt") == nullptr);
  // The map's own loose files first (itself, its light), then what it shares.
  CHECK(plan.loose.size() == 4 && plan.own_loose == 2);

  // Written, the loose files removed, the game folder opened again: the map plays from its pack.
  ge::vfs::MapPackWritten w;
  CHECK_MSG(ge::vfs::write_map_pack(plan.folder, plan.files, plan.map_file, &w, &error), error);
  for (const std::string& f : plan.loose) fs::remove(f);
  cc::SearchPath again;
  CHECK(cc::open_game_dir(root.string(), std::string(q1.base_dir), again, error));
  CHECK(cc::loose_maps(again, q1).empty());
  std::vector<uint8_t> store;
  CHECK(cc::find_file(again, "maps/keep.bsp", store).size() == the_map().size());
  CHECK(cc::find_file(again, "sound/keep/wind.wav", store).size() == 4);
  CHECK(cc::find_file(again, "maps/keep.lit", store).size() == 5);
  // Planned again, everything comes back out of the pack and nothing is loose.
  cc::MapPackPlan second;
  CHECK_MSG(cc::plan_map_pack(again, q1, "keep", second, error), error);
  CHECK(second.packed == 4 && second.loose.empty() && second.files == plan.files);

  // A map of the game's own archive needs no pack; a map nobody has is said so.
  CHECK(!cc::plan_map_pack(again, q1, "start", second, error));
  CHECK(error.find("already mounts") != std::string::npos);
  CHECK(!cc::plan_map_pack(again, q1, "nowhere", second, error));
  CHECK(error.find("hold no maps/nowhere.bsp") != std::string::npos);
  ge::test::clear_dir(root);
}
