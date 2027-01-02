// Taking a classic game in (games/shooters_edge/classic/content/import.hpp) from fixtures only,
// never a game's data: a cue sheet's image (a raw data track holding the base folder in upper case
// beside programs and configs, and two audio tracks) copied into data/q1/id1 with its music as
// track02.flac and track03.flac, whose samples' hash is the image's track bytes' own; taken in
// again, nothing rewritten; a store-like folder (the install under a game folder, its music as
// WAV at the top, a mod's music beside it left out, programs left out); an installer's LHA
// archive on a disc; the soundtrack store's names, ranks and manifest.
//
// ge:summary Tests taking a game in: a cue/bin image, an install folder, an installer, the music
// ge:keywords test import copy data-folder iso cue bin audio-track soundtrack flac manifest lha
// ge:keywords track-numbers wav
// ge:skill classic testing
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "assets/sha256.hpp"
#include "audio/flac.hpp"
#include "audio/wav.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/import.hpp"
#include "shooters_edge/classic/content/put_file.hpp"
#include "temp_dir.hpp"
#include "vfs/disc.hpp"
#include "vfs/lha.hpp"
#include "vfs/lzma.hpp"
#include "vfs/pak.hpp"
#include "vfs/zip.hpp"

namespace content = ge::classic::content;
namespace vfs = ge::vfs;
namespace fs = std::filesystem;

namespace {

using Files = std::vector<std::pair<std::string, std::vector<uint8_t>>>;

fs::path fresh(const std::string& name) {
  const fs::path d = fs::temp_directory_path() / "ge_import_test" / name;
  ge::test::clear_dir(d);
  fs::create_directories(d);
  return d;
}

void save(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
}

std::vector<uint8_t> pak(const std::string& map) {
  std::vector<uint8_t> out;
  std::string error;
  vfs::write_pak({{"maps/" + map + ".bsp", std::vector<uint8_t>(300, 7)},
                  {"gfx/palette.lmp", std::vector<uint8_t>(768, 1)}},
                 &out, &error);
  return out;
}

std::vector<int16_t> tone(uint32_t sectors, int step) {
  std::vector<int16_t> s(size_t(sectors) * 588 * 2);
  for (size_t i = 0; i < s.size(); i++) s[i] = int16_t((int(i) * step) % 16000 - 8000);
  return s;
}

std::vector<uint8_t> le(const std::vector<int16_t>& s) {
  std::vector<uint8_t> b;
  for (int16_t v : s) {
    b.push_back(uint8_t(uint16_t(v)));
    b.push_back(uint8_t(uint16_t(v) >> 8));
  }
  return b;
}

std::string at(uint32_t s) {
  char t[16];
  std::snprintf(t, sizeof t, "%02u:%02u:%02u", s / 75 / 60, s / 75 % 60, s % 75);
  return t;
}

std::vector<int32_t> flac_samples(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  std::vector<uint8_t> b((std::istreambuf_iterator<char>(in)), {});
  std::vector<int32_t> s;
  ge::audio::FlacInfo info;
  std::string error;
  CHECK_MSG(ge::audio::flac_decode(b, &s, &info, &error), error);
  return s;
}

// A Quake II mission pack's first pack, and an identifier that knows it by its digest as the
// profiles know the releases' own.
std::vector<uint8_t> reckoning_pak() { return pak("xswamp"); }

content::PackIdentifier knows_the_fixture() {
  return [](uint64_t size, std::string_view sha, const ge::classic::content::Profile** game) {
    const std::vector<uint8_t> want = reckoning_pak();
    const auto* q2 = ge::classic::content::find_profile("q2");
    if (size != want.size() || sha != ge::assets::sha256_hex(want))
      return static_cast<const ge::classic::content::MissionPack*>(nullptr);
    *game = q2;
    return ge::classic::content::find_pack(*q2, "xatrix");
  };
}

}  // namespace

TEST(import_copies_a_cue_images_game_and_its_audio_tracks) {
  const fs::path src = fresh("cue"), data = fresh("cue_data");
  const Files files = {{"ID1/PAK0.PAK", pak("start")},
                       {"ID1/PAK1.PAK", pak("end")},
                       {"ID1/CONFIG.CFG", {'b', 'i', 'n', 'd'}},
                       {"GAME.EXE", {'M', 'Z'}}};
  std::vector<uint8_t> bin = vfs::raw_sectors(vfs::write_iso(files, false));
  const uint32_t data_sectors = uint32_t(bin.size() / 2352);
  const std::vector<int16_t> t2 = tone(80, 5), t3 = tone(30, 11);
  const std::vector<uint8_t> b2 = le(t2), b3 = le(t3);
  bin.insert(bin.end(), b2.begin(), b2.end());
  bin.insert(bin.end(), b3.begin(), b3.end());
  save(src / "disc.bin", bin);
  std::ofstream(src / "disc.cue") << "FILE \"disc.bin\" BINARY\nTRACK 01 MODE1/2352\nINDEX 01 "
                                     "00:00:00\nTRACK 02 AUDIO\nINDEX 01 "
                                  << at(data_sectors) << "\nTRACK 03 AUDIO\nINDEX 01 "
                                  << at(data_sectors + 80) << "\n";
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game((src / "disc.cue").string(), data.string(), &r, &error), error);
  CHECK(r.game != nullptr && r.game->id == "q1");
  CHECK(r.game_dir == (data / "q1").string());
  CHECK(r.copied.size() == 2);
  CHECK(fs::exists(data / "q1/id1/pak0.pak") && fs::exists(data / "q1/id1/pak1.pak"));
  CHECK(!fs::exists(data / "q1/id1/config.cfg") && !fs::exists(data / "q1/game.exe"));
  CHECK(r.tracks.size() == 2);
  CHECK(r.tracks[0].track == 2 && r.tracks[0].from == "disc" && r.tracks[0].kept);
  CHECK(r.tracks[0].pcm_sha256 == ge::assets::sha256_hex(b2));  // the image's own bytes
  CHECK(r.tracks[1].pcm_sha256 == ge::assets::sha256_hex(b3));
  CHECK(r.tracks[0].length_check == -1);  // a second of tone is not the disc's track 2
  const std::vector<int32_t> got = flac_samples(data / "q1/music/track02.flac");
  CHECK(std::equal(got.begin(), got.end(), t2.begin(), t2.end()));
  const std::vector<content::StoredTrack> m = content::read_manifest(r.game_dir);
  CHECK(m.size() == 2 && m[1].file == "track03.flac" && m[1].pcm_sha256 == r.tracks[1].pcm_sha256);

  // Taken in once: the same image again reads nothing (taken.txt holds its fingerprint).
  CHECK(fs::exists(data / "q1/taken.txt"));
  content::ImportReport again;
  CHECK(content::import_game((src / "disc.cue").string(), data.string(), &again, &error));
  CHECK(again.unchanged && again.copied.empty() && again.same.empty() && again.tracks.empty());
  CHECK(again.game_dir == r.game_dir);
  // A copy that lost a file is taken in again: the lost one copied, the rest checked and kept.
  fs::remove(data / "q1/id1/pak1.pak");
  content::ImportReport mended;
  CHECK(content::import_game((src / "disc.cue").string(), data.string(), &mended, &error));
  CHECK(!mended.unchanged && mended.copied.size() == 1 && mended.same.size() == 1);
  CHECK(mended.tracks.size() == 2 && !mended.tracks[0].kept);
}

