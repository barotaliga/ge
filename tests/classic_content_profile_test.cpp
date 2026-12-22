// A classic game's content profile (games/shooters_edge/classic/content/profile.hpp): the first row
// is the one every reader uses by default and found by its id; its packs' names, its first pack's
// place in an install, and its asset kinds' names and paths agree both ways; a pack's assets of a
// kind are found sorted and nothing of another kind slips in; the palette is read from the
// profile's path and its absence names the path and the profile. Return to Castle Wolfenstein's
// row knows every pack of its two releases by size and SHA-256, and its two programs each leave
// the other's packs unmounted.
//
// ge:summary Tests the content profile: rows, pack names, asset kinds, the palette
// ge:keywords test classicenhance profile content-profile asset-kind pack-name palette
// ge:keywords rtcw release-pack known_release_pack off-prefixes load-order
// ge:skill classicenhance testing
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "assets/pcx.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/load_order.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classicenhance/texture.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"
#include "vfs/zip.hpp"

TEST(the_first_row_is_the_default_and_found_by_id) {
  const ge::classic::content::Profile& p = ge::classic::content::q1_profile();
  CHECK(&p == &ge::classic::content::kProfiles[0]);
  CHECK(ge::classic::content::find_profile(p.id) == &p);
  CHECK(ge::classic::content::find_profile("no-such-game") == nullptr);
  CHECK(ge::classic::content::profile_ids().find(std::string(p.id)) != std::string::npos);
  CHECK(!p.what.empty() && !p.base_dir.empty() && !p.palette.empty());
}

TEST(packs_are_numbered_and_the_first_sits_in_the_base_folder) {
  const ge::classic::content::Profile& p = ge::classic::content::q1_profile();
  CHECK(ge::classic::content::pack_name(p, 0) == "pak0.pak");
  CHECK(ge::classic::content::pack_name(p, 12) == "pak12.pak");
  CHECK(ge::classic::content::first_pack_path(p) == std::string(p.base_dir) + "/pak0.pak");
}

TEST(an_asset_kind_names_its_files_both_ways) {
  const ge::classic::content::Profile& p = ge::classic::content::q1_profile();
  CHECK(ge::classic::content::asset_name(p.maps, "maps/e1m1.bsp") == "e1m1");
  CHECK(ge::classic::content::asset_path(p.maps, "e1m1") == "maps/e1m1.bsp");
  CHECK(ge::classic::content::asset_name(p.sounds, "sound/doors/drclos4.wav") == "doors/drclos4");
  CHECK(ge::classic::content::asset_name(p.maps, "maps/e1m1.lit").empty());  // another extension
  CHECK(ge::classic::content::asset_name(p.maps, "gfx/e1m1.bsp").empty());   // another folder
  CHECK(ge::classic::content::asset_name(p.maps, "maps/.bsp").empty());      // no name
  // A name in capitals (Quake II's packs hold some): the same kind, its own spelling kept.
  CHECK(ge::classic::content::asset_name(p.sounds, "sound/weapons/RAILGF1A.WAV") ==
        "weapons/RAILGF1A");
  CHECK(ge::classic::content::asset_name(p.sounds, "Sound/doors/Drclos4.Wav") == "doors/Drclos4");
  CHECK(ge::classic::content::asset_name(p.models, "progs/s_light.spr").empty());
  CHECK(ge::classic::content::asset_name(p.sprites, "progs/s_light.spr") == "s_light");
}

TEST(a_packs_assets_of_a_kind_are_found_sorted) {
  const ge::classic::content::Profile& p = ge::classic::content::q1_profile();
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"maps/b.bsp", {1}}, {"sound/x.wav", {2}}, {"maps/a.bsp", {3}}, {"maps/a.lit", {4}}};
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &bytes, &error), error);
  ge::vfs::Pak pak;
  CHECK_MSG(ge::vfs::read_pak(bytes, &pak, &error), error);
  const std::vector<const ge::vfs::PakEntry*> maps = ge::classic::content::assets_of(pak, p.maps);
  CHECK(maps.size() == 2);
  if (maps.size() == 2) {
    CHECK(maps[0]->path == "maps/a.bsp");
    CHECK(maps[1]->path == "maps/b.bsp");
  }
  CHECK(ge::classic::content::assets_of(pak, p.sounds).size() == 1);
  CHECK(ge::classic::content::assets_of(pak, p.models).empty());
}

