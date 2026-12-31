// Where each enhanced file lies (layout.hpp).
//
// ge:summary A texture's, a skin's, a picture's and a sound's path in the drop-in folder
// ge:keywords cache layout drop-in names luma charsets wad skins-list
// ge:skill classic enhance
// ge:test tests/classic_enhance_layout_test.cpp
#include "shooters_edge/classic/enhance/layout.hpp"

#include <fstream>

#include "shooters_edge/classic/enhance/cache.hpp"

namespace ge::classic {

namespace fs = std::filesystem;

namespace {

// `name` as a path below a folder: '\' as '/', no empty or dotted part, and '_' for what a disk
// somewhere refuses. A '*' is written '#', as the clients that read these do.
std::string below(std::string_view name, bool keep_case = false) {
  std::string out, part;
  const auto end_part = [&] {
    if (part.find_first_not_of('.') == std::string::npos) part.assign(part.size(), '_');
    if (!part.empty()) out += (out.empty() ? "" : "/") + part;
    part.clear();
  };
  for (const char raw : name) {
    const char c = !keep_case && raw >= 'A' && raw <= 'Z' ? char(raw - 'A' + 'a') : raw;
    if (c == '/' || c == '\\') {
      end_part();
    } else if (c == '*') {
      part += '#';
    } else if (uint8_t(c) < 0x20 || c == ':' || c == '"' || c == '<' || c == '>' || c == '|' ||
               c == '?') {
      part += '_';
    } else {
      part += c;
    }
  }
  end_part();
  return out.empty() ? "_" : out;
}

fs::path in_drop(const std::string& path) { return fs::path(kDropIn) / path; }

std::string_view stem_of(std::string_view path) {
  const size_t dot = path.rfind('.');
  return dot != std::string_view::npos && path.find('/', dot) == std::string_view::npos
             ? path.substr(0, dot)
             : path;
}

}  // namespace

fs::path texture_file(std::string_view name) {
  const std::string at = below(name);
  // A full-colour game names a wall by its whole path.
  const bool whole = at.starts_with("textures/") || at.starts_with("models/");
  return in_drop((whole ? "" : "textures/") + at + ".png");
}

fs::path luma_file(const fs::path& file) {
  fs::path out = file;
  out.replace_extension();
  out += "_luma.png";
  return out;
}

fs::path relief_file(const fs::path& file) {
  return fs::path("relief") / file.lexically_relative(kDropIn);
}

fs::path skin_file(std::string_view model, size_t k) {
  return in_drop("textures/models/" + safe_name(std::string(model)) + "_" + std::to_string(k) +
                 ".png");
}

fs::path painted_file(std::string_view path) { return in_drop(below(stem_of(path)) + ".png"); }

fs::path picture_file(std::string_view name) {
  if (name.find('/') != std::string_view::npos) return in_drop(below(name) + ".png");
  return in_drop((name == "conchars" ? "textures/charsets/" : "textures/wad/") + below(name) +
                 ".png");
}

fs::path sound_file(std::string_view name) { return in_drop("sound/" + below(name, true)); }

fs::path skins_list(std::string_view model) {
  return fs::path("models") / (safe_name(std::string(model)) + ".skins");
}

std::vector<fs::path> skin_files(const fs::path& dir, std::string_view model) {
  std::vector<fs::path> out;
  std::error_code ec;
  if (std::ifstream list(dir / skins_list(model)); list) {
    std::string line;
    while (std::getline(list, line)) {
      if (!line.empty()) out.push_back(painted_file(line));
      if (!line.empty() && !fs::exists(dir / out.back(), ec)) return {};
    }
    return out;
  }
  for (size_t k = 0; fs::exists(dir / skin_file(model, k), ec); ++k)
    out.push_back(skin_file(model, k));
  return out;
}

}  // namespace ge::classic