TEST(import_takes_a_changed_source_in_again) {
  const fs::path src = fresh("changed"), data = fresh("changed_data");
  save(src / "id1/pak0.pak", pak("start"));
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error), error);
  CHECK(r.copied.size() == 1);
  CHECK(content::import_game(src.string(), data.string(), &r, &error) && r.unchanged);
  save(src / "id1/pak1.pak", pak("end"));  // the player added a pack
  CHECK(content::import_game(src.string(), data.string(), &r, &error));
  CHECK(!r.unchanged && r.copied.size() == 1 && r.same.size() == 1);
  CHECK(fs::exists(data / "q1/id1/pak1.pak"));
  CHECK(content::import_game(src.string(), data.string(), &r, &error) && r.unchanged);
}

TEST(import_copies_a_store_install_and_its_music_files) {
  const fs::path src = fresh("store"), data = fresh("store_data");
  save(src / "Game/id1/pak0.pak", pak("start"));
  save(src / "Game/id1/maps/extra.bsp", std::vector<uint8_t>(40, 2));
  save(src / "Game/id1/autoexec.cfg", {'x'});
  save(src / "Game/game.exe", {'M', 'Z'});
  std::vector<float> f(size_t{2} * 4410);
  for (size_t i = 0; i < f.size(); i++) f[i] = float(int(i % 200) - 100) / 400.0f;
  save(src / "Game/music/Track02.wav", ge::audio::wav_bytes(f, 2, 44100));
  save(src / "Game/music/track03.wav", ge::audio::wav_bytes(f, 2, 44100));
  save(src / "Game/addon/music/track02.wav", ge::audio::wav_bytes(f, 1, 22050));  // a mod's
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error), error);
  CHECK(fs::exists(data / "q1/id1/pak0.pak") && !fs::exists(data / "q1/id1/maps/extra.bsp"));
  CHECK(!fs::exists(data / "q1/id1/autoexec.cfg"));
  CHECK(r.tracks.size() == 2 && r.tracks[0].track == 2 && r.tracks[1].track == 3);
  CHECK(r.tracks[0].from == "wav" && r.tracks[0].channels == 2 && r.tracks[0].rate == 44100);
  CHECK(fs::exists(data / "q1/music/track03.flac"));
}

// One large pack, from a folder and from a disc image: its share is told while it goes, never back.
TEST(import_tells_the_share_of_a_large_pack_as_its_bytes_go) {
  std::vector<uint8_t> large;
  std::string error;
  std::vector<uint8_t> level(size_t{9} << 20);
  for (size_t i = 0; i < level.size(); i++) level[i] = uint8_t(i * 7 + (i >> 12));
  vfs::write_pak({{"maps/start.bsp", level}}, &large, &error);
  const fs::path src = fresh("large");
  save(src / "folder/id1/pak0.pak", large);
  save(src / "disc.iso", vfs::write_iso({{"id1/pak0.pak", large}}, true));
  for (const char* from : {"folder", "disc.iso"}) {
    const fs::path data = fresh("large_data");
    std::vector<double> told;
    content::ImportOptions opts;
    opts.music = false;
    opts.share = [&](const std::string&, double v) { told.push_back(v); };
    content::ImportReport r;
    CHECK_MSG(content::import_game((src / from).string(), data.string(), &r, &error, opts), error);
    std::ifstream in(data / "q1/id1/pak0.pak", std::ios::binary);
    CHECK(std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), {}) == large);
    CHECK_MSG(told.size() == 6 && told.back() == 1.0, std::to_string(told.size()));
    for (size_t i = 1; i < told.size(); i++) CHECK(told[i] >= told[i - 1] && told[i] <= 1);
  }
}

// An install whose game folder is a link to a folder elsewhere (kept on another disk) is taken in
// as if the folder were its own.
TEST(import_follows_a_game_folder_that_is_a_link) {
  const fs::path src = fresh("linked"), elsewhere = fresh("linked_elsewhere"),
                 data = fresh("linked_data");
  save(elsewhere / "pak0.pak", pak("start"));
  std::error_code ec;
  fs::create_directory_symlink(elsewhere, src / "id1", ec);
  if (ec) return;  // a system that makes no links (Windows without the right) has nothing to show
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error), error);
  CHECK(fs::exists(data / "q1/id1/pak0.pak"));
}

TEST(import_takes_the_words_by_key_out_of_the_releases_archive) {
  // A release whose program prints keys ($qc_got_item) keeps the words in an archive beside the
  // base folder: only that file is taken, loose under the base folder.
  const fs::path src = fresh("kpf"), data = fresh("kpf_data");
  save(src / "rerelease/id1/pak0.pak", pak("start"));
  const std::string words = "qc_got_item = \"You got the {}\"\n";
  save(src / "rerelease/Game.kpf",
       vfs::write_stored_zip(
           {{"localization/loc_english.txt", std::vector<uint8_t>(words.begin(), words.end())},
            {"gfx/big.lmp", std::vector<uint8_t>(64, 3)}}));
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error), error);
  const fs::path loc = data / "q1/id1/localization/loc_english.txt";
  CHECK(fs::exists(loc) && fs::file_size(loc) == words.size());
  CHECK(!fs::exists(data / "q1/Game.kpf") && !fs::exists(data / "q1/id1/gfx/big.lmp"));
}