TEST(the_palette_comes_from_the_profiles_path) {
  const ge::classic::content::Profile& p = ge::classic::content::q1_profile();
  std::vector<uint8_t> rgb(768);
  for (size_t i = 0; i < rgb.size(); i++) rgb[i] = uint8_t(i * 7);
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak({{std::string(p.palette), rgb}}, &bytes, &error), error);
  ge::vfs::Pak pak;
  CHECK_MSG(ge::vfs::read_pak(bytes, &pak, &error), error);
  ge::classic::Palette palette;
  CHECK_MSG(ge::classic::read_palette(p, pak, bytes, &palette, &error), error);
  CHECK(palette.rgb[3] == 21 && palette.rgb[767] == rgb[767]);

  std::vector<uint8_t> none;
  CHECK_MSG(ge::vfs::write_pak({{"gfx/other.lmp", rgb}}, &none, &error), error);
  CHECK_MSG(ge::vfs::read_pak(none, &pak, &error), error);
  CHECK(!ge::classic::read_palette(p, pak, none, &palette, &error));
  CHECK(error.find(std::string(p.palette)) != std::string::npos);
  CHECK(error.find(std::string(p.id)) != std::string::npos);
}

TEST(q2_s_palette_is_the_one_at_the_end_of_its_pcx_picture) {
  const ge::classic::content::Profile* q = ge::classic::content::find_profile("q2");
  CHECK(q != nullptr && q != &ge::classic::content::q1_profile());
  ge::assets::IndexedImage pic;
  pic.width = 16;
  pic.height = 4;
  pic.indices.assign(64, 3);
  pic.palette.resize(768);
  for (size_t i = 0; i < pic.palette.size(); i++) pic.palette[i] = uint8_t(i * 5);
  const std::vector<uint8_t> pcx = ge::assets::encode_pcx(pic);
  const std::span<const uint8_t> rgb = ge::classic::content::palette_of(*q, pcx);
  CHECK(rgb.size() == 768 && rgb[1] == 5 && rgb[767] == pic.palette[767]);
  // A file that is no PCX picture holds none; Quake's palette file is the bytes.
  CHECK(ge::classic::content::palette_of(*q, std::vector<uint8_t>(900, 1)).empty());
  CHECK(ge::classic::content::palette_of(ge::classic::content::q1_profile(), pcx).size() == 768);
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak({{std::string(q->palette), pcx}}, &bytes, &error), error);
  ge::vfs::Pak pak;
  CHECK_MSG(ge::vfs::read_pak(bytes, &pak, &error), error);
  ge::classic::Palette palette;
  CHECK_MSG(ge::classic::read_palette(*q, pak, bytes, &palette, &error), error);
  CHECK(palette.rgb[2] == 10);
}

TEST(each_game_knows_its_mission_packs_by_folder_and_by_digest) {
  const auto* q2 = ge::classic::content::find_profile("q2");
  CHECK(q2 != nullptr);
  const ge::classic::content::MissionPack* xat = ge::classic::content::find_pack(*q2, "XATRIX");
  CHECK(xat != nullptr && xat->name == "The Reckoning");
  CHECK(ge::classic::content::find_pack(ge::classic::content::q1_profile(), "xatrix") == nullptr);
  CHECK(ge::classic::content::find_pack(ge::classic::content::q1_profile(), "Rogue")->name ==
        "Dissolution of Eternity");
  CHECK(ge::classic::content::find_pack(*q2, "rogue")->name == "Ground Zero");
  const ge::classic::content::Profile* game = nullptr;
  const ge::classic::content::MissionPack* gz = ge::classic::content::known_pack(
      109117652, "9de07d2722c7667c681319163edfd8dcd58e0640f8a4aa0c5917a9b19d8be02e", &game);
  CHECK(gz != nullptr && gz->folder == "rogue" && game == q2);
  CHECK(ge::classic::content::known_pack(109117652, std::string(64, '0'), &game) == nullptr);
}

