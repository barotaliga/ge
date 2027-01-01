// A FILM AND ITS FILES (docs/movies.md § One file to pass on): the .ges as it is written, with its
// voices, music, models and recordings beside it in its folder, or all of it in one .gesz, a plain
// zip with the .ges at its root. Both are read the same way. What a film names and does not bring
// is the game's own (`own_files`), which a pack leaves out: whoever plays it has the game.
//
// A file in a pack is named under the pack only: a name that climbs out of it is refused.
//
// ge:summary A film opened from a .ges or a .gesz, its files read, and the .gesz packed
// ge:keywords movie pack gesz ges zip archive film-files open_film pack_film voices models share
// ge:skill movie vfs
// ge:test tests/movie_pack_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "movie/script.hpp"
#include "vfs/zip.hpp"

namespace ge::movie {

inline constexpr std::string_view kScriptEnding = ".ges";
inline constexpr std::string_view kPackEnding = ".gesz";

class FilmFiles {
 public:
  bool open(const std::filesystem::path& file, std::string& error);
  // A pack already in memory (one a page fetched), `name` the film's. `changed` is never true.
  bool open(std::string name, std::vector<uint8_t> pack, std::string& error);

  const std::string& text() const { return text_; }  // the .ges
  const std::string& name() const { return name_; }  // its name without the ending
  bool packed() const { return !bytes_.empty(); }
  std::span<const uint8_t> pack() const { return bytes_; }  // the .gesz; empty for a .ges
  bool has(std::string_view file) const;
  bool read(const std::string& file, std::vector<uint8_t>& out) const;
  // The path a file of the film can be opened at; "" in a pack, or when it is not the film's.
  std::filesystem::path path(std::string_view file) const;
  // Read the .ges again when it was saved since; true when its words changed.
  bool changed();

 private:
  std::filesystem::path file_, folder_;
  std::filesystem::file_time_type saved_{};
  std::string text_, name_;
  std::vector<uint8_t> bytes_;  // a pack's
  vfs::Zip zip_;
};

// Every file a film names, each once, in its order: configs, fonts, pictures, recordings, models,
// skins, voices, sounds, music.
std::vector<std::string> files_of(const Script& script);

struct Packed {
  std::vector<std::string> files;      // in the pack
  std::vector<std::string> own_files;  // named, not beside the film: the game's
  uint64_t bytes = 0;
};
// The film at `ges` with every file of its own as the one file `out`. A model in a folder below
// the film's brings that folder, where its pictures are.
bool pack_film(const std::filesystem::path& ges, const std::filesystem::path& out, Packed& packed,
               std::string& error);

}  // namespace ge::movie