TEST(import_opens_an_installers_archive) {
  const fs::path src = fresh("installer"), data = fresh("installer_data");
  save(src / "RESOURCE.1",
       vfs::write_lha({{"id1\\pak0.pak", pak("start")}, {"id1\\readme.txt", {'r'}}}, '5', 1));
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error), error);
  CHECK(fs::exists(data / "q1/id1/pak0.pak"));
  CHECK(!content::import_game(fresh("empty").string(), data.string(), &r, &error));
  CHECK(error.find("no game") != std::string::npos);
}

// One of the sound files the engine's own reader is held to (tests/golden/sound_files/).
static std::vector<uint8_t> sample(const char* name) {
  std::ifstream in(fs::path(GE_SOURCE_DIR) / "tests/golden/sound_files" / name, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

TEST(soundtrack_numbers_names_and_ranks) {
  const std::vector<std::string> named = {"Track02.ogg", "track_11.flac", "music.txt"};
  CHECK((content::track_numbers(named) == std::vector<int>{2, 11, 0}));
  const std::vector<std::string> album = {"01 - one.flac", "02 - two.flac", "10 - ten.flac"};
  CHECK((content::track_numbers(album) == std::vector<int>{2, 3, 11}));
  CHECK(content::track_file(2) == "track02.flac");
  CHECK(content::soundtrack_of("q1")->seconds.size() == 10);
  const fs::path dir = fresh("rank");
  content::Samples disc;
  disc.data.assign(size_t{2} * 1000, 6);
  const std::vector<uint8_t> lossy = sample("two_tones.ogg"), other = sample("two_tones.mp3");
  content::StoredTrack t;
  std::string error;
  const auto put = [&](const std::vector<uint8_t>& bytes) {
    return content::store_music_file(dir.string(), "q1", 4, bytes, &t, &error);
  };
  CHECK_MSG(put(lossy), error);
  CHECK(t.kept && t.file == "track04.ogg" && t.pcm_sha256 == "-");
  CHECK(fs::file_size(dir / "music/track04.ogg") == lossy.size());  // the file as it came
  CHECK(content::store_disc_track(dir.string(), "q1", 4, disc, &t, &error));
  CHECK(t.kept && t.from == "disc");  // a disc's track replaces one with loss
  CHECK(!fs::exists(dir / "music/track04.ogg") && fs::exists(dir / "music/track04.flac"));
  CHECK(put(other));
  CHECK(!t.kept && t.from == "disc");  // and is not replaced by one
  CHECK(!put({'O', 'g', 'g', 'S'}));
}

TEST(a_levels_track_and_its_kept_file) {
  CHECK(content::level_track("{\n\"classname\" \"worldspawn\"\n\"sounds\" \"4\"\n}\n{\n}") == 4);
  CHECK(content::level_track("{\n\"classname\" \"worldspawn\"\n}\n{\n\"sounds\" \"2\"\n}") == 0);
  CHECK(content::level_track("") == 0);
  const fs::path dir = fresh("kept");
  save(dir / "music/track04.flac", {'f', 'L', 'a', 'C'});
  CHECK(fs::path(content::track_path(dir.string(), 4)) == dir / "music" / "track04.flac");
  save(dir / "music/Track06.MP3", {'I', 'D', '3'});
  // By the file, not its letters: a disk that takes any case (Windows, macOS) finds track06.mp3.
  const std::string six = content::track_path(dir.string(), 6);
  CHECK_MSG(!six.empty() && fs::equivalent(six, dir / "music" / "Track06.MP3"), six);
  CHECK(content::track_path(dir.string(), 5).empty() && content::track_path("", 4).empty());
}

TEST(quake_iis_mission_packs_ask_the_digital_releases_track_numbers) {
  // The digital release's numbers: rogue's 2..11 are 12..21, xatrix's a table of its own; anything
  // else stays.
  CHECK(content::q2_remap_track("rogue", 2) == 12 && content::q2_remap_track("rogue", 11) == 21);
  CHECK(content::q2_remap_track("xatrix", 2) == 9 && content::q2_remap_track("xatrix", 7) == 2);
  CHECK(content::q2_remap_track("xatrix", 11) == 18);
  CHECK(content::q2_remap_track("baseq2", 5) == 5 && content::q2_remap_track("rogue", 12) == 12);
  CHECK(content::q2_remap_track("rogue", 1) == 1);
  // The folder as `-game` may give it: any case, a path, a trailing slash.
  CHECK(content::q2_remap_track("XATRIX", 2) == 9 && content::q2_remap_track("Rogue", 2) == 12);
  CHECK(content::q2_remap_track("C:\\Quake2\\xatrix\\", 2) == 9);
  CHECK(content::q2_remap_track("/games/quake2/rogue/", 11) == 21);
  CHECK(content::q2_remap_track("/games/rogue/baseq2", 5) == 5);
}

TEST(import_takes_a_games_mission_packs_in_beside_it) {
  // An install with both packs: each copied into its own folder beside the base folder.
  const fs::path src = fresh("packs"), data = fresh("packs_data");
  save(src / "Quake/id1/pak0.pak", pak("start"));
  save(src / "Quake/HIPNOTIC/PAK0.PAK", pak("hip1m1"));
  save(src / "Quake/rogue/pak0.pak", pak("r1m1"));
  save(src / "Quake/rogue/progs.dat", {'p'});
  save(src / "Quake/mymod/pak0.pak", pak("mine"));  // a mod, not a pack: left behind
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error), error);
  CHECK(r.base && r.game->id == "q1" && r.packs.size() == 2);
  CHECK(fs::exists(data / "q1/hipnotic/pak0.pak") && fs::exists(data / "q1/rogue/pak0.pak"));
  CHECK(!fs::exists(data / "q1/rogue/progs.dat") && !fs::exists(data / "q1/mymod"));
  content::ImportReport again;
  CHECK(content::import_game(src.string(), data.string(), &again, &error));
  CHECK(again.unchanged && again.packs.size() == 2 && again.packs[0]->name == "Scourge of Armagon");
}

