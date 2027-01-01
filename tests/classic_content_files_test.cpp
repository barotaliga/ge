// The search path every shooter game opens a classic install with
// (games/shooters_edge/classic/content/files.hpp) over folders written here: the base folder's
// packs, a later pack overriding an earlier one and a loose file overriding both; a mod folder over
// the base, its pack and its loose file winning and every other file still the base's; a mod's zip
// read too; the maps listed with the start map first; a loose file written after the mount found;
// the base game's numbered packs (and no stand-in) as the content packs, whose cache key is the one
// classic-enhance's pipeline gives the same packs, a content zip standing in for the first pack
// (`pak0.pk3`) among them; a map's `.lit` beside it, else in `lits/`; the colormap read raw from
// a lump or from the top 64 rows of a picture; the bundled client's folder never among the content
// packs; Quake III Arena's folder, its zips in name order
// over its loose files, its scripts listed; each game's load order its own.
//
// ge:summary Tests the shared search path: base and mod folders, packs, zips, loose files
// ge:keywords test shooters-edge search-path mod gamedir pak pk3 loose-files content_packs
// ge:keywords sky_box_files sky-box game_colormap colormap files_in load-order name-order q3
// ge:keywords files_as_listed listing-order
// ge:skill vfs shooter testing
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/pcx.hpp"
#include "assets/sha256.hpp"
#include "assets/tga.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/load_order.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/zip.hpp"

namespace cl = shooters_edge::client;
namespace fs = std::filesystem;

namespace {

using Files = std::vector<std::pair<std::string, std::vector<uint8_t>>>;

std::vector<uint8_t> bytes_of(const std::string& s) { return {s.begin(), s.end()}; }

void write(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

void write_pack(const fs::path& p, const Files& files) {
  std::vector<uint8_t> b;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &b, &error), error);
  write(p, b);
}

std::string text_of(const cl::SearchPath& sp, const std::string& name) {
  std::vector<uint8_t> store;
  const auto b = cl::find_file(sp, name, store);
  return {b.begin(), b.end()};
}

// <root>/<base>: pak0 (maps a, start; sound x "base"), pak1 (sound x "later"), a loose readme;
// <root>/mod: pak0 (sound y "mod"), a loose readme.
fs::path make_tree() {
  const fs::path root = fs::temp_directory_path() / "ge_se_files_test";
  ge::test::clear_dir(root);
  const fs::path base = root / std::string(ge::classic::content::q1_profile().base_dir);
  write_pack(base / "pak0.pak", {{"maps/a.bsp", bytes_of("A")},
                                 {"maps/start.bsp", bytes_of("S")},
                                 {"sound/x.wav", bytes_of("base")}});
  write_pack(base / "PAK1.PAK", {{"sound/x.wav", bytes_of("later")}});
  write(base / "readme.txt", bytes_of("base readme"));
  write_pack(root / "mod" / "pak0.pak", {{"sound/y.wav", bytes_of("mod")}});
  write(root / "mod" / "readme.txt", bytes_of("mod readme"));
  return root;
}

}  // namespace

TEST(the_base_folder_layers_its_packs_and_loose_files) {
  const fs::path root = make_tree();
  const std::string base(ge::classic::content::q1_profile().base_dir);
  cl::SearchPath sp;
  std::string error;
  CHECK_MSG(cl::open_game_dir(root.string(), base, sp, error), error);
  CHECK(text_of(sp, "sound/x.wav") == "later");  // pak1 over pak0, its name in any case
  CHECK(text_of(sp, "maps/a.bsp") == "A");
  CHECK(text_of(sp, "readme.txt") == "base readme");
  CHECK(text_of(sp, "sound/y.wav").empty());  // the mod is not mounted
  const std::vector<std::string> maps = cl::map_names(sp);
  CHECK(maps.size() == 2 && maps[0] == "start" && maps[1] == "a");
  CHECK(cl::archive_paths(sp).size() == 2);
  CHECK(cl::content_packs(sp).size() == 2);
  // `path`: the header, then the source searched first at the top, a pack with its count.
  const std::string path = ge::classic::content::search_path_text(sp);
  CHECK_MSG(path.starts_with("Current search path:\n"), path);
  const size_t p1 = path.find("PAK1.PAK (1 files)"), p0 = path.find("pak0.pak (3 files)");
  CHECK_MSG(p1 != std::string::npos && p0 != std::string::npos && p1 < p0, path);
  ge::test::clear_dir(root);
}

