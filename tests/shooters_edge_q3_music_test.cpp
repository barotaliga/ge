// Quake III's music from its packs: a pack's WAV kept once as FLAC in the cache, a music line's
// intro played once and then its loop round and round, and the game's own `music <file> [loop]`
// while it is loaded.
//
// ge:summary Tests Quake III's music: the pack's WAV kept as FLAC, the intro and the loop, `music`
// ge:keywords test q3 music music-line intro loop wav flac kept cache
// ge:skill classic audio
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "audio/flac.hpp"
#include "audio/music_console.hpp"
#include "audio/wav.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/content/take_in.hpp"
#include "shooters_edge/games/q3/client/q3_music.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace fs = std::filesystem;

// A second of a rising tone, stereo at 22050 a second, as the game's music files are.
std::vector<uint8_t> tune(float pitch) {
  std::vector<float> s;
  for (int i = 0; i < 22050; ++i) {
    const float v = 0.25f * std::sin(static_cast<float>(i) * pitch * 0.001f);
    s.push_back(v);
    s.push_back(-v);
  }
  return ge::audio::wav_bytes(s, 2, 22050);
}

struct Packs {
  cl::SearchPath files;
  fs::path cache;
  Packs() {
    std::vector<uint8_t> pak;
    std::string error;
    std::vector<uint8_t> floats = tune(3);
    floats[20] = 3;  // the format: 32-bit float samples, which the game refuses for music
    CHECK(ge::vfs::write_pak(
        {{"music/intro.wav", tune(1)}, {"music/loop.wav", tune(2)}, {"music/floats.wav", floats}},
        &pak, &error));
    CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
    static int made = 0;
    cache = fs::temp_directory_path() / ("q3_music_test_" + std::to_string(++made));
    fs::remove_all(cache);
  }
  ~Packs() { fs::remove_all(cache); }
};

}  // namespace

TEST(a_music_line_is_an_intro_and_a_loop_and_one_name_loops_itself) {
  const cl::MusicNames two = cl::music_names("music/a.wav music/b.wav");
  CHECK(two.intro == "music/a.wav" && two.loop == "music/b.wav");
  const cl::MusicNames one = cl::music_names("  music/a.wav ");
  CHECK(one.intro == "music/a.wav" && one.loop == "music/a.wav");
  const cl::MusicNames none = cl::music_names("");
  CHECK(none.intro.empty() && none.loop.empty());
  CHECK(cl::is_pack_music("music/A.WAV") && !cl::is_pack_music("track02"));
}

TEST(a_packs_music_file_is_kept_once_as_flac_with_its_samples) {
  Packs p;
  std::string why;
  const std::string kept = cl::q3_music_kept(p.files, "music/intro.wav", p.cache, &why);
  CHECK_MSG(!kept.empty() && fs::is_regular_file(kept), why);
  std::ifstream in(kept, std::ios::binary);
  const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
  std::vector<int32_t> samples;
  ge::audio::FlacInfo info;
  std::string error;
  CHECK_MSG(ge::audio::flac_decode(bytes, &samples, &info, &error), error);
  CHECK(info.rate == 22050 && info.channels == 2 && info.frames == 22050);
  // Asked again: the same kept file, not written again.
  const auto when = fs::last_write_time(kept);
  CHECK(cl::q3_music_kept(p.files, "music/intro.wav", p.cache, &why) == kept);
  CHECK(fs::last_write_time(kept) == when);
  // The other file is kept apart.
  CHECK(cl::q3_music_kept(p.files, "music/loop.wav", p.cache, &why) != kept);
}

TEST(a_music_file_the_packs_lack_or_of_another_kind_is_refused_with_why) {
  Packs p;
  std::string why;
  CHECK(cl::q3_music_kept(p.files, "music/none.wav", p.cache, &why).empty());
  CHECK(why.find("music/none.wav") != std::string::npos && why.find("not in") != std::string::npos);
  why.clear();
  CHECK(cl::q3_music_kept(p.files, "music/floats.wav", p.cache, &why).empty());
  CHECK(why.find("cannot be played") != std::string::npos);
}

TEST(the_levels_music_line_plays_its_intro_once_then_its_loop_round_and_round) {
  ge::audio::MusicConsole m;
  m.file_of = [](const std::string& name) {
    return "/kept/" + cl::music_names(name).loop + ".flac";
  };
  cl::play_music_line(m, "music/a.wav music/b.wav");
  CHECK(m.named == "music/a.wav music/b.wav");  // the level's track: the loop
  CHECK(m.manual == -1 && m.player.playing() == "/kept/music/a.wav.flac" && !m.player.loops());
  cl::play_music_line(m, "music/a.wav music/b.wav");  // asked again each frame: plays on
  CHECK(m.manual == -1 && m.player.playing() == "/kept/music/a.wav.flac");
  // One name: it loops from its start.
  ge::audio::MusicConsole n;
  n.file_of = m.file_of;
  cl::play_music_line(n, "music/c.wav");
  CHECK(n.named == "music/c.wav" && n.manual == 0);
  CHECK(n.player.playing() == "/kept/music/c.wav.flac" && n.player.loops());
  cl::play_music_line(n, "");  // none: the music stops
  CHECK(n.player.playing().empty());
}

TEST(the_games_music_command_plays_a_pack_file_while_it_is_loaded) {
  Packs p;
  ge::console::Console c;
  ge::audio::MusicConsole m;
  ge::audio::add_music_commands(c, m);
  c.cvars().set_layer("game:q3");
  cl::add_q3_music(c, m, &p.files, p.cache);
  c.cvars().set_layer("engine");
  c.execute("music music/intro.wav music/loop.wav");
  CHECK(m.manual == -1 && !m.player.playing().empty() && !m.player.loops());
  CHECK(m.named == "music/intro.wav music/loop.wav");
  CHECK(fs::is_directory(p.cache / "music"));
  std::vector<std::string> said;
  c.set_sink([&said](std::string_view line) { said.emplace_back(line); });
  c.execute("music music/none.wav");
  CHECK(!said.empty() && said[0].find("WARNING") == 0);
  // Another game: ours again (`music info` names what plays).
  c.drop_layer("game:q3");
  said.clear();
  c.execute("music info");
  CHECK(!said.empty() && said[0].find("WARNING") == std::string::npos);
}
