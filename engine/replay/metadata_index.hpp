// DEMOS READ INTO METADATA (metadata.hpp): one file by the games' readers, and a folder with all
// below it into an index that is quick to bring up to date.
//
// A `DemoReader` is a game's half: which files are its own, and what one says. A reader fills what
// the recording tells and says in `sources` what it worked out or guessed; the file's own facts
// (name, size, hashes, time) are filled here, for every game alike.
//
// `index_folder` keeps an entry of the index before as it is while the file's size and time are the
// same and the same program made it. A file's own metadata file (`<name>.json` beside it) is taken
// in place of reading the demo when it is about these very bytes: a person's corrections stay.
//
// ge:summary Demos read into metadata by the games' readers, a folder's index brought up to date
// ge:keywords demo-metadata demo-index folder sub-folders incremental archive zip sidecar
// ge:keywords demo-reader read_demo index_folder metadata_beside sha256 problems parser
// ge:skill replay
// ge:test tests/replay_metadata_index_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "replay/metadata.hpp"

namespace ge::replay::metadata {

inline constexpr std::string_view kIndexName = "demos.json";

struct DemoReader {
  // Its files' endings, each with its dot (".mvd").
  std::span<const std::string_view> endings;
  // Whether this file (unpacked) is one of its own. The name is the file's own, for a format whose
  // bytes do not tell it from another.
  bool (*mine)(std::span<const uint8_t> file, std::string_view name) = nullptr;
  // False with a line saying why when it could not be read to its end; what was read stays in
  // `out`.
  bool (*read)(std::span<const uint8_t> file, std::string_view name, Demo& out,
               std::string& error) = nullptr;
  // `demo` put into the bytes of one of its own demos, in place of the description it had
  // (metadata_block.hpp's `write_block` where the format allows it). Null: its demos hold none.
  // False with a line saying why; what is in `file` then is not used.
  bool (*embed)(std::vector<uint8_t>& file, std::string_view name, const Demo& demo,
                std::string& error) = nullptr;
};

enum class Told : uint8_t {
  read,     // every word of it
  problem,  // in part or not at all: `Demo::problems` says why
  unknown,  // no reader's file
};

// A demo's bytes as they lie in a file called `name`, packed or not.
Told read_demo(std::vector<uint8_t> bytes, std::string_view name,
               std::span<const DemoReader> readers, Demo& out);

struct IndexAsk {
  std::filesystem::path folder;
  std::span<const DemoReader> readers;
  Generator program;      // who makes it; another version reads every demo again
  bool summary = false;   // without the statistics
  bool again = false;     // read every demo, whatever the index before says
  bool own_files = true;  // take the metadata files beside the demos
  // A `.ged` told by its own description, off its end alone: such an entry has no `sha256`.
  bool quick = false;
  size_t threads = 0;  // 0: the machine's
  int64_t now_s = 0;   // written as `generated`; 0: left out
  // Called now and then with the files done and all there are; false ends the work.
  std::function<bool(size_t done, size_t of)> progress;
};

struct IndexTally {
  size_t kept = 0, read = 0, beside = 0, problems = 0, gone = 0;
  size_t passed_over = 0;  // files with a demo's ending that are no game's here
};

// `before`: the folder's index as it was, or null. False: the folder could not be opened, or
// `progress` ended it.
bool index_folder(const IndexAsk& ask, const Metadata* before, Metadata& out, IndexTally& tally,
                  std::string& error);

// The metadata file beside a demo: `duel.mvd` has `duel.mvd.json`.
std::filesystem::path metadata_beside(const std::filesystem::path& demo);

}  // namespace ge::replay::metadata