TEST(a_game_states_how_its_tga_rows_are_read) {
  // Return to Castle Wolfenstein reads every .tga from the bottom row up; the others by the header.
  const fs::path root = fs::temp_directory_path() / "ge_se_tga_rows";
  const std::vector<uint8_t> top = {10, 20, 30, 255}, under = {1, 2, 3, 255};
  ge::assets::Image img{1, 2, top};
  img.rgba.insert(img.rgba.end(), under.begin(), under.end());
  for (const char* id : {"q3", "rtcw"}) {
    const ge::classic::content::Profile* p = ge::classic::content::find_profile(id);
    CHECK(p != nullptr);
    if (p == nullptr) continue;
    const std::string base(p->base_dir);
    write(root / base / "textures" / "sky.tga", ge::assets::encode_tga(img));
    cl::SearchPath sp;
    std::string error;
    CHECK_MSG(cl::open_game_dir(root.string(), base, sp, error, *p), error);
    const auto read = ge::classic::content::open_picture(sp, "textures/sky.tga");
    CHECK(read && read->rgba.size() == 8);
    if (!read || read->rgba.size() != 8) continue;
    const std::vector<uint8_t> first(read->rgba.begin(), read->rgba.begin() + 4);
    CHECK_MSG(first == (std::string_view(id) == "rtcw" ? under : top), id);
  }
  ge::test::clear_dir(root);
}

TEST(a_pure_join_reads_only_configs_menus_recordings_and_journals_outside_the_packs) {
  const fs::path root = make_tree();
  const fs::path base = root / std::string(ge::classic::content::q1_profile().base_dir);
  write(base / "sound" / "x.wav", bytes_of("loose"));
  write(base / "sound" / "new.wav", bytes_of("loose new"));
  write(base / "autoexec.CFG", bytes_of("bind x"));
  write(base / "demos" / "duel.dm_68", bytes_of("rec"));
  cl::SearchPath sp;
  std::string error;
  CHECK_MSG(cl::open_game_dir(root.string(), std::string(base.filename().string()), sp, error),
            error);
  CHECK(text_of(sp, "sound/x.wav") == "loose");  // the loose file wins as it always does
  sp.pure = true;
  CHECK(text_of(sp, "sound/x.wav") == "later");  // the packs' copy instead
  CHECK(text_of(sp, "sound/new.wav").empty());   // none in a pack: none at all
  CHECK(text_of(sp, "readme.txt").empty());
  CHECK(text_of(sp, "autoexec.cfg") == "bind x");
  CHECK(text_of(sp, "demos/duel.dm_68") == "rec");
  sp.pure = false;
  CHECK(text_of(sp, "sound/new.wav") == "loose new");
  for (const char* yes : {"q3config.cfg", "ui/main.MENU", "ui/x.game", "journal.dat", "a.dm_66"})
    CHECK_MSG(ge::classic::content::pure_loose_kind(yes), yes);
  for (const char* no : {"maps/a.bsp", "a.dm_", "a.dm_6x", "cfg", "x.cfg/y", "vm/ui.qvm"})
    CHECK_MSG(!ge::classic::content::pure_loose_kind(no), no);
  ge::test::clear_dir(root);
}

TEST(q2_s_folders_rank_their_packs_over_their_loose_files) {
  const ge::classic::content::Profile& two = ge::classic::content::kProfiles[1];
  const fs::path root = fs::temp_directory_path() / "ge_se_files_q2";
  ge::test::clear_dir(root);
  const fs::path base = root / std::string(two.base_dir);
  write_pack(base / "pak0.pak",
             {{"pics/a.pcx", bytes_of("pak0")}, {"pics/b.pcx", bytes_of("pak0")}});
  write(base / "pics" / "a.pcx", bytes_of("loose"));
  write(base / "pics" / "c.pcx", bytes_of("loose"));
  write(root / ("Q2"
                "Game.kpf"),
        ge::vfs::write_stored_zip(
            {{"pics/b.pcx", bytes_of("kpf")}, {"pics/d.pcx", bytes_of("kpf")}}));
  cl::SearchPath sp;
  std::string error;
  CHECK_MSG(cl::open_game_dir(root.string(), std::string(two.base_dir), sp, error, two), error);
  CHECK(text_of(sp, "pics/a.pcx") == "pak0");   // the folder's pack over its loose file
  CHECK(text_of(sp, "pics/c.pcx") == "loose");  // a loose file no pack holds
  CHECK(text_of(sp, "pics/b.pcx") == "pak0");   // the base folder over the root archive
  CHECK(text_of(sp, "pics/d.pcx") == "kpf");
  ge::test::clear_dir(root);
}

