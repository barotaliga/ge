// Maps' pictures: which is wanted, found on disk, made, and held (map_pictures.hpp).
//
// ge:summary Maps' pictures kept: the wanted one read or made, the job watched, the files' names
// ge:keywords map-pictures map-picture-cache side-process lru part-file
// ge:skill net ui
// ge:test tests/serverlist_map_pictures_test.cpp
#include "serverlist/map_pictures.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <utility>
#include <vector>

namespace ge::serverlist {
namespace {

namespace fs = std::filesystem;

constexpr size_t kLongestName = 48;

std::vector<uint8_t> bytes_of(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  std::vector<char> all((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  return {all.begin(), all.end()};
}

void remove_file(const std::string& path) {
  std::error_code gone;
  fs::remove(path, gone);
}

}  // namespace

std::string MapPictures::file_name(std::string_view map, int64_t bytes, int version) {
  std::string name;
  bool changed = map.size() > kLongestName;
  uint32_t sum = 2166136261U;
  for (const char c : map) {
    sum = (sum ^ static_cast<unsigned char>(c)) * 16777619U;
    const bool upper = c >= 'A' && c <= 'Z';
    const bool plain = upper || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    changed = changed || !plain;
    if (name.size() < kLongestName) name += upper ? static_cast<char>(c + 32) : plain ? c : '_';
  }
  if (name.empty()) return {};
  // Two names a file can't tell apart stay two.
  if (changed) name += "-x" + std::to_string(sum);
  return name + "-" + std::to_string(bytes) + "-v" + std::to_string(version) + ".png";
}

std::string MapPictures::path(const std::string& map, const Known& k) const {
  return (fs::path(setup_.folder) / file_name(map, k.bytes, setup_.version)).string();
}

void MapPictures::open(MapPicturesSetup setup) {
  close();
  setup_ = std::move(setup);
}

void MapPictures::close() {
  end_job();
  known_.clear();
  held_.clear();
  wanted_.clear();
  lingers_.clear();
  setup_ = {};
}

MapPictures::Held* MapPictures::held(std::string_view map) {
  const auto it =
      std::find_if(held_.begin(), held_.end(), [&](const Held& h) { return h.map == map; });
  if (it == held_.end()) return nullptr;
  held_.splice(held_.begin(), held_, it);
  return &held_.front();
}

void MapPictures::hold(const std::string& map, ui::Image image, bool real) {
  if (Held* h = held(map)) {
    h->image = std::move(image);
    h->real = real;
    return;
  }
  held_.push_front({map, std::move(image), real});
  while (held_.size() > std::max<size_t>(setup_.held, 1)) held_.pop_back();
}

const ui::Image* MapPictures::want(std::string_view map) {
  if (map.empty()) return nullptr;
  wanted_ = map;
  const Held* h = held(map);
  return h == nullptr ? nullptr : &h->image;
}

bool MapPictures::load(const std::string& map, Known& k) {
  const std::string file = path(map, k);
  std::error_code none;
  if (!fs::is_regular_file(file, none)) return false;
  std::optional<ui::Image> image = setup_.read ? setup_.read(bytes_of(file)) : std::nullopt;
  if (!image || image->empty()) {
    remove_file(file);
    return false;
  }
  hold(map, std::move(*image), true);
  return true;
}

void MapPictures::end_job() {
  if (job_ == 0) return;
  if (setup_.stop) setup_.stop(job_);
  job_ = 0;
  remove_file(path(making_, known_[making_]) + ".part");
}

// The program ended: its file gets its name if it is whole.
void MapPictures::finish_job() {
  job_ = 0;
  Known& k = known_[making_];
  const std::string file = path(making_, k), part = file + ".part";
  std::error_code failed;
  const std::vector<uint8_t> drawn = bytes_of(part);
  std::optional<ui::Image> image =
      setup_.read && !drawn.empty() ? setup_.read(drawn) : std::nullopt;
  if (image && !image->empty()) fs::rename(part, file, failed);
  if (!image || image->empty() || failed) {
    remove_file(part);
    k.none = true;
    return;
  }
  hold(making_, std::move(*image), true);
}

void MapPictures::frame(int64_t now_us, bool playing) {
  if (job_ != 0 && !setup_.running(job_)) finish_job();
  if (job_ != 0 && now_us - started_us_ > setup_.most_us) {
    end_job();
    known_[making_].none = true;
  }
  if (job_ != 0 && playing) end_job();

  const std::string map = std::exchange(wanted_, {});
  if (map != lingers_) {
    lingers_ = map;
    since_us_ = now_us;
  }
  if (map.empty()) return;
  Known& k = known_[map];
  if (k.bytes == -2) k.bytes = setup_.map_bytes ? setup_.map_bytes(map) : -1;
  const Held* h = held(map);
  if (h == nullptr) {
    // Read again when it has left the memory: the file is there.
    if (k.bytes >= 0 && load(map, k)) return;
    if (std::optional<ui::Image> small =
            setup_.stand_in && !k.looked ? setup_.stand_in(map) : std::nullopt;
        small && !small->empty())
      hold(map, std::move(*small), false);
    else
      k.looked = true;  // it has none: not asked again
    h = held(map);
  }
  const bool real = h != nullptr && h->real;
  if (real || k.none || k.bytes < 0 || playing || job_ != 0 || !setup_.start) return;
  if (now_us - since_us_ < setup_.moment_us) return;
  std::error_code failed;
  fs::create_directories(setup_.folder, failed);
  const std::string part = path(map, k) + ".part";
  remove_file(part);  // left by a game that ended badly
  job_ = setup_.start(map, part);
  making_ = map;
  started_us_ = now_us;
  k.none = job_ == 0;
}

}  // namespace ge::serverlist
