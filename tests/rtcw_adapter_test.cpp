// Tests: Return to Castle Wolfenstein in the window (games/shooters_edge/games/rtcw/client/
// rtcw_adapter.hpp): its game row and adapter, its console and crosshairs read off packs written
// here, its recordings found where the game keeps them, and a file that is none refused in a
// player's words.
//
// ge:summary Tests of Return to Castle Wolfenstein's adapter: its row, console, crosshairs, demos
// ge:keywords test rtcw rtcw_adapter game-row console console-back crosshairs find-demo open-demo
// ge:skill testing shooter
// ge:test tests/rtcw_adapter_test.cpp
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "audio/sound_file.hpp"
#include "audio/wav.hpp"
#include "check.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_adapter.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_game_screen.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_sound_scripts.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_menu.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "vfs/zip.hpp"

namespace cl = shooters_edge::client;
namespace pf = shooters_edge::profiles;

namespace {

using Files = std::vector<std::pair<std::string, std::vector<uint8_t>>>;

ge::assets::Image flat(int w, int h, uint8_t grey, uint8_t alpha = 255) {
  ge::assets::Image img;
  img.width = w;
  img.height = h;
  img.rgba.assign(size_t(w) * size_t(h) * 4, grey);
  for (size_t i = 3; i < img.rgba.size(); i += 4) img.rgba[i] = alpha;
  return img;
}

cl::SearchPath packs_of(const Files& files) {
  cl::SearchPath path;
  std::string error;
  CHECK_MSG(
      ge::classic::content::add_archive(path, "pak0.pk3", ge::vfs::write_stored_zip(files), error),
      error);
  return path;
}

TEST(the_window_asks_the_game_for_its_sounds_as_another_s) {
  const cl::ClientModule* m = cl::client_module("rtcw");
  CHECK(m != nullptr);
  if (m == nullptr) return;
  CHECK(m->heard_as != nullptr && m->voice_standing != nullptr);
  if (m->heard_as != nullptr) CHECK(m->heard_as("*jump1.wav", "q3") == "player/sarge/jump1.wav");
}

// A player's sounds may be FLAC, OGG or MP3: the game and the weapons worn from another play them
// under the name of the WAV, and know that they are there.
TEST(a_compressed_sound_plays_by_the_name_of_its_wav) {
  const std::vector<float> beat(4000, 0.25f);
  const std::vector<uint8_t> wav = ge::audio::wav_bytes(beat, 1, 22050);
  const std::vector<uint8_t> flac = ge::audio::wav_as_flac(wav);
  CHECK(!flac.empty());
  const std::string click = "sound/weapons/change.wav";
  cl::SearchPath files =
      packs_of({{"sound/weapons/change.flac", flac}, {"scripts/a.txt", {'a', 'b'}}});
  files.guest_sources = 1;  // the worn weapons' own packs, under the game's
  std::string error;
  CHECK_MSG(ge::classic::content::add_archive(
                files, "pak1.pk3",
                ge::vfs::write_stored_zip(Files{{"sound/player/own/falling1.flac", flac}}), error),
            error);
  const cl::GameAdapter& a = cl::rtcw_adapter();
  for (const std::string& name : {std::string("player/own/falling1.wav"),
                                  std::string("weapons/change.wav"), cl::rtcw_guest_sound(click)}) {
    ge::audio::Pcm heard;
    CHECK_MSG(a.open_sound(a, files, name, heard, error), name);
    CHECK_MSG(heard.samples.size() == beat.size() && heard.rate == 22050, name);
  }
  ge::audio::Pcm none;
  CHECK(!a.open_sound(a, files, cl::rtcw_guest_sound("sound/weapons/none.wav"), none, error));

  const cl::SearchPath worn = packs_of({{"sound/worn/shot.ogg", {'O'}}});
  CHECK(cl::rtcw_sound_there(files, nullptr, "sound/player/own/falling1.wav"));
  CHECK(!cl::rtcw_sound_there(files, nullptr, "sound/worn/shot.wav"));
  CHECK(cl::rtcw_sound_there(files, &worn, "sound/worn/shot.wav"));
  CHECK(cl::rtcw_sound_is_file("sound/world/door.ogg") && !cl::rtcw_sound_is_file("teslaZap"));
}

TEST(the_game_has_a_row_and_its_adapter_answers_every_call) {
  const pf::GameProfile* row = pf::find_game("rtcw");
  CHECK(row != nullptr);
  const ge::classic::content::Profile* content = ge::classic::content::find_profile("rtcw");
  CHECK(content != nullptr);
  if (row == nullptr || content == nullptr) return;
  CHECK(cl::plays(*content));
  CHECK(!cl::remixes(*content));  // its rules are its module's own
  CHECK(row->fallback_map.empty());
  const cl::GameAdapter& a = cl::rtcw_adapter();
  CHECK(a.game == row);
  // The client module row finds it by the game's id.
  CHECK(&cl::adapter_of("rtcw") == &cl::rtcw_adapter());
  // Every call the window makes unasked is answered.
  CHECK(a.list_mods && a.find_program && a.list_maps && a.map_info && a.map_textures &&
        a.open_model && a.open_sound && a.pictures && a.find_config && a.open_locations &&
        a.held_weapons && a.crosshairs && a.menu && a.modes && a.list_demos && a.find_demo &&
        a.open_demo && a.material_options);
}

// The campaign's packs hold no map of a match: the menu is told those of the install's others.
TEST(the_menu_is_told_a_match_s_maps_while_the_campaign_is_mounted) {
  const std::filesystem::path root =
      std::filesystem::temp_directory_path() / "ge_rtcw_adapter_maps";
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root / "main");
  const auto pack = [&root](const char* name, const char* map) {
    const std::vector<uint8_t> zip =
        ge::vfs::write_stored_zip(Files{{std::string("maps/") + map + ".bsp", {0}}});
    CHECK(ge::lab::write_file((root / "main" / name).string(), zip));
  };
  pack("pak0.pk3", "escape1");
  pack("mp_pak0.pk3", "mp_beach");
  const cl::GameAdapter& a = cl::rtcw_adapter();
  cl::SearchPath files;
  std::string error;
  CHECK_MSG(ge::classic::content::open_game_dir(root.string(), "main", files, error,
                                                pf::content_of(*a.game)),
            error);
  CHECK(a.list_maps(a, files) == std::vector<std::string>{"escape1"});
  CHECK(shooters_edge::menu::rtcw_menu_now().match_maps == std::vector<std::string>{"mp_beach"});
  shooters_edge::menu::rtcw_menu_now() = {};
  std::filesystem::remove_all(root);
}

