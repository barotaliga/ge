// The games whose files lie in one named archive (games/shooters_edge/classic/content/
// named_archive.hpp) and the maps named by their place (episode_maps.hpp), over folders and small
// made-up files written here: which archive wins, in any letter case and in a store's folder; what
// is no archive; an install taken into a data folder.
//
// ge:summary Tests a game's named archives: found, ranked, refused, taken in; map names by place
// ge:keywords test named-archive iwad doom freedoom find_archives archive_words map_place_named
// ge:skill classic testing
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/content/asset_kinds.hpp"
#include "shooters_edge/classic/content/episode_maps.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/find_games.hpp"
#include "shooters_edge/classic/content/import.hpp"
#include "shooters_edge/classic/content/load_order.hpp"
#include "shooters_edge/classic/content/named_archive.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "temp_dir.hpp"
#include "vfs/lumps.hpp"

namespace cc = ge::classic::content;
namespace fs = std::filesystem;

namespace {

fs::path fresh(const std::string& name) {
  const fs::path root = fs::temp_directory_path() / ("ge_named_archive_" + name);
  ge::test::clear_dir(root);
  fs::create_directories(root);
  return root;
}

// An archive with no file in it: its head, a count of 0 and where its list would be.
void archive(const fs::path& at, const std::string& head = "IWAD") {
  fs::create_directories(at.parent_path());
  std::ofstream(at, std::ios::binary) << head << std::string("\0\0\0\0\x0c\0\0\0", 8);
}

// An archive of these lumps, each holding `text`.
void archive_of_lumps(const fs::path& at, const std::vector<std::string>& names,
                      const std::string& text = "x",
                      ge::vfs::LumpArchiveKind kind = ge::vfs::LumpArchiveKind::base) {
  std::vector<ge::vfs::LumpSource> lumps;
  lumps.reserve(names.size());
  for (const std::string& n : names) lumps.push_back({n, {text.begin(), text.end()}});
  std::vector<uint8_t> bytes;
  std::string why;
  CHECK_MSG(ge::vfs::write_lumps(kind, lumps, &bytes, &why), why);
  fs::create_directories(at.parent_path());
  std::ofstream(at, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}

std::string text_of(const cc::SearchPath& files, const char* name) {
  std::vector<uint8_t> store;
  const auto b = cc::find_file(files, name, store);
  return {b.begin(), b.end()};
}

const cc::Profile& doom() { return *cc::find_profile("doom"); }

// The archive an install is played from, by its row's file name; "" none.
std::string played(const fs::path& root) {
  const auto found = cc::find_archives(doom(), root);
  return found.empty() ? "" : std::string(found[0].archive->file);
}

}  // namespace

TEST(the_archive_that_wins_is_the_lists_first_whatever_the_folder_holds) {
  const fs::path root = fresh("order");
  CHECK(played(root).empty());
  archive(root / "freedoom2.wad");
  archive(root / "freedoom1.wad");
  CHECK(played(root) == "freedoom1.wad");
  const std::vector<std::string> rising = {"doom1.wad",    "doom.wad",  "doomu.wad", "tnt.wad",
                                           "plutonia.wad", "doom2.wad", "doom2f.wad"};
  for (const std::string& name : rising) {
    archive(root / name);
    CHECK_MSG(played(root) == name, played(root));
  }
  CHECK(cc::find_archives(doom(), root).size() == 9);
  // A game of numbered packs has none.
  CHECK(cc::find_archives(cc::q1_profile(), root).empty());
}

TEST(an_archive_is_found_in_any_letter_case_and_in_a_stores_folder) {
  const fs::path root = fresh("case");
  archive(root / "rerelease" / "doom.wad");
  archive(root / "Base" / "DOOM.WAD");
  const auto found = cc::find_archives(doom(), root);
  CHECK(found.size() == 2 && found[0].path.parent_path().filename() == "Base");
  archive(root / "base" / "nested" / "doom2.wad");  // deeper down is another folder's
  CHECK(played(root) == "doom.wad");
}

TEST(a_file_of_the_name_that_is_no_game_is_passed_over) {
  const fs::path root = fresh("other");
  archive(root / "doom2.wad", "PWAD");  // a patch of a game
  fs::create_directories(root / "doom.wad");
  std::ofstream(root / "doom1.wad") << "IW";
  CHECK(played(root).empty());
  archive(root / "mylevel.wad");
  CHECK(played(root).empty());
}

TEST(an_archive_is_named_to_the_player_by_its_game_and_its_release) {
  const auto words = [](const char* file) {
    return cc::archive_words(*cc::archive_of(doom(), file), doom());
  };
  CHECK(words("doom1.wad") == "shareware" && words("DOOM.WAD") == "registered");
  CHECK(words("doomu.wad") == "The Ultimate Doom" && words("doom2f.wad") == "Doom II, French");
  CHECK(words("freedoom1.wad") == "Freedoom: Phase 1");
  CHECK(!cc::archive_of(doom(), "doom1.wad")->full && cc::archive_of(doom(), "doom.wad")->full);
  CHECK(cc::archive_of(doom(), "doom3.wad") == nullptr);
  CHECK(cc::archive_names(doom()).ends_with("freedoom1.wad or freedoom2.wad"));
}

TEST(a_game_of_named_archives_has_no_numbered_pack_and_names_no_kind_of_file) {
  CHECK(cc::game_pack(doom(), "doom2.wad") && !cc::game_pack(doom(), "pak0.pak"));
  CHECK(!cc::game_pack(cc::q1_profile(), "doom2.wad"));
  CHECK(cc::asset_kinds(doom()).empty());
  CHECK(cc::asset_name(doom().maps, "maps/e1m1.bsp").empty());
  CHECK(!cc::two_programs(doom()) && doom().palette.empty());
}

TEST(maps_are_named_by_episode_or_by_number) {
  CHECK(cc::map_place_name({1, 1}) == "E1M1" && cc::map_place_name({0, 7}) == "MAP07");
  CHECK(cc::map_place_name({1, 10}).empty() && cc::map_place_name({0, 0}).empty());
  CHECK(cc::map_place_named("e4m9") == cc::MapPlace({4, 9}));
  CHECK(cc::map_place_named("Map32") == cc::MapPlace({0, 32}));
  for (const char* none : {"", "e0m1", "e1m0", "e1m10", "map00", "map1", "mapxx", "start", "x1m1"})
    CHECK_MSG(!cc::map_place_named(none), none);
  const auto maps = [](const char* file) {
    return cc::map_place_names(cc::archive_of(doom(), file)->maps);
  };
  CHECK(maps("doom1.wad").size() == 9 && maps("doom.wad").back() == "E3M9");
  CHECK(maps("doomu.wad").back() == "E4M9" && maps("freedoom1.wad").size() == 36);
  CHECK(maps("doom2.wad").front() == "MAP01" && maps("doom2.wad").back() == "MAP32");
}

TEST(an_archive_under_another_releases_name_is_told_by_its_maps) {
  const fs::path root = fresh("inside");
  const auto told = [&](const std::vector<std::string>& maps) {
    archive_of_lumps(root / "doom.wad", maps);
    return played(root);
  };
  CHECK(told({"E1M1", "E1M9", "E2M1", "E3M1", "E3M9", "E4M1", "E4M9"}) == "doomu.wad");
  CHECK(told({"E1M1", "E1M9", "E2M1", "E3M1", "E3M9"}) == "doom.wad");
  CHECK(told({"E1M1", "E1M9"}) == "doom1.wad");
  CHECK(told({"MAP01", "MAP32"}) == "doom2.wad");
  CHECK(told({"THINGS"}) == "doom.wad");  // no map at all: as its name says
  // One with the maps its name promises keeps its name.
  archive_of_lumps(root / "freedoom1.wad", {"E1M1", "E3M9", "E4M1", "E4M9"});
  CHECK(cc::find_archives(doom(), root).back().archive->file == "freedoom1.wad");
}

TEST(a_damaged_archive_gives_way_and_alone_is_refused_with_why) {
  const fs::path root = fresh("damaged");
  archive_of_lumps(root / "doom2.wad", {"MAP01", "MAP32"}, std::string(400, 'x'));
  fs::resize_file(root / "doom2.wad", 300);
  cc::SearchPath files;
  std::string why;
  CHECK(!cc::open_game_dir(root.string(), "doom", files, why, doom()));
  CHECK_MSG(why.find("doom2.wad") != std::string::npos && why.find("Copy the file") != why.npos,
            why);
  archive_of_lumps(root / "doom1.wad", {"E1M1", "E1M9"});
  CHECK(played(root) == "doom1.wad");
  CHECK_MSG(cc::open_game_dir(root.string(), "doom", files, why, doom()), why);
}

TEST(the_archive_is_read_under_a_mods_folder_and_the_archives_added) {
  const fs::path root = fresh("mounted");
  const auto patch = ge::vfs::LumpArchiveKind::patch;
  archive_of_lumps(root / "DOOM1.WAD", {"E1M1", "PLAYPAL", "GENMIDI", "E1M9"}, "game");
  archive_of_lumps(root / "harder" / "a.wad", {"PLAYPAL", "GENMIDI"}, "mod", patch);
  archive_of_lumps(root / "mine.wad", {"PLAYPAL"}, "first", patch);
  archive_of_lumps(root / "over.wad", {"PLAYPAL"}, "second", patch);
  cc::SearchPath files;
  std::string why;
  CHECK_MSG(cc::open_game_dir(root.string(), "doom", files, why, doom()), why);
  CHECK(text_of(files, "playpal") == "game" && text_of(files, "GENMIDI") == "game");
  files.added = {(root / "mine.wad").string(), (root / "over.wad").string()};
  CHECK_MSG(cc::open_game_dir(root.string(), "harder", files, why, doom()), why);
  CHECK(files.added.size() == 2 && text_of(files, "playpal") == "second");
  CHECK(text_of(files, "genmidi") == "mod");
  CHECK(cc::search_path_text(files, false).find("DOOM1.WAD (4 files)") != std::string::npos);
  files.added = {(root / "none.wad").string()};
  CHECK(!cc::open_game_dir(root.string(), "doom", files, why, doom()));
  CHECK_MSG(why.find("none.wad") != why.npos && why.find("-file") != why.npos, why);
}

TEST(a_search_of_a_disk_finds_whole_damaged_and_known_archives) {
  const fs::path root = fresh("disk");
  archive_of_lumps(root / "a/Doom II/DOOM2.WAD", {"MAP01", "MAP32"});
  archive_of_lumps(root / "a/Doom II/levels.wad", {"MAP01"}, "x", ge::vfs::LumpArchiveKind::patch);
  archive_of_lumps(root / "b/doom1.wad", {"E1M1", "E1M9"});
  archive_of_lumps(root / "c/tnt.wad", {"MAP01", "MAP32"}, std::string(400, 'x'));
  fs::resize_file(root / "c/tnt.wad", 300);
  const cc::FindReport r = cc::find_games({root.string()});
  CHECK(r.games.size() == 3 && r.mods.empty() && r.other_packs.empty());
  if (r.games.size() != 3) return;
  const auto in = [&](const char* folder) -> const cc::FoundGame& {
    for (const cc::FoundGame& g : r.games)
      if (g.source == (root / folder).generic_string()) return g;
    return r.games[0];
  };
  const cc::FoundGame& two = in("a/Doom II");
  CHECK(two.sound() && two.edition == cc::Edition::full && two.release == "Doom II");
  CHECK(in("b").sound() && in("b").edition == cc::Edition::demo);
  CHECK(!in("c").sound() && in("c").edition == cc::Edition::incomplete);
  CHECK(!in("c").files.empty() && !in("c").files[0].problem.empty());
  const fs::path data = fresh("disk_data");
  cc::ImportReport took;
  std::string why;
  CHECK_MSG(cc::import_found(two, data.string(), &took, &why), why);
  CHECK(took.copied == std::vector<std::string>{"doom2.wad"} &&
        played(data / "doom") == "doom2.wad");
}

TEST(an_install_opens_with_no_base_folder_and_is_refused_without_an_archive) {
  const fs::path root = fresh("open");
  cc::SearchPath files;
  std::string why;
  CHECK(!cc::open_game_dir(root.string(), "doom", files, why, doom()));
  CHECK_MSG(why.find("doom2.wad") != std::string::npos, why);
  archive(root / "doom1.wad");
  CHECK_MSG(cc::open_game_dir(root.string(), "doom", files, why, doom()), why);
  CHECK(fs::path(files.folder) == root / "doom");
}

TEST(an_install_is_taken_in_with_its_archives_at_the_top_and_nothing_else) {
  const fs::path src = fresh("from"), data = fresh("data");
  archive(src / "Ultimate Doom" / "base" / "DOOM.WAD");
  archive(src / "Ultimate Doom" / "base" / "mine.wad", "PWAD");
  std::ofstream(src / "Ultimate Doom" / "base" / "default.cfg") << "x";
  cc::ImportReport r;
  std::string why;
  CHECK_MSG(cc::import_game(src.string(), data.string(), &r, &why), why);
  CHECK(r.game == &doom() && r.base && r.copied == std::vector<std::string>{"doom.wad"});
  CHECK(played(data / "doom") == "doom.wad");
  CHECK(cc::import_game(src.string(), data.string(), &r, &why) && r.unchanged);
  // A damaged copy never takes the good one's place.
  archive(src / "Ultimate Doom" / "base" / "DOOM.WAD", "XXXX");
  CHECK(!cc::import_game(src.string(), data.string(), &r, &why));
  CHECK_MSG(why.find("DOOM.WAD is damaged") != std::string::npos, why);
  CHECK(played(data / "doom") == "doom.wad");
}
