// The files a browser lacks, sent as one pak (content.hpp's `content_pak_answer`).
//
// ge:summary The hub's answer to a page's ask for the files it lacks: one pak, each file by its hash
// ge:keywords hub content-pak content_pak_answer pak bundle fewer-requests files by-hash 413
// ge:skill net
// ge:test tests/hub_content_test.cpp
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "hub/archive.hpp"
#include "hub/content.hpp"
#include "hub/content_files.hpp"
#include "vfs/pak.hpp"
#include "web/file_pak.hpp"

namespace ge::hub {

namespace {

namespace fs = std::filesystem;

// A page asks for kPakBytes of plain bytes at most, and a kept file is never much bigger.
constexpr uint64_t kMostKept = web::kPakBytes + (1u << 20);

void refuse(Answer& out, int code, const char* why) {
  out.code = code;
  out.body = std::string(why) + "\n";
}

}  // namespace

bool content_pak_answer(std::string_view target, const Site& site, Answer& out) {
  if (target_path(target) != web::kPakPath) return false;
  out = {};
  out.type = "text/plain; charset=utf-8";
  std::vector<std::string> shas;
  if (!web::pak_hashes(query_param(target, "f"), shas)) {
    refuse(out, 400,
           "a pak is asked for by its files' hashes: /content/pak?f=<64 hex>,<64 hex>,...");
    return true;
  }
  const std::string dir = content_dir(site);
  uint64_t bytes = 0;
  for (const std::string& s : shas) {
    std::error_code ec;
    const uint64_t size = dir.empty() ? 0 : fs::file_size(fs::path(dir) / content_file_path(s), ec);
    if (dir.empty() || ec) {
      refuse(out, 404, "no such content file: each is kept for a pack, and its list names it");
      return true;
    }
    bytes += size;
  }
  if (shas.size() > 1 && bytes > kMostKept) {
    refuse(out, 413, "too much for one pak; next: ask for fewer files at once");
    return true;
  }
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
  for (const std::string& s : shas) {
    files.emplace_back(web::pak_name(s), std::vector<uint8_t>());
    if (!read_file(fs::path(dir) / content_file_path(s), files.back().second)) {
      refuse(out, 404, "a content file is gone");
      return true;
    }
  }
  std::vector<uint8_t> pak;
  std::string error;
  if (!vfs::write_pak(files, &pak, &error)) {
    refuse(out, 413, "the files do not go into one pak");
    return true;
  }
  out.type = "application/octet-stream";
  out.body.assign(pak.begin(), pak.end());
  out.max_age_s = 365 * 24 * 3600;  // named by its files' hashes: it never changes
  out.locks = std::move(shas);
  return true;
}

}  // namespace ge::hub
