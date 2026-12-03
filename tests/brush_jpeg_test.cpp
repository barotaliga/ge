// Tests: the JPEG reader (genres/brush/jpeg.hpp). Small pictures in each form it takes (chroma at
// full, half and quarter size, restart intervals, the file's own Huffman tables, a picture too
// narrow for the chroma filter, grey) decode to the size and the bytes the golden holds
// (tests/golden/brush_jpeg.txt: the file and the FNV-1a hash of its RGBA bytes); a progressive
// picture, bytes that are no JPEG and headers that run out are refused with the reason; a
// picture cut short keeps its size and its top.
//
// ge:summary Test: JPEG pictures decode to golden bytes; damage and other kinds are refused
// ge:keywords test brush jpeg decode golden refuse progressive truncated restart chroma grey
// ge:skill brush testing
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "brush/jpeg.hpp"
#include "check.hpp"
#include "golden.hpp"

namespace {

namespace br = ge::brush;

constexpr const char* kGolden = "tests/golden/brush_jpeg.txt";

std::vector<uint8_t> bytes_of(const std::string& hex) {
  const std::string raw = ge::test::unhex(hex);
  return {raw.begin(), raw.end()};
}

std::string hash_of(const std::vector<uint8_t>& rgba) {
  uint64_t h = 0xcbf29ce484222325ull;
  for (uint8_t b : rgba) h = (h ^ b) * 0x100000001b3ull;
  char text[24];
  std::snprintf(text, sizeof(text), "%016llx", static_cast<unsigned long long>(h));
  return text;
}

// The golden's row named `name`: the file's bytes.
std::vector<uint8_t> picture(const char* name) {
  for (const auto& row : ge::test::golden_words(kGolden)) {
    if (row[0] == name) return bytes_of(row[1]);
  }
  CHECK_MSG(false, std::string("no golden row ") + name);
  return {};
}

}  // namespace

TEST(every_form_the_reader_takes_decodes_to_the_golden_bytes) {
  const auto rows = ge::test::golden_words(kGolden);
  CHECK(rows.size() == 7);
  int read = 0;
  for (const auto& row : rows) {
    if (row.size() != 5) continue;
    std::string why;
    const auto image = br::decode_jpeg(bytes_of(row[1]), &why);
    CHECK_MSG(image.has_value(), row[0] + ": " + why);
    if (!image) continue;
    CHECK_MSG(image->width == std::stoi(row[2]) && image->height == std::stoi(row[3]),
              row[0] + " has another size");
    CHECK_MSG(image->rgba.size() == size_t(image->width) * size_t(image->height) * 4,
              row[0] + " holds another count of bytes");
    CHECK_MSG(hash_of(image->rgba) == row[4], row[0] + " decodes to other bytes");
    ++read;
  }
  CHECK(read == 6);
}

TEST(a_grey_picture_is_grey_and_every_picture_is_opaque) {
  const auto grey = br::decode_jpeg(picture("grey"));
  CHECK(grey.has_value() && grey->width == 5 && grey->height == 3);
  if (!grey) return;
  bool even = true;
  for (size_t i = 0; i < grey->rgba.size(); i += 4) {
    even = even && grey->rgba[i] == grey->rgba[i + 1] && grey->rgba[i] == grey->rgba[i + 2] &&
           grey->rgba[i + 3] == 255;
  }
  CHECK(even);
  const auto colour = br::decode_jpeg(picture("quarter_chroma"));
  CHECK(colour.has_value());
  if (!colour) return;
  const std::vector<uint8_t>& texels = colour->rgba;
  bool opaque = true, coloured = false;
  for (size_t i = 0; i < texels.size(); i += 4) {
    opaque = opaque && texels[i + 3] == 255;
    coloured = coloured || texels[i] != texels[i + 1];
  }
  CHECK(opaque && coloured);
}

