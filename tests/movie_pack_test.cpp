// A film's files (engine/movie/pack.hpp).
//
// ge:summary Tests: a film and its files packed as one .gesz, read back; a climbing name refused
// ge:keywords test movie gesz pack zip traversal reload
// ge:skill movie vfs testing
// ge:test tests/movie_pack_test.cpp
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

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