TEST(a_maps_coloured_light_is_found_beside_it_then_in_lits) {
  const fs::path root = fs::temp_directory_path() / "ge_se_files_lit_test";
  ge::test::clear_dir(root);
  const std::string base(ge::classic::content::q1_profile().base_dir);
  write_pack(root / base / "pak0.pak", {{"maps/a.bsp", bytes_of("A")},
                                        {"maps/a.lit", bytes_of("beside")},
                                        {"maps/b.bsp", bytes_of("B")}});
  write(root / base / "lits" / "a.lit", bytes_of("kept"));
  write(root / base / "lits" / "b.lit", bytes_of("kept b"));
  cl::SearchPath sp;
  std::string error;
  CHECK_MSG(cl::open_game_dir(root.string(), base, sp, error), error);
  std::vector<uint8_t> store;
  std::string found;
  std::span<const uint8_t> lit = cl::map_lit(sp, "a", store, &found);
  CHECK(std::string(lit.begin(), lit.end()) == "beside" && found == "maps/a.lit");
  lit = cl::map_lit(sp, "b", store, &found);
  CHECK(std::string(lit.begin(), lit.end()) == "kept b" && found == "lits/b.lit");
  found.clear();
  CHECK(cl::map_lit(sp, "c", store, &found).empty() && found.empty());
  ge::test::clear_dir(root);
}

TEST(a_sky_boxs_six_pictures_are_found_each_by_its_own_path_and_format) {
  const fs::path root = fs::temp_directory_path() / "ge_se_files_sky_test";
  ge::test::clear_dir(root);
  const std::string base(ge::classic::content::q1_profile().base_dir);
  // rt, bk and lf in the pack under env/; ft as a png under gfx/env/; up with an underscore; dn
  // both as a tga and a pcx, the tga first.
  write_pack(root / base / "pak0.pak", {{"env/duskrt.tga", bytes_of("rt")},
                                        {"env/duskbk.tga", bytes_of("bk")},
                                        {"env/duskbk.pcx", bytes_of("bk pcx")},
                                        {"env/dusklf.pcx", bytes_of("lf")}});
  write(root / base / "gfx" / "env" / "duskft.png", bytes_of("ft"));
  write(root / base / "env" / "dusk_up.jpg", bytes_of("up"));
  write(root / base / "env" / "duskdn.pcx", bytes_of("dn pcx"));
  write(root / base / "env" / "duskdn.tga", bytes_of("dn"));
  cl::SearchPath sp;
  std::string error;
  CHECK_MSG(cl::open_game_dir(root.string(), base, sp, error), error);
  cl::SkyBoxFiles found;
  std::string missing;
  CHECK_MSG(cl::sky_box_files(sp, "dusk", &found, &missing), missing);
  CHECK(found.paths[0] == "env/duskrt.tga" && found.paths[2] == "env/dusklf.pcx");
  CHECK(found.paths[3] == "gfx/env/duskft.png" && found.paths[4] == "env/dusk_up.jpg");
  CHECK(found.paths[5] == "env/duskdn.tga");
  CHECK(std::string(found.bytes[5].begin(), found.bytes[5].end()) == "dn");
  // The .pcx beside a picture is its fellow in the game's colours; most have none.
  CHECK(std::string(found.flat[5].begin(), found.flat[5].end()) == "dn pcx");
  CHECK(found.flat[0].empty() && found.flat[3].empty());
  // A player's picture stands over the pack's whatever its ending, and over its fellow.
  write(root / base / "env" / "duskbk.png", bytes_of("mine"));
  cl::SearchPath over;
  CHECK_MSG(cl::open_game_dir(root.string(), base, over, error), error);
  CHECK(std::string(found.flat[1].begin(), found.flat[1].end()) == "bk pcx");
  found = {};
  CHECK(cl::sky_box_files(over, "dusk", &found, &missing) && found.flat[1].empty());
  CHECK(found.paths[1] == "env/duskbk.png" && found.paths[5] == "env/duskdn.tga");
  // One missing refuses the box and names it; a name with a dot or a slash finds nothing.
  fs::remove(root / base / "env" / "dusk_up.jpg");
  cl::SearchPath again;
  CHECK_MSG(cl::open_game_dir(root.string(), base, again, error), error);
  CHECK(!cl::sky_box_files(again, "dusk", &found, &missing) && missing == "up");
  CHECK(!cl::sky_box_files(again, "../dusk", &found, &missing));
  CHECK(!cl::sky_box_files(again, "", &found, &missing));
  ge::test::clear_dir(root);
}

TEST(a_mod_folder_sits_over_the_base) {
  const fs::path root = make_tree();
  // A zip in the mod beside its pack, mounted after it.
  write(root / "mod" / "extra.pk3",
        ge::vfs::write_stored_zip({{"sound/z.wav", bytes_of("zipped")}}));
  cl::SearchPath sp;
  std::string error;
  CHECK_MSG(cl::open_game_dir(root.string(), "mod", sp, error), error);
  CHECK(text_of(sp, "sound/y.wav") == "mod");        // the mod's own
  CHECK(text_of(sp, "sound/x.wav") == "later");      // the base's, through the mod
  CHECK(text_of(sp, "readme.txt") == "mod readme");  // the mod's loose file wins
  CHECK(text_of(sp, "sound/z.wav") == "zipped");
  CHECK(cl::map_names(sp).size() == 2);
  CHECK(sp.folder == (root / "mod").string());  // saves go to the mod's folder
  // The content packs are the base game's, not the mod's.
  CHECK(cl::content_packs(sp).size() == 2);
  // A file written into the game folder after the mount is found.
  write(root / "mod" / "demos" / "new.dem", bytes_of("fresh"));
  CHECK(text_of(sp, "demos/new.dem") == "fresh");
  ge::test::clear_dir(root);
}