TEST(two_writers_of_one_file_each_leave_it_whole) {
  // Two windows started at once take the same game in: neither fails and the file is one's own.
  const fs::path file = fresh("two_writers") / "id1/pak0.pak";
  constexpr int kWriters = 4;
  std::vector<int> failed(kWriters, 0);
  std::vector<std::thread> writers;
  writers.reserve(kWriters);
  for (int w = 0; w < kWriters; w++)
    writers.emplace_back([&, w] {
      const std::vector<uint8_t> bytes(1 << 20, uint8_t('a' + w));
      for (int i = 0; i < 20; i++) failed[size_t(w)] += content::put_file(file, bytes) ? 1 : 0;
    });
  for (std::thread& t : writers) t.join();
  for (const int f : failed) CHECK(f == 0);
  std::ifstream in(file, std::ios::binary);
  const std::string kept((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  CHECK(kept.size() == size_t(1) << 20 && kept.find_first_not_of(kept[0]) == std::string::npos);
  int files = 0;
  for (const auto& e : fs::directory_iterator(file.parent_path())) files += e.exists() ? 1 : 0;
  CHECK(files == 1);  // no temporary file left behind
}

TEST(import_tells_a_pack_two_games_name_alike_by_the_base_folder_beside_it) {
  const fs::path src = fresh("q2packs"), data = fresh("q2packs_data");
  save(src / "Quake II/baseq2/pak0.pak", pak("base1"));
  save(src / "Quake II/rogue/pak0.pak", pak("rmine1"));
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error), error);
  CHECK(r.game->id == "q2" && r.packs.size() == 1 && r.packs[0]->name == "Ground Zero");
  CHECK(fs::exists(data / "q2/rogue/pak0.pak"));
}

TEST(import_takes_a_pack_alone_and_says_the_game_is_needed) {
  // The pack's own folder pointed at: the pack copied, the base game's claim left alone.
  const fs::path src = fresh("xatrix") / "xatrix", data = fresh("xatrix_data");
  save(src / "pak0.pak", reckoning_pak());
  save(src / "video/xin.cin", std::vector<uint8_t>(32, 4));
  save(data / "q2/taken.txt", {'x'});
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error), error);
  CHECK(!r.base && r.game->id == "q2" && r.packs.size() == 1);
  CHECK(fs::exists(data / "q2/xatrix/pak0.pak") && fs::exists(data / "q2/xatrix/video/xin.cin"));
  CHECK(r.notes.size() == 1 && r.notes[0].find("Quake II itself") != std::string::npos);
  CHECK(fs::exists(data / "q2/taken.txt") && fs::exists(data / "q2/taken-xatrix.txt"));
  content::ImportReport again;
  CHECK(content::import_game(src.string(), data.string(), &again, &error));
  CHECK(again.unchanged && !again.base && again.packs.size() == 1);
}

TEST(import_reads_a_packs_disc_by_its_digest) {
  // A pack's disc: the pack under another folder's name, its movies under its own, a patch of the
  // base game's player models, and its music on audio tracks kept as the pack's own.
  const fs::path src = fresh("pack_disc"), data = fresh("pack_disc_data");
  const Files files = {{"Data/all/pak0.pak", reckoning_pak()},
                       {"Data/max/Xatrix/video/xin.cin", std::vector<uint8_t>(40, 5)},
                       {"Data/max/Xatrix/gamex86.dll", {'M', 'Z'}},
                       {"Data/patch/baseq2/players/male/w_ripper.md2", {'I', 'D', 'P', '2'}},
                       {"Setup.exe", {'M', 'Z'}}};
  std::vector<uint8_t> bin = vfs::raw_sectors(vfs::write_iso(files, true));
  const uint32_t data_sectors = uint32_t(bin.size() / 2352);
  const std::vector<uint8_t> b2 = le(tone(40, 7));
  bin.insert(bin.end(), b2.begin(), b2.end());
  save(src / "x.bin", bin);
  std::ofstream(src / "x.cue") << "FILE \"x.bin\" BINARY\nTRACK 01 MODE1/2352\nINDEX 01 "
                                  "00:00:00\nTRACK 02 AUDIO\nINDEX 01 "
                               << at(data_sectors) << "\n";
  content::ImportReport r;
  std::string error;
  CHECK(!content::import_game((src / "x.cue").string(), data.string(), &r, &error));
  content::ImportOptions opts;
  opts.identify = knows_the_fixture();
  CHECK_MSG(content::import_game((src / "x.cue").string(), data.string(), &r, &error, opts), error);
  CHECK(!r.base && r.packs.size() == 1 && r.packs[0]->folder == "xatrix");
  CHECK(fs::exists(data / "q2/xatrix/pak0.pak") && fs::exists(data / "q2/xatrix/video/xin.cin"));
  CHECK(fs::exists(data / "q2/baseq2/players/male/w_ripper.md2"));
  CHECK(!fs::exists(data / "q2/xatrix/gamex86.dll"));
  CHECK(r.music_folder == "xatrix" && r.tracks.size() == 1);
  CHECK(fs::exists(data / "q2/xatrix/music/track02.flac") && !fs::exists(data / "q2/music"));
}

TEST(import_gives_a_discs_tracks_to_each_pack_on_it) {
  // One disc carrying both of Quake's packs and one set of audio tracks, which both packs' maps
  // ask for: each pack keeps the tracks.
  const fs::path src = fresh("qpacks_disc"), data = fresh("qpacks_disc_data");
  const Files files = {{"Armagon/HIPNOTIC/PAK0.PAK", pak("hip1m1")},
                       {"Eternity/ROGUE/PAK0.PAK", pak("r1m1")}};
  std::vector<uint8_t> bin = vfs::raw_sectors(vfs::write_iso(files, true));
  const uint32_t data_sectors = uint32_t(bin.size() / 2352);
  const std::vector<uint8_t> b2 = le(tone(30, 5));
  bin.insert(bin.end(), b2.begin(), b2.end());
  save(src / "QPacks.BIN", bin);
  std::ofstream(src / "QPacks.cue") << "FILE \"QPacks.BIN\" BINARY\nTRACK 01 MODE1/2352\nINDEX 01 "
                                       "00:00:00\nTRACK 02 AUDIO\nINDEX 01 "
                                    << at(data_sectors) << "\n";
  content::ImportOptions opts;
  opts.identify = [](uint64_t size, std::string_view sha,
                     const ge::classic::content::Profile** game) {
    const auto* q1 = ge::classic::content::find_profile("q1");
    *game = q1;
    for (const auto& [map, folder] :
         {std::pair{"hip1m1", "hipnotic"}, std::pair{"r1m1", "rogue"}}) {
      const std::vector<uint8_t> want = pak(map);
      if (size == want.size() && sha == ge::assets::sha256_hex(want))
        return ge::classic::content::find_pack(*q1, folder);
    }
    return static_cast<const ge::classic::content::MissionPack*>(nullptr);
  };
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game((src / "QPacks.cue").string(), data.string(), &r, &error, opts),
            error);
  CHECK(!r.base && r.packs.size() == 2 && r.tracks.size() == 1);
  for (const char* folder : {"hipnotic", "rogue"}) {
    CHECK(fs::exists(data / "q1" / folder / "pak0.pak"));
    CHECK(fs::exists(data / "q1" / folder / "music/track02.flac"));
    CHECK(fs::exists(data / "q1" / folder / "music/tracks.txt"));
  }
  CHECK(flac_samples(data / "q1/rogue/music/track02.flac") ==
        flac_samples(data / "q1/hipnotic/music/track02.flac"));
  CHECK(!fs::exists(data / "q1/music"));
}

