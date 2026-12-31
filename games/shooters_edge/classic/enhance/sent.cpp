// A hub's packed picture written, read and laid out (sent.hpp).
//
// ge:summary Writes and reads the packed picture a hub sends, and places it in the page's cache
// ge:keywords sent-picture packed-picture write_sent read_sent place_sent jpeg zstd fourth-channel
// ge:skill classic classicenhance
// ge:test tests/classic_enhance_sent_test.cpp
#include "shooters_edge/classic/enhance/sent.hpp"

#include <algorithm>
#include <utility>

#include "assets/jpeg.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "vfs/zstd.hpp"

namespace ge::classic {

namespace {

constexpr uint8_t kMagic[4] = {'G', 'E', 'P', '1'};

void put(std::vector<uint8_t>& out, uint64_t v, int bytes) {
  for (int i = 0; i < bytes; ++i) out.push_back(uint8_t(v >> (8 * i)));
}

// The file's bytes taken in order; `ok` false from the first one missing on.
struct Taker {
  std::span<const uint8_t> left;
  bool ok = true;

  std::span<const uint8_t> bytes(size_t n) {
    if (n > left.size()) ok = false;
    if (!ok) return {};
    const std::span<const uint8_t> out = left.first(n);
    left = left.subspan(n);
    return out;
  }
  uint32_t number(int width) {
    uint32_t v = 0;
    int at = 0;
    for (const uint8_t b : bytes(size_t(width))) v |= uint32_t(b) << (8 * at++);
    return v;
  }
};

// `p` at twice its size, each texel weighed from the four it lies between, the border's repeated.
assets::Image doubled(const assets::Image& p) {
  assets::Image out{p.width * 2, p.height * 2, {}};
  out.rgba.resize(size_t(out.width) * size_t(out.height) * 4);
  const auto row = [&p](int y) {
    return &p.rgba[size_t(std::clamp(y, 0, p.height - 1)) * size_t(p.width) * 4];
  };
  for (int y = 0; y < out.height; ++y) {
    // The nearer row and column weigh three quarters, the further ones one.
    const uint8_t* const near = row(y / 2);
    const uint8_t* const far = row(y % 2 == 0 ? y / 2 - 1 : y / 2 + 1);
    uint8_t* to = &out.rgba[size_t(y) * size_t(out.width) * 4];
    for (int x = 0; x < out.width; ++x) {
      const size_t a = size_t(x / 2) * 4;
      const size_t b = size_t(std::clamp(x % 2 == 0 ? x / 2 - 1 : x / 2 + 1, 0, p.width - 1)) * 4;
      for (size_t c = 0; c < 4; ++c)
        *to++ = uint8_t((9 * near[a + c] + 3 * (near[b + c] + far[a + c]) + far[b + c] + 8) / 16);
    }
  }
  return out;
}

// A part's `channels` bytes a texel laid into `out`'s from `first` on; false when it does not hold
// a picture of that size.
bool lay(SentPart kind, std::span<const uint8_t> bytes, assets::Image& out, size_t channels,
         size_t first) {
  const size_t texels = size_t(out.width) * size_t(out.height);
  std::vector<uint8_t> plain;
  size_t stride = channels;
  if (kind == SentPart::jpeg) {
    std::optional<assets::Image> picture = assets::decode_jpeg(bytes);
    if (picture && picture->width * 2 == out.width && picture->height * 2 == out.height)
      picture = doubled(*picture);
    if (!picture || picture->width != out.width || picture->height != out.height) return false;
    plain = std::move(picture->rgba);
    stride = 4;
  } else {
    bool cut = false;
    std::string why;
    if (!vfs::zstd_unpack(bytes, plain, cut, why, texels * channels) || cut) return false;
  }
  if (plain.size() != texels * stride) return false;
  for (size_t i = 0; i < texels; ++i)
    for (size_t c = 0; c < channels; ++c) out.rgba[i * 4 + first + c] = plain[i * stride + c];
  return true;
}

// Whether `path` stays below the folder it is put in.
bool stays_below(std::string_view path) {
  return !path.empty() && path.front() != '/' && path.find("..") == std::string_view::npos &&
         path.find_first_of("\\:") == std::string_view::npos &&
         path.find('\0') == std::string_view::npos;
}

}  // namespace

std::vector<uint8_t> write_sent(const SentPicture& p) {
  std::vector<uint8_t> out(std::begin(kMagic), std::end(kMagic));
  out.reserve(64 + p.path.size() + p.colour_bytes.size() + p.fourth_bytes.size());
  put(out, p.path.size(), 2);
  out.insert(out.end(), p.path.begin(), p.path.end());
  put(out, p.width, 2);
  put(out, p.height, 2);
  const auto part = [&out](SentPart kind, const std::vector<uint8_t>& bytes) {
    out.push_back(uint8_t(kind));
    put(out, bytes.size(), 4);
    out.insert(out.end(), bytes.begin(), bytes.end());
  };
  part(p.colour, p.colour_bytes);
  part(p.fourth, p.fourth_bytes);
  return out;
}

bool is_sent(std::span<const uint8_t> bytes) {
  return bytes.size() >= 4 && std::equal(std::begin(kMagic), std::end(kMagic), bytes.begin());
}

std::optional<assets::Image> read_sent(std::span<const uint8_t> bytes, std::string* path) {
  if (!is_sent(bytes)) return {};
  Taker in{bytes.subspan(4)};
  const std::span<const uint8_t> name = in.bytes(in.number(2));
  assets::Image out;
  out.width = int(in.number(2));
  out.height = int(in.number(2));
  const uint32_t colour = in.number(1);
  const std::span<const uint8_t> colours = in.bytes(in.number(4));
  const uint32_t fourth = in.number(1);
  const std::span<const uint8_t> fourths = in.bytes(in.number(4));
  if (!in.ok || out.width == 0 || out.height == 0 || colour > 2 || fourth > 2) return {};
  out.rgba.assign(size_t(out.width) * size_t(out.height) * 4, 255);
  if (fourth != 0 && !lay(SentPart(fourth), fourths, out, 1, 3)) return {};
  if (colour != 0) {
    if (!lay(SentPart(colour), colours, out, 3, 0)) return {};
  } else {
    for (size_t i = 0; i < out.rgba.size(); i += 4) std::fill_n(&out.rgba[i], 3, out.rgba[i + 3]);
  }
  if (path != nullptr) path->assign(name.begin(), name.end());
  return out;
}

bool place_sent(const std::filesystem::path& root, std::span<const uint8_t> bytes) {
  if (!is_sent(bytes)) return false;
  Taker in{bytes.subspan(4)};
  const std::span<const uint8_t> name = in.bytes(in.number(2));
  const std::string path(name.begin(), name.end());
  return in.ok && stays_below(path) && write_whole(root / kSentFolder / path, bytes);
}

bool SentRoom::takes(std::string_view name, std::span<const uint8_t> bytes) {
  if (in_.contains(name)) return true;
  if (!is_sent(bytes)) return false;
  Taker in{bytes.subspan(4)};
  in.bytes(in.number(2));
  uint64_t w = in.number(2), h = in.number(2);
  if (!in.ok) return false;
  for (; side_ > 0 && std::max(w, h) > side_; w = (w + 1) / 2) h = (h + 1) / 2;
  if (used_ + w * h * 4 > most_) return false;
  used_ += w * h * 4;
  in_.emplace(name);
  return true;
}

}  // namespace ge::classic