TEST(the_content_packs_skip_the_bundled_clients_folder) {
  // An install with the bundled client's folder beside the base: playing the base as itself mounts
  // the client's folder first, and its own pack is not a content pack.
  const fs::path root = make_tree();
  const std::string_view client =
      ge::classic::content::load_order_of(ge::classic::content::q1_profile()).client_folder;
  write_pack(root / std::string(client) / "pak0.pak", {{"locs/a.loc", bytes_of("here")}});
  const std::string base(ge::classic::content::q1_profile().base_dir);
  cl::SearchPath sp;
  std::string error;
  CHECK_MSG(cl::open_game_dir(root.string(), base, sp, error), error);
  CHECK(cl::content_packs(sp).size() == 2);
  ge::test::clear_dir(root);
}

TEST(a_missing_game_folder_says_where_to_point) {
  cl::SearchPath sp;
  std::string error;
  CHECK(!cl::open_game_dir((fs::temp_directory_path() / "ge_se_no_such").string(), "nope", sp,
                           error));
  CHECK(error.find("Point the game at the folder") != std::string::npos);
}

TEST(the_content_packs_key_the_cache_as_the_pipeline_does) {
  const fs::path root = make_tree();
  cl::SearchPath sp;
  std::string error;
  CHECK_MSG(cl::open_game_dir(root.string(), "mod", sp, error), error);
  // A stand-in pack added by hand is not one of the game's packs.
  CHECK_MSG(cl::add_archive(
                sp, "stage-fixture.pak",
                [] {
                  std::vector<uint8_t> b;
                  std::string e;
                  ge::vfs::write_pak({{"progs/x.mdl", {1}}}, &b, &e);
                  return b;
                }(),
                error),
            error);
  const auto packs = cl::content_packs(sp);
  CHECK(packs.size() == 2);
  std::vector<std::string> digests;
  digests.reserve(packs.size());
  for (const auto p : packs) digests.push_back(ge::assets::sha256_hex(p));
  const std::string key = ge::classic::set_key(digests);
  CHECK(key.size() == 64 && key != digests[0]);
  CHECK(ge::classic::set_key({&digests[0], 1}) == digests[0]);
  ge::test::clear_dir(root);
}

// A mission pack mounted over the base game: its packs follow the base's in the cache's key, and
// the game reads the pack's own cache when it was made, else the base game's.
TEST(a_mission_pack_keys_its_cache_laid_over_the_base_game) {
  const fs::path root = make_tree();
  write_pack(root / "Hipnotic" / "pak0.pak", {{"maps/hip1m1.bsp", bytes_of("H")}});
  cl::SearchPath sp;
  std::string error;
  CHECK_MSG(cl::open_game_dir(root.string(), "Hipnotic", sp, error), error);
  const auto base = cl::content_packs(sp);
  const auto laid = cl::content_packs_with_mission(sp);
  CHECK(base.size() == 2);
  CHECK(laid.size() == 3);
  const auto key_of = [](const std::vector<std::span<const uint8_t>>& packs) {
    std::vector<std::string> digests;
    digests.reserve(packs.size());
    for (const auto p : packs) digests.push_back(ge::assets::sha256_hex(p));
    return ge::classic::set_key(digests);
  };
  const fs::path cache = root / "cache";
  CHECK(cl::content_cache(sp, cache).empty());  // nothing enhanced yet
  const fs::path base_dir = ge::classic::pack_dir(cache, key_of(base));
  CHECK(ge::classic::write_record(base_dir, "textures", "k"));
  CHECK(cl::content_cache(sp, cache) == base_dir);  // the base game's, until the pack's is made
  const fs::path laid_dir = ge::classic::pack_dir(cache, key_of(laid));
  CHECK(ge::classic::write_record(laid_dir, "textures", "k"));
  CHECK(cl::content_cache(sp, cache) == laid_dir);
  // Another game folder (not a mission pack) keys the base's cache alone.
  cl::SearchPath mod;
  CHECK_MSG(cl::open_game_dir(root.string(), "mod", mod, error), error);
  CHECK(cl::content_packs_with_mission(mod).size() == 2);
  CHECK(cl::content_cache(mod, cache) == base_dir);
  ge::test::clear_dir(root);
}

