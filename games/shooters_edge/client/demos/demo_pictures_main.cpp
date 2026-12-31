// `-demopictures`: every match of the demos asked for drawn into its picture (demo_pictures.hpp).
//
// ge:summary demo_pictures_main: -demopictures' run over a demo or a folder, a line a picture
// ge:keywords demo-pictures demopictures demo_pictures_main intermission jpeg png folder
// ge:skill shooter render
#include <algorithm>
#include <cstdint>
#include <future>
#include <map>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "capture/jpeg.hpp"
#include "core/output.hpp"
#include "gpu/device.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/content/load_order.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/content/map_still.hpp"
#include "shooters_edge/client/demos/demo_pictures.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/window/args.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace pf = shooters_edge::profiles;
namespace out = ge::core::output;
using ge::replay::RecordingFacts;

namespace {

constexpr size_t kAtOnce = 4;   // demos read beside each other
constexpr size_t kStills = 16;  // maps' stills kept
constexpr int kQuality = 92;    // a JPEG's

// One game's files, and its maps as they were drawn.
struct PicturedGame {
  const GameAdapter* adapter = nullptr;
  std::string basedir, folder;
  const SearchPath* files = nullptr;
  std::unique_ptr<SearchPath> own, apart;  // `apart`: its other program's packs
  std::unique_ptr<MatchBoards> boards;
  std::vector<std::pair<std::string, ge::ui::Image>> stills;  // the last drawn last

  // The map's still, black with a word on the log when it can not be drawn.
  ge::ui::Image still(ge::gpu::Device& device, const std::string& map, int width, int height);
};

ge::ui::Image PicturedGame::still(ge::gpu::Device& device, const std::string& map, int width,
                                  int height) {
  for (const auto& [name, image] : stills)
    if (name == map) return image;
  const ge::classic::content::Profile& content = pf::content_of(*adapter->game);
  const std::string name = ge::classic::content::asset_path(content.maps, map);
  std::vector<uint8_t> store;
  const SearchPath* from = files;
  std::span<const uint8_t> bytes = find_file(*from, name, store);
  std::string error;
  if (bytes.empty() && ge::classic::content::two_programs(content)) {
    if (apart == nullptr) {
      apart = std::make_unique<SearchPath>();
      open_game_dir(basedir, folder, *apart, error, content, !files->multiplayer);
    }
    from = apart.get();
    bytes = find_file(*from, name, store);
  }
  ge::ui::Image image;
  image.width = width, image.height = height;
  error = "the game's files don't hold it";
  if (bytes.empty() ||
      !draw_map_still(device, *from, *adapter, bytes, map, width, height, image.rgba, error)) {
    out::status("demopictures: no picture of the map " + map + ": " + error +
                "; its scores stand on black");
    image.rgba.assign(size_t(width) * size_t(height) * 4, 0);
    for (size_t i = 3; i < image.rgba.size(); i += 4) image.rgba[i] = 255;
  }
  if (stills.size() >= kStills) stills.erase(stills.begin());
  stills.emplace_back(map, image);
  return image;
}

struct ReadDemo {
  std::vector<RecordingFacts> matches;
  std::string error;
  bool read = false;
};

bool write_picture(const fs::path& file, const ge::ui::Image& p, bool png, std::string& error) {
  const std::vector<uint8_t> bytes =
      png ? ge::lab::encode_png_rgb(p.width, p.height, p.rgba)
          : ge::capture::encode_jpeg(p.width, p.height, p.rgba, kQuality, false);
  std::error_code ec;
  fs::create_directories(file.parent_path(), ec);
  const fs::path part = file.string() + ".part";
  if (ge::lab::write_file(part.string(), bytes)) {
    fs::rename(part, file, ec);
    if (!ec) return true;
  }
  fs::remove(part, ec);
  error = "it could not be written to " + file.string();
  return false;
}

}  // namespace

