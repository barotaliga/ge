// Quake III Arena in the window: its game row, its adapter and what the window does with a map of
// its family.
//
// ge:summary Tests of Quake III Arena's game row and adapter: played, its recordings, no shared art
// ge:keywords test q3 q3_adapter game-row plays demo-extensions open-demo
// ge:skill testing shooter
// ge:test tests/shooters_edge_q3_adapter_test.cpp
#include <string>
#include <utility>
#include <vector>

#include "audio/pcm.hpp"
#include "audio/wav.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_sound.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/games/q3/client/q3_adapter.hpp"
#include "shooters_edge/games/q3/defs/q3_figure_fixture.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "vfs/zip.hpp"

namespace cl = shooters_edge::client;
namespace pf = shooters_edge::profiles;

namespace {

TEST(the_game_has_a_row_and_the_window_plays_it) {
  const pf::GameProfile* row = pf::find_game("q3");
  CHECK(row != nullptr);
  if (row == nullptr) return;
  const ge::classic::content::Profile* content = ge::classic::content::find_profile("q3");
  CHECK(content != nullptr);
  if (content != nullptr) {
    CHECK(cl::plays(*content));
    CHECK(!cl::remixes(*content));  // its matches are its own server's: never the other game
  }
  CHECK(cl::remixes(ge::classic::content::q1_profile()));
  // Its rules are the module's own, its matches its own server's: no program, no first map.
  CHECK(row->multiplayer_programs.empty());
  CHECK(row->fallback_map.empty());
  CHECK(!row->palette_look);
  CHECK(row->demo_folder == "demos/");
  bool newest = false, ours = false;
  for (const std::string_view ext : row->demo_extensions) {
    newest = newest || ext == ".dm_68";
    ours = ours || ext == ".ged";
  }
  CHECK(newest && ours);
}

TEST(the_adapter_of_the_game_is_its_own) {
  const cl::GameAdapter& a = cl::adapter_of("q3");
  CHECK(&a == &cl::q3_adapter());
  CHECK(a.game == pf::find_game("q3"));
  CHECK(a.find_demo != nullptr && a.open_demo != nullptr && a.list_maps != nullptr);
#if SE_BUILT_Q1
  // Quake's stays Quake's.
  CHECK(&cl::adapter_of("q1") != &a);
#endif
}

TEST(a_step_is_opened_by_the_figures_kind_and_a_missing_voice_by_the_first_figures) {
  // Three sounds told apart by their lengths, and one figure whose table says it walks as a
  // machine.
  const auto wav = [](size_t frames) {
    const std::vector<float> quiet(frames, 0.0f);
    return ge::audio::wav_bytes(quiet, 1, 22050);
  };
  std::string table = ge::classic::content::q3_table_fixture();
  const size_t at = table.find("footsteps normal");
  CHECK(at != std::string::npos);
  table.replace(at, 16, "footsteps mech");
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"models/players/tankjr/animation.cfg", {table.begin(), table.end()}},
      {"sound/player/footsteps/mech2.wav", wav(100)},
      {"sound/player/footsteps/step2.wav", wav(200)},
      {"sound/player/sarge/jump1.wav", wav(300)},
  };
  cl::SearchPath path;
  std::string error;
  CHECK_MSG(
      ge::classic::content::add_archive(path, "pak0.pk3", ge::vfs::write_stored_zip(files), error),
      error);
  const cl::GameAdapter& a = cl::q3_adapter();
  const auto frames = [&](const std::string& name) -> int64_t {
    ge::audio::Pcm pcm;
    std::string why;
    return a.open_sound(a, path, name, pcm, why) ? pcm.frames() : -1;
  };
  CHECK(frames("player/tankjr/+step2.wav") == 100);  // its table's kind
  CHECK(frames("player/nobody/+step2.wav") == 200);  // no table: a plain step
  CHECK(frames("player/tankjr/jump1.wav") == 300);   // no voice of its own: the first figure's
  CHECK(frames("player/sarge/jump1.wav") == 300);
  CHECK(frames("player/tankjr/taunt.wav") == -1);  // nobody has it
  // The same files named for the enhanced cache (s_upscale), which keeps them by the file.
  CHECK(a.sound_file != nullptr);
  if (a.sound_file == nullptr) return;
  CHECK(a.sound_file(a, path, "player/tankjr/+step2.wav") == "player/footsteps/mech2.wav");
  CHECK(a.sound_file(a, path, "player/tankjr/jump1.wav") == "player/sarge/jump1.wav");
  CHECK(a.sound_file(a, path, "player/sarge/jump1.wav") == "player/sarge/jump1.wav");
  CHECK(a.sound_file(a, path, "items/flight.wav") == "items/flight.wav");
}