// Team Arena's folder over Quake III Arena's: its `pak<n>.pk3` zips follow the base's first zip in
// the key, so the pack's textures get a cache of their own.
TEST(team_arenas_zips_key_its_cache_laid_over_quake_iii_arenas) {
  namespace cc = ge::classic::content;
  const cc::Profile& q3 = *cc::find_profile("q3");
  const fs::path root = fs::temp_directory_path() / "ge_se_files_ta_test";
  ge::test::clear_dir(root);
  const fs::path base = root / std::string(q3.base_dir);
  write(base / "pak0.pk3", ge::vfs::write_stored_zip({{"maps/q3dm1.bsp", bytes_of("M")}}));
  write(root / "missionpack" / "pak0.pk3",
        ge::vfs::write_stored_zip({{"maps/mpteam1.bsp", bytes_of("T")}}));
  write(root / "missionpack" / "PAK1.PK3", ge::vfs::write_stored_zip({{"x.txt", bytes_of("1")}}));
  write(root / "missionpack" / "extra.pk3", ge::vfs::write_stored_zip({{"y.txt", bytes_of("2")}}));
  cc::SearchPath sp;
  std::string error;
  CHECK_MSG(cc::open_game_dir(root.string(), "missionpack", sp, error, q3), error);
  CHECK(cl::content_packs(sp).size() == 1);
  CHECK(cl::content_packs_with_mission(sp).size() == 3);  // not a zip of another name
  cc::SearchPath alone;
  CHECK_MSG(cc::open_game_dir(root.string(), std::string(q3.base_dir), alone, error, q3), error);
  CHECK(cl::content_packs_with_mission(alone).size() == 1);
  ge::test::clear_dir(root);
}

TEST(a_content_zip_standing_in_for_the_first_pack_keys_the_cache) {
  const fs::path root = make_tree();
  const fs::path base = root / std::string(ge::classic::content::q1_profile().base_dir);
  // The base's first pack repackaged as a content zip: the zip is the first content pack.
  fs::remove(base / "pak0.pak");
  const std::vector<uint8_t> zip =
      ge::vfs::write_stored_zip({{"maps/a.bsp", bytes_of("A")}, {"maps/start.bsp", bytes_of("S")}});
  write(base / "PAK0.PK3", zip);
  write(base / "extra.pk3", ge::vfs::write_stored_zip({{"sound/z.wav", bytes_of("zipped")}}));
  cl::SearchPath sp;
  std::string error;
  CHECK_MSG(cl::open_game_dir(root.string(), "mod", sp, error), error);
  CHECK(text_of(sp, "maps/a.bsp") == "A");
  auto packs = cl::content_packs(sp);
  CHECK(packs.size() == 2);  // the zip, then pak1; not the other zip, nor the mod's pack
  if (packs.size() == 2) {
    CHECK(ge::assets::sha256_hex(packs[0]) == ge::assets::sha256_hex(zip));
    CHECK(std::string(packs[1].begin(), packs[1].end()).find("later") != std::string::npos);
  }
  // With the first pack back beside it, the pack is the first and the zip is not a content pack.
  write_pack(base / "pak0.pak", {{"maps/a.bsp", bytes_of("A")}});
  cl::SearchPath again;
  CHECK_MSG(cl::open_game_dir(root.string(), "mod", again, error), error);
  packs = cl::content_packs(again);
  CHECK(packs.size() == 2);
  for (const auto p : packs) CHECK(ge::assets::sha256_hex(p) != ge::assets::sha256_hex(zip));
  ge::test::clear_dir(root);
}

// The release's words by key: from its own archive (a `*.kpf` zip) beside the game folder, or a
// loose file on the search path first; none when neither holds the file.
TEST(the_releases_words_come_from_its_archive_beside_the_game_folder) {
  const fs::path root = make_tree();
  const std::string base(ge::classic::content::q1_profile().base_dir);
  cl::SearchPath sp;
  std::string error;
  CHECK_MSG(cl::open_game_dir(root.string(), base, sp, error), error);
  CHECK(cl::localized_text(sp) == nullptr);
  const fs::path other = fs::temp_directory_path() / "ge_se_files_test_words";
  ge::test::clear_dir(other);
  const fs::path game = other / base;
  fs::create_directories(game);
  write(other / "Release.KPF",
        ge::vfs::write_stored_zip(
            {{"localization/loc_english.txt", bytes_of("qc_nailgun = \"Nailgun\"\n")}}));
  cl::SearchPath release;
  CHECK_MSG(cl::open_game_dir(other.string(), base, release, error), error);
  const auto words = cl::localized_text(release);
  CHECK(words != nullptr && words->words.at("qc_nailgun") == "Nailgun");
  CHECK(cl::localized_text(release) == words);  // read once a folder
  // A loose file on the search path is read before the archive.
  write(root / base / "localization" / "loc_english.txt", bytes_of("qc_nailgun = Loose\n"));
  cl::SearchPath loose;
  CHECK_MSG(cl::open_game_dir(root.string(), base, loose, error), error);
  const auto first = cl::localized_text(loose);
  CHECK(first != nullptr && first->words.at("qc_nailgun") == "Loose");
  ge::test::clear_dir(other);
  ge::test::clear_dir(root);
}

