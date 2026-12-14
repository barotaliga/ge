// WHERE A TV NODE FINDS RECORDINGS ON THE WEB (docs/tv.md § Recordings from the web), and what is
// known of each one before any of its bytes are downloaded.
//
//   - An ADDRESS (`read_web_source`) names one of three kinds of site (the doc lists their
//     spellings). Reading it yields three URLs: the prefix for downloads, the index to ask first,
//     and a page for people.
//   - A file counts as a RECORDING when its extension is in the game's list (`RecordingKinds`). It
//   is
//     downloaded alone, or cut from a zip or a game-specific bundle by byte range.
//   - Every recording has an ID on the node: a hub supplies a content hash (verified on arrival);
//     otherwise `stable_id` hashes the address text with the file's location, which never changes
//     between runs and so keeps links stable.
//
// Indexing lives in web_index.hpp, downloading in web_download.hpp, the node side in
// web_store.hpp.
//
// ge:summary Web addresses a TV node takes recordings from (archive item, git repository, hub),
// ge:summary which files count as recordings, their ids, game-specific bundles
// ge:keywords tv web-recordings remote archive github hub-archive extension id sha256 bundle
// ge:keywords read_web_source stable_id
// ge:skill net
// ge:test tests/tv_web_source_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "vfs/zip.hpp"

namespace ge::tv {

// A member of a game-specific bundle as the game's table reader reports it. `aux` and `check` are
// opaque values handed back to the game when the member is extracted.
struct BundleMember {
  std::string name;
  bool file{true};  // false for members that hold no data (folders, markers)
  uint64_t at{0};   // byte offset of the stored data inside the bundle
  uint64_t packed{0};
  uint64_t size{0};
  uint64_t aux{0};
  uint32_t check{0};
};

// A bundle format a particular game uses, with its three callbacks.
struct BundleFormat {
  std::string ending;        // extension, lower case, without the dot
  bool opened_whole{false};  // the game's player can run the whole bundle directly
  // Given the bundle's leading 12 bytes, reports the table offset and member count.
  std::function<bool(std::span<const uint8_t> head, uint64_t& dir_at, uint32_t& count,
                     std::string& why)>
      head;
  // Parses the table (its offset through end of file) into members.
  std::function<bool(std::span<const uint8_t> dir, uint32_t count, std::vector<BundleMember>& out,
                     std::string& why)>
      directory;
  // Turns one member's stored bytes back into the original file.
  std::function<bool(std::span<const uint8_t> packed, const BundleMember& e,
                     std::vector<uint8_t>& out, std::string& why)>
      unpack;
};

// Per-game input: recording extensions and bundle formats.
struct RecordingKinds {
  std::vector<std::string> endings;  // e.g. "dem", "mvd"; lower case without dots
  std::vector<BundleFormat> packed;
};

enum class Carrier : uint8_t { whole, zip, game };

// One indexed recording; nothing is downloaded until some viewer asks for it.
struct WebRecording {
  std::string key;
  bool checked{false};  // `key` is a content hash that the download must match
  std::string url;
  std::string path;  // location; members of a bundle read "<bundle>/<member>"
  Carrier pack{Carrier::whole};
  int64_t from{0}, to{-1};  // inclusive byte span to request; to < 0 asks for all of it
  uint64_t bytes{0};        // size once extracted
  vfs::ZipEntry zip;        // zip members: method, crc, sizes; `data` holds the header offset
  BundleMember entry;       // game bundles: the member
  int kind{-1};             // game bundles: which format in `RecordingKinds::packed`
};

// Lower-cased extension of the final path segment; empty when it has none.
std::string file_extension(std::string_view name);
bool is_recording(const RecordingKinds& kinds, std::string_view name);
// Index of the bundle format matching the extension, or -1.
int bundle_format_of(const RecordingKinds& kinds, std::string_view name);
// A stable id derived from address text and location.
std::string stable_id(std::string_view source_name, std::string_view path);

enum class WebKind : uint8_t { archive, github, hub };

struct WebSource {
  std::string name;  // the operator's text, unchanged
  WebKind kind{WebKind::archive};
  std::string files;             // download prefix; append the URL-escaped location
  std::string listing;           // index URL; hubs append a page number
  std::string page;              // human-facing page
  std::string item;              // archive identifier, "owner/repo", or hub host name
  std::string path;              // sub-path to restrict to (empty means everything)
  std::string owner, repo, ref;  // github
};

// Parses an address; returns false for anything that matches no form.
bool read_web_source(std::string_view text, WebSource& out);

}  // namespace ge::tv