TEST(a_maps_scripts_are_read_with_the_games_words_and_its_compressed_pictures) {
  const cl::GameAdapter& a = cl::rtcw_adapter();
  const auto has = [](const ge::bsp::MaterialOptions& o, std::string_view word) {
    for (const ge::bsp::SurfaceWord& w : o.surface_words)
      if (w.word == word) return true;
    return false;
  };
  ge::bsp::MaterialOptions single, multi;
  a.material_options(a, cl::SearchPath{}, "escape1", single);
  a.material_options(a, cl::SearchPath{}, "mp_beach", multi);
  CHECK(has(single, "carpetsteps") && has(multi, "carpetsteps"));
  CHECK(has(single, "ai_nosight") && !has(multi, "ai_nosight"));  // the campaign's alone
  ge::bsp::MaterialOptions path;                                  // the hub names a map by its file
  a.material_options(a, cl::SearchPath{}, "maps/mp_beach.bsp", path);
  CHECK(!has(path, "ai_nosight"));
  CHECK(single.compression_offered && single.compressed_textures == 1);
  CHECK(single.colour_bits == 32 && multi.colour_bits == 32);
}

TEST(the_console_is_written_in_the_games_letters_over_its_drifting_smoke) {
  const cl::GameAdapter& a = cl::rtcw_adapter();
  // No packs: no console of its own, and the HUD says why it has no pictures, in a player's words.
  const cl::ClassicPictures none = a.pictures(a, cl::SearchPath{}, false, {});
  CHECK(none.menu.console_glyphs.rgba.empty());
  CHECK(!none.hud_why.empty() && none.hud_why.find('`') == std::string::npos);
  // The smoke kept as a .jpg would be named .tga as the material names it; a .tga reads the same.
  const cl::SearchPath packs = packs_of({
      {"gfx/2d/bigchars.tga", ge::assets::encode_tga(flat(256, 256, 255))},
      {"ui/assets/SMOKE-16bit.tga", ge::assets::encode_tga(flat(8, 8, 100))},
      {"ui/assets/wolficonback4.tga", ge::assets::encode_tga(flat(16, 8, 200))},
  });
  const cl::ClassicPictures p = a.pictures(a, packs, false, {});
  CHECK(p.menu.console_glyphs.width == 256 && p.menu.console_glyphs.height == 256);
  CHECK(p.menu.console_back_at != nullptr);
  const auto back = p.menu.pictures.find("conback");
  CHECK(back != p.menu.pictures.end());
  if (back == p.menu.pictures.end()) return;
  const ge::ui::Image& still = back->second;
  CHECK(still.width == 640 && still.height == 238);
  // Away from the logo: the two layers added, a third and a fifth of the smoke's 100.
  CHECK(still.rgba[0] == 50 && still.rgba[3] == 255);
  // Inside the logo's place (192..447 across, 70..197 down): the logo, opaque.
  const size_t logo = (size_t(100) * 640 + 300) * 4;
  CHECK(still.rgba[logo] == 200);
}

