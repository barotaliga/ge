// The files a browser lacks, as paks, defined (file_pak.hpp).
//
// ge:summary The paks made for a browser defined: parts by number and bytes, the URL, the split
// ge:keywords web pak_asks pak_url pak_hashes split_pak
// ge:skill net
// ge:test tests/web_file_pak_test.cpp
#include "web/file_pak.hpp"

#include <algorithm>

#include "vfs/pak.hpp"

namespace ge::web {

std::vector<PakAsk> pak_asks(const std::vector<ListedFile>& files,
                             const std::vector<size_t>& which) {
  std::vector<PakAsk> out;
  uint64_t bytes = 0;
  for (const size_t i : which) {
    const ListedFile& f = files[i];
    if (out.empty() || out.back().files.size() == kPakFiles || bytes + f.bytes > kPakBytes) {
      out.emplace_back();
      bytes = 0;
    }
    out.back().files.push_back(i);
    out.back().shas.push_back(f.sha);
    bytes += f.bytes;
  }
  for (PakAsk& a : out) a.url = pak_url(a.shas);
  return out;
}

std::string pak_url(const std::vector<std::string>& shas) {
  std::string url = std::string(kPakPath) + "?f=";
  for (const std::string& s : shas) url += (&s == &shas.front() ? "" : ",") + s;
  return url;
}

bool pak_hashes(std::string_view f, std::vector<std::string>& out) {
  out.clear();
  while (out.size() < kPakFiles) {
    const std::string_view sha = f.substr(0, 64);
    if (sha.size() != 64 || !std::all_of(sha.begin(), sha.end(), [](char c) {
          return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        }))
      return false;
    out.emplace_back(sha);
    if (f.size() == 64) return true;
    if (f[64] != ',') return false;
    f.remove_prefix(65);
  }
  return false;
}

std::string pak_name(std::string_view sha) { return std::string(sha.substr(0, 32)); }

bool split_pak(std::span<const uint8_t> pak, const std::vector<std::string>& shas,
               std::vector<std::span<const uint8_t>>& out, std::string& error) {
  out.clear();
  vfs::Pak dir;
  if (!vfs::read_pak(pak, &dir, &error)) return false;
  for (size_t i = 0; i < shas.size(); i++) {
    if (dir.entries.size() != shas.size() || dir.entries[i].path != pak_name(shas[i])) {
      error = "the pak holds other files than were asked for";
      return false;
    }
    out.push_back(vfs::pak_file(pak, dir.entries[i]));
  }
  return true;
}

}  // namespace ge::web