TEST(import_reads_a_release_zip_and_a_7z_of_its_disc) {
  const fs::path src = fresh("archives"), data = fresh("archives_data");
  save(src / "release.zip",
       vfs::write_stored_zip({{"QuakeM1/Quake/ID1/PAK0.PAK", pak("start")},
                              {"QuakeM1/Quake/HIPNOTIC/PAK0.PAK", pak("hip1m1")},
                              {"QuakeM1/Quake/HIPNOTIC/README.TXT", {'r'}}}));
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game((src / "release.zip").string(), data.string(), &r, &error), error);
  CHECK(r.base && r.packs.size() == 1 && fs::exists(data / "q1/hipnotic/pak0.pak"));
  CHECK(!fs::exists(data / "q1/hipnotic/readme.txt"));
  // A 7z of a disc copier's image: unpacked beside the data, read, and the unpacked image removed.
  const std::vector<uint8_t> iso = vfs::write_iso({{"Data/all/pak0.pak", reckoning_pak()}}, true);
  save(src / "disc.7z", vfs::write_7z("disc.iso", iso, 1));
  content::ImportOptions opts;
  opts.identify = knows_the_fixture();
  CHECK_MSG(content::import_game((src / "disc.7z").string(), data.string(), &r, &error, opts),
            error);
  CHECK(r.packs.size() == 1 && fs::exists(data / "q2/xatrix/pak0.pak"));
  CHECK(!fs::exists(data / ".unpacking/unpacked.iso"));
}

TEST(packs_on_this_machine_are_offered_until_taken_in) {
  // A store's library with an install holding a pack, a pack's folder alone, another game's base
  // beside a folder of a shared name, and a disc holding a pack under another name (its size).
  const fs::path lib = fresh("offers"), data = fresh("offers_data");
  save(lib / "Quake/id1/pak0.pak", pak("start"));
  save(lib / "Quake/hipnotic/pak0.pak", pak("hip1m1"));
  save(lib / "Packs/xatrix/pak0.pak", reckoning_pak());
  save(lib / "Quake II/baseq2/pak0.pak", pak("base1"));
  save(lib / "Quake II/mods/rogue/readme.txt", {'r'});  // named, holds no pack
  std::vector<content::Offer> offers = content::find_offers({lib.string()}, data.string());
  CHECK_MSG(offers.size() == 2, std::to_string(offers.size()));
  if (offers.size() != 2) return;
  bool hip = false, xat = false;
  for (const content::Offer& o : offers) {
    if (o.pack->folder == "hipnotic")
      hip = o.game->id == "q1" && fs::path(o.source).filename() == "Quake";
    if (o.pack->folder == "xatrix")
      xat = o.game->id == "q2" && fs::path(o.source).filename() == "xatrix";
  }
  CHECK(hip && xat);
  // Taken in: no longer offered.
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game((lib / "Quake").string(), data.string(), &r, &error), error);
  offers = content::find_offers({lib.string()}, data.string());
  CHECK(offers.size() == 1 && offers[0].pack->folder == "xatrix");
}

TEST(a_pack_folder_two_games_name_alike_is_offered_as_the_game_its_size_says) {
  // Quake's Dissolution of Eternity and Quake II's Ground Zero are both in a folder named rogue.
  // Alone (no base folder beside it), Dissolution's first pack at its release's size is offered
  // as Quake's pack, never as Quake II's.
  const fs::path lib = fresh("same_name"), data = fresh("same_name_data");
  const auto* q1 = ge::classic::content::find_profile("q1");
  const auto* dissolution = ge::classic::content::find_pack(*q1, "rogue");
  save(lib / "quake1/rogue/pak0.pak", {'P'});
  fs::resize_file(lib / "quake1/rogue/pak0.pak", dissolution->size);
  const std::vector<content::Offer> offers = content::find_offers({lib.string()}, data.string());
  CHECK_MSG(offers.size() == 1, std::to_string(offers.size()));
  if (offers.size() != 1) return;
  CHECK_MSG(offers[0].game == q1 && offers[0].pack == dissolution,
            std::string(offers[0].game->id) + " " + std::string(offers[0].pack->name));
}

TEST(a_game_taken_in_before_packs_were_known_gets_them_offered_and_taken) {
  // A base game taken in by an older build (its taken file of the first form), its packs left
  // behind in the source: offered from the source the taken file names, and taken in again.
  const fs::path src = fresh("old_take") / "Quake", data = fresh("old_take_data");
  save(src / "id1/pak0.pak", pak("start"));
  save(src / "hipnotic/pak0.pak", pak("hip1m1"));
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error), error);
  ge::test::clear_dir(data / "q1/hipnotic");
  {
    std::ifstream in(data / "q1/taken.txt");
    std::string text((std::istreambuf_iterator<char>(in)), {});
    text.replace(0, 7, "taken 1");
    std::ofstream(data / "q1/taken.txt") << text;
  }
  const std::vector<content::Offer> offers = content::find_offers({}, data.string());
  CHECK(offers.size() == 1 && offers[0].pack->folder == "hipnotic");
  content::ImportReport again;
  CHECK_MSG(content::import_game(src.string(), data.string(), &again, &error), error);
  CHECK(!again.unchanged && again.packs.size() == 1 && fs::exists(data / "q1/hipnotic/pak0.pak"));
  CHECK(content::find_offers({}, data.string()).empty());
}

