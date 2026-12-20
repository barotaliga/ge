// The skin file's words and the pick of a surface's material (skin_file.hpp).
//
// ge:summary Reads a skin file's pairs word by word and picks a surface's material
// ge:keywords skin skin-file read_skin_file surface_material words comma comment quote
// ge:skill morph
// ge:test tests/morph_skin_file_test.cpp
#include "morph/skin_file.hpp"

#include <algorithm>

namespace ge::morph {

namespace {

constexpr size_t kWordCap = 1024;  // a longer bare word reads as nothing
constexpr size_t kNameCap = 63;    // a surface's name is cut here

// The text walked a word at a time.
class Words {
 public:
  explicit Words(std::string_view text) : rest_(text.substr(0, text.find('\0'))) {}

  // The next word; false at the text's end (the place is then left where it was).
  bool next(std::string& word) {
    word.clear();
    std::string_view at = rest_;
    for (bool skipped = true; skipped;) {
      while (!at.empty() && blank(at.front())) at.remove_prefix(1);
      skipped = false;
      if (at.starts_with("//")) {
        at.remove_prefix(std::min(at.find('\n'), at.size()));
        skipped = true;
      } else if (at.starts_with("/*")) {
        const size_t close = at.find("*/");
        at.remove_prefix(close == std::string_view::npos ? at.size() : close + 2);
        skipped = true;
      }
    }
    if (at.empty()) return false;
    if (at.front() == '"') {
      const size_t close = at.find('"', 1);
      word = at.substr(1, close == std::string_view::npos ? close : close - 1);
      word.resize(std::min(word.size(), kWordCap));
      at.remove_prefix(close == std::string_view::npos ? at.size() : close + 1);
    } else {
      // The first character is the word's whatever it is; it then runs to a blank or a comma.
      size_t end = 1;
      while (end < at.size() && !blank(at[end]) && at[end] != ',') ++end;
      if (end < kWordCap) word = at.substr(0, end);
      at.remove_prefix(end);
    }
    rest_ = at;
    return true;
  }

  // Steps over a comma that touches the last word.
  void comma() {
    if (rest_.starts_with(',')) rest_.remove_prefix(1);
  }

  bool done() const { return rest_.empty(); }

 private:
  // Every character up to the blank parts words, and so does one past the plain letters.
  static bool blank(char c) { return static_cast<signed char>(c) <= ' '; }
  std::string_view rest_;
};

}  // namespace

namespace {

std::string lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(),
                 [](unsigned char c) { return char(c >= 'A' && c <= 'Z' ? c + 32 : c); });
  return s;
}

constexpr size_t kKindCap = 64;  // a model's kind is cut here

// A decimal number at the word's start (a sign, digits, a point, digits); 0 when none.
float gen_number(std::string_view w) {
  size_t i = 0;
  double sign = 1;
  if (i < w.size() && (w[i] == '-' || w[i] == '+')) sign = w[i++] == '-' ? -1 : 1;
  double whole = 0, part = 0, place = 1;
  for (; i < w.size() && w[i] >= '0' && w[i] <= '9'; ++i) whole = whole * 10 + (w[i] - '0');
  if (i < w.size() && w[i] == '.') {
    for (++i; i < w.size() && w[i] >= '0' && w[i] <= '9'; ++i) {
      part = part * 10 + (w[i] - '0');
      place *= 10;
    }
  }
  return float(sign * (whole + part / place));
}

}  // namespace

SkinFile read_skin_file(std::string_view text, SkinRead how) {
  SkinFile skin;
  Words words(text);
  std::string name, material;
  while (!words.done() && words.next(name) && !name.empty()) {
    words.comma();
    if (name.find("tag_") != std::string::npos) continue;
    words.next(material);
    name = lower(std::move(name));
    if (how.models && name.find("md3_") != std::string::npos) {
      name.resize(std::min(name.size(), kKindCap));
      skin.models.push_back({name, material});
      continue;
    }
    if (how.models && name.find("playerscale") != std::string::npos) {
      skin.scale = gen_number(material);
      continue;
    }
    name.resize(std::min(name.size(), kNameCap));
    skin.pairs.push_back({name, material});
  }
  return skin;
}

std::string_view skin_model(const SkinFile& skin, std::string_view kind) {
  const std::string want = lower(std::string(kind));
  for (const SkinFile::Hung& h : skin.models) {
    if (h.kind == want) return h.path;
  }
  return {};
}

std::string_view surface_material(const Surface& surface, const SkinFile* skin, int skin_number) {
  if (skin != nullptr && !skin->pairs.empty()) {
    const auto named =
        std::find_if(skin->pairs.begin(), skin->pairs.end(),
                     [&](const SkinFile::Pair& p) { return p.surface == surface.name; });
    return named == skin->pairs.end() ? std::string_view{} : std::string_view{named->material};
  }
  if (surface.materials.empty()) return {};
  const auto count = int(surface.materials.size());
  return surface.materials[size_t(((skin_number % count) + count) % count)];
}

}  // namespace ge::morph
