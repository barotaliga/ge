// The list of a packed film's files (pack_list.hpp).
//
// ge:summary files.sha256 written and read, one checksum and name a line
// ge:keywords movie gesz pack-list checksum sha256
// ge:skill movie vfs
// ge:test tests/movie_pack_test.cpp
#include "movie/pack_list.hpp"

#include <algorithm>

namespace ge::movie {
namespace {

constexpr std::string_view kHead = "# ge-film 1", kOwn = "# own ";
constexpr size_t kHex = 64;

bool read_line(std::string_view line, PackList::File& f) {
  if (line.size() < kHex + 3 || line.substr(kHex, 2) != "  ") return false;
  f.sha = line.substr(0, kHex);
  f.name = line.substr(kHex + 2);
  return f.sha.find_first_not_of("0123456789abcdef") == std::string::npos;
}

}  // namespace

std::string write_pack_list(const PackList& list) {
  std::string out = std::string(kHead) + "\n";
  for (const auto& f : list.files) out += f.sha + "  " + f.name + "\n";
  for (const auto& f : list.own) out += std::string(kOwn) + f.sha + "  " + f.name + "\n";
  return out;
}

bool read_pack_list(std::string_view text, PackList& out) {
  out = {};
  bool first = true;
  while (!text.empty()) {
    const size_t end = std::min(text.find('\n'), text.size());
    std::string_view line = text.substr(0, end);
    text.remove_prefix(std::min(end + 1, text.size()));
    if (line.ends_with('\r')) line.remove_suffix(1);
    if (first && line != kHead) return false;
    first = false;
    PackList::File f;
    if (line.starts_with(kOwn)) {
      if (!read_line(line.substr(kOwn.size()), f)) return false;
      out.own.push_back(std::move(f));
    } else if (!line.empty() && !line.starts_with('#')) {
      if (!read_line(line, f)) return false;
      out.files.push_back(std::move(f));
    }
  }
  return !first;
}

}  // namespace ge::movie
