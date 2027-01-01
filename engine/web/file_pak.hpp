// THE FILES A BROWSER LACKS, AS PAKS (docs/hub.md § Files in paks): a page that holds part of a
// pack's files (web/file_list.hpp) asks for the rest in a few paks made for it, never one by one. A
// map's finer pictures are hundreds of files: asked for alone they are hundreds of requests in a
// few seconds, slow on a long line and what a web server's guard takes for a program emptying the
// site.
//
//   GET /content/pak?f=<sha256>,<sha256>,...   a pak (vfs/pak.hpp) of exactly those files, in order
//
// An entry is named by the first half of its file's hash (`pak_name`: a pak's names end at 55
// characters) and holds the file as it goes out alone: plain or one zstd frame, locked under its
// own key on a hub that locks (web/lock.hpp). So the page opens, checks and keeps each file as its
// own
// (`file_url`), and a file two maps share is fetched once.
//
// A PART ENDS at kPakFiles files or kPakBytes of plain bytes, in the list's order; a bigger file is
// a part alone. The same words on every platform: the hub writes what the page reads.
//
// ge:summary The files a browser lacks asked for as paks made for it: the URL, the parts, the split
// ge:keywords web hub pak parts bundle fewer-requests pak_asks pak_url
// ge:keywords pak_hashes split_pak pak_name
// ge:keywords crawler rate-limit request-count content-pak
// ge:skill net
// ge:test tests/web_file_pak_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "web/file_list.hpp"

namespace ge::web {

inline constexpr std::string_view kPakPath = "/content/pak";
inline constexpr size_t kPakFiles = 50;             // the hashes fit any web server's request line
inline constexpr uint64_t kPakBytes = 12ull << 20;  // plain, in a part of more than one file

struct PakAsk {
  std::string url;
  std::vector<std::string> shas;
  std::vector<size_t> files;  // each one's place in what was asked for
};

// `which` of `files` (places in it) in parts, in order.
std::vector<PakAsk> pak_asks(const std::vector<ListedFile>& files,
                             const std::vector<size_t>& which);
std::string pak_url(const std::vector<std::string>& shas);
// The hashes in the URL's `f`; false when one is none, or there are none or more than kPakFiles.
bool pak_hashes(std::string_view f, std::vector<std::string>& out);
std::string pak_name(std::string_view sha);
// The files of a pak that came for `shas`, as views into it; false when it is not theirs.
bool split_pak(std::span<const uint8_t> pak, const std::vector<std::string>& shas,
               std::vector<std::span<const uint8_t>>& out, std::string& error);

}  // namespace ge::web
