// A game's sounds under any ending: the newest file mounted stands for the name the game asks for,
// loose or in a pack; a server hands an ordinary client a WAV; a track in a pack is kept once to
// play from, a loose one plays where it lies.
//
// ge:summary Tests a game's sounds and music under each ending: found, served, kept
// ge:keywords test find_sound served_file music_kept wav flac ogg mp3 loop cue
// ge:skill classic audio vfs
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "audio/flac.hpp"
#include "audio/sound_file.hpp"
#include "audio/wav.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/sound_files.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"

namespace {

namespace ct = ge::classic::content;
namespace au = ge::audio;
namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

Bytes sample(const char* name) {
  std::ifstream in(fs::path(GE_SOURCE_DIR) / "tests/golden/sound_files" / name, std::ios::binary);
  return Bytes(std::istreambuf_iterator<char>(in), {});
}

// A quarter of a second of a tone.
Bytes tone(float pitch, int channels = 1, int rate = 22050) {
  std::vector<float> s;
  for (int i = 0; i < rate / 4; ++i)
    for (int c = 0; c < channels; ++c)
      s.push_back(0.25f * std::sin(static_cast<float>(i) * pitch * 0.001f));
  return au::wav_bytes(s, channels, rate);
}

struct Files {
  ct::SearchPath path;
  fs::path root;
  explicit Files(const char* name) : root(fs::temp_directory_path() / name) {
    ge::test::clear_dir(root);
  }
  ~Files() { ge::test::clear_dir(root); }
  Files(const Files&) = delete;
  Files& operator=(const Files&) = delete;
  void pack(const char* name, const std::vector<std::pair<std::string, Bytes>>& files) {
    Bytes pak;
    std::string error;
    CHECK(ge::vfs::write_pak(files, &pak, &error));
    CHECK_MSG(ct::add_archive(path, name, std::move(pak), error), error);
  }
};

}  // namespace

TEST(the_file_mounted_last_stands_for_the_sound_whatever_its_ending) {
  Files f("ge_sound_files_newest");
  f.pack("pak0.pak", {{"sound/a.wav", tone(1)}, {"sound/b.wav", tone(1)}});
  f.pack("pak1.pak", {{"sound/a.ogg", sample("two_tones.ogg")}});
  Bytes store;
  std::string found;
  CHECK(ct::find_sound(f.path, "sound/a.wav", store, &found).size() ==
        sample("two_tones.ogg").size());
  CHECK(found == "sound/a.ogg");
  CHECK(!ct::find_sound(f.path, "sound/b.wav", store, &found).empty() && found == "sound/b.wav");
  f.pack("pak2.pak", {{"sound/a.wav", tone(2)}});
  CHECK(!ct::find_sound(f.path, "sound/a.wav", store, &found).empty() && found == "sound/a.wav");
  CHECK(ct::find_sound(f.path, "sound/none.wav", store).empty());
  // ... and the game hears it.
  au::Pcm pcm;
  f.pack("pak3.pak", {{"sound/a.mp3", sample("two_tones.mp3")}});
  const ct::Profile* quake = ct::find_profile("q1");
  CHECK(quake != nullptr);
  if (quake == nullptr) return;
  std::string why;
  CHECK_MSG(ct::open_sound(f.path, *quake, "a.wav", pcm, why) && pcm.samples.size() > 1000, why);
}

TEST(a_server_hands_an_ordinary_client_a_wav) {
  Files f("ge_sound_files_served");
  Bytes looped = tone(3);  // its loop from sample 100 on, as the games mark one
  for (uint32_t v : {0x20657563u, 28u, 1u, 1u, 100u, 0x61746164u, 0u, 0u, 100u})
    for (int b = 0; b < 4; b++) looped.push_back(static_cast<uint8_t>(v >> (8 * b)));
  const auto size = static_cast<uint32_t>(looped.size() - 8);
  for (size_t b = 0; b < 4; b++) looped[4 + b] = static_cast<uint8_t>(size >> (8 * b));
  au::Pcm before, after;
  std::string why;
  CHECK_MSG(au::read_wav(looped, "looped", &before, &why), why);
  CHECK(before.loop_start == 100);
  f.pack("pak0.pak", {{"sound/a.flac", au::wav_as_flac(looped)}, {"sound/b.wav", tone(1)}});
  Bytes store;
  const auto given = ct::served_file(f.path, "sound/a.wav", store);
  CHECK_MSG(au::read_wav(given, "given", &after, &why), why);
  CHECK(after.loop_start == 100 && after.samples == before.samples && after.rate == before.rate);
  CHECK(ct::served_file(f.path, "sound/b.wav", store).size() == tone(1).size());
  CHECK(!ct::served_file(f.path, "sound/a.flac", store).empty());  // ours may ask for it by name
  CHECK(ct::served_file(f.path, "sound/b.ogg", store).empty());    // nothing else is made
}

TEST(a_track_in_a_pack_is_kept_once_and_a_loose_one_plays_where_it_lies) {
  Files f("ge_sound_files_music");
  Bytes floats = tone(3);
  floats[20] = 7;  // a kind of samples no reader knows
  f.pack("pak0.pak", {{"music/a.wav", tone(1, 2)},
                      {"music/b.wav", tone(2, 2)},
                      {"music/bad.wav", floats},
                      {"music/c.mp3", sample("two_tones.mp3")}});
  std::string why;
  const fs::path cache = f.root / "cache";
  const std::string kept = ct::music_kept(f.path, "music/a.wav", cache, &why);
  CHECK_MSG(kept.ends_with(".flac") && fs::is_regular_file(kept), why);
  const auto when = fs::last_write_time(kept);
  CHECK(ct::music_kept(f.path, "music/a.wav", cache, &why) == kept);
  CHECK(fs::last_write_time(kept) == when);
  CHECK(ct::music_kept(f.path, "music/b.wav", cache, &why) != kept);
  // One with loss is kept as it came, under the name the map asks for.
  const std::string mp3 = ct::music_kept(f.path, "music/c.wav", cache, &why);
  CHECK(mp3.ends_with(".mp3") && fs::file_size(mp3) == sample("two_tones.mp3").size());
  CHECK(ct::music_kept(f.path, "music/none.wav", cache, &why).empty());
  CHECK(why.find("music/none.wav") != std::string::npos && why.find("not in") != std::string::npos);
  CHECK(ct::music_kept(f.path, "music/bad.wav", cache, &why).empty());
  CHECK(why.find("cannot be played") != std::string::npos);

  fs::create_directories(f.root / "id1/music");
  const Bytes ogg = sample("two_tones.ogg");
  std::ofstream(f.root / "id1/music/a.ogg", std::ios::binary)
      .write(reinterpret_cast<const char*>(ogg.data()), static_cast<std::streamsize>(ogg.size()));
  std::string error;
  CHECK_MSG(ge::vfs::add_directory(&f.path.vfs, (f.root / "id1").string(), "id1", &error), error);
  CHECK(fs::equivalent(ct::music_kept(f.path, "music/a.wav", cache, &why),
                       f.root / "id1/music/a.ogg"));
}
