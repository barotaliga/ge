// What the finder's files share (find_games.hpp is the API): the sources packs are read from, and
// the steps one search goes through.
//
// ge:summary The game finder's internal steps: sources, packs told apart, checked, weighed
// ge:keywords find-games internal source open_source identify check_pack weigh_game
// ge:skill classic
// ge:test tests/classic_content_find_games_test.cpp
#pragma once

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/find_games.hpp"
#include "vfs/bytes_at.hpp"

namespace ge::classic::content::detail::find {

// Archives and images as trees (import.hpp `open_tree`), the last one kept open: a zip is held in
// memory whole.
class Sources {
 public:
  std::shared_ptr<Tree> open(const std::string& source, std::string* error);
  // The pack's bytes by place: seeks in a file on disk; anything else is unpacked and held by the
  // answer. An empty answer: `*error`.
  vfs::BytesAt bytes(const DataFile& f, std::string* error);

 private:
  std::string last_;
  std::shared_ptr<Tree> tree_;
};

// A pack by the place it was found in, before it is known what it is.
struct RawPack {
  DataFile file;
  std::string dir;     // its folder: on disk, or "<source>" + '\n' + the folder inside
  std::string name;    // as called there, lower case
  bool reads = false;  // its directory was read
};

// What the walk brought back.
struct Walked {
  std::vector<RawPack> packs;
  std::vector<std::string> programs;            // folders holding a mod's program
  std::map<std::string, std::string> releases;  // folder on disk: the re-release its words tell of
};
Walked walk(const std::vector<std::string>& roots, const FindOptions& opts, FindReport* report);

// Whether `name` (lower case) is a numbered pack of `p` ("pak0.pak", "sp_pak1.pk3").
bool numbered(const Profile& p, std::string_view name);

// `raw`'s size and directory read: `known`, `parts`, `maps`, `reads`, and `problem` when it cannot
// be read. With `quick` a pack inside an archive goes by its size and name alone.
void identify(RawPack* raw, Sources* sources, bool quick);
// The bytes of `f` checked: `state`, `problem`, `bad`.
void check_pack(DataFile* f, Sources* sources);

// `g`'s edition, release words, what it is missing and notes, from its files.
void weigh(FoundGame* g, const std::string& re_release);

std::string folder_words(const std::string& dir);  // a RawPack's `dir` for people
std::string dir_source(const std::string& dir);    // its source on disk
std::string dir_inside(const std::string& dir);    // its folder in an archive, "" on disk

}  // namespace ge::classic::content::detail::find