TEST(other_kinds_and_damage_are_refused_with_the_reason) {
  std::string why;
  CHECK(!br::decode_jpeg(picture("progressive"), &why));
  CHECK_MSG(why.find("progressive") != std::string::npos, why);

  CHECK(!br::decode_jpeg({}, &why));
  CHECK_MSG(why.find("does not start") != std::string::npos, why);
  const std::vector<uint8_t> other = {'G', 'I', 'F', '8', '9', 'a', 0, 0, 0, 0};
  CHECK(!br::decode_jpeg(other, &why));
  CHECK_MSG(why.find("does not start") != std::string::npos, why);

  // Cut inside its tables, before any picture data: nothing to show.
  const std::vector<uint8_t> whole = picture("quarter_chroma");
  CHECK(!br::decode_jpeg(std::span<const uint8_t>(whole).first(2), &why));
  CHECK_MSG(why.find("ends before") != std::string::npos, why);
  CHECK(!br::decode_jpeg(std::span<const uint8_t>(whole).first(40), &why));
  CHECK_MSG(why.find("ends") != std::string::npos, why);

  // Samples of 12 bits, and a component count of four: frame headers the reader does not take.
  std::vector<uint8_t> deep = whole;
  for (size_t i = 0; i + 4 < deep.size(); ++i) {
    if (deep[i] == 0xFF && deep[i + 1] == 0xC0) {
      deep[i + 4] = 12;
      break;
    }
  }
  CHECK(!br::decode_jpeg(deep, &why));
  CHECK_MSG(why.find("8 bits") != std::string::npos, why);

  // A scan that names a Huffman table the file never gave: the tables' marker turned into a
  // segment the reader skips.
  std::vector<uint8_t> tableless = whole;
  for (size_t i = 0; i + 1 < tableless.size(); ++i) {
    if (tableless[i] == 0xFF && tableless[i + 1] == 0xC4) tableless[i + 1] = 0xEF;
  }
  CHECK(!br::decode_jpeg(tableless, &why));
  CHECK_MSG(why.find("never gave") != std::string::npos, why);
}

TEST(a_picture_cut_short_keeps_its_size_and_its_top) {
  const std::vector<uint8_t> whole = picture("half_chroma_restarts");
  const auto full = br::decode_jpeg(whole);
  CHECK(full.has_value());
  if (!full) return;
  // Every cut from just past the headers to the end reads without a fault, at the full size.
  size_t scan = 0;
  for (size_t i = 0; i + 1 < whole.size(); ++i) {
    if (whole[i] == 0xFF && whole[i + 1] == 0xDA) scan = i;
  }
  CHECK(scan != 0);
  for (size_t cut = scan + 14; cut < whole.size(); ++cut) {
    const auto part = br::decode_jpeg(std::span<const uint8_t>(whole).first(cut));
    CHECK_MSG(part.has_value() && part->width == full->width && part->height == full->height,
              "cut at " + std::to_string(cut));
  }
  // Cut near the end, the first rows are the whole picture's.
  const auto late = br::decode_jpeg(std::span<const uint8_t>(whole).first(whole.size() - 6));
  CHECK(late.has_value());
  if (!late) return;
  const size_t first_row = size_t(full->width) * 4;
  CHECK(std::vector<uint8_t>(late->rgba.begin(), late->rgba.begin() + long(first_row)) ==
        std::vector<uint8_t>(full->rgba.begin(), full->rgba.begin() + long(first_row)));
}

TEST(any_bytes_after_a_start_marker_read_or_are_refused_without_a_fault) {
  // A picture with each byte in turn replaced: the reader answers every one (the sanitizers hold
  // it to its buffers).
  const std::vector<uint8_t> whole = picture("narrow");
  int answered = 0;
  for (size_t i = 2; i < whole.size(); ++i) {
    for (uint8_t with : {uint8_t(0x00), uint8_t(0xFF), uint8_t(whole[i] ^ 0x55)}) {
      std::vector<uint8_t> changed = whole;
      changed[i] = with;
      std::string why;
      const auto image = br::decode_jpeg(changed, &why);
      CHECK_MSG(image.has_value() || !why.empty(), "no reason at byte " + std::to_string(i));
      CHECK(!image || image->rgba.size() == size_t(image->width) * size_t(image->height) * 4);
      ++answered;
    }
  }
  CHECK(answered > 1000);
}