TEST(quake_iii_arenas_row_is_a_full_colour_game_of_zips) {
  namespace cc = ge::classic::content;
  const cc::Profile* q3 = cc::find_profile("q3");
  CHECK(q3 != nullptr);
  if (q3 == nullptr) return;
  CHECK(cc::profile_ids().find("q3") != std::string::npos);
  // Its packs are zips: the first is the one an install is known by, and no other file stands in.
  CHECK(cc::pack_name(*q3, 0) == "pak0.pk3" && cc::zip_name(*q3, 0) == "pak0.pk3");
  CHECK(cc::first_pack_path(*q3) == "baseq3/pak0.pk3");
  CHECK(cc::asset_name(q3->maps, "maps/q3dm17.bsp") == "q3dm17");
  CHECK(cc::asset_name(q3->models, "models/weapons2/railgun/railgun.md3") ==
        "weapons2/railgun/railgun");
  CHECK(cc::asset_name(q3->sounds, "sound/weapons/railgun/railgf1a.wav") ==
        "weapons/railgun/railgf1a");
  // It has no sprite files: the kind matches nothing, whatever the path.
  CHECK(cc::asset_name(q3->sprites, "sprites/plasma1.tga").empty());
  CHECK(cc::asset_name(q3->sprites, "x").empty());
  // No palette, colourmap or wad, and no file telling a part of the game from the whole.
  CHECK(q3->palette.empty() && q3->colormap.empty() && q3->wad.empty() && q3->full_game.empty());
  const std::vector<uint8_t> any(1024, 7);
  CHECK(cc::palette_of(*q3, any).empty());
  CHECK(q3->fullbright_first == 256);
  // The other rows are where they were: code that names a row by its place still means it.
  CHECK(cc::kProfiles[0].id == "q1" && cc::kProfiles[1].id == "q2" && q3 == &cc::kProfiles[2]);
}

TEST(return_to_castle_wolfenstein_s_row_knows_its_packs_by_hash) {
  namespace cc = ge::classic::content;
  const cc::Profile* rtcw = cc::find_profile("rtcw");
  CHECK(rtcw != nullptr);
  if (rtcw == nullptr) return;
  CHECK(&cc::kProfiles[3] == rtcw);  // after the earlier games, which keep their places
  CHECK(cc::first_pack_path(*rtcw) == "main/pak0.pk3");
  CHECK(cc::asset_name(rtcw->maps, "maps/escape1.bsp") == "escape1");
  CHECK(cc::asset_name(rtcw->models, "models/weapons2/mp40/mp40.mdc") == "weapons2/mp40/mp40");
  CHECK(rtcw->full_game == "maps/end.bsp" && rtcw->palette.empty());
  CHECK(rtcw->releases.size() == 8);
  const cc::Profile* game = nullptr;
  const cc::ReleasePack* first = cc::known_release_pack(
      315823656, "1dfcfc3187ba09fe32cd8a7921a09cd15dd789816186c89b11e5e0d954c55e6c", &game);
  CHECK(first != nullptr && game == rtcw && first->name == "pak0.pk3");
  CHECK(first != nullptr && first->programs == (cc::kSinglePlayer | cc::kMultiplayer));
  const cc::ReleasePack* update = cc::known_release_pack(
      167075, "8defe8227bd345c485bac98f8c1191c2360d0c784953e9c38a81d245eb1901b9", &game);
  CHECK(update != nullptr && update->release == "the 1.41 update" &&
        update->programs == cc::kMultiplayer);
  // The right digest at the wrong size, or the other way round, is no known pack.
  CHECK(cc::known_release_pack(315823655,
                               "1dfcfc3187ba09fe32cd8a7921a09cd15dd789816186c89b11e5e0d954c55e6c",
                               nullptr) == nullptr);
  CHECK(cc::known_release_pack(315823656, std::string(64, '0'), nullptr) == nullptr);
  for (const cc::ReleasePack& r : rtcw->releases) {
    CHECK(r.sha256.size() == 64);
    // Each program loads the first pack and its own; none loads the other's.
    if (r.name.starts_with("sp_")) CHECK(r.programs == cc::kSinglePlayer);
    if (r.name.starts_with("mp_")) CHECK(r.programs == cc::kMultiplayer);
  }
}

