// A film's files (engine/movie/pack.hpp).
//
// ge:summary Tests: a film and its files packed as one .gesz, read back, held to its checksums;
// ge:summary a climbing name refused
// ge:keywords test movie gesz pack zip traversal reload
// ge:skill movie vfs testing
// ge:test tests/movie_pack_test.cpp
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "audio/wav.hpp"
#include "check.hpp"
#include "movie/pack.hpp"

namespace mv = ge::movie;
namespace fs = std::filesystem;

namespace {

fs::path folder() {
  const fs::path p = fs::temp_directory_path() / "ge_movie_pack_test";
  fs::remove_all(p);
  fs::create_directories(p / "rook");
  return p;
}
void put(const fs::path& p, const std::string& text) { std::ofstream(p, std::ios::binary) << text; }
std::string text_of(const mv::FilmFiles& f, const std::string& name) {
  std::vector<uint8_t> b;
  return f.read(name, b) ? std::string(b.begin(), b.end()) : "(none)";
}

constexpr const char* kFilm =
    "movie \"x\"\nmap hall\nactor r model rook/rook.glb at 0 0 0\nactor k model progs/player.mdl "
    "at 9 9 9\n"
    "map hall\ncamera c at 9 9 9\nscene \"s\"\n  cut to c\n  music theme.flac\n"
    "  r says \"Hm.\" voice hm.wav\n";

}  // namespace

TEST(packed_and_read_back) {
  const fs::path at = folder();
  put(at / "night.ges", kFilm);
  put(at / "theme.flac", "music"), put(at / "hm.wav", "voice"), put(at / "notes.txt", "mine");
  put(at / "rook/rook.glb", "model"), put(at / "rook/skin.png", "skin");
  mv::Packed p;
  std::string error;
  CHECK(mv::pack_film(at / "night.ges", at / "night.gesz", p, error));
  CHECK(p.files.size() == 5);  // the film, its model with the skin beside it, music, voice
  CHECK(p.own_files.size() == 1 && p.own_files[0] == "progs/player.mdl");
  fs::copy_file(at / "night.gesz", at / "rook/moved.gesz");
  mv::FilmFiles f;
  CHECK(f.open(at / "rook/moved.gesz", error) && f.packed());
  CHECK(f.text() == kFilm);
  CHECK(text_of(f, "theme.flac") == "music" && text_of(f, "rook/skin.png") == "skin");
  CHECK(!f.has("notes.txt") && !f.has("../theme.flac"));
  CHECK(!mv::pack_film(at / "night.gesz", at / "again.gesz", p, error));
  fs::remove_all(at);
}

