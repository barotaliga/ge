// A FILM AND ITS FILES (docs/movies.md § One file to pass on): the .ges as it is written, with its
// voices, music, models and recordings beside it in its folder, or all of it in one .gesz, a plain
// zip with the .ges at its root. Both are read the same way. What a film names and does not bring
// is the game's own (`own_files`), which a pack leaves out: whoever plays it has the game.
//
// A pack begins with a list of its files and their checksums (pack_list.hpp), which `check` holds
// it to; the list names the game's own files the film was made with too, which `differing` holds
// the player's to.
//
// A file in a pack is named under the pack only: a name that climbs out of it is refused.
//
// ge:summary A film opened from a .ges or a .gesz, its files read, and the .gesz packed
// ge:keywords movie pack gesz ges zip archive film-files open_film pack_film voices models share
// ge:keywords checksum damaged missing made-with check differing kept_as
// ge:skill movie vfs
// ge:test tests/movie_pack_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "movie/look.hpp"
#include "movie/pack_list.hpp"
#include "movie/script.hpp"
#include "vfs/zip.hpp"

namespace ge::movie {

inline constexpr std::string_view kScriptEnding = ".ges";
inline constexpr std::string_view kPackEnding = ".gesz";

// What a pack's own list found wrong with it.
struct PackCheck {
  bool listed = false;  // false: packed before packs had a list, or not a pack; nothing is known
  std::vector<std::string> damaged, missing;
  bool whole() const { return damaged.empty() && missing.empty(); }
};

class FilmFiles {
 public:
  bool open(const std::filesystem::path& file, std::string& error);
  // A pack already in memory (one a page fetched), `name` the film's. `changed` is never true.
  bool open(std::string name, std::vector<uint8_t> pack, std::string& error);

  const std::string& text() const { return text_; }  // the .ges
  const std::string& name() const { return name_; }  // its name without the ending
  bool packed() const { return !bytes_.empty(); }
  std::span<const uint8_t> pack() const { return bytes_; }  // the .gesz; empty for a .ges
  // The name `file` is kept under: itself, or a sound of the same name with another ending (the
  // film says `theme.wav`, theme.flac is there); "" when there is neither.
  std::string kept_as(std::string_view file) const;
  bool has(std::string_view file) const { return !kept_as(file).empty(); }
  bool read(const std::string& file, std::vector<uint8_t>& out) const;
  // The path a file of the film can be opened at; "" in a pack, or when it is not the film's.
  std::filesystem::path path(std::string_view file) const;
  // Every file of the pack held to its list. Reads them all: once, as a film is opened to play.
  PackCheck check() const;
  // The game's own files that are not as they were where the film was packed; `read` reads the
  // player's. One the player has not got is not named here: the film says so itself.
  std::vector<std::string> differing(const ReadFile& read) const;
  // Read the .ges again when it was saved since; true when its words changed.
  bool changed();

 private:
  bool holds(std::string_view file) const;  // under this very name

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
// the film's brings that folder, where its pictures are. A WAV is packed as the FLAC of the same
// name when that is smaller: the same samples, and the film finds it by the name it says.
//
// `game` reads a file of the game's, for the checksums of what the film was made with: those it
// names and has not beside it, and `also` (its maps). Null: none are noted.
bool pack_film(const std::filesystem::path& ges, const std::filesystem::path& out, Packed& packed,
               std::string& error, const ReadFile& game = {},
               const std::vector<std::string>& also = {});

}  // namespace ge::movie