TEST(each_program_of_return_to_castle_wolfenstein_leaves_the_other_s_packs_unmounted) {
  namespace cc = ge::classic::content;
  namespace fs = std::filesystem;
  const fs::path root = fs::temp_directory_path() / "ge_rtcw_load_order_test";
  fs::remove_all(root);
  fs::create_directories(root / "main");
  for (const char* name : {"pak0.pk3", "sp_pak1.pk3", "sp_pak2.pk3", "mp_pak0.pk3", "mp_bin.pk3"})
    std::ofstream(root / "main" / name) << "x";
  const cc::Profile* rtcw = cc::find_profile("rtcw");
  CHECK(rtcw != nullptr);
  if (rtcw == nullptr) return;
  const auto names = [&](bool multiplayer) {
    std::vector<std::string> out;
    for (const std::string& at : ge::vfs::game_archives(
             root.string(), "main", cc::load_order_of(*rtcw, multiplayer).layout))
      out.push_back(fs::path(at).filename().string());
    return out;
  };
  CHECK((names(false) == std::vector<std::string>{"pak0.pk3", "sp_pak1.pk3", "sp_pak2.pk3"}));
  CHECK((names(true) == std::vector<std::string>{"pak0.pk3", "mp_bin.pk3", "mp_pak0.pk3"}));
  CHECK(cc::load_order_of(*rtcw).main_files[0] == "wolfconfig.cfg");
  CHECK(cc::load_order_of(*rtcw, true).main_files[0] == "wolfconfig_mp.cfg");
  // Quake III Arena's folder mounts every zip in it.
  const cc::Profile* q3 = cc::find_profile("q3");
  CHECK(q3 != nullptr && cc::load_order_of(*q3, true).layout.off_prefixes.empty() &&
        cc::load_order_of(*q3, true).layout.top_prefixes.empty());
  fs::remove_all(root);
}

TEST(a_file_both_programs_have_is_read_from_the_program_s_own_pack) {
  namespace cc = ge::classic::content;
  namespace fs = std::filesystem;
  const fs::path root = fs::temp_directory_path() / "ge_rtcw_own_pack_test";
  fs::remove_all(root);
  fs::create_directories(root / "main");
  using Files = std::vector<std::pair<std::string, std::string>>;
  const auto pack = [&](const char* name, const Files& files) {
    std::vector<std::pair<std::string, std::vector<uint8_t>>> in;
    for (const auto& [path, text] : files)
      in.emplace_back(path, std::vector<uint8_t>(text.begin(), text.end()));
    const std::vector<uint8_t> bytes = ge::vfs::write_stored_zip(in);
    std::ofstream(root / "main" / name, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
  };
  pack("pak0.pk3", {{"default.cfg", "shared"}, {"both.txt", "shared"}});
  pack("mp_pak0.pk3", {{"default.cfg", "matches"}, {"match.txt", "matches"}});
  pack("sp_pak1.pk3", {{"both.txt", "campaign"}, {"campaign.txt", "campaign"}});
  const cc::Profile* rtcw = cc::find_profile("rtcw");
  CHECK(rtcw != nullptr);
  if (rtcw == nullptr) return;
  // What `path` reads as in one program: "" when that program does not have it.
  const auto read = [&](bool multiplayer, const char* path) -> std::string {
    ge::vfs::SearchPath search;
    std::string error;
    CHECK_MSG(ge::vfs::add_game(&search, root.string(), "main", &error,
                                cc::load_order_of(*rtcw, multiplayer).layout),
              error);
    const ge::vfs::FileRef* file = ge::vfs::find(search, path);
    std::vector<uint8_t> bytes;
    if (file == nullptr || !ge::vfs::read(search, *file, &bytes, &error)) return "";
    return {bytes.begin(), bytes.end()};
  };
  CHECK(read(true, "default.cfg") == "matches" && read(false, "default.cfg") == "shared");
  CHECK(read(true, "both.txt") == "shared" && read(false, "both.txt") == "campaign");
  CHECK(read(true, "campaign.txt").empty() && read(false, "match.txt").empty());
  fs::remove_all(root);
}
