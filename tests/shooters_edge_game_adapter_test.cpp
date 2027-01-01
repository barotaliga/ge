// The first classic game's adapter (games/shooters_edge/client/module/game_adapter.hpp): its mods
// are the folders beside the base that hold archives or a program; each mode finds its program
// through a mod's folder over the base, passing over a program of the other mode's layout and a
// file of a form this build has no runner for, each with its reason; a map's info and textures are
// read off its file (the pictures the same views `read_map_pictures` gives, so the drawn map is
// unchanged); the demos are listed and found by a bare name with the game's extensions; a model is
// read into its form with a picture beside it standing in for a skin; a sound is read from
// `sound/`; the menus' pictures are the packs' with a PNG or TGA of a picture's name standing in
// for it; a config file in the packs runs through `exec` after the player's own; a map's place
// names are read from its loc file; the game's own held weapons are its first-person models, all or
// none; its menu, its modes and its HUD's pictures are its own; a missile fired up is drawn nose up
// in either game, by the way each game's entities pitch.
//
// ge:summary Tests Quake's adapter: mods, programs by form, map info, textures, demos
// ge:keywords test shooters-edge game-adapter list_mods find_program program-form map_info
// ge:keywords map_textures list_demos find_demo demo_folder attract mission-pack pack-pictures
// ge:keywords qwprogs open_model open_sound replacement-skin
// ge:keywords pictures replacement-picture find_config read_configs_from open_locations
// ge:keywords held_weapons load_worn_held menu-table game-modes hud_art_of
// ge:keywords pitch_down alias_pitch_up
// ge:skill shooter testing
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "assets/image.hpp"
#include "assets/iqm.hpp"
#include "assets/pcx.hpp"
#include "assets/sha256.hpp"
#include "assets/test_model.hpp"
#include "assets/tga.hpp"
#include "audio/wav.hpp"
#include "bsp/pictures.hpp"
#include "bsp/read.hpp"
#include "bsp/wal.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "lab/png.hpp"
#include "morph/write.hpp"
#include "quakec/assembler.hpp"
#include "quakec/layout.hpp"
#include "shooters_edge/app/classic_models.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/locs.hpp"
#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/games/q1/client/qw_adapter.hpp"
#include "shooters_edge/games/q1/menu/q1_menu.hpp"
#include "shooters_edge/games/q1/menu/q1_menu_art.hpp"
#include "shooters_edge/games/q2/client/q2_adapter.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/view/weapons.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace gc = ge::classic;

namespace cl = shooters_edge::client;
namespace pf = shooters_edge::profiles;
namespace pg = ge::quakec;
namespace fs = std::filesystem;
namespace as = ge::assets;

namespace {

void write(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

std::vector<uint8_t> program(const pg::Layout& form) { return pg::Assembler(form).bytes(); }

std::string base_dir() { return std::string(ge::classic::content::q1_profile().base_dir); }

}  // namespace

TEST(the_mods_are_the_folders_beside_the_base_that_hold_a_program_or_an_archive) {
  const fs::path root = fs::temp_directory_path() / "ge_se_game_adapter_mods";
  ge::test::clear_dir(root);
  write(root / base_dir() / "progs.dat", program(pg::kSinglePlayerLayout));
  write(root / "arena" / "qwprogs.dat", program(pg::kMultiplayerLayout));
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak({{"maps/x.bsp", {1, 2, 3}}}, &pak, &error));
  write(root / "maps_only" / "pak0.pak", pak);
  write(root / "notes" / "readme.txt", {'h', 'i'});  // no archive, no program: not a mod
  const cl::GameAdapter& a = cl::qw_adapter();
  const std::vector<cl::ModFolder> mods = a.list_mods(a, root.string());
  CHECK(mods.size() == 2);
  if (mods.size() == 2) {
    CHECK(mods[0].folder == "arena" && mods[0].archives == 0);
    CHECK(mods[0].programs.size() == 1 && mods[0].programs[0] == "qwprogs.dat");
    CHECK(mods[1].folder == "maps_only" && mods[1].archives == 1 && mods[1].programs.empty());
  }
  ge::test::clear_dir(root);
}

TEST(each_mode_finds_its_program_through_the_mod_folder) {
  const fs::path root = fs::temp_directory_path() / "ge_se_game_adapter_programs";
  ge::test::clear_dir(root);
  write(root / base_dir() / "progs.dat", program(pg::kSinglePlayerLayout));  // the campaign
  write(root / "mod" / "qwprogs.dat", program(pg::kMultiplayerLayout));
  const cl::GameAdapter& a = cl::adapter_of(pf::q1_game());
  cl::SearchPath sp;
  std::string error, why;
  CHECK_MSG(cl::open_game_dir(root.string(), "mod", sp, error), error);
  cl::FoundProgram p;
  CHECK_MSG(a.find_program(a, sp, false, p, why), why);
  CHECK(p.file.name == "qwprogs.dat" && p.file.form == pf::ProgramForm::qc);
  CHECK(p.file.side == pf::ProgramSide::server && !cl::single_player(p.progs));
  CHECK_MSG(a.find_program(a, sp, true, p, why), why);
  CHECK(p.file.name == "progs.dat" && cl::single_player(p.progs));

  // The base game alone: its progs.dat is the single-player form, so multiplayer finds none.
  cl::SearchPath only_base;
  CHECK_MSG(cl::open_game_dir(root.string(), base_dir(), only_base, error), error);
  CHECK(!a.find_program(a, only_base, false, p, why));
  CHECK_MSG(why.find("progs.dat is a single-player program") != std::string::npos, why);

  // A file that is no program is passed over with its reason.
  write(root / "mod" / "qwprogs.dat", {1, 2, 3});
  cl::SearchPath broken;
  CHECK_MSG(cl::open_game_dir(root.string(), "mod", broken, error), error);
  CHECK(!a.find_program(a, broken, false, p, why));
  CHECK_MSG(why.find("qwprogs.dat did not load") != std::string::npos, why);

  // A game whose multiplayer program is of a form with no runner: named, never read as QC.
  static constexpr pf::ProgramFile kLibrary[] = {
      {.name = "qwprogs.dat", .form = pf::ProgramForm::game_library}};
  pf::GameProfile other = pf::q1_game();
  other.multiplayer_programs = kLibrary;
  cl::GameAdapter b = a;
  b.game = &other;
  write(root / "mod" / "qwprogs.dat", program(pg::kMultiplayerLayout));
  cl::SearchPath lib;
  CHECK_MSG(cl::open_game_dir(root.string(), "mod", lib, error), error);
  CHECK(!b.find_program(b, lib, false, p, why));
  CHECK_MSG(why.find("native game library program, which this build has no runner for") !=
                std::string::npos,
            why);
  CHECK(cl::runs_form(pf::ProgramForm::qc) && !cl::runs_form(pf::ProgramForm::sandboxed_bytecode));
  ge::test::clear_dir(root);
}

