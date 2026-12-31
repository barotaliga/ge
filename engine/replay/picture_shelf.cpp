// The shelf (picture_shelf.hpp): one file at a time on a thread that gives way to the game.
//
// ge:summary The picture shelf defined: a file read, its pictures decoded, the last few kept
// ge:keywords picture-shelf pictures decode background cache packed series
// ge:skill replay ui
// ge:test tests/replay_recordings_page_pictures_test.cpp
#include "replay/picture_shelf.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

#include "core/side_work.hpp"
#include "replay/pictures.hpp"
#include "replay/series.hpp"
#include "vfs/unpack.hpp"

namespace ge::replay {

namespace {

namespace fs = std::filesystem;

constexpr size_t kKept = 6;
constexpr size_t kMostMoments = 6;                 // shown of one recording
constexpr int64_t kMostRead = int64_t{256} << 20;  // a packed file or a series is read whole

std::vector<uint8_t> bytes_of(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::vector<Picture> pictures_in(const std::string& path) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  if (!in) return {};
  const int64_t size = in.tellg();
  uint8_t head[16] = {};
  in.seekg(0);
  in.read(reinterpret_cast<char*>(head),
          static_cast<std::streamsize>(std::min<int64_t>(size, sizeof head)));
  if (!in || size < 20) return {};
  if (is_stream(head)) return pictures_of_file(path);
  if (size > kMostRead) return {};
  vfs::Unpacked plain;
  std::string error;
  if (is_series(head))
    plain.bytes = bytes_of(path);
  else if (vfs::wrapping_of(head) == vfs::Wrapping::none ||
           !vfs::unpack_one(bytes_of(path), plain, error))
    return {};
  if (!is_series(plain.bytes)) return pictures_of(plain.bytes);
  SeriesView view;
  if (!read_series(plain.bytes, view, error)) return {};
  for (size_t i = view.entries.size(); i-- > 0;) {
    std::vector<Picture> all = pictures_of(view.entries[i].bytes);
    std::erase_if(all, [](const Picture& p) { return p.kind != kPictureResult; });
    if (!all.empty()) return all;
  }
  return {};
}

uint64_t stamp_of(const std::string& path) {
  std::error_code none;
  const auto size = fs::file_size(path, none);
  if (none) return 0;
  const auto time = fs::last_write_time(path, none);
  return static_cast<uint64_t>(size) * 1099511628211u ^
         static_cast<uint64_t>(time.time_since_epoch().count());
}

}  // namespace

ShownPictures read_shown_pictures(const std::string& path) {
  ShownPictures out;
  std::vector<Picture> all = pictures_in(path);
  std::stable_sort(all.begin(), all.end(),
                   [](const Picture& a, const Picture& b) { return a.time_ms < b.time_ms; });
  const auto shown = [](Picture& p) -> std::optional<ShownPicture> {
    std::string error;
    std::optional<lab::Picture> pixels = picture_pixels(p, error);
    if (!pixels) return std::nullopt;
    ShownPicture s{.time_ms = p.time_ms, .text = std::move(p.text), .image = {}};
    s.image.width = pixels->width;
    s.image.height = pixels->height;
    s.image.rgba = std::move(pixels->rgba);
    return s;
  };
  for (size_t i = all.size(); i-- > 0 && !out.result;)
    if (all[i].kind == kPictureResult) out.result = shown(all[i]);
  for (Picture& p : all)
    if (p.kind == kPictureMoment && out.moments.size() < kMostMoments)
      if (std::optional<ShownPicture> s = shown(p)) out.moments.push_back(std::move(*s));
  return out;
}

PictureShelf::~PictureShelf() {
  if (at_work_.valid()) at_work_.wait();
}

void PictureShelf::take() {
  if (!at_work_.valid() || at_work_.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
    return;
  Kept done = at_work_.get();
  std::erase_if(kept_, [&](const Kept& k) { return k.path == done.path; });
  if (kept_.size() >= kKept) kept_.erase(kept_.begin());
  kept_.push_back(std::move(done));
}

const ShownPictures* PictureShelf::of(const std::string& path) {
  take();
  const uint64_t stamp = stamp_of(path);
  if (stamp == 0) return nullptr;
  const auto k =
      std::find_if(kept_.begin(), kept_.end(), [&](const Kept& e) { return e.path == path; });
  if (k != kept_.end()) std::rotate(k, k + 1, kept_.end());
  const Kept* here = kept_.empty() || kept_.back().path != path ? nullptr : &kept_.back();
  if ((here == nullptr || here->stamp != stamp) && !at_work_.valid())
    at_work_ = std::async(std::launch::async, [path, stamp] {
      core::give_way();
      return Kept{path, stamp, std::make_shared<const ShownPictures>(read_shown_pictures(path))};
    });
  return here == nullptr ? nullptr : here->pictures.get();
}

}  // namespace ge::replay