TEST(a_pack_held_to_its_list) {
  const fs::path at = folder();
  put(at / "night.ges", kFilm);
  put(at / "theme.flac", "music of the night"), put(at / "hm.wav", "voice");
  std::string map = "the map", error;
  const mv::ReadFile game = [&](const std::string& f, std::vector<uint8_t>& out) {
    if (f != "maps/hall.bsp") return false;
    out.assign(map.begin(), map.end());
    return true;
  };
  mv::Packed p;
  CHECK(mv::pack_film(at / "night.ges", at / "a.gesz", p, error, game, {"maps/hall.bsp"}));
  mv::FilmFiles f;
  CHECK(f.open(at / "a.gesz", error) && f.check().listed && f.check().whole());
  CHECK(f.differing(game).empty());
  map = "the map, built again";
  CHECK(f.differing(game) == std::vector<std::string>{"maps/hall.bsp"});
  CHECK(f.differing([](const std::string&, std::vector<uint8_t>&) { return false; }).empty());
  mv::PackList list;
  CHECK(mv::read_pack_list(text_of(f, "files.sha256"), list));
  CHECK(list.files.size() == 3 && list.files[0].name == "night.ges" && list.own.size() == 1);

  // One byte of the music gone wrong on the way, and a voice taken out of the pack.
  std::string bytes;
  {  // closed before the folder goes: Windows removes no open file
    std::ifstream in(at / "a.gesz", std::ios::binary);
    bytes.assign(std::istreambuf_iterator<char>(in), {});
  }
  bytes[bytes.find("music of the night")] = 'M';
  put(at / "b.gesz", bytes);
  CHECK(f.open(at / "b.gesz", error));
  CHECK(f.check().damaged == std::vector<std::string>{"theme.flac"} && f.check().missing.empty());
  const auto raw = [](const std::string& s) { return std::vector<uint8_t>(s.begin(), s.end()); };
  const std::vector<uint8_t> zip =
      ge::vfs::write_stored_zip({{"files.sha256", raw(mv::write_pack_list(list))},
                                 {"night.ges", raw(kFilm)},
                                 {"theme.flac", raw("another tune")}});
  put(at / "c.gesz", std::string(zip.begin(), zip.end()));
  CHECK(f.open(at / "c.gesz", error));
  CHECK(f.check().damaged == std::vector<std::string>{"theme.flac"});
  CHECK(f.check().missing == std::vector<std::string>{"hm.wav"});
  // Packed before packs had a list: it plays, and nothing is claimed.
  const std::vector<uint8_t> old = ge::vfs::write_stored_zip({{"night.ges", raw(kFilm)}});
  put(at / "d.gesz", std::string(old.begin(), old.end()));
  CHECK(f.open(at / "d.gesz", error) && !f.check().listed && f.check().whole());
  CHECK(!mv::read_pack_list("something else\n", list));
  CHECK(!mv::read_pack_list("# ge-film 1\nabc  x\n", list));
  fs::remove_all(at);
}

// The film says `theme.flac` and `hm.wav`; the player has other kinds of both.
TEST(a_sound_by_its_name_with_another_ending_and_a_wav_packed_smaller) {
  const fs::path at = folder();
  put(at / "night.ges", kFilm), put(at / "theme.ogg", "tune");
  const std::vector<uint8_t> voice = ge::audio::wav_bytes(std::vector<float>(4800), 1, 48000);
  put(at / "hm.wav", std::string(voice.begin(), voice.end()));
  mv::Packed p;
  mv::FilmFiles f;
  std::string error;
  CHECK(f.open(at / "night.ges", error) && f.has("theme.flac"));
  CHECK(f.path("theme.flac") == at / "theme.ogg");
  CHECK(mv::pack_film(at / "night.ges", at / "a.gesz", p, error));
  CHECK(f.open(at / "a.gesz", error) && f.check().whole() && f.check().listed);
  CHECK(text_of(f, "theme.flac") == "tune" && f.kept_as("hm.wav") == "hm.flac");
  CHECK(text_of(f, "hm.wav").starts_with("fLaC") && p.bytes < 2000);
  fs::remove_all(at);
}

TEST(beside_the_film_and_not_above_it) {
  const fs::path at = folder();
  put(at / "secret.txt", "no"), put(at / "rook/a.ges", "movie \"a\"\n"),
      put(at / "rook/b.wav", "b");
  mv::FilmFiles f;
  std::string error;
  CHECK(f.open(at / "rook/a.ges", error) && !f.packed());
  CHECK(text_of(f, "b.wav") == "b" && text_of(f, "../secret.txt") == "(none)");
  CHECK(f.path("b.wav") == at / "rook" / "b.wav" && f.path("c.wav").empty());
  CHECK(!f.changed());
  put(at / "rook/a.ges", "movie \"b\"\n");
  fs::last_write_time(at / "rook/a.ges",
                      fs::file_time_type::clock::now() + std::chrono::seconds(5));
  CHECK(f.changed() && f.text() == "movie \"b\"\n" && !f.changed());
  CHECK(!f.open(at / "gone.ges", error) && !error.empty());
  fs::remove_all(at);
}
