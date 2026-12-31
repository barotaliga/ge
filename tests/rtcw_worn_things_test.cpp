// Another game's weapon on Return to Castle Wolfenstein's status bar and in a hand: its icon off a
// picture file or a wad, its one count, and the muzzle a model without one is given; and the
// player's own pictures over a guest's skin and over this game's, loose or in a pack.
//
// ge:summary Tests: worn weapons' icons, counts and muzzles
// ge:keywords own-textures own-pictures
// ge:keywords rtcw classic-remix sv_wear worn-pictures worn-icon wad muzzle tag_flash test
// ge:skill classic ui
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/tga.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_worn_things.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_pictures.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "temp_dir.hpp"
#include "vfs/wad.hpp"
#include "vfs/zip.hpp"

namespace cc = ge::classic::content;
namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace hud = shooters_edge::hud;

namespace {

// A palette whose colour N is N, N, 1, and a wad of one picture: colour 7 beside a clear pixel.
std::shared_ptr<const cc::SearchPath> packs() {
  std::vector<uint8_t> palette(768, 1), wad;
  for (size_t i = 0; i < 256; ++i) palette[i * 3] = palette[i * 3 + 1] = uint8_t(i);
  std::string error;
  CHECK_MSG(ge::vfs::write_wad(
                {{.name = "inv_gun",
                  .bytes = ge::vfs::write_picture({.width = 2, .height = 1, .indices = {7, 255}})}},
                &wad, &error),
            error);
  auto path = std::make_shared<cc::SearchPath>();
  const auto zip = ge::vfs::write_stored_zip(
      {{"gfx.wad", wad},
       {"gfx/palette.lmp", palette},
       {"icons/one.tga", {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 24, 0, 9, 8, 7}}});
  CHECK_MSG(cc::add_archive(*path, "pak0.pk3", zip, error), error);
  return path;
}

}  // namespace

TEST(a_worn_icon_is_a_file_or_a_picture_in_a_wad_and_all_else_is_the_games_own) {
  std::string asked;
  const ge::gen3::OpenPicture open = cl::rtcw_worn_pictures(
      packs(), [&asked](const std::string& name) -> std::optional<ge::ui::Image> {
        asked = name;
        return std::nullopt;
      });
  const auto lump = open("worn:gfx.wad:inv_gun");
  CHECK(lump && lump->width == 2 && lump->height == 1);
  if (lump) CHECK(lump->rgba == std::vector<uint8_t>({7, 7, 1, 255, 255, 255, 1, 0}));
  const auto file = open("worn:icons/one");
  CHECK(file && file->rgba == std::vector<uint8_t>({7, 8, 9, 255}));
  CHECK(!open("worn:gfx.wad:inv_none") && !open("worn:other.wad:inv_gun") && !open("worn:none"));
  CHECK(asked.empty());
  CHECK(!open("icons/one") && asked == "icons/one");
}

TEST(the_status_bar_is_told_one_count_and_the_icon) {
  cl::RtcwDemoView view;
  view.release = gc::RtcwRelease::kSingle;
  view.player.weapon = gc::kRtcwWeaponMp40;
  hud::RtcwHudWorn out;
  CHECK(!cl::rtcw_worn_told(view, true, &out));
  for (const std::string_view id : cl::rtcw_worn_games()) {
    view.worn = gc::rtcw_worn(id, view.release);
    view.player.weapon = gc::kRtcwWeaponMp40;
    view.player.ammo[gc::kRtcwWeaponLuger] = 90;
    view.player.ammo_clip[gc::kRtcwWeaponMp40] = 8;
    CHECK(cl::rtcw_worn_told(view, true, &out));
    CHECK_MSG(out.rounds == 98, std::to_string(out.rounds));
    CHECK(out.icon.starts_with("worn:"));
    CHECK(cl::rtcw_worn_told(view, false, &out) && out.icon.empty());
    view.player.weapon = gc::kRtcwWeaponKnife;
    if (cl::rtcw_worn_told(view, true, &out)) CHECK(out.rounds == -1);
    view.player.weapon = gc::kRtcwWeaponMp40;
    view.player.entity_flags = gc::kRtcwFlagMountedGun;
    CHECK(!cl::rtcw_worn_told(view, true, &out));
    view.player.entity_flags = 0;
  }
}

TEST(a_model_with_no_muzzle_gets_one_at_its_far_end) {
  ge::morph::Model m;
  ge::morph::Frame& f = m.frames.emplace_back();
  f.positions = {0, 0, 0, 20, 2, 4, 20, 4, 4};
  f.min = {0, 0, 0}, f.max = {20, 4, 4};
  cl::rtcw_worn_grip(m, true);
  CHECK(m.tag_names == std::vector<std::string>{"tag_flash"});
  const auto at = m.frames[0].tags.at(0).origin;
  CHECK(at[0] == 10 && at[1] == 1 && at[2] == 2);
  cl::rtcw_worn_grip(m, false);
  CHECK(m.tag_names.size() == 1 && m.frames[0].tags.size() == 1);
}