TEST(only_the_games_own_packs_its_mission_packs_and_their_loose_folders_are_taken) {
  // A bundled install: a client's folder of its own packs beside the game, the multiplayer
  // folder with the client's extras, a player's packs and maps in the base folder, and a mod.
  const fs::path src = fresh("bundled"), data = fresh("bundled_data");
  save(src / "nq/id1/pak0.pak", pak("start"));
  save(src / "nq/id1/PAK1.PAK", pak("end"));
  save(src / "nq/id1/pak2.pak.bak", pak("old"));  // not a numbered pack
  save(src / "nq/id1/extras.pak", pak("extra"));  // a player's own
  save(src / "nq/id1/textures.pk3", pak("tex"));  // a client's
  save(src / "nq/id1/maps/custom.bsp", pak("custom"));
  save(src / "nq/ezquake/pak0.pk3", pak("hud"));  // a client's folder
  save(src / "nq/ezquake/textures/wall.png", {'p'});
  save(src / "nq/qw/qwprogs.dat", {'q'});
  save(src / "nq/qw/skins/base.pcx", {'s'});
  save(src / "nq/qw/maps/aerowalk.bsp", pak("aerowalk"));
  save(src / "nq/qw/frogbot.pk3", pak("bot"));
  save(src / "nq/hipnotic/pak0.pak", pak("hip1m1"));
  save(src / "nq/hipnotic/maps/extra.bsp", pak("x"));
  save(src / "nq/fortress/pak0.pak", pak("2fort"));  // a mod
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error), error);
  CHECK(r.packs.size() == 1);
  CHECK(fs::exists(data / "q1/id1/pak0.pak") && fs::exists(data / "q1/id1/pak1.pak"));
  CHECK(fs::exists(data / "q1/hipnotic/pak0.pak") && fs::exists(data / "q1/qw/skins/base.pcx"));
  CHECK(!fs::exists(data / "q1/id1/pak2.pak.bak") && !fs::exists(data / "q1/id1/extras.pak"));
  CHECK(!fs::exists(data / "q1/id1/textures.pk3") && !fs::exists(data / "q1/id1/maps"));
  CHECK(!fs::exists(data / "q1/ezquake") && !fs::exists(data / "q1/fortress"));
  CHECK(!fs::exists(data / "q1/qw/qwprogs.dat") && !fs::exists(data / "q1/qw/maps"));
  CHECK(!fs::exists(data / "q1/qw/frogbot.pk3") && !fs::exists(data / "q1/hipnotic/maps"));
  CHECK(r.copied.size() == 4);
  // Quake II keeps its movies and players' models loose; Zaero, a mod, stays behind.
  const fs::path q2 = fresh("bundled_q2"), q2data = fresh("bundled_q2_data");
  save(q2 / "Quake 2/baseq2/pak0.pak", pak("base1"));
  save(q2 / "Quake 2/baseq2/video/ntro.cin", {'c'});
  save(q2 / "Quake 2/baseq2/players/male/tris.md2", {'m'});
  save(q2 / "Quake 2/baseq2/maps/q2dm9.bsp", pak("q2dm9"));
  save(q2 / "Quake 2/xatrix/pak0.pak", pak("xswamp"));
  save(q2 / "Quake 2/xatrix/video/xin.cin", {'c'});
  save(q2 / "Quake 2/Zaero/pak0.pak", pak("zbase1"));
  CHECK_MSG(content::import_game(q2.string(), q2data.string(), &r, &error), error);
  CHECK(fs::exists(q2data / "q2/baseq2/video/ntro.cin"));
  CHECK(fs::exists(q2data / "q2/baseq2/players/male/tris.md2"));
  CHECK(fs::exists(q2data / "q2/xatrix/video/xin.cin"));
  CHECK(!fs::exists(q2data / "q2/baseq2/maps") && !fs::exists(q2data / "q2/Zaero"));
  CHECK(!fs::exists(q2data / "q2/zaero"));
}

TEST(a_pack_on_a_disc_image_or_in_a_zip_in_the_store_folders_is_offered_as_itself) {
  // Listed by seeks, never read whole: a Ground Zero disc image (its pack beside Quake II's base
  // folder) and a zip holding Scourge of Armagon's folder are offered as the files themselves; a
  // zip of an add-on that is no pack, and a small zip, are not.
  const fs::path lib = fresh("offer_files"), data = fresh("offer_files_data");
  const std::vector<uint8_t> filler(size_t(content::kOfferImageBytes), 7);
  save(lib / "discs/groundzero.iso", vfs::write_iso({{"baseq2/pak0.pak", pak("base1")},
                                                     {"rogue/pak0.pak", pak("rmine1")},
                                                     {"setup/filler.bin", filler}},
                                                    true));
  save(lib / "downloads/scourge.zip",
       vfs::write_stored_zip(
           {{"Scourge\\HIPNOTIC\\PAK0.PAK", pak("hip1m1")}, {"filler.bin", filler}}));
  save(lib / "downloads/zaero.zip",
       vfs::write_stored_zip({{"zaero/pak0.pak", pak("zbase1")}, {"filler.bin", filler}}));
  save(lib / "downloads/small.zip", vfs::write_stored_zip({{"xatrix/pak0.pak", pak("xswamp")}}));
  std::vector<content::Offer> offers = content::find_offers({lib.string()}, data.string());
  CHECK_MSG(offers.size() == 2, std::to_string(offers.size()));
  bool gz = false, hip = false;
  for (const content::Offer& o : offers) {
    gz = gz || (o.game->id == "q2" && o.pack->folder == "rogue" &&
                fs::path(o.source).filename() == "groundzero.iso");
    hip = hip || (o.game->id == "q1" && o.pack->folder == "hipnotic" &&
                  fs::path(o.source).filename() == "scourge.zip");
  }
  CHECK(gz && hip);
  // The offer taken in from the image: the pack lands beside its game and is no longer offered.
  content::ImportReport r;
  std::string error;
  CHECK_MSG(
      content::import_game((lib / "discs/groundzero.iso").string(), data.string(), &r, &error),
      error);
  CHECK(fs::exists(data / "q2/rogue/pak0.pak"));
  offers = content::find_offers({lib.string()}, data.string());
  CHECK(offers.size() == 1 && offers[0].pack->folder == "hipnotic");
}

