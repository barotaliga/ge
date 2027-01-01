// WHAT A PACKED FILM HOLDS, WITH A CHECKSUM EACH (docs/movies.md § One file to pass on): the file
// `files.sha256` a .gesz begins with. It is the plain text every checksum tool writes and reads, so
// `sha256sum -c files.sha256` holds an unpacked film to it too:
//
//   # ge-film 1
//   <sha256>  night.ges                    a file of the pack
//   # own <sha256>  maps/dm3.bsp           the game's own file the film was made with, not in it
//
// A line that starts with # and is not known is passed over, so the list can grow.
//
// ge:summary A .gesz's list of its files with a SHA-256 each, and the game's files it was made with
// ge:keywords movie gesz checksum sha256 files.sha256 pack-list damaged missing integrity own-files
// ge:skill movie vfs
// ge:test tests/movie_pack_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace ge::movie {

inline constexpr std::string_view kPackList = "files.sha256";

struct PackList {
  struct File {
    std::string sha, name;  // 64 lower-case hex digits; the name as the film writes it
  };
  std::vector<File> files;  // in the pack, the list itself not among them
  std::vector<File> own;    // the game's own, as they were where the film was packed
};

std::string write_pack_list(const PackList& list);
// False when `text` is not such a list, or a line of it is broken.
bool read_pack_list(std::string_view text, PackList& out);

}  // namespace ge::movie
