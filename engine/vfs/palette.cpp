// The palette's and the colour map's readers and writers (palette.hpp).
//
// ge:summary The palette's and the colour map's size-checked readers and fixture writers
// ge:keywords vfs palette colormap read write refuse
// ge:skill vfs
// ge:test tests/vfs_palette_test.cpp
#include "vfs/palette.hpp"

#include <algorithm>

namespace ge::vfs {
namespace {

bool refuse(std::string* error, const std::string& what) {
  if (error)
    *error = what + ". The file is damaged or not classic content: fetch it again (skill: vfs)";
  return false;
}

// Whole tables of `each` bytes, `at_least` of them or more.
bool whole_tables(std::span<const uint8_t> bytes, size_t each, size_t at_least, const char* what,
                  std::string* error) {
  if (bytes.size() % each == 0 && bytes.size() / each >= std::max<size_t>(at_least, 1)) return true;
  return refuse(error, std::string(what) + ": " + std::to_string(bytes.size()) +
                           " bytes, not at least " + std::to_string(std::max<size_t>(at_least, 1)) +
                           " whole tables of " + std::to_string(each) + " bytes");
}

}  // namespace

bool read_palettes(std::span<const uint8_t> bytes, size_t at_least, std::vector<Palette>* out,
                   std::string* error) {
  out->clear();
  const size_t each = Palette{}.rgb.size();
  if (!whole_tables(bytes, each, at_least, "palettes", error)) return false;
  out->resize(bytes.size() / each);
  for (size_t i = 0; i < out->size(); ++i)
    std::copy_n(bytes.data() + i * each, each, (*out)[i].rgb.begin());
  return true;
}

bool read_light_rows(std::span<const uint8_t> bytes, size_t at_least, std::vector<LightRow>* out,
                     std::string* error) {
  out->clear();
  if (!whole_tables(bytes, kPaletteColours, at_least, "light rows", error)) return false;
  out->resize(bytes.size() / kPaletteColours);
  for (size_t i = 0; i < out->size(); ++i)
    std::copy_n(bytes.data() + i * kPaletteColours, kPaletteColours, (*out)[i].begin());
  return true;
}

bool read_palette(std::span<const uint8_t> bytes, Palette* out, std::string* error) {
  if (bytes.size() != out->rgb.size()) {
    return refuse(error, "palette: " + std::to_string(bytes.size()) + " bytes, not the " +
                             std::to_string(out->rgb.size()) + " of 256 colours");
  }
  std::copy(bytes.begin(), bytes.end(), out->rgb.begin());
  return true;
}

bool read_colormap(std::span<const uint8_t> bytes, Colormap* out, std::string* error) {
  const size_t n = out->map.size();
  if (bytes.size() != n && bytes.size() != n + 1) {
    return refuse(error, "colormap: " + std::to_string(bytes.size()) + " bytes, not the " +
                             std::to_string(n) + " of 64 levels x 256 indices (or one more)");
  }
  std::copy_n(bytes.begin(), n, out->map.begin());
  out->fullbright = bytes.size() > n ? int(bytes[n]) : -1;
  return true;
}

std::vector<uint8_t> write_palette(const Palette& palette) {
  return {palette.rgb.begin(), palette.rgb.end()};
}

std::vector<uint8_t> write_colormap(const Colormap& colormap) {
  std::vector<uint8_t> out(colormap.map.begin(), colormap.map.end());
  if (colormap.fullbright >= 0) out.push_back(uint8_t(colormap.fullbright));
  return out;
}

}  // namespace ge::vfs
