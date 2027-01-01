// The maps' pictures, found in the packs, on the disk, or drawn beside the window
// (map_pictures.hpp).
//
// ge:summary MapPictures: the packs' level picture, the kept file, the -mapstill program watched
// ge:keywords map_pictures levelshots mapstill spawn_detached picture-cache decode_png
// ge:skill shooter ui
// ge:test tests/shooters_edge_map_pictures_test.cpp
#include "shooters_edge/client/content/map_pictures.hpp"

#include <algorithm>
#include <optional>
#include <system_error>
#include <utility>

#include "lab/png.hpp"
#include "server/process.hpp"
#include "shooters_edge/classic/content/load_order.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace gs = ge::server;
namespace pf = shooters_edge::profiles;

namespace {

constexpr double kLookS = 0.2;  // the program drawing one is looked at this often, s
// Another number when the pictures are drawn in another way: every one is then drawn again.
constexpr const char* kDrawn = "1";

// The size of the map's file there; 0: none.
size_t map_bytes(const SearchPath& files, const pf::GameProfile& game, const std::string& map) {
  std::vector<uint8_t> store;
  return find_file(files, ge::classic::content::asset_path(pf::content_of(game).maps, map), store)
      .size();
}

// The small picture the packs keep of `map`; empty: they keep none.
ge::ui::Image packs_own(const SearchPath& files, const std::string& map) {
  ge::ui::Image image;
  if (std::optional<ge::assets::Image> own =
          ge::classic::content::open_picture(files, "levelshots/" + map))
    image.width = own->width, image.height = own->height, image.rgba = std::move(own->rgba);
  return image;
}

}  // namespace

void MapPictures::show_game(VideoPlace place, const SearchPath& files) {
  stop();
  known_.clear();
  wanted_.clear(), resting_.clear();
  place_ = std::move(place);
  files_ = &files;
  other_.reset();
  apart_.clear();
}

const SearchPath* MapPictures::other() {
  const pf::GameProfile* game = pf::find_game(place_.game);
  if (game == nullptr || files_ == nullptr) return nullptr;
  const ge::classic::content::Profile& content = pf::content_of(*game);
  if (!ge::classic::content::two_programs(content)) return nullptr;
  if (!other_) {
    other_.emplace();
    std::string why;  // the open packs say what is wrong with a folder
    if (!open_game_dir(place_.basedir, place_.folder, *other_, why, content, !files_->multiplayer))
      *other_ = {};
  }
  return other_->folder.empty() ? nullptr : &*other_;
}

const SearchPath* MapPictures::holder(const std::string& map) {
  const pf::GameProfile* game = pf::find_game(place_.game);
  if (game == nullptr || files_ == nullptr) return nullptr;
  if (map_bytes(*files_, *game, map) > 0) return files_;
  const SearchPath* apart = other();
  return apart != nullptr && map_bytes(*apart, *game, map) > 0 ? apart : nullptr;
}

const ge::ui::Image* MapPictures::apart(const std::string& map) {
  const auto [at, is_new] = apart_.try_emplace(map);
  if (const SearchPath* in = is_new ? holder(map) : nullptr; in != nullptr && in != files_)
    at->second = packs_own(*in, map);
  return at->second.empty() ? nullptr : &at->second;
}

bool MapPictures::match_holds(const std::string& map) {
  const pf::GameProfile* game = pf::find_game(place_.game);
  if (game == nullptr || files_ == nullptr) return false;
  const SearchPath* apart = files_->multiplayer ? nullptr : other();
  return holds_map(apart != nullptr ? *apart : *files_, *game, map);
}

bool holds_map(const SearchPath& files, const pf::GameProfile& game, const std::string& map) {
  return map_bytes(files, game, map) > 0;
}

void MapPictures::stop() {
  if (pid_ == 0) return;
  std::string ignored;
  gs::process_stop(pid_, 0, ignored);
  std::error_code ec;
  fs::remove(file_.string() + ".part", ec);
  pid_ = 0;
}