TEST(the_colormap_is_read_raw_from_a_lump_or_from_the_top_of_a_picture) {
  namespace cc = ge::classic::content;
  const fs::path root = fs::temp_directory_path() / "ge_se_files_colormap";
  ge::test::clear_dir(root);
  // Quake: 64 rows of 256 indices and one byte after them, as the lump has.
  constexpr size_t kRows = size_t(64) * 256;
  std::vector<uint8_t> lump(kRows + 1);
  for (size_t i = 0; i < lump.size(); i++) lump[i] = uint8_t(i * 7);
  write_pack(root / std::string(cc::q1_profile().base_dir) / "pak0.pak",
             {{std::string(cc::q1_profile().colormap), lump}});
  cl::SearchPath one;
  std::string error;
  CHECK_MSG(cl::open_game_dir(root.string(), std::string(cc::q1_profile().base_dir), one, error),
            error);
  const std::vector<uint8_t> rows = cc::game_colormap(one);
  CHECK(rows.size() == kRows && rows[0] == lump[0] && rows.back() == lump[kRows - 1]);

  // Quake II: a picture 256 wide; its first 64 rows.
  const cc::Profile& two = cc::kProfiles[1];
  ge::assets::IndexedImage picture;
  picture.width = 256;
  picture.height = 80;
  picture.indices.resize(size_t(256) * 80);
  for (size_t i = 0; i < picture.indices.size(); i++) picture.indices[i] = uint8_t(i / 256 + i % 3);
  picture.palette.assign(768, 9);
  write_pack(root / std::string(two.base_dir) / "pak0.pak",
             {{std::string(two.colormap), ge::assets::encode_pcx(picture)}});
  cl::SearchPath q2;
  CHECK_MSG(cl::open_game_dir(root.string(), std::string(two.base_dir), q2, error, two), error);
  const std::vector<uint8_t> top = cc::game_colormap(q2, two);
  CHECK(top.size() == kRows);
  CHECK(std::equal(top.begin(), top.end(), picture.indices.begin()));
  // A picture 320 rows tall carries the blend table under the light levels: both are read.
  picture.height = 320;
  picture.indices.resize(size_t(256) * 320);
  for (size_t i = 0; i < picture.indices.size(); i++) picture.indices[i] = uint8_t(i / 256 + i % 5);
  write_pack(root / std::string(two.base_dir) / "pak0.pak",
             {{std::string(two.colormap), ge::assets::encode_pcx(picture)}});
  cl::SearchPath q2_tall;
  CHECK_MSG(cl::open_game_dir(root.string(), std::string(two.base_dir), q2_tall, error, two),
            error);
  const std::vector<uint8_t> tall = cc::game_colormap(q2_tall, two);
  CHECK(tall.size() == kRows + size_t(256) * 256);
  CHECK(std::equal(tall.begin(), tall.end(), picture.indices.begin()));

  // A lump too short for 64 rows is no colormap.
  write_pack(root / std::string(cc::q1_profile().base_dir) / "pak0.pak",
             {{std::string(cc::q1_profile().colormap), std::vector<uint8_t>(1000, 1)}});
  cl::SearchPath short_one;
  CHECK_MSG(
      cl::open_game_dir(root.string(), std::string(cc::q1_profile().base_dir), short_one, error),
      error);
  CHECK(cc::game_colormap(short_one).empty());
  ge::test::clear_dir(root);
}