TEST(a_maps_info_and_textures_are_read_off_its_file) {
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &map, &error),
            error);
  std::vector<uint8_t> pak;
  CHECK(ge::vfs::write_pak({{"maps/room.bsp", map}}, &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const cl::GameAdapter& a = cl::qw_adapter();
  const std::vector<std::string> maps = a.list_maps(a, files);
  CHECK(maps.size() == 1 && maps[0] == "room");
  cl::MapInfo info;
  CHECK_MSG(a.map_info(a, files, "room", info, error), error);
  CHECK(info.name == "room" && info.title == ge::bsp::sample_fixture().message);
  CHECK(info.family == ge::bsp::Family::v29 && info.textures > 0);
  CHECK(!a.map_info(a, files, "nowhere", info, error));
  CHECK(error.find("maps/nowhere.bsp") != std::string::npos);

  std::vector<uint8_t> store;
  const std::vector<ge::bsp::MapPicture> pics = a.map_textures(a, files, "room", map, store);
  CHECK(pics.size() == info.textures);
  const std::vector<ge::bsp::MapPicture> direct = ge::bsp::read_map_pictures(map);
  CHECK(pics.size() == direct.size());
  for (size_t i = 0; i < pics.size() && i < direct.size(); ++i) {
    CHECK(pics[i].name == direct[i].name && pics[i].width == 64 && pics[i].height == 64);
    CHECK(pics[i].level[0] == direct[i].level[0] && pics[i].level[3] != nullptr);
  }
  // A TGA in the game's files stands in for a texture by its name; a map's own folder first. Its
  // alpha is not read: a wall is solid, whatever a pack keeps there.
  as::Image tga;
  tga.width = 4;
  tga.height = 2;
  tga.rgba.assign(size_t{4} * 2 * 4, 9);
  std::vector<uint8_t> tga_pak;
  as::Image only_map = tga;
  only_map.rgba.assign(size_t{4} * 2 * 4, 77);
  CHECK(ge::vfs::write_pak({{"textures/" + direct[0].name + ".tga", as::encode_tga(tga)},
                            {"textures/room/" + direct[0].name + ".tga", as::encode_tga(only_map)},
                            {"textures/" + direct[1].name + ".tga", {1, 2, 3}}},
                           &tga_pak, &error));
  CHECK_MSG(cl::add_archive(files, "pak1.pak", std::move(tga_pak), error), error);
  const std::vector<ge::bsp::MapPicture> swapped = a.map_textures(a, files, "room", map, store);
  CHECK(swapped[0].rgba_width == 4 && swapped[0].rgba_height == 2);
  const auto solid = [](std::vector<uint8_t> v) {
    for (size_t i = 3; i < v.size(); i += 4) v[i] = 255;
    return v;
  };
  CHECK(swapped[0].rgba == solid(only_map.rgba) && swapped[0].level[0] == direct[0].level[0]);
  CHECK(swapped[1].rgba.empty());  // a file that does not read: the map's own is drawn
  CHECK(a.map_textures(a, files, "other", map, store)[0].rgba == solid(tga.rgba));

  // A family that keeps its pictures in other files: one entry a texture, its pixels from its wall
  // texture file wherever the open files hold one (a map of that family copied into
  // Quake's folder draws too), a texture with no file a check (no pixels); Quake II's adapter
  // reads it the same.
  std::vector<uint8_t> v38;
  CHECK(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v38, &v38, &error));
  ge::bsp::Map m38;
  CHECK_MSG(ge::bsp::read_bsp(v38, &m38, &error), error);
  const std::vector<ge::bsp::MapPicture> none = a.map_textures(a, files, "room", v38, store);
  CHECK(none.size() == m38.textures.size() && none[0].width == 0);
  ge::bsp::WalHead head;
  head.name = m38.textures[0].name;
  std::vector<uint8_t> wal_pak;
  CHECK(ge::vfs::write_pak({{ge::bsp::wal_path(m38.textures[0].name),
                             ge::bsp::write_wal(head, 16, 8, std::vector<uint8_t>(128, 5))}},
                           &wal_pak, &error));
  CHECK_MSG(cl::add_archive(files, "pak2.pak", std::move(wal_pak), error), error);
  for (const cl::GameAdapter* g : {&a, &cl::q2_adapter()}) {
    const std::vector<ge::bsp::MapPicture> walls = g->map_textures(*g, files, "room", v38, store);
    CHECK(walls.size() == m38.textures.size());
    CHECK(walls[0].width == 16 && walls[0].height == 8 && walls[0].level[0][0] == 5);
    CHECK(walls[0].name == m38.textures[0].name);
    if (walls.size() > 1) CHECK(walls[1].width == 0 && walls[1].name == m38.textures[1].name);
  }
}