int demo_pictures_main(const Args& args, const SearchPath& open, const BaseGame& base) {
  const auto refuse = [](const std::string& why) {
    out::error("shooters_edge: -demopictures: " + why + "; see docs/replays.md § Pictures");
    return 2;
  };
  if (args.format != "jpeg" && args.format != "jpg" && args.format != "png")
    return refuse("--format=" + args.format + " is none it writes: choose jpeg or png");
  const bool png = args.format == "png";
  std::vector<PicturedDemo> asked;
  std::string error;
  if (!pictures_asked(args.demopictures, args.out, asked, error)) return refuse(error);
  if (asked.empty()) return refuse("no demo lies in " + args.demopictures);
  auto device = ge::gpu::create_device({.label = "demopictures", .validation = 0});
  if (!device) return refuse("no GPU device");
  const int width = args.size_given ? args.width : 1280;
  const int height = args.size_given ? args.height : 1024;

  std::map<std::string, std::unique_ptr<PicturedGame>> games;  // null: its files don't open
  const auto game_of = [&](const std::string& id) -> PicturedGame* {
    const auto [at, fresh] = games.try_emplace(id);
    if (!fresh) return at->second.get();
    const pf::GameProfile* row = pf::find_game(id);
    if (row == nullptr) return nullptr;
    auto g = std::make_unique<PicturedGame>();
    g->adapter = &adapter_of(*row);
    if (id == args.profile) {
      g->basedir = args.basedir, g->folder = args.game;
      g->files = &open;
    } else {
      const ge::classic::content::Profile& content = pf::content_of(*row);
      std::string why;
      if (base.dir(id).empty()) return nullptr;  // said once a demo
      if (!check_game_folder(base.dir(id), &g->basedir, &why, content)) {
        out::status("demopictures: " + why);
        return nullptr;
      }
      g->folder = client::game_of(g->basedir, content);
      g->own = std::make_unique<SearchPath>();
      if (!open_game_dir(g->basedir, g->folder, *g->own, why, content)) {
        out::status("demopictures: " + why);
        return nullptr;
      }
      g->files = g->own.get();
    }
    g->boards = std::make_unique<MatchBoards>(*g->adapter, *g->files);
    at->second = std::move(g);
    return at->second.get();
  };

  size_t made = 0, kept = 0, failed = 0;
  const auto pass = [&](const fs::path& demo, const std::string& why) {
    out::status("demopictures: " + demo.string() + ": " + why);
    failed++;
  };
  const auto picture = [&](const PicturedDemo& demo, const ReadDemo& read) {
    if (!read.read) return pass(demo.demo, read.error);
    if (!read.error.empty()) out::status("demopictures: " + demo.demo.string() + ": " + read.error);
    for (size_t n = 0; n < read.matches.size(); n++) {
      const RecordingFacts& f = read.matches[n];
      const fs::path file = picture_file(demo, n, read.matches.size(), png ? ".png" : ".jpg");
      std::error_code ec;
      if (!args.again && fs::exists(file, ec)) {
        kept++;
        continue;
      }
      PicturedGame* game = game_of(f.game);
      if (game == nullptr) {
        pass(demo.demo, "the files of its game (" + f.game + ") are not here");
        return;
      }
      ge::ui::Image image = game->still(*device, f.map, width, height);
      if (!game->boards->draw(f, image)) {
        pass(demo.demo, "nobody played on " + f.map);
        continue;
      }
      if (std::string why; !write_picture(file, image, png, why)) {
        pass(demo.demo, why);
        continue;
      }
      made++;
      out::status("demopictures: made " + file.string());
    }
  };
  for (size_t at = 0; at < asked.size(); at += kAtOnce) {
    std::vector<std::future<ReadDemo>> reads;
    const size_t end = std::min(asked.size(), at + kAtOnce);
    reads.reserve(end - at);
    for (size_t i = at; i < end; i++)
      reads.push_back(std::async(std::launch::async, [&demo = asked[i].demo] {
        ReadDemo r;
        r.read = read_pictured(demo, r.matches, r.error);
        return r;
      }));
    for (size_t i = at; i < end; i++) picture(asked[i], reads[i - at].get());
  }
  out::status("demopictures: " + std::to_string(made) + " made, " + std::to_string(kept) +
              " there already, " + std::to_string(failed) + " not made, of " +
              std::to_string(asked.size()) + (asked.size() == 1 ? " demo" : " demos"));
  return made + kept > 0 ? 0 : 2;
}

}  // namespace shooters_edge::client