TEST(quake_iii_arenas_folder_mounts_its_zips_in_name_order_over_its_loose_files) {
  namespace cc = ge::classic::content;
  const cc::Profile& q3 = *cc::find_profile("q3");
  const fs::path root = fs::temp_directory_path() / "ge_se_files_q3_test";
  ge::test::clear_dir(root);
  const fs::path base = root / std::string(q3.base_dir);
  const auto zip = [](const Files& files) { return ge::vfs::write_stored_zip(files); };
  // Each zip says who it is in `who.txt`; the name order is _late, pak0, pak10, pak2, zz.
  write(base / "pak0.pk3", zip({{"who.txt", bytes_of("pak0")},
                                {"only0.txt", bytes_of("pak0")},
                                {"maps/q3dm0.bsp", bytes_of("M")},
                                {"maps/q3dm1.bsp", bytes_of("M")},
                                {"scripts/base.shader", bytes_of("a")},
                                {"scripts/sub/deep.shader", bytes_of("d")},
                                {"default.cfg", bytes_of("bind x y\n")},
                                {"ten.txt", bytes_of("pak0")}}));
  write(base / "pak10.pk3", zip({{"who.txt", bytes_of("pak10")}, {"ten.txt", bytes_of("pak10")}}));
  write(base / "PAK2.PK3", zip({{"who.txt", bytes_of("pak2")},
                                {"ten.txt", bytes_of("pak2")},
                                {"Scripts/Sky.SHADER", bytes_of("s")}}));
  write(base / "_late.pk3",
        zip({{"who.txt", bytes_of("_late")}, {"under.txt", bytes_of("_late")}}));
  // A zip unpacked into a folder is no pack here.
  write(base / "work.pk3dir" / "who.txt", bytes_of("pk3dir"));
  write(base / "who.txt", bytes_of("loose"));
  write(base / "loose.txt", bytes_of("loose"));
  write(base / "scripts" / "mine.shader", bytes_of("m"));

  cc::SearchPath sp;
  std::string error;
  CHECK_MSG(cc::open_game_dir(root.string(), std::string(q3.base_dir), sp, error, q3), error);
  // The last name wins, and a pack numbered 10 sorts under the one numbered 2.
  CHECK(text_of(sp, "ten.txt") == "pak2");
  CHECK(text_of(sp, "who.txt") == "pak2");
  // A name starting with `_` is a pack like the rest, the first by name.
  CHECK(text_of(sp, "under.txt") == "_late");
  // A loose file is found, and loses to every pack.
  CHECK(text_of(sp, "loose.txt") == "loose");
  CHECK(!sp.loose_first);
  const std::vector<std::string> packs = cc::archive_paths(sp);
  CHECK(packs.size() == 4);
  if (packs.size() == 4) {
    CHECK(fs::path(packs[0]).filename() == "_late.pk3");
    CHECK(fs::path(packs[1]).filename() == "pak0.pk3");
    CHECK(fs::path(packs[2]).filename() == "pak10.pk3");
    CHECK(fs::path(packs[3]).filename() == "PAK2.PK3");
  }
  // Its maps by the row, the start map first; its scripts right in their folder, each once.
  const std::vector<std::string> maps = cc::map_names(sp, q3);
  CHECK(maps.size() == 2 && maps[0] == "q3dm0" && maps[1] == "q3dm1");
  const std::vector<std::string> scripts = cc::files_in(sp, "scripts/", ".shader");
  CHECK(scripts == (std::vector<std::string>{"scripts/base.shader", "scripts/mine.shader",
                                             "scripts/sky.shader"}));
  CHECK(text_of(sp, scripts[2]) == "s");
  CHECK(cc::files_in(sp, "scripts/", ".arena").empty());
  // As the game lists them: the zip that wins first, each zip's files in its own order and one
  // folder further down too, the loose ones last.
  CHECK(cc::files_as_listed(sp, "scripts/", ".shader") ==
        (std::vector<std::string>{"Scripts/Sky.SHADER", "scripts/base.shader",
                                  "scripts/sub/deep.shader", "scripts/mine.shader"}));
  CHECK(cc::files_as_listed(sp, "scripts/", ".arena").empty());
  // No palette is asked of it.
  std::vector<uint8_t> store;
  CHECK(cc::game_palette(sp, store, q3).empty());
  CHECK(cc::game_colormap(sp, q3).empty());
  ge::test::clear_dir(root);
}

// Two programs in one folder, each leaving the other's packs unmounted: the folder opened for one
// of them, then the other, holds that one's files; another game's opens the same either way.
TEST(a_folder_two_programs_share_holds_the_packs_of_the_one_it_is_opened_for) {
  namespace cc = ge::classic::content;
  const cc::Profile& two = *cc::find_profile("rtcw");
  const cc::Profile& one = *cc::find_profile("q3");
  CHECK(cc::two_programs(two) && !cc::two_programs(one) && !cc::two_programs(cc::q1_profile()));
  const fs::path root = fs::temp_directory_path() / "ge_se_two_programs";
  ge::test::clear_dir(root);
  const fs::path base = root / std::string(two.base_dir);
  const auto zip = [](const Files& files) { return ge::vfs::write_stored_zip(files); };
  write(base / "pak0.pk3", zip({{"who.txt", bytes_of("both")}, {"base.txt", bytes_of("both")}}));
  write(base / "sp_pak1.pk3", zip({{"who.txt", bytes_of("single")}, {"s.txt", bytes_of("s")}}));
  write(base / "mp_pak0.pk3", zip({{"who.txt", bytes_of("multi")}, {"m.txt", bytes_of("m")}}));
  cc::SearchPath sp;
  std::string error;
  CHECK_MSG(cc::open_game_dir(root.string(), "main", sp, error, two), error);
  CHECK(!sp.multiplayer && text_of(sp, "s.txt") == "s" && text_of(sp, "m.txt").empty());
  CHECK_MSG(cc::open_game_dir(root.string(), "main", sp, error, two, true), error);
  CHECK(sp.multiplayer && text_of(sp, "m.txt") == "m" && text_of(sp, "s.txt").empty());
  CHECK(text_of(sp, "base.txt") == "both");
  ge::test::clear_dir(root);
  const fs::path other = root / std::string(one.base_dir);
  write(other / "pak0.pk3", zip({{"who.txt", bytes_of("both")}}));
  write(other / "sp_pak1.pk3", zip({{"s.txt", bytes_of("s")}}));
  cc::SearchPath alone;
  CHECK_MSG(cc::open_game_dir(root.string(), "", alone, error, one, true), error);
  CHECK(!alone.multiplayer && text_of(alone, "s.txt") == "s");
  ge::test::clear_dir(root);
}