TEST(import_takes_both_quake_packs_off_their_cd_image) {
  // The Quake packs' CD: one raw data track (its sheet beside it) holding both packs' folders in
  // upper case and no base folder; each pack lands beside Quake's base folder, the game needed.
  const fs::path src = fresh("qpacks"), data = fresh("qpacks_data");
  const Files files = {{"HIPNOTIC/PAK0.PAK", pak("hip1m1")},
                       {"ROGUE/PAK0.PAK", pak("r1m1")},
                       {"ROGUE/PROGS.DAT", {'p'}},
                       {"SETUP.EXE", {'M', 'Z'}}};
  save(src / "QPacks.BIN", vfs::raw_sectors(vfs::write_iso(files, false)));
  std::ofstream(src / "QPacks.cue") << "FILE \"QPacks.BIN\" BINARY\nTRACK 01 MODE1/2352\nINDEX 01 "
                                       "00:00:00\n";
  save(data / "q1/taken.txt", {'x'});
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game((src / "QPacks.cue").string(), data.string(), &r, &error), error);
  CHECK(!r.base && r.game != nullptr && r.game->id == "q1" && r.packs.size() == 2);
  CHECK(r.notes.size() == 1 && r.notes[0].find("Quake itself") != std::string::npos);
  CHECK(fs::exists(data / "q1/hipnotic/pak0.pak") && fs::exists(data / "q1/rogue/pak0.pak"));
  CHECK(!fs::exists(data / "q1/rogue/progs.dat") && !fs::exists(data / "q1/setup.exe"));
  // The image alone, its sheet lost: the raw sectors are read as the disc.
  const fs::path bare = fresh("qpacks_bare"), into = fresh("qpacks_bare_data");
  fs::copy_file(src / "QPacks.BIN", bare / "QPacks.BIN");
  content::ImportReport b;
  CHECK_MSG(content::import_game((bare / "QPacks.BIN").string(), into.string(), &b, &error), error);
  CHECK(b.packs.size() == 2 && fs::exists(into / "q1/rogue/pak0.pak"));
}

// Quake III Arena's install: its numbered zips are taken in under its own id (loose files are not),
// and a caller that takes only some games in is refused before anything is copied.
TEST(import_takes_a_game_of_zips_in_and_leaves_a_game_the_caller_does_not_take) {
  const fs::path src = fresh("q3"), data = fresh("q3_data");
  save(src / "Arena/baseq3/pak0.pk3", vfs::write_stored_zip({{"maps/q3dm1.bsp", {1, 2, 3}}}));
  save(src / "Arena/baseq3/pak1.pk3", vfs::write_stored_zip({{"scripts/a.shader", {4}}}));
  save(src / "Arena/baseq3/scripts/mine.shader", {'m'});
  save(src / "Arena/baseq3/q3config.cfg", {'x'});
  content::ImportReport r;
  std::string error;
  content::ImportOptions opts;
  opts.music = false;
  opts.takes = [](const content::Profile& p) { return p.id != "q3"; };
  CHECK(!content::import_game(src.string(), data.string(), &r, &error, opts));
  CHECK_MSG(error.find("Quake III Arena") != std::string::npos, error);
  CHECK(!fs::exists(data / "q3"));
  opts.takes = nullptr;
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error, opts), error);
  CHECK(r.game == content::find_profile("q3") && r.base);
  CHECK(fs::exists(data / "q3/baseq3/pak0.pk3") && fs::exists(data / "q3/baseq3/pak1.pk3"));
  CHECK(!fs::exists(data / "q3/baseq3/scripts/mine.shader"));
  CHECK(!fs::exists(data / "q3/baseq3/q3config.cfg"));  // the player's own settings stay theirs
}

TEST(a_damaged_pack_is_refused_and_the_good_one_taken_before_stays) {
  const fs::path src = fresh("cut"), data = fresh("cut_data");
  const std::vector<uint8_t> whole = vfs::write_stored_zip({{"maps/q3dm1.bsp", {1, 2, 3}}});
  save(src / "baseq3/pak0.pk3", whole);
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error), error);
  save(src / "baseq3/pak0.pk3", {whole.begin(), whole.begin() + 20});
  CHECK(!content::import_game(src.string(), data.string(), &r, &error));
  CHECK_MSG(error.find("pak0.pk3 is damaged") != std::string::npos, error);
  std::error_code ec;
  CHECK(fs::file_size(data / "q3/baseq3/pak0.pk3", ec) == whole.size());
  save(src / "baseq3/pak0.pk3", whole);
  CHECK(content::import_game(src.string(), data.string(), &r, &error));
}

TEST(import_takes_every_pack_of_a_game_whose_programs_each_have_their_own) {
  const fs::path src = fresh("rtcw"), data = fresh("rtcw_data");
  const std::vector<uint8_t> zip = vfs::write_stored_zip({{"maps/a.bsp", {1, 2, 3}}});
  for (const char* name : {"pak0.pk3", "sp_pak1.pk3", "SP_PAK2.PK3", "mp_pak0.pk3", "mp_pak5.pk3",
                           "mp_bin.pk3", "sp_pak.pk3", "sp_pak1b.pk3", "my_pak1.pk3"})
    save(src / "Wolf/Main" / name, zip);
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error), error);
  CHECK(r.game == content::find_profile("rtcw") && r.base);
  const fs::path main = data / "rtcw/main";
  for (const char* name : {"pak0.pk3", "sp_pak1.pk3", "sp_pak2.pk3", "mp_pak0.pk3", "mp_pak5.pk3",
                           "mp_bin.pk3"})  // the last by its release's name: it has no number
    CHECK_MSG(fs::exists(main / name), name);
  // Archives that are no pack of the game's stay behind.
  for (const char* name : {"sp_pak.pk3", "sp_pak1b.pk3", "my_pak1.pk3"})
    CHECK_MSG(!fs::exists(main / name), name);
  CHECK(content::import_game(src.string(), data.string(), &r, &error) && r.unchanged);
  // Taken in by a program that knew only the first pack: the same source is taken in again.
  std::ifstream in(data / "rtcw/taken.txt");
  std::string text((std::istreambuf_iterator<char>(in)), {});
  in.close();
  const size_t at = text.find("stems ");
  CHECK(at != std::string::npos);
  if (at == std::string::npos) return;
  text.erase(at, text.find('\n', at) + 1 - at);
  std::ofstream(data / "rtcw/taken.txt") << text;
  CHECK(content::import_game(src.string(), data.string(), &r, &error) && !r.unchanged);
}