const MapPictures::Known* MapPictures::known(const std::string& map) {
  const auto at = std::ranges::find(known_, map, &Known::map);
  if (at == known_.end()) return nullptr;
  known_.splice(known_.begin(), known_, at);
  return &known_.front();
}

void MapPictures::keep(const std::string& map, ge::ui::Image image, bool settled) {
  std::erase_if(known_, [&map](const Known& k) { return k.map == map; });
  known_.push_front({map, std::move(image), settled});
  if (known_.size() > kKept) known_.pop_back();
}

void MapPictures::settle(const std::string& map) {
  if (known(map) == nullptr) return keep(map, {});
  known_.front().settled = true;
}

const ge::ui::Image* MapPictures::of(const std::string& map) {
  if (map.empty() || files_ == nullptr) return nullptr;
  wanted_ = map;
  const Known* k = known(map);
  return k != nullptr && !k->image.empty() ? &k->image : nullptr;
}

fs::path MapPictures::file_of(const std::string& map) {
  const pf::GameProfile* game = pf::find_game(place_.game);
  if (game == nullptr || files_ == nullptr || place_.home.empty()) return {};
  // A map's name out of a recording is somebody else's text: never a path of its own.
  if (map.find_first_of("/\\:") != std::string::npos || map.starts_with('.')) return {};
  const SearchPath* in = holder(map);
  if (in == nullptr) return {};
  const size_t bytes = map_bytes(*in, *game, map);
  return fs::path(place_.home) / "map-pictures" / place_.game /
         (map + "-" + std::to_string(bytes) + "-" + kDrawn + ".png");
}

bool MapPictures::read(const fs::path& file, const std::string& map) {
  std::error_code ec;
  if (file.empty() || !fs::exists(file, ec)) return false;
  std::optional<ge::lab::Picture> pic = ge::lab::read_png(file.string());
  if (!pic) {
    fs::remove(file, ec);  // damaged: drawn again
    return false;
  }
  ge::ui::Image image;
  image.width = pic->width, image.height = pic->height, image.rgba = std::move(pic->rgba);
  keep(map, std::move(image));
  return true;
}

void MapPictures::frame(double now, bool playing) {
  const std::string want = std::exchange(wanted_, {});
  if (want != resting_) {
    resting_ = want;
    since_ = now;
  }
  if (pid_ != 0 && now >= look_) {
    look_ = now + kLookS;
    const bool runs = gs::process_alive(pid_);
    if (read(file_, drawing_)) {
      pid_ = 0;
    } else if (!runs) {
      pid_ = 0;
      settle(drawing_);
    }
  }
  if (playing) return stop();
  if (want.empty() || now - since_ < kRestS) return;

  if (const Known* k = known(want); k == nullptr) {
    if (read(file_of(want), want)) return;
    const SearchPath* in = holder(want);
    if (in == nullptr) in = files_;  // a small picture without its map
    if (ge::ui::Image own = in != nullptr ? packs_own(*in, want) : ge::ui::Image{}; !own.empty())
      keep(want, std::move(own), false);
  } else if (k->settled) {
    return;
  }
  if (pid_ != 0) return;
  const fs::path file = file_of(want);
  if (file.empty()) return settle(want);
  std::string why;
  const std::vector<std::string> job = {
      "-mapstill", want, file.string(),
      "--size=" + std::to_string(kWidth) + "x" + std::to_string(kHeight)};
  std::error_code ec;
  const fs::path log =
      fs::temp_directory_path(ec) / ("mapstill-" + std::to_string(this_process()) + ".log");
  if (!gs::spawn_detached(program_args(place_, job, this_process()), "", log.string(), pid_, why)) {
    pid_ = 0;
    return settle(want);
  }
  drawing_ = want;
  file_ = file;
  look_ = now + kLookS;
}

}  // namespace shooters_edge::client