TEST(each_games_load_order_is_its_own) {
  namespace cc = ge::classic::content;
  const cc::LoadOrder& one = cc::load_order_of(cc::kProfiles[0]);
  const cc::LoadOrder& two = cc::load_order_of(*cc::find_profile("q2"));
  const cc::LoadOrder& three = cc::load_order_of(*cc::find_profile("q3"));
  CHECK(&one != &two && &two != &three && &one != &three);
  CHECK(!one.layout.archives_over_loose && two.layout.archives_over_loose);
  CHECK(three.layout.archives_over_loose && !three.layout.pak_prefix);
  CHECK(!three.layout.underscore_off && !three.layout.pk3dir);
  CHECK(three.layout.zip_endings == std::vector<std::string>{".pk3"});
  // Its start: the packs' defaults, its own saved config, one autoexec, then the command line.
  CHECK(three.defaults_in_packs && three.main_files[0] == "q3config.cfg");
  using S = cc::StartStep;
  CHECK(three.start == (std::vector<S>{S::defaults, S::main, S::autoexec, S::own, S::command_sets,
                                       S::command_rest}));
}

TEST(a_held_folder_listing_finds_what_the_disk_walk_finds) {
  namespace cc = ge::classic::content;
  const fs::path root = fs::temp_directory_path() / "ge_se_files_held_test";
  ge::test::clear_dir(root);
  write(root / "Locs" / "DM2.LOC", {1});
  write(root / "maps" / "e1m1.bsp", {2});
  const std::vector<std::string> names = {"locs/dm2.loc",  "Locs/DM2.LOC", "maps/E1M1.BSP",
                                          "maps/none.bsp", "none/x.tga",   "locs/./dm2.loc"};
  std::vector<fs::path> walked;
  walked.reserve(names.size());
  for (const std::string& n : names) walked.push_back(cc::on_disk_any_case(root, n));
  CHECK(!walked[0].empty() && walked[3].empty() && walked[4].empty());
  {
    const cc::HoldFolderListings hold;
    for (size_t i = 0; i < names.size(); i++)
      CHECK(cc::on_disk_any_case(root, names[i]) == walked[i]);
    // Written while held: not seen until the hold ends.
    write(root / "maps" / "late.bsp", {3});
    CHECK(cc::on_disk_any_case(root, "maps/late.bsp").empty());
  }
  CHECK(!cc::on_disk_any_case(root, "maps/late.bsp").empty());
  ge::test::clear_dir(root);
}

// What is made from the packs (the enhanced copies) is not of a file put in their place.
TEST(a_file_in_a_game_files_place_is_told_from_the_packs_own) {
  namespace cc = ge::classic::content;
  const fs::path root = make_tree();
  const std::string base(cc::q1_profile().base_dir);
  write(root / base / "maps" / "a.bsp", bytes_of("mine"));
  write(root / base / "maps" / "start.bsp", bytes_of("S"));  // the packs' own, unpacked
  write(root / base / "sound" / "new.wav", bytes_of("mine"));
  write_pack(root / "mod" / "pak1.pak", {{"sound/x.wav", bytes_of("LATER")}});
  write_pack(root / base / "pak7.pak", {{"env/red_rt.tga", bytes_of("T")}});
  write(root / base / "env" / "red_rt.png", bytes_of("P"));
  write(root / base / "env" / "new_rt.png", bytes_of("P"));
  cc::SearchPath sp;
  std::string error;
  CHECK_MSG(cc::open_game_dir(root.string(), base, sp, error), error);
  CHECK(cc::stands_for_game_file(sp, "maps/a.bsp"));
  CHECK(!cc::stands_for_game_file(sp, "maps/start.bsp"));
  CHECK(!cc::stands_for_game_file(sp, "sound/new.wav"));  // in no file's place
  CHECK(!cc::stands_for_game_file(sp, "sound/x.wav"));    // a later pack of the game's own
  CHECK(!cc::stands_for_game_file(sp, "sound/none.wav"));
  CHECK(cc::stands_for_game_file(sp, "env/red_rt.png"));  // over the packs' .tga
  CHECK(!cc::stands_for_game_file(sp, "env/red_rt.tga"));
  CHECK(!cc::stands_for_game_file(sp, "env/new_rt.png"));
  cc::SearchPath mod;
  CHECK_MSG(cc::open_game_dir(root.string(), "mod", mod, error), error);
  CHECK(cc::stands_for_game_file(mod, "sound/x.wav"));
  ge::test::clear_dir(root);
}
