// A game's materials from its files (materials.hpp).
//
// ge:summary Reads a game's material scripts from its search path into one material book
// ge:keywords open_materials material_files materials scripts has_picture has_video
// ge:skill classic brush
// ge:test tests/classic_content_materials_test.cpp
#include "shooters_edge/classic/content/materials.hpp"

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "vfs/search.hpp"

namespace ge::classic::content {

namespace {

// How a video's file starts.
constexpr uint8_t kVideoMark[2] = {0x84, 0x10};

bool plays(const SearchPath& files, std::string_view name) {
  std::string path(name);
  if (name.find_first_of("/\\") == std::string_view::npos) path.insert(0, "video/");
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = find_file(files, path, store);
  return bytes.size() >= 2 && bytes[0] == kVideoMark[0] && bytes[1] == kVideoMark[1];
}

}  // namespace

brush::MaterialFiles material_files(const SearchPath& files) {
  brush::MaterialFiles out;
  out.has_picture = [&files](std::string_view name) {
    const auto held = [&files](std::string_view file) {
      return ge::vfs::find(files.vfs, file) != nullptr;
    };
    return !brush::picture_file(name, held).empty();
  };
  out.has_video = [&files](std::string_view name) { return plays(files, name); };
  return out;
}

MaterialSet open_materials(const SearchPath& files, const brush::MaterialOptions& options) {
  MaterialSet out;
  out.scripts = files_as_listed(files, "scripts/", ".shader");
  std::vector<brush::ScriptFile> texts;
  texts.reserve(out.scripts.size());
  for (const std::string& path : out.scripts) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find_file(files, path, store);
    texts.push_back({path, std::string(bytes.begin(), bytes.end())});
  }
  out.book = brush::read_materials(texts, material_files(files), options);
  return out;
}

}  // namespace ge::classic::content