TEST(the_shared_hud_gets_no_pictures_and_says_why) {
  const cl::GameAdapter& a = cl::q3_adapter();
  const cl::SearchPath none;
  const cl::ClassicPictures p = a.pictures(a, none, false, {});
  CHECK(!p.hud_why.empty());
  CHECK(p.hud_why.find('`') == std::string::npos);
  std::vector<ge::viewmodel::HeldModel> held(1);
  std::string why = "x";
  CHECK(!a.held_weapons(a, none, held, why));
  CHECK(held.empty() && why.empty());
}

TEST(a_name_of_another_protocols_recording_is_looked_for_under_the_games_own) {
  const cl::GameAdapter& a = cl::q3_adapter();
  const cl::SearchPath none;
  std::vector<uint8_t> bytes;
  std::string found, error;
  CHECK(!a.find_demo(a, none, "four.dm_48", bytes, found, error));
  CHECK_MSG(error.starts_with("Protocol 48 not supported for demos"), error);
  // The same name under a protocol the game plays is the one played.
  cl::SearchPath packs;
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"demos/four.dm_66", {1, 2, 3}}};
  CHECK_MSG(
      ge::classic::content::add_archive(packs, "pak6.pk3", ge::vfs::write_stored_zip(files), error),
      error);
  error.clear();
  CHECK_MSG(a.find_demo(a, packs, "four.dm_48", bytes, found, error), error);
  CHECK(bytes.size() == 3 && found.find("four.dm_66") != std::string::npos);
  // The game's own protocols are looked for, and an absent one says so in other words.
  error.clear();
  CHECK(!a.find_demo(a, none, "four.dm_68", bytes, found, error));
  CHECK_MSG(error.find("Protocol") == std::string::npos, error);
}

// A bare name's search is told file by file, as the game tells it.
TEST(a_demo_search_says_each_file_not_found_and_the_one_played) {
  const cl::GameAdapter& a = cl::q3_adapter();
  cl::SearchPath packs;
  std::string error;
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"demos/four.dm_66", {1, 2, 3}}};
  CHECK_MSG(
      ge::classic::content::add_archive(packs, "pak6.pk3", ge::vfs::write_stored_zip(files), error),
      error);
  std::vector<std::string> lines;
  a.demo_tries(a, packs, "four", lines);
  CHECK(lines ==
        std::vector<std::string>({"Not found: demos/four.dm_68", "Not found: demos/four.dm_67",
                                  "Demo file: demos/four.dm_66"}));
  lines.clear();
  a.demo_tries(a, packs, "four.dm_48", lines);
  CHECK(lines.size() == 4 && lines[0] == "Protocol 48 not supported for demos" &&
        lines[3] == "Demo file: demos/four.dm_66");
  lines.clear();
  a.demo_tries(a, packs, "five", lines);
  CHECK(lines.size() == 3 && lines[2] == "Not found: demos/five.dm_66");
  // A name in the game's own protocol, or a path, is opened as named: no search to tell.
  lines.clear();
  a.demo_tries(a, packs, "four.dm_66", lines);
  a.demo_tries(a, packs, "/tmp/four.dm_66", lines);
  CHECK(lines.empty());
}

TEST(bytes_that_are_no_recording_are_refused_in_words) {
  const cl::GameAdapter& a = cl::q3_adapter();
  cl::Demo d;
  std::string error;
  CHECK(!a.open_demo(a, std::vector<uint8_t>{1, 2, 3}, d, error));
  CHECK(!error.empty());
}

}  // namespace

// A sound the packs lack plays the game's default sound (the feedback beep), and the sound list
// says so.
TEST(a_sound_the_packs_lack_plays_the_default_beep) {
  const auto wav = [](size_t frames) {
    const std::vector<float> quiet(frames, 0.0f);
    return ge::audio::wav_bytes(quiet, 1, 22050);
  };
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"sound/feedback/hit.wav", wav(100)},
      {"sound/misc/here.wav", wav(200)},
  };
  cl::SearchPath path;
  std::string error;
  CHECK_MSG(
      ge::classic::content::add_archive(path, "pak0.pk3", ge::vfs::write_stored_zip(files), error),
      error);
  ge::audio::Synth synth;
  cl::DemoSounds sounds(synth, path, cl::kDemoVolume, 0, cl::q3_adapter());
  cl::DemoState s;
  s.sounds = {"", "misc/here.wav", "mod/gone.wav"};
  sounds.level(s, nullptr);
  CHECK(sounds.stats().missing == 1);
  std::vector<cl::DemoSound> started(1);
  started[0].entity = 1;
  started[0].sound = 2;
  sounds.frame(s, started, {}, 1, 0.01f);
  CHECK(sounds.stats().started == 1);
  bool told = false;
  for (const std::string& line : sounds.list_lines())
    told = told || line == "  not found  mod/gone.wav - using default";
  CHECK(told);
}
