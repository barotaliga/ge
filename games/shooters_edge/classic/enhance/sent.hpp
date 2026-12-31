// AN ENHANCED PICTURE AS A HUB SENDS IT. The cache keeps its pictures unpacked (stored_png.hpp), a
// map's some hundreds of megabytes: right for a disk, not for a line. A hub that shows a match in
// a browser packs each picture small and hands it over with the name it has in the cache, and the
// page's viewer lays them out as a cache of its own, one folder a game:
//
//   <root>/sent/<game id>/textures/<name>/albedo.png    (its bytes a packed picture, not a PNG)
//
// `content_cache` finds that folder by the game's id, since a page never holds the whole packs a
// cache is keyed by, and every reader of cached.hpp takes a packed picture where it takes a PNG.
//
// THE BYTES, little endian: "GEP1", the path below the root's `sent/` (u16 length, then the
// letters), the width and the height (u16 each), then two parts, each a kind (u8), a size (u32) and
// its bytes: the colours and the fourth channel (a relief's roughness, a letter's see-through,
// a glow). A part is none (colours: the fourth channel's value in all three; the fourth: 255), a
// JPEG, or its bytes as they are packed by zstd. A JPEG may hold the part at half the picture's
// size (its own header says): it is drawn out to the whole as it is read. What a JPEG would blur
// into something else (a glow's edge, a letter's outline) goes by zstd.
//
// ge:summary An enhanced picture packed small for a browser, and laid out there as a cache
// ge:keywords sent-picture packed-picture hub browser download finer jpeg zstd cache place_sent
// ge:keywords write_sent read_sent sent-folder web-viewer upscaled
// ge:skill classic classicenhance
// ge:test tests/classic_enhance_sent_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/image.hpp"

namespace ge::classic {

// The folder under a cache's root that holds what a hub sent, one folder a game's id.
inline constexpr const char* kSentFolder = "sent";

enum class SentPart : uint8_t { none, jpeg, zstd };

struct SentPicture {
  std::string path;  // "<game id>/textures/<name>/albedo.png"
  uint16_t width = 0, height = 0;
  SentPart colour = SentPart::none, fourth = SentPart::none;
  std::vector<uint8_t> colour_bytes;  // zstd: three bytes a texel
  std::vector<uint8_t> fourth_bytes;  // zstd: one byte a texel
};

std::vector<uint8_t> write_sent(const SentPicture& p);
// Whether `bytes` opens as a packed picture does.
bool is_sent(std::span<const uint8_t> bytes);
// The packed picture drawn out as RGBA, its path into `*path` when given; nothing when it is cut or
// damaged.
std::optional<assets::Image> read_sent(std::span<const uint8_t> bytes, std::string* path = nullptr);

// `bytes`, a packed picture, put where the readers find it under the cache's `root`; false when it
// is not one, names a place outside its folder, or cannot be written.
bool place_sent(const std::filesystem::path& root, std::span<const uint8_t> bytes);

// The memory one drawing has for sent pictures, counted as they lie there unpacked: four bytes a
// texel, a picture wider than `side` at the half it is drawn at.
class SentRoom {
 public:
  SentRoom(uint64_t most_bytes, uint32_t side) : most_(most_bytes), side_(side) {}
  // Whether the picture `name` is among those there is room for: the first to ask are, until the
  // room is full, and one that was goes on being.
  bool takes(std::string_view name, std::span<const uint8_t> bytes);
  uint64_t used() const { return used_; }

 private:
  uint64_t most_ = 0;
  uint64_t used_ = 0;
  uint32_t side_ = 0;
  std::set<std::string, std::less<>> in_;
};

}  // namespace ge::classic