TEST(the_demos_are_listed_and_found_by_a_bare_name) {
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak({{"demo1.dem", {1}}, {"demos/final.mvd", {2}}, {"maps/x.bsp", {3}}},
                           &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const cl::GameAdapter& a = cl::qw_adapter();
  const std::vector<std::string> demos = a.list_demos(a, files);
  CHECK(demos.size() == 2 && demos[0] == "demo1.dem" && demos[1] == "demos/final.mvd");
  std::vector<uint8_t> bytes;
  std::string found;
  CHECK_MSG(a.find_demo(a, files, "demos/final", bytes, found, error), error);
  CHECK(bytes.size() == 1 && bytes[0] == 2);
  CHECK(!a.find_demo(a, files, "nothing", bytes, found, error));
  CHECK(!a.find_demo(a, files, "final", bytes, found, error));  // Quake: top level only
}

// `record` while joined to a QuakeWorld server writes a .qwd: `playdemo` with the bare name it was
// recorded under finds it, and DEMOS lists it.
TEST(a_recording_of_a_joined_server_is_played_by_its_bare_name) {
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak({{"match.qwd", {4}}}, &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const cl::GameAdapter& a = cl::qw_adapter();
  CHECK(a.list_demos(a, files) == std::vector<std::string>{"match.qwd"});
  std::vector<uint8_t> bytes;
  std::string found;
  CHECK_MSG(a.find_demo(a, files, "match", bytes, found, error), error);
  CHECK(bytes.size() == 1 && bytes[0] == 4);
}

TEST(q2_finds_a_bare_demo_name_in_its_demos_folder_and_plays_it_behind_the_menu) {
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak({{"demos/q2demo1.dm2", {7}}}, &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const cl::GameAdapter& a = cl::q2_adapter();
  std::vector<uint8_t> bytes;
  std::string found;
  const std::vector<std::string> loop = cl::attract_words(std::string(a.game->attract), files, a);
  CHECK(loop == std::vector<std::string>{"q2demo1"});
  CHECK_MSG(a.find_demo(a, files, loop[0], bytes, found, error), error);
  CHECK(bytes.size() == 1 && bytes[0] == 7);
  CHECK_MSG(found.starts_with("demos/q2demo1.dm2"), found);
  // The full game's packs hold its own two: the title plays those, never asking for the other.
  CHECK(ge::vfs::write_pak({{"demos/demo1.dm2", {1}}, {"demos/demo2.dm2", {2}}}, &pak, &error));
  cl::SearchPath full;
  CHECK_MSG(cl::add_archive(full, "pak0.pak", std::move(pak), error), error);
  CHECK((cl::attract_words(std::string(a.game->attract), full, a) ==
         std::vector<std::string>{"demo1", "demo2"}));
  // None held: the whole list, so the first one's absence is told.
  CHECK(cl::attract_words("x y", full, a) == (std::vector<std::string>{"x", "y"}));
}

// Quake II's `demo` plays a name from `demos/` (its extension optional) or, after a leading slash,
// from the top of the files; the words that play a demo complete its name relative to `demos/`.
TEST(q2_plays_a_demo_by_its_own_word_from_the_top_after_a_slash_and_completes_its_name) {
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak({{"demos/duel.dm2", {7}}, {"top.dm2", {8}}}, &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const cl::GameAdapter& a = cl::q2_adapter();
  std::vector<uint8_t> bytes;
  std::string found;
  CHECK_MSG(a.find_demo(a, files, "/top", bytes, found, error), error);
  CHECK(bytes.size() == 1 && bytes[0] == 8);
  CHECK_MSG(a.find_demo(a, files, "/demos/duel.dm2", bytes, found, error), error);
  CHECK(bytes.size() == 1 && bytes[0] == 7);
  CHECK(!a.find_demo(a, files, "/duel", bytes, found, error));  // the slash skips `demos/`
  ge::console::Console con;
  cl::add_adapter_commands(con, a, files, ".");
  const std::vector<std::string> names = con.arg_values("playdemo");
  CHECK(names.size() == 2 && names[0] == "duel.dm2" && names[1] == "top.dm2");
  CHECK(con.arg_values("timedemo") == names);
}

TEST(q2_finds_a_gzipped_demo_by_its_bare_name) {
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(
      ge::vfs::write_pak({{"demos/duel.dm2.gz", {5}}, {"demos/relay.mvd2.gz", {6}}}, &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const cl::GameAdapter& a = cl::q2_adapter();
  std::vector<uint8_t> bytes;
  std::string found;
  CHECK_MSG(a.find_demo(a, files, "duel", bytes, found, error), error);
  CHECK(bytes.size() == 1 && bytes[0] == 5);
  CHECK_MSG(a.find_demo(a, files, "relay", bytes, found, error), error);
  CHECK(bytes.size() == 1 && bytes[0] == 6);
  CHECK(a.list_demos(a, files).size() == 2);  // DEMOS and Tab list them too
}

TEST(a_model_is_read_into_its_form_with_a_picture_standing_in_for_a_skin) {
  const ge::morph::Model sample = ge::morph::sample_model();
  as::Image skin0;
  skin0.width = 8;
  skin0.height = 4;
  skin0.rgba.assign(size_t{8} * 4 * 4, 200);
  skin0.rgba[3] = 0;  // the first texel see-through
  std::vector<uint8_t> bsp, pak;
  std::string error;
  CHECK(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &bsp, &error));
  CHECK(ge::vfs::write_pak(
      {{"progs/armor.mdl", ge::morph::write_model(sample)},
       {"progs/armor.mdl_0.tga", as::encode_tga(skin0, true)},
       {"progs/s_bubble.spr", ge::morph::write_sprite(ge::morph::sample_sprite())},
       {"maps/b_bh25.bsp", bsp},
       {"progs/odd.md9", {1, 2, 3}}},
      &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const cl::GameAdapter& a = cl::qw_adapter();
  cl::OpenedModel m;
  CHECK_MSG(a.open_model(a, files, "progs/armor.mdl", m, error), error);
  CHECK(m.form == cl::ModelForm::morph);
  CHECK(m.morph.skins.size() == sample.skins.size() && m.skins.size() == sample.skins.size());
  CHECK(m.skins[0].width == 8 && m.skins[0].rgba == skin0.rgba);             // alpha kept
  for (size_t s = 1; s < m.skins.size(); s++) CHECK(m.skins[s].width == 0);  // none beside it
  CHECK_MSG(a.open_model(a, files, "progs/s_bubble.spr", m, error), error);
  CHECK(m.form == cl::ModelForm::sprite && !m.sprite.frames.empty());
  CHECK_MSG(a.open_model(a, files, "maps/b_bh25.bsp", m, error), error);
  CHECK(m.form == cl::ModelForm::brush && !m.brush.surfaces.empty());
  // Not there: false with no reason. A kind the game does not draw: the reason, and what next.
  CHECK(!a.open_model(a, files, "progs/missing.mdl", m, error) && error.empty());
  CHECK(!a.open_model(a, files, "progs/odd.md9", m, error) &&
        error.find("use a .mdl, .md2, .md3, .mdc, .iqm, .spr, .sp2 or .bsp") != std::string::npos);
}

// Quake's torch on a Quake map under Quake II's rules (Quake III's: shooters_edge_q3_things_test):
// its indices are painted by Quake's palette, not by the played game's.
TEST(another_games_mdl_keeps_quakes_colours) {
  const ge::morph::Model sample = ge::morph::sample_model();
  std::vector<uint8_t> palette(768), pak;
  for (size_t i = 0; i < palette.size(); i++) palette[i] = uint8_t(i * 7 + 3);
  std::string error;
  CHECK(ge::vfs::write_pak(
      {{"progs/flame.mdl", ge::morph::write_model(sample)}, {"gfx/palette.lmp", palette}}, &pak,
      &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const cl::GameAdapter& a = cl::q2_adapter();
  cl::OpenedModel m;
  CHECK_MSG(a.open_model(a, files, "progs/flame.mdl", m, error), error);
  CHECK(m.own_colours && m.skins.size() == m.morph.skins.size() && !m.skins.empty());
  if (m.skins.empty()) return;
  const size_t index = m.morph.skins[0].indices[0];
  CHECK(m.skins[0].width == m.morph.skins[0].width && m.skins[0].rgba[0] == palette[index * 3]);
  CHECK(m.skins[0].rgba[2] == palette[index * 3 + 2] && m.skins[0].rgba[3] == 255);
}

TEST(a_mods_skeletal_model_is_baked_into_frames_with_its_materials_pictures_in_one_skin) {
  // The test model's two materials: `skin` has a picture beside the model, `fin` none (grey).
  const as::Model limb = as::make_test_model();
  as::Image skin;
  skin.width = 4;
  skin.height = 4;
  skin.rgba.assign(size_t{4} * 4 * 4, 220);
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak({{"progs/limb.iqm", as::write_iqm(limb, {.metres = 0.025})},
                            {"progs/skin.tga", as::encode_tga(skin, true)},
                            {"progs/bad.iqm", {'I', 'N', 'T', 'E', 'R'}}},
                           &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const cl::GameAdapter& a = cl::qw_adapter();
  cl::OpenedModel m;
  CHECK_MSG(a.open_model(a, files, "progs/limb.iqm", m, error), error);
  CHECK(m.form == cl::ModelForm::morph && m.morph.skins.size() == 1 && m.skins.size() == 1);
  // A frame group a clip (`wave`, `twist`); the skin the two pictures one under the other.
  CHECK(!m.morph.frames.empty() && m.morph.frames.back().group == 1);
  CHECK(m.skins.size() == 1 && m.skins[0].width == 8 && m.skins[0].height == 12);
  CHECK(m.skins.size() == 1 && m.skins[0].rgba[0] == 220);
  // The limb is a metre tall: 40 map units up the file's +z.
  CHECK(!m.morph.frames.empty() && m.morph.frames[0].max[2] > 38 && m.morph.frames[0].max[2] < 48);
  CHECK(!m.morph.frames.empty() && std::abs(m.morph.frames[0].min[2]) < 1);
  CHECK(!a.open_model(a, files, "progs/bad.iqm", m, error) &&
        error.find("progs/bad.iqm") != std::string::npos &&
        error.find("next:") != std::string::npos);
}

TEST(a_sound_is_read_from_the_sound_folder) {
  const std::vector<float> tone = {0.0f, 0.5f, -0.5f, 0.25f};
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak({{"sound/weapons/r_exp3.wav", ge::audio::wav_bytes(tone, 1, 11025)}},
                           &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const cl::GameAdapter& a = cl::qw_adapter();
  ge::audio::Pcm pcm;
  CHECK_MSG(a.open_sound(a, files, "weapons/r_exp3.wav", pcm, error), error);
  CHECK(pcm.rate == 11025 && pcm.samples.size() == tone.size());
  CHECK(!a.open_sound(a, files, "weapons/none.wav", pcm, error) && error.empty());
}

TEST(a_picture_file_of_a_menu_pictures_name_stands_in_for_it) {
  // The packs' menu pictures, with the plaque and the glyph sheet each in a TGA of their name.
  const auto fixture = shooters_edge::menu::q1_menu_fixture_files();
  std::vector<std::pair<std::string, std::vector<uint8_t>>> listed(fixture.begin(), fixture.end());
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak(listed, &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const cl::GameAdapter& a = cl::qw_adapter();
  const cl::ClassicPictures own = a.pictures(a, files, false, {});
  CHECK(own.menu.loaded() && own.menu.density == 1);
  const ge::ui::Image* plaque = own.menu.find("qplaque");
  CHECK(plaque != nullptr);
  // The glyph sheet at twice its size sets the set's density; the plaque at its own size is
  // scaled up to it, alpha kept; a picture of an odd size is fitted to the pack's.
  as::Image glyphs, qplaque, odd;
  glyphs.width = glyphs.height = 256;
  glyphs.rgba.assign(size_t{256} * 256 * 4, 40);
  qplaque.width = plaque->width;
  qplaque.height = plaque->height;
  qplaque.rgba.assign(size_t(plaque->width) * size_t(plaque->height) * 4, 200);
  qplaque.rgba[3] = 0;
  const ge::ui::Image* title = own.menu.find("ttl_main");
  CHECK(title != nullptr);
  odd.width = title->width + 1;
  odd.height = title->height;
  odd.rgba.assign(size_t(odd.width) * size_t(odd.height) * 4, 255);
  std::vector<uint8_t> extra;
  CHECK(ge::vfs::write_pak({{"gfx/conchars.tga", as::encode_tga(glyphs)},
                            {"gfx/qplaque.tga", as::encode_tga(qplaque, true)},
                            {"gfx/ttl_main.tga", as::encode_tga(odd)}},
                           &extra, &error));
  CHECK_MSG(cl::add_archive(files, "pak1.pak", std::move(extra), error), error);
  const cl::ClassicPictures stood = a.pictures(a, files, false, {});
  CHECK(stood.menu.loaded() && stood.menu.density == 2);
  CHECK(stood.menu.glyphs.rgba == glyphs.rgba);
  const ge::ui::Image* big = stood.menu.find("qplaque");
  CHECK(big != nullptr && big->width == plaque->width * 2 && big->height == plaque->height * 2);
  CHECK(big->rgba[0] == 200 && big->rgba[3] == 0 && big->rgba[7] == 0);  // one texel, two pixels
  const ge::ui::Image* kept = stood.menu.find("ttl_main");
  CHECK(kept != nullptr && kept->width == title->width * 2 &&
        kept->rgba != ge::ui::scaled_nearest(*title, 2).rgba && kept->rgba[0] == 255);
}

TEST(q2_s_menu_pictures_are_read_from_its_pics_folder) {
  // Quake II's glyph sheet and main menu pictures as its own PCX files, the last colour clear.
  const auto pcx = [](int w, int h) {
    as::IndexedImage img;
    img.width = w;
    img.height = h;
    img.indices.assign(size_t(w) * size_t(h), 7);
    img.indices[0] = 255;
    img.palette.assign(768, 90);
    return as::encode_pcx(img);
  };
  std::vector<std::pair<std::string, std::vector<uint8_t>>> listed = {
      {"pics/conchars.pcx", pcx(128, 128)},          {"pics/m_main_game.pcx", pcx(99, 32)},
      {"pics/m_main_multiplayer.pcx", pcx(215, 32)}, {"pics/m_main_options.pcx", pcx(150, 32)},
      {"pics/m_main_quit.pcx", pcx(100, 32)},        {"pics/m_main_plaque.pcx", pcx(38, 166)},
      {"pics/m_cursor3.pcx", pcx(22, 29)},           {"pics/m_banner_options.pcx", pcx(275, 32)}};
  const auto read = [&](bool video) {
    auto all = listed;
    if (video) all.push_back({"pics/m_main_video.pcx", pcx(118, 32)});
    std::vector<uint8_t> pak;
    std::string error;
    CHECK(ge::vfs::write_pak(all, &pak, &error));
    cl::SearchPath files;
    CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
    const cl::GameAdapter& a = cl::q2_adapter();
    return a.pictures(a, files, false, {}).menu;
  };
  const shooters_edge::menu::ClassicArt art = read(true);
  CHECK(art.of("q2") && !art.loaded() && art.screen_height() == 240);
  const ge::ui::Image* game = art.find("m_main_game");
  CHECK(game != nullptr && game->width == 99 && game->rgba[3] == 0 && game->rgba[7] == 255);
  CHECK(art.find("m_cursor3") != nullptr && art.find("m_banner_options") != nullptr);
  // The words cut from the five plates are cut only when all five were read: their print.
  CHECK(art.strip_print != 0);
  CHECK(read(false).strip_print == 0);
}

TEST(q2_s_menu_pictures_come_enhanced_from_the_packs_cache) {
  // The packs' cache holds the glyph sheet and one plate at 4x (classic-enhance's pictures stage):
  // those come from it, the rest are the pack's own scaled up nearest to the same density.
  const auto pcx = [](int w, int h) {
    as::IndexedImage img;
    img.width = w;
    img.height = h;
    img.indices.assign(size_t(w) * size_t(h), 7);
    img.palette.assign(768, 90);
    return as::encode_pcx(img);
  };
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak({{"pics/conchars.pcx", pcx(128, 128)},
                            {"pics/m_main_game.pcx", pcx(99, 32)},
                            {"pics/m_main_quit.pcx", pcx(100, 32)}},
                           &pak, &error));
  const fs::path root = fs::temp_directory_path() / "ge_se_q2_enhanced_pictures";
  ge::test::clear_dir(root);
  const fs::path dir = ge::classic::pack_dir(root, ge::assets::sha256_hex(pak));
  CHECK(ge::classic::write_record(dir, "textures", "k"));
  const auto png = [&](const std::string& name, int w, int h) {
    fs::create_directories((dir / "pictures" / "enhanced" / name).parent_path());
    ge::lab::Picture p{w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4, 200)};
    CHECK(ge::lab::write_png((dir / "pictures" / "enhanced" / (name + ".png")).string(), p));
  };
  png("pics/conchars", 512, 512);
  png("pics/m_main_game", 396, 128);
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const cl::GameAdapter& a = cl::q2_adapter();
  const cl::ClassicPictures got = a.pictures(a, files, true, root);
  CHECK(got.cache == dir && got.menu.density == 4);
  CHECK(got.menu.glyphs.width == 512 && got.menu.glyphs.rgba[0] == 200);
  const ge::ui::Image* game = got.menu.find("m_main_game");
  const ge::ui::Image* quit = got.menu.find("m_main_quit");
  CHECK(game != nullptr && game->width == 396 && game->rgba[0] == 200);
  CHECK(quit != nullptr && quit->width == 400 && quit->rgba[0] == 90);
  // Without scr_upscale the pack's own, at their own size.
  CHECK(a.pictures(a, files, false, root).menu.find("m_main_game")->width == 99);
  ge::test::clear_dir(root);
}

TEST(a_config_file_in_the_games_packs_runs_through_exec_after_the_players_own) {
  std::vector<uint8_t> pak;
  std::string error;
  const auto text = [](std::string_view t) { return std::vector<uint8_t>(t.begin(), t.end()); };
  CHECK(ge::vfs::write_pak({{"mymod.cfg", text("set se_test_cfg pack\n")},
                            {"mine.cfg", text("set se_test_cfg pack-mine\n")}},
                           &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const cl::GameAdapter& a = cl::qw_adapter();
  std::string got;
  CHECK(a.find_config(a, files, "mymod.cfg", got) && got == "set se_test_cfg pack\n");
  CHECK(!a.find_config(a, files, "none.cfg", got));
  CHECK(!a.find_config(a, files, "../mymod.cfg", got));
  // The player's folder first: its mine.cfg wins over the pack's; mymod comes from the pack.
  const fs::path dir = fs::temp_directory_path() / "ge_se_game_adapter_cfg";
  ge::test::clear_dir(dir);
  write(dir / "mine.cfg", text("set se_test_cfg player\n"));
  ge::console::Console con;
  con.cvars().add({.name = "se_test_cfg", .kind = ge::console::CvarKind::text});
  con.set_search_path({dir});
  cl::read_configs_from(con, a, files);
  CHECK(con.exec_file("mymod"));
  con.run();
  CHECK(con.cvars().find("se_test_cfg")->value == "pack");
  CHECK(con.exec_file("mine.cfg"));
  con.run();
  CHECK(con.cvars().find("se_test_cfg")->value == "player");
  CHECK(!con.exec_file("none.cfg"));
}

TEST(a_maps_place_names_are_read_from_its_loc_file) {
  std::vector<uint8_t> pak;
  std::string error;
  const std::string loc = "4096 0 256 ra\n-800 1600 0 $loc_name_mh$loc_name_separatorlow\nbad\n";
  CHECK(ge::vfs::write_pak(
      {{"locs/dm6.loc", std::vector<uint8_t>(loc.begin(), loc.end())}, {"locs/empty.loc", {}}},
      &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const cl::GameAdapter& a = cl::qw_adapter();
  ge::classic::Locs locs;
  CHECK(a.open_locations(a, files, "dm6", locs));
  CHECK(locs.points.size() == 2 && locs.from == "locs/dm6.loc");
  CHECK(locs.points[0].name == "ra" && locs.points[0].at.x == 512.0f);
  CHECK(locs.points[1].name == "mh-low");
  ge::classic::Locs none;
  CHECK(!a.open_locations(a, files, "empty", none) && none.points.empty());
  CHECK(!a.open_locations(a, files, "e1m1", none));
}

TEST(the_games_own_held_weapons_are_its_first_person_models_in_the_number_keys_order) {
  const pf::GameProfile& g = pf::q1_game();
  const std::vector<uint8_t> model = ge::morph::write_model(ge::morph::sample_model());
  std::vector<std::pair<std::string, std::vector<uint8_t>>> listed = {
      {"gfx/palette.lmp", std::vector<uint8_t>(768, 90)}};
  for (const std::string_view name : g.held_weapons) listed.push_back({std::string(name), model});
  // All but the last: the set is refused with the one missing named; nothing stands in for it.
  std::vector<uint8_t> pak;
  std::string error;
  std::vector<std::pair<std::string, std::vector<uint8_t>>> short_set(listed.begin(),
                                                                      listed.end() - 1);
  CHECK(ge::vfs::write_pak(short_set, &pak, &error));
  cl::SearchPath part;
  CHECK_MSG(cl::add_archive(part, "pak0.pak", std::move(pak), error), error);
  const cl::GameAdapter& a = cl::qw_adapter();
  std::vector<ge::viewmodel::HeldModel> held;
  std::string why;
  CHECK(!a.held_weapons(a, part, held, why) && held.empty());
  CHECK(why.find(std::string(g.held_weapons.back())) != std::string::npos);
  // No palette: refused, saying so; a palette and no models: false with nothing to say.
  cl::SearchPath none;
  CHECK(!a.held_weapons(a, none, held, why) && why.find("palette") != std::string::npos);
  CHECK(ge::vfs::write_pak({listed[0]}, &pak, &error));
  cl::SearchPath bare;
  CHECK_MSG(cl::add_archive(bare, "pak0.pak", std::move(pak), error), error);
  CHECK(!a.held_weapons(a, bare, held, why) && why.empty());
  // The whole set: eight models, each with its firing frames as the fire clip; the axe's, an even
  // run, as two takes of it (its two swings), one after the other.
  CHECK(ge::vfs::write_pak(listed, &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  CHECK_MSG(a.held_weapons(a, files, held, why), why);
  // After them the mission packs' own, each the weapon of its kind while the files lack it.
  CHECK(g.held_weapons.size() == 8 &&
        held.size() == g.held_weapons.size() + g.pack_held_weapons.size());
  for (size_t k = 0; k < g.pack_held_weapons.size() && 8 + k < held.size(); ++k)
    CHECK(held[8 + k].clips.size() ==
          held[size_t(shooters_edge::view::kPackKinds[k])].clips.size());
  for (size_t i = 0; i < g.held_weapons.size(); ++i) {
    const ge::viewmodel::HeldModel& h = held[i];
    CHECK(h.frames.size() == ge::morph::sample_model().frames.size() && !h.skin.image.rgba.empty());
    const int firing = int(h.frames.size()) - 1;
    if (firing < 1) continue;
    const int takes = i == 0 && firing % 2 == 0 ? 2 : 1;  // the axe first, in the keys' order
    CHECK(ge::viewmodel::count_held_clips(h, "fire") == takes);
    for (int k = 0; k < takes; ++k) {
      const ge::viewmodel::HeldClip& c =
          h.clips[size_t(ge::viewmodel::find_held_clip(h, "fire", k))];
      CHECK(c.first == 1 + k * (firing / takes) && c.count == firing / takes);
    }
  }
}

TEST(q2_s_own_held_weapons_load_from_its_packs_with_no_quake_weapon_asked_for) {
  // Quake II's packs hold its own view models and palette, never Quake's: the set loads, one a
  // row of its rules' weapon table, Quake's rows (worn only under remix) kept by the blaster's.
  const pf::GameProfile& g = *pf::find_game("q2");
  ge::assets::IndexedImage colormap;
  colormap.width = colormap.height = 1;
  colormap.indices = {0};
  colormap.palette.assign(768, 90);
  const std::vector<uint8_t> model = ge::morph::write_model2(ge::morph::sample_model());
  std::vector<std::pair<std::string, std::vector<uint8_t>>> listed = {
      {"pics/colormap.pcx", ge::assets::encode_pcx(colormap)}};
  for (const std::string_view name : g.held_weapons) listed.push_back({std::string(name), model});
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak(listed, &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const cl::GameAdapter& a = cl::q2_adapter();
  std::vector<ge::viewmodel::HeldModel> held;
  std::string why;
  CHECK_MSG(a.held_weapons(a, files, held, why), why);
  CHECK_MSG(held.size() == size_t(shooters_edge::server::kSqWeaponCount),
            std::to_string(held.size()));
  for (const ge::viewmodel::HeldModel& h : held) CHECK(!h.frames.empty());
  // Another game's things worn: the list names every row, Quake's too, and still loads with no
  // Quake in the files.
  std::vector<std::string_view> rows;
  for (const shooters_edge::server::SqWeaponRow& row : shooters_edge::server::kSqWeapons)
    rows.emplace_back(row.view_model);
  pf::GameProfile dressed = g;
  dressed.held_weapons = rows;
  cl::GameAdapter wearing = a;
  wearing.game = &dressed;
  CHECK_MSG(wearing.held_weapons(wearing, files, held, why), why);
  CHECK(held.size() == rows.size());
}

// A pack with Quake II's base view models, and those of the arsenals asked for but `without`.
static cl::SearchPath weapons_pack(bool quake, bool arena, std::string_view without = {}) {
  namespace sv = shooters_edge::server;
  ge::assets::IndexedImage colormap;
  colormap.width = colormap.height = 1;
  colormap.indices = {0};
  colormap.palette.assign(768, 90);
  std::vector<std::pair<std::string, std::vector<uint8_t>>> listed = {
      {"pics/colormap.pcx", ge::assets::encode_pcx(colormap)},
      {"gfx/palette.lmp", std::vector<uint8_t>(768, 90)}};
  for (const sv::SqWeaponRow& row : sv::kSqWeapons) {
    const std::string name = row.view_model;
    if (row.pack != gc::Q2Pack::base || name == without) continue;
    if (row.arsenal == sv::SqArsenal::quake && !quake) continue;
    if (row.arsenal == sv::SqArsenal::arena && !arena) continue;
    // Quake III Arena's weapons are their own family, held by their hands' tag_weapon.
    if (name.ends_with(".md3")) {
      ge::morph::Model weapon = ge::morph::sample_model();
      weapon.skins.clear();
      weapon.skin_paths = {name.substr(0, name.size() - 4) + ".tga"};
      listed.push_back({name, ge::morph::write_model3(weapon)});
      ge::morph::Model hand;
      hand.tag_names = {"tag_weapon"};
      hand.frames.resize(1);
      hand.frames[0].tags = {ge::morph::TagPose{{0, 0, 0}, {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}}};
      listed.push_back(
          {name.substr(0, name.size() - 4) + "_hand.md3", ge::morph::write_model3(hand)});
      continue;
    }
    listed.push_back({name, name.ends_with(".mdl")
                                ? ge::morph::write_model(ge::morph::sample_model())
                                : ge::morph::write_model2(ge::morph::sample_model())});
  }
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak(listed, &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  return files;
}

TEST(a_remix_in_quake_ii_holds_quake_s_weapons_with_no_mission_pack_loaded) {
  // Quake II wearing Quake's things (`cr_items q1`) lists every row of its weapons, the mission
  // packs' by their own names. With the base game's packs and Quake's alone, the set still loads:
  // the packs' rows kept by the blaster's model, never drawn, and every other row its own.
  namespace sv = shooters_edge::server;
  pf::GameProfile dressed = *pf::find_game("q2");
  std::vector<std::string_view> every;
  for (const sv::SqWeaponRow& row : sv::kSqWeapons) every.push_back(row.view_model);
  dressed.held_weapons = every;
  const cl::SearchPath files = weapons_pack(true, true);
  cl::GameAdapter wearing = cl::q2_adapter();
  wearing.game = &dressed;
  std::vector<ge::viewmodel::HeldModel> held;
  std::string why;
  CHECK_MSG(wearing.held_weapons(wearing, files, held, why), why);
  CHECK(held.size() == size_t(sv::kSqWeaponCount));
  for (const ge::viewmodel::HeldModel& h : held) CHECK(!h.frames.empty());
}

TEST(a_remix_in_quake_ii_holds_quake_iii_s_weapons_with_quake_s_not_installed) {
  // `cr_items q3`: the rules fire Quake III Arena's weapons on rows of their own, nothing renamed,
  // and the set in the hand is read from its files, not from Quake II's alone (which left the
  // blaster in the hand for every one of them).
  namespace sv = shooters_edge::server;
  cl::RemixFiles remix;
  for (const pf::RemixArms& arms : pf::kRemixArms)
    if (arms.played == "q2" && arms.items == "q3") remix.arms = &arms;
  if (remix.arms == nullptr) return;  // a build without Quake III Arena has no such row
  const cl::SearchPath own = weapons_pack(false, false);
  remix.files = weapons_pack(false, true);
  remix.files.folder = "a game's folder";  // named, so the set is its files' and no directory's
  std::vector<ge::viewmodel::HeldModel> held;
  CHECK(cl::load_worn_held(cl::q2_adapter(), remix, own, {}, held));
  CHECK(held.size() == size_t(sv::kSqWeaponCount));
  if (held.size() != size_t(sv::kSqWeaponCount)) return;
  int arena = 0;
  for (size_t w = 0; w < held.size(); w++) {
    if (sv::kSqWeapons[w].arsenal != sv::SqArsenal::arena) continue;
    arena++;
    // Its own hands' one frame, not the blaster's run of them.
    CHECK_MSG(held[w].frames.size() == 1 && held[0].frames.size() > 1,
              sv::kSqWeapons[w].view_model);
  }
  CHECK(arena == 9);
  // A set with one of its files gone is refused by name, never held as the blaster.
  std::vector<std::string_view> every;
  std::string_view gone;
  for (const sv::SqWeaponRow& row : sv::kSqWeapons) {
    every.push_back(row.view_model);
    if (row.arsenal == sv::SqArsenal::arena) gone = row.view_model;
  }
  pf::GameProfile dressed = *pf::find_game("q2");
  dressed.held_weapons = every;
  cl::GameAdapter wearing = cl::q2_adapter();
  wearing.game = &dressed;
  std::string why;
  CHECK(!wearing.held_weapons(wearing, weapons_pack(false, true, gone), held, why));
  CHECK_MSG(why.find(gone) != std::string::npos, why);
}

TEST(a_games_menu_modes_and_hud_are_its_own) {
  const cl::GameAdapter& a = cl::qw_adapter();
  // Quake: its classic pages, both modes.
  CHECK(&a.menu(a) == &shooters_edge::menu::q1_menu());
  const cl::GameModes m = a.modes(a);
  CHECK(m.single && m.multi);
  // A game's own table builds its own pages: one with no campaign has no SINGLE PLAYER.
  static constexpr shooters_edge::menu::PageTitle kPages[] = {{"main", ""}, {"multi", "MULTI"}};
  static constexpr shooters_edge::menu::Entry kRows[] = {
      {.page = "main", .id = "multi", .text = "MULTIPLAYER", .opens = "multi"},
      {.page = "multi", .id = "back", .text = "BACK", .kind = ge::ui::ItemKind::back}};
  const shooters_edge::menu::MenuTable table{kPages, kRows, {}};
  ge::ui::Menu built = shooters_edge::menu::build_menu(table);
  CHECK(built.page("single") == nullptr && built.page("multi") != nullptr);
  CHECK(shooters_edge::menu::find_entry("main", "multi", table) != nullptr);
  CHECK(shooters_edge::menu::find_entry("main", "single", table) == nullptr);
  // The HUD's pictures: a classic game's own whenever its folder is open, even empty.
  shooters_edge::hud::HudArt game, own;
  own.density = 3;
  cl::SearchPath none, open;
  open.folder = "base";
  CHECK(&cl::hud_art_of(none, game, own) == &own);
  CHECK(&cl::hud_art_of(open, game, own) == &game);
}

TEST(q2_s_row_has_its_own_adapter_which_names_its_native_rules_and_passes_them_over) {
  const pf::GameProfile* q = pf::find_game("q2");
  CHECK(q != nullptr);
  const cl::GameAdapter& a = cl::adapter_of(*q);
  CHECK(&a == &cl::q2_adapter() && a.game == q);
  CHECK(&cl::adapter_of(pf::q1_game()) == &cl::qw_adapter());
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak({{"gamex86.dll", {1, 2, 3}}, {"maps/demo1.bsp", {4}}}, &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  cl::FoundProgram found;
  std::string why;
  CHECK(!a.find_program(a, files, false, found, why));
  CHECK(why.find("gamex86.dll") != std::string::npos);
  CHECK(why.find("native game library") != std::string::npos);
  const std::vector<std::string> maps = a.list_maps(a, files);
  CHECK(maps.size() == 1 && maps[0] == "demo1");
  const cl::GameModes m = a.modes(a);
  CHECK(m.single && m.multi);
}

TEST(a_mission_packs_own_console_and_quit_pictures_win_over_the_base_games) {
  // Quake II's base folder, then a pack's folder (`rogue`, `xatrix`) over it: the pack's
  // `conback` and `quit` are its own art (both packs ship them), every other picture the base's.
  const auto pcx = [](int w, int h) {
    as::IndexedImage img;
    img.width = w;
    img.height = h;
    img.indices.assign(size_t(w) * size_t(h), 7);
    img.palette.assign(768, 90);
    return as::encode_pcx(img);
  };
  const fs::path root = fs::temp_directory_path() / "ge_se_q2_pack_pictures";
  ge::test::clear_dir(root);
  const ge::classic::content::Profile& content = pf::content_of(*pf::find_game("q2"));
  std::vector<uint8_t> base, pack;
  std::string error;
  CHECK(ge::vfs::write_pak({{"pics/conchars.pcx", pcx(128, 128)},
                            {"pics/conback.pcx", pcx(320, 240)},
                            {"pics/quit.pcx", pcx(100, 50)},
                            {"pics/m_main_game.pcx", pcx(99, 32)}},
                           &base, &error));
  CHECK(ge::vfs::write_pak({{"pics/conback.pcx", pcx(640, 480)}, {"pics/quit.pcx", pcx(200, 60)}},
                           &pack, &error));
  write(root / std::string(content.base_dir) / "pak0.pak", base);
  write(root / "rogue" / "pak0.pak", pack);
  const cl::GameAdapter& a = cl::q2_adapter();
  for (const bool packed : {false, true}) {
    cl::SearchPath files;
    CHECK_MSG(cl::open_game_dir(root.string(), packed ? "rogue" : std::string(content.base_dir),
                                files, error, content),
              error);
    const shooters_edge::menu::ClassicArt art = a.pictures(a, files, false, {}).menu;
    const ge::ui::Image* back = art.find("conback");
    const ge::ui::Image* quit = art.find("quit");
    CHECK(back != nullptr && quit != nullptr && art.find("m_main_game") != nullptr);
    if (back == nullptr || quit == nullptr) continue;
    CHECK(back->width == (packed ? 640 : 320) && quit->width == (packed ? 200 : 100));
  }
  ge::test::clear_dir(root);
}

// A rocket fired 30 degrees up: Quake sends its pitch as +30 (a vertex-animated model's pitch tips
// it up), Quake II as -30 (every entity's pitch tips it down, as a view's does). Drawn by the way
// each adapter says its game pitches, the nose (the file's +x) points up (the engine's +y) in both.
TEST(a_rocket_fired_up_is_drawn_nose_up_in_either_game) {
  const auto nose_up = [](const cl::GameAdapter& game, float pitch) {
    const float angles[3] = {pitch, 0, 0};
    float q[4];
    shooters_edge::models::rotation_of(angles, !game.pitch_down, q);
    const double x = q[0], y = q[1], z = q[2], w = q[3];
    // The file's +x turned by q: its height in the engine's frame.
    return 2 * (x * y + w * z);
  };
  CHECK(!cl::qw_adapter().pitch_down);
  CHECK(cl::q2_adapter().pitch_down);
  CHECK(std::abs(nose_up(cl::qw_adapter(), 30) - 0.5) < 1e-6);
  CHECK(std::abs(nose_up(cl::q2_adapter(), -30) - 0.5) < 1e-6);
}
