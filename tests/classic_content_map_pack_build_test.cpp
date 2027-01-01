// A MAP PACK PLANNED OFF A GAME'S FILES: a loose map's loose sounds, models and light are packed,
// what the game's own archive holds is installed and left out, what no place holds is missing; the
// pack written from the plan plays with the loose files gone; a packed map is planned again from
// its own pack; an installed map is refused; and the loose maps of a folder are listed.
//
// A 46 map's materials are followed to their scripts and pictures, its pack is a zip, and the
// pack's own scripts and pictures are read with its map.
//
// ge:summary Test: plan_map_pack's packed, installed and missing; the pack played; loose_maps;
// ge:summary a 46 map's materials followed and read out of its pack
// ge:keywords test classic content map-pack plan_map_pack loose_maps repack
// ge:skill classic vfs bsp testing
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "bsp/material.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/map_pack_build.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "temp_dir.hpp"
#include "vfs/map_pack.hpp"
#include "vfs/pak.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cc = ge::classic::content;
namespace fs = std::filesystem;

std::vector<uint8_t> bytes_of(const std::string& s) { return {s.begin(), s.end()}; }

void write(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

ge::bsp::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  ge::bsp::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

// A map whose entities name a loose sound, a sound of the game's own pack, a loose model under a
// key of a mod's own, and a sound nobody has.
std::vector<uint8_t> the_map() {
  ge::bsp::Fixture fx = ge::bsp::sample_fixture();
  fx.entities.push_back(entity({{"classname", "ambient"}, {"noise", "keep/wind.wav"}}));
  fx.entities.push_back(entity({{"classname", "ambient"}, {"noise", "misc/base.wav"}}));
  fx.entities.push_back(entity({{"classname", "goal"}, {"mdl", "progs/flag.mdl"}}));
  fx.entities.push_back(entity({{"classname", "ambient"}, {"noise", "keep/lost.wav"}}));
  std::vector<uint8_t> out;
  std::string error;
  CHECK_MSG(ge::bsp::write_bsp(fx, ge::bsp::Family::v29, &out, &error), error);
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

TEST(a_maps_sound_is_packed_under_the_ending_it_has) {
  const cc::Profile& q1 = cc::q1_profile();
  const fs::path root = make_tree("ge_se_map_pack_endings");
  const fs::path keep = root / std::string(q1.base_dir) / "sound" / "keep";
  fs::rename(keep / "Wind.wav", keep / "Wind.ogg");
  cc::SearchPath files;
  std::string error;
  CHECK_MSG(cc::open_game_dir(root.string(), std::string(q1.base_dir), files, error), error);
  cc::MapPackPlan plan;
  CHECK_MSG(cc::plan_map_pack(files, q1, "keep", plan, error), error);
  const cc::MapPackLine* wind = line(plan, "sound/keep/wind.ogg");
  CHECK(wind != nullptr && wind->state == cc::NeedState::packed && plan.missing == 1);
  CHECK(line(plan, "sound/keep/lost.wav") != nullptr);  // what nothing holds, as the map asks
  ge::test::clear_dir(root);
}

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

TEST(a_46_maps_materials_follow_it_into_its_pack_and_are_read_out_of_it) {
  const cc::Profile& q3 = *cc::find_profile("q3");
  const fs::path root = fs::temp_directory_path() / "ge_se_map_pack_build_q3";
  ge::test::clear_dir(root);
  const fs::path base = root / std::string(q3.base_dir);
  ge::bsp::Fixture fx = ge::bsp::sample_fixture();
  for (ge::bsp::FixtureRoom& room : fx.rooms) {
    room.floor = "textures/base/floor";
    room.wall = "textures/keep/wall";
    room.ceiling = "textures/keep/sky";
  }
  fx.rooms[1].wall = "textures/keep/trim";  // no script, no picture: missing
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(ge::bsp::write_bsp(fx, ge::bsp::Family::v46, &map, &error), error);
  // The game's own pack: a script and its picture, installed.
  write(base / "pak0.pk3",
        ge::vfs::write_stored_zip(
            {{"scripts/base.shader",
              bytes_of("textures/base/floor\n{\n\t{\n\t\tmap textures/base/floor.tga\n\t}\n}\n")},
             {"textures/base/floor.tga", bytes_of("floor")}}));
  write(base / "maps" / "arena.bsp", map);
  write(base / "scripts" / "keep.shader",
        bytes_of("textures/keep/wall\n{\n\t{\n\t\tmap textures/keep/wall_a.tga\n\t}\n"
                 "\t{\n\t\tmap $lightmap\n\t\tblendfunc filter\n\t}\n}\n"
                 "textures/keep/sky\n{\n\tskyparms env/keep - -\n\tsurfaceparm sky\n}\n"));
  write(base / "textures" / "keep" / "wall_a.jpg",
        bytes_of("wall"));  // a .tga written, a .jpg kept
  for (int side = 0; side < 6; side++)
    write(base / ge::bsp::sky_side("env/keep", side), bytes_of("sky"));
  write(base / "textures" / "fixture" / "vault.jpg", bytes_of("vault"));  // the vault's plain one

  cc::SearchPath files;
  CHECK_MSG(cc::open_game_dir(root.string(), "", files, error, q3), error);
  cc::MapPackPlan plan;
  CHECK_MSG(cc::plan_map_pack(files, q3, "arena", plan, error), error);
  const cc::MapPackLine* script = line(plan, "scripts/keep.shader");
  CHECK(script != nullptr && script->state == cc::NeedState::packed && script->kind == "material");
  CHECK(script != nullptr && script->from == "textures/keep/wall");
  const cc::MapPackLine* wall = line(plan, "textures/keep/wall_a.jpg");
  CHECK(wall != nullptr && wall->state == cc::NeedState::packed && wall->kind == "picture");
  CHECK(line(plan, "env/keep_rt.tga") != nullptr && line(plan, "env/keep_dn.tga") != nullptr);
  CHECK(line(plan, "textures/fixture/vault.jpg") != nullptr);
  const cc::MapPackLine* own = line(plan, "scripts/base.shader");
  CHECK(own != nullptr && own->state == cc::NeedState::installed);
  const cc::MapPackLine* floor = line(plan, "textures/base/floor.tga");
  CHECK(floor != nullptr && floor->state == cc::NeedState::installed);
  const cc::MapPackLine* trim = line(plan, "textures/keep/trim.tga");
  CHECK(trim != nullptr && trim->state == cc::NeedState::missing);
  CHECK_MSG(plan.packed == 10 && plan.installed == 2 && plan.missing == 1,
            std::to_string(plan.packed) + " " + std::to_string(plan.installed) + " " +
                std::to_string(plan.missing));

  // Written as a zip, since every pack of this game is one; the loose files gone.
  ge::vfs::MapPackWritten w;
  CHECK_MSG(cc::write_planned_map_pack(plan, q3, &w, error), error);
  CHECK(w.zip && fs::path(w.on_disk) == base / "maps" / "arena.pk3" && w.files == plan.packed);
  ge::vfs::Zip zip;
  std::vector<uint8_t> written(fs::file_size(w.on_disk));
  std::ifstream(w.on_disk, std::ios::binary)
      .read(reinterpret_cast<char*>(written.data()), std::streamsize(written.size()));
  CHECK(ge::vfs::read_zip(written, &zip, &error) && !zip.entries.empty() &&
        zip.entries.front().name == "maps/arena.bsp");
  for (const std::string& f : plan.loose) fs::remove(f);
  cc::SearchPath again;
  CHECK(cc::open_game_dir(root.string(), "", again, error, q3));
  std::vector<uint8_t> store;
  CHECK(cc::find_file(again, "maps/arena.bsp", store).size() == map.size());
  // The pack's script is read after the game's, and its pictures are there.
  const cc::MaterialSet set = cc::open_materials(again, {}, "arena");
  const ge::bsp::Material* keep = set.book.find("textures/keep/wall");
  CHECK(keep != nullptr && keep->file == "scripts/keep.shader");
  CHECK(set.book.find("textures/base/floor") != nullptr);
  CHECK(cc::material_files(again).has_picture("textures/keep/wall_a.tga"));
  CHECK(!cc::material_files(again).has_picture("textures/keep/trim.tga"));
  // Named for another map, a pack left open gives nothing.
  CHECK(cc::open_materials(again, {}, "q3dm1").book.find("textures/keep/wall") == nullptr);
  ge::test::clear_dir(root);
}
