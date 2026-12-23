// The picture in a save (save_picture.hpp).
//
// ge:summary A save's own picture put into its file and read back
// ge:keywords save-picture add_save_picture read_save_picture save_stamp rewrite chunks
// ge:skill classic save
// ge:test tests/classic_content_save_picture_test.cpp
#include "shooters_edge/classic/content/save_picture.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include "save/file.hpp"
#include "save/picture.hpp"

namespace ge::classic::content {

namespace fs = std::filesystem;

bool add_save_picture(const SearchPath& path, const std::string& name, int width, int height,
                      std::span<const uint8_t> rgba, std::string& error) {
  std::vector<uint8_t> bytes, out, chunk;
  std::string none;
  if (!read_save(path, name, bytes, none)) return true;
  ge::save::FileReader r;
  if (!r.open(bytes, name)) return true;
  ge::save::FileWriter w(out, r.meta());
  ge::save::put_picture(w, width, height, rgba);
  for (const ge::save::ChunkInfo& c : r.chunks()) {
    if (c.tag == ge::save::kMetaTag || c.tag == ge::save::kPictTag) continue;
    ge::save::Reader in = r.reader(c);
    chunk.resize(in.left());
    in.raw(chunk.data(), chunk.size());
    w.chunk(c.tag, c.instance, c.version).raw(chunk.data(), chunk.size());
  }
  return w.finish(&error) && write_save(path, name, out, error);
}

bool read_save_picture(const SearchPath& path, const std::string& name, ge::assets::Image& out) {
  std::vector<uint8_t> bytes;
  std::string none;
  ge::save::FileReader r;
  return read_save(path, name, bytes, none) && r.open(bytes, name) &&
         r.find(ge::save::kPictTag) != nullptr &&
         ge::save::read_picture(r, out.width, out.height, out.rgba, none);
}

std::string save_stamp(const SearchPath& path, const std::string& name) {
  const std::string own = own_folder(path);
  if (own.empty()) return {};
  const fs::path file = fs::path(own) / "saves" / (name + ".save");
  std::error_code ec;
  const fs::file_time_type at = fs::last_write_time(file, ec);
  if (ec) return {};
  const auto size = fs::file_size(file, ec);
  if (ec) return {};
  // One library's file clock counts in 128 bits, which no to_string takes; the times fit in 64.
  const auto ticks = static_cast<int64_t>(at.time_since_epoch().count());
  return std::to_string(ticks) + " " + std::to_string(size);
}

}  // namespace ge::classic::content