TEST(a_flash_parked_behind_the_eye_is_taken_off_and_the_gun_kept) {
  ge::morph::Model m;
  ge::morph::Skin& skin = m.skins.emplace_back();
  skin.width = 2, skin.height = 1;
  skin.indices = {10, 250};  // the left half is steel, the right half glows
  // The gun ahead of the eye, and a flash that leaps from behind it.
  m.st = {0.1f, 0.5f, 0.1f, 0.5f, 0.1f, 0.5f, 0.9f, 0.5f, 0.9f, 0.5f, 0.9f, 0.5f};
  m.indices = {0, 1, 2, 3, 4, 5};
  m.source_vertex = {0, 1, 2, 3, 4, 5};
  m.surfaces.emplace_back().index_count = 6;
  m.frames.emplace_back().positions = {10,  0, 0, 12,  0, 0, 12,  1, 0,
                                       -50, 0, 0, -50, 1, 0, -50, 0, 1};
  m.frames.emplace_back().positions = {9, 0, 0, 11, 0, 0, 11, 1, 0, 20, 0, 0, 20, 1, 0, 20, 0, 1};
  CHECK(cl::rtcw_worn_bare(m));
  CHECK(m.indices == std::vector<uint32_t>({0, 1, 2}) && m.surfaces[0].index_count == 3);
  CHECK(!cl::rtcw_worn_bare(m));
}

TEST(the_other_games_materials_win_even_from_a_script_of_the_same_name) {
  // Each name a material of these stages.
  const auto script = [](std::initializer_list<std::string_view> names, std::string_view stages) {
    std::string text;
    for (const std::string_view name : names)
      text.append(name).append("\n{\n").append(stages).append("}\n");
    return std::vector<uint8_t>(text.begin(), text.end());
  };
  const auto pack = [](cc::SearchPath& to, const std::string& name, std::vector<uint8_t> bytes) {
    std::string error;
    const auto zip = ge::vfs::write_stored_zip({{"scripts/models.shader", std::move(bytes)}});
    CHECK_MSG(cc::add_archive(to, name, zip, error), error);
  };
  cc::SearchPath path;
  pack(path, "theirs.pk3",
       script({"things/cross", "things/both"}, "{\nmap $lightmap\n}\n{\nmap $whiteimage\n}\n"));
  path.guest_sources = path.vfs.sources.size();
  pack(path, "ours.pk3", script({"things/crate", "things/both"}, "{\nmap $whiteimage\n}\n"));
  const ge::bsp::MaterialBook level = cc::open_materials(path).book;
  CHECK(level.find("things/crate") != nullptr);
  const ge::bsp::MaterialBook worn = cl::rtcw_worn_materials(path, level);
  const ge::bsp::Material* cross = worn.find("things/cross");
  const ge::bsp::Material* both = worn.find("things/both");
  CHECK(cross != nullptr && both != nullptr && worn.find("things/crate") != nullptr);
  if (cross != nullptr && both != nullptr) CHECK(both->stages.size() == cross->stages.size());
  const ge::bsp::Material* before = level.find("things/both");
  CHECK(before != nullptr && both != nullptr && before->stages.size() != both->stages.size());
}

TEST(a_players_own_picture_is_worn_and_says_it_is_his) {
  namespace fs = std::filesystem;
  const fs::path root = fs::temp_directory_path() / "rtcw_own_pictures";
  ge::test::clear_dir(root);
  const auto grey = [](uint8_t v) {
    return ge::assets::encode_tga({2, 2, std::vector<uint8_t>(16, v)}, true);
  };
  const auto write = [&root](const char* name, const std::vector<uint8_t>& bytes) {
    fs::create_directories((root / "main" / name).parent_path());
    std::ofstream(root / "main" / name, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  };
  write("pak0.pk3", ge::vfs::write_stored_zip({{"textures/town/wall.tga", grey(10)},
                                               {"models/men/coat.tga", grey(11)},
                                               {"gfx/2d/letters.tga", grey(12)},
                                               {"gfx/palette.lmp", std::vector<uint8_t>(768, 9)}}));
  write("textures/town/wall.tga", grey(20));
  write("textures/my.pk3", ge::vfs::write_stored_zip({{"models/men/coat.tga", grey(21)},
                                                      {"textures/models/imp_1.tga", grey(22)},
                                                      {"models/red.tga", grey(23)}}));
  cc::SearchPath files;
  std::string error;
  CHECK_MSG(cc::open_game_dir(root.string(), "main", files, error, *cc::find_profile("rtcw")),
            error);
  const auto shown = [&files](const char* name, bool* own) {
    const auto got = cc::open_picture(files, name, nullptr, nullptr, own);
    return got ? int(got->rgba[0]) : -1;
  };
  bool own = false;
  CHECK(shown("textures/town/wall.tga", &own) == 20 && own);
  CHECK(shown("models/men/coat.tga", &own) == 21 && own);
  CHECK(shown("gfx/2d/letters.tga", &own) == 12 && !own);

  // A guest's: by the skin's number, or by its file's name.
  ge::morph::Model imp;
  imp.skins.assign(2, {.width = 1, .height = 1, .indices = {3}});
  ge::assets::Image out;
  CHECK(cl::rtcw_worn_picture(files, "progs/imp.mdl", imp, out, 0, &own) && !own);
  CHECK(out.width == 1 && out.rgba[0] == 9);
  CHECK(cl::rtcw_worn_picture(files, "progs/imp.mdl", imp, out, 1, &own) && own);
  CHECK(out.width == 2 && out.rgba[0] == 22);
  ge::morph::Model man;
  man.skin_paths = {"models/red.pcx"};
  CHECK(cl::rtcw_worn_picture(files, "models/man.md2", man, out, 0, &own) && own);
  CHECK(out.rgba[0] == 23);
  files.pure = true;
  CHECK(shown("textures/town/wall.tga", &own) == 10 && !own);
  CHECK(cl::rtcw_worn_picture(files, "progs/imp.mdl", imp, out, 1, &own) && !own);
  ge::test::clear_dir(root);
}