TEST(import_takes_the_loose_files_a_games_row_names) {
  const fs::path src = fresh("loose"), data = fresh("loose_data");
  const std::vector<uint8_t> zip = vfs::write_stored_zip({{"maps/a.bsp", {1, 2, 3}}});
  const std::vector<uint8_t> words = {'h', 'e', 'j'};
  save(src / "Wolf/Main/pak0.pk3", zip);
  save(src / "Wolf/Main/Scripts/Translation.cfg", words);
  save(src / "Wolf/Main/scripts/mine.shader", {'x'});       // the player's own
  save(src / "Wolf/other/scripts/translation.cfg", {'y'});  // a mod's
  save(src / "Wolf/Main/wolfconfig.cfg", {'z'});
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error), error);
  const fs::path game = data / "rtcw", kept = game / "main/scripts/translation.cfg";
  CHECK(r.copied.size() == 2 && r.copied[0] == "main/pak0.pk3" &&
        r.copied[1] == "main/scripts/translation.cfg");
  CHECK(fs::exists(kept) && fs::file_size(kept) == words.size());
  CHECK(!fs::exists(game / "main/scripts/mine.shader") && !fs::exists(game / "other"));
  CHECK(!fs::exists(game / "main/wolfconfig.cfg"));
  CHECK(content::import_game(src.string(), data.string(), &r, &error) && r.unchanged);
  CHECK(content::take_missed_files(game.string()).empty());

  // Taken in by a program that left it behind: no `loose` line, no file.
  const auto as_before = [&] {
    std::ifstream in(game / "taken.txt");
    std::string text;
    for (std::string line; std::getline(in, line);)
      if (!line.starts_with("loose ") && line.find("translation") == std::string::npos)
        text += line + "\n";
    in.close();
    std::ofstream(game / "taken.txt") << text;
    fs::remove(kept);
  };
  // The source pointed at again is taken in again.
  as_before();
  CHECK(content::import_game(src.string(), data.string(), &r, &error) && !r.unchanged);
  CHECK(r.copied.size() == 1 && r.same.size() == 1 && fs::exists(kept));
  // The copy opened picks the file up from where it was taken, once.
  as_before();
  const std::vector<std::string> got = content::take_missed_files(game.string());
  CHECK(got.size() == 1 && got[0] == "main/scripts/translation.cfg" && fs::exists(kept));
  CHECK(content::take_missed_files(game.string()).empty());
  CHECK(content::import_game(src.string(), data.string(), &r, &error) && r.unchanged);
  // With the source gone the copy is left as it is, to be asked again.
  as_before();
  fs::rename(src, src.string() + "_away");
  CHECK(content::take_missed_files(game.string()).empty() && !fs::exists(kept));
  fs::rename(src.string() + "_away", src);
  CHECK(content::take_missed_files(game.string()).size() == 1);
}

TEST(import_brings_a_pack_without_a_number_into_a_copy_made_before_it_was_known) {
  const fs::path src = fresh("named"), data = fresh("named_data");
  const std::vector<uint8_t> zip = vfs::write_stored_zip({{"maps/a.bsp", {1, 2, 3}}});
  save(src / "Wolf/Main/pak0.pk3", zip);
  save(src / "Wolf/Main/MP_BIN.pk3", zip);
  save(src / "Wolf/Main/zz_mine.pk3", zip);     // the player's own
  save(src / "Wolf/other/mp_bin.pk3", {1, 2});  // a mod's
  content::ImportReport r;
  std::string error;
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error), error);
  const fs::path game = data / "rtcw", bin = game / "main/mp_bin.pk3";
  CHECK(fs::exists(bin) && content::take_missed_files(game.string()).empty());
  const auto as_before = [&] {  // taken in by a program that left it behind
    std::ifstream in(game / "taken.txt");
    std::string text;
    for (std::string line; std::getline(in, line);)
      if (line.find("mp_bin") == std::string::npos) text += line + "\n";
    in.close();
    std::ofstream(game / "taken.txt") << text;
    fs::remove(bin);
  };
  as_before();
  const std::vector<std::string> got = content::take_missed_files(game.string());
  CHECK(got.size() == 1 && got[0] == "main/mp_bin.pk3" && fs::file_size(bin) == zip.size());
  CHECK(content::take_missed_files(game.string()).empty());
  CHECK(content::import_game(src.string(), data.string(), &r, &error) && r.unchanged);
  as_before();  // the source pointed at again
  CHECK(content::import_game(src.string(), data.string(), &r, &error) && !r.unchanged);
  CHECK(r.copied.size() == 1 && r.copied[0] == "main/mp_bin.pk3");
  CHECK(!fs::exists(game / "main/zz_mine.pk3"));
}

TEST(import_takes_quake_iiis_team_arena_in_beside_it) {
  // Quake III Arena's mission pack: a folder of zips beside `baseq3`, its first `pak0.pk3`.
  const fs::path src = fresh("q3ta"), data = fresh("q3ta_data");
  save(src / "Arena/baseq3/pak0.pk3", vfs::write_stored_zip({{"maps/q3dm1.bsp", {1, 2, 3}}}));
  save(src / "Arena/missionpack/pak0.pk3", vfs::write_stored_zip({{"maps/mpteam1.bsp", {4}}}));
  save(src / "Arena/missionpack/pak1.pk3", vfs::write_stored_zip({{"vm/ui.qvm", {5}}}));
  save(src / "Arena/missionpack/q3config.cfg", {'x'});
  content::ImportReport r;
  std::string error;
  content::ImportOptions opts;
  opts.music = false;
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error, opts), error);
  CHECK(r.game == content::find_profile("q3") && r.base && r.packs.size() == 1);
  CHECK(r.packs[0]->name == "Team Arena" && r.packs[0]->folder == "missionpack");
  CHECK(fs::exists(data / "q3/missionpack/pak0.pk3") &&
        fs::exists(data / "q3/missionpack/pak1.pk3"));
  CHECK(!fs::exists(data / "q3/missionpack/q3config.cfg"));
}

// The player's own data folder for a game (`ImportOptions::place`): the copy goes there, not under
// the data root, and a folder that is not there refuses the game with the words it gives.
TEST(import_puts_a_game_in_the_folder_the_player_chose) {
  const fs::path src = fresh("placed"), data = fresh("placed_data"), own = fresh("placed_own");
  save(src / "Game/id1/pak0.pak", pak("start"));
  content::ImportReport r;
  std::string error;
  content::ImportOptions opts;
  opts.place = [&](const auto&, std::string*) { return own.string(); };
  CHECK_MSG(content::import_game(src.string(), data.string(), &r, &error, opts), error);
  CHECK(fs::exists(own / "id1/pak0.pak") && !fs::exists(data / "q1"));
  opts.place = [](const auto&, std::string* why) {
    *why = "its drive is out";
    return std::string();
  };
  CHECK(!content::import_game(src.string(), data.string(), &r, &error, opts));
  CHECK(error.find("its drive is out") != std::string::npos);
  CHECK(!fs::exists(data / "q1"));
}