TEST(the_smoke_drifts_with_the_clock) {
  ge::assets::Image smoke = flat(4, 4, 0);
  for (int y = 0; y < 4; ++y)  // a column of light the drift carries along
    for (int c = 0; c < 3; ++c) smoke.rgba[(size_t(y) * 4) * 4 + size_t(c)] = 255;
  ge::ui::Image at0, at10;
  cl::rtcw_console_back(smoke, {}, 0, at0);
  cl::rtcw_console_back(smoke, {}, 10, at10);
  CHECK(at0.rgba.size() == at10.rgba.size());
  CHECK(at0.rgba != at10.rgba);
  // No smoke: black.
  ge::ui::Image dark;
  cl::rtcw_console_back({}, {}, 3, dark);
  CHECK(dark.width == 640 && dark.rgba[0] == 0 && dark.rgba[3] == 255);
}

TEST(its_ten_crosshairs_are_read_and_sized_for_the_games_screen) {
  const cl::GameAdapter& a = cl::rtcw_adapter();
  Files files;
  for (char c = 'a'; c <= 'j'; ++c)
    files.push_back({std::string("gfx/2d/crosshair") + c + ".tga",
                     ge::assets::encode_tga(flat(32, 32, uint8_t(c), 128))});
  cl::CrosshairMarks marks;
  CHECK(a.crosshairs(a, packs_of(files), marks));
  CHECK(marks.marks.size() == 10);
  CHECK(marks.density == 32.0f / 24.0f);
  // The one the game draws by default comes first.
  CHECK(marks.mark(1).rgba[0] == 'e' && marks.mark(7).rgba[0] == 'a');
  cl::CrosshairMarks none;
  CHECK(!a.crosshairs(a, cl::SearchPath{}, none));
}

TEST(its_recordings_are_found_where_the_game_keeps_them_and_a_broken_one_is_refused) {
  const cl::GameAdapter& a = cl::rtcw_adapter();
  const cl::SearchPath packs = packs_of({{"demos/escape.dm_49", {1, 2, 3}}});
  std::vector<uint8_t> bytes;
  std::string found, error;
  CHECK_MSG(a.find_demo(a, packs, "escape", bytes, found, error), error);
  CHECK(bytes.size() == 3 && found.find("escape.dm_49") != std::string::npos);
  cl::Demo demo;
  CHECK(!a.open_demo(a, bytes, demo, error));
  CHECK(!error.empty() && error.find('`') == std::string::npos);
  std::vector<ge::viewmodel::HeldModel> held(1);
  std::string why = "x";
  CHECK(!a.held_weapons(a, packs, held, why));
  CHECK(held.empty() && why.empty());
}

}  // namespace
