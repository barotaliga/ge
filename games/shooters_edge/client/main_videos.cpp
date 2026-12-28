// VIDEOS SAVED FROM THE WINDOW: DEMOS' V and E, V over a demo watched and the console's
// `demo_video`, each handed to the saver that makes them beside the game (video_save.hpp).
//
// A demo that is a file is made again from that file. What is no file as it is watched (a live
// broadcast, another player's eye in its replay, one recording of a series) is written out first,
// for the video alone.
//
// ge:summary The window's videos: the menu's, the key's and the console's asks given to the saver
// ge:keywords demo_video save-video videos-folder wire_videos videos_frame main-stages
// ge:skill shooter replay
#include "shooters_edge/client/main_internal.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "platform/reveal.hpp"
#include "shooter/demo_transport.hpp"
#include "shooters_edge/client/demo_playback.hpp"
#include "shooters_edge/client/demo_share.hpp"
#include "shooters_edge/client/video_save.hpp"
#include "shooters_edge/menu/game_menu.hpp"

namespace shooters_edge::client::detail::main_window {
namespace {

namespace cl = shooters_edge::client;
namespace fs = std::filesystem;

cl::VideoPlace place_now(const MainRun& r) {
  cl::VideoPlace place{.game = r.args.profile,
                       .basedir = r.args.basedir,
                       .folder = r.args.game,
                       .home = r.early.data.folders.root,
                       .videos = (fs::path(r.early.files.own) / "videos").string()};
  for (const auto& [id, dir] : r.early.data.folders.games)  // a game's own folder (fs_data_game)
    place.sets.emplace_back("fs_data_" + id, dir);
  // What a video is made with is kept in video.cfg and not in the player's config, so what was
  // typed here goes along.
  for (const std::string_view name : {"demo_video_size", "demo_video_fps", "demo_video_codec",
                                      "demo_video_text", "demo_video_messages", "demo_video_hud"})
    if (const ge::console::Cvar* c = r.early.console.cvars().find(name);
        c != nullptr && c->value != c->fallback)
      place.sets.emplace_back(name, c->value);
  return place;
}

// The demo watched as a file the video can be made from; none when it cannot be written.
std::optional<cl::VideoAsk> watched_file(const MainRun& r) {
  const cl::Timedemo& t = r.early.bench;
  cl::VideoAsk ask{.demo = t.name};
  if (t.found.empty() || (!r.tv_watch.on && t.demo.series == nullptr)) return ask;
  static int written = 0;
  std::error_code ec;
  const fs::path p =
      fs::temp_directory_path(ec) / ("se-video-" + std::to_string(cl::this_process()) + "-" +
                                     std::to_string(++written) + ".recording");
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char*>(t.demo.bytes.data()),
          static_cast<std::streamsize>(t.demo.bytes.size()));
  f.close();
  if (!f) {
    fs::remove(p, ec);
    return std::nullopt;
  }
  ask.demo = p.string();
  ask.temporary = true;
  ask.name = r.tv_watch.on ? "broadcast"
                           : fs::path(t.demo.series->names[t.demo.series_at]).stem().string();
  return ask;
}

// "duel-1m20s": a moment's file beside the demo's own.
std::string moment_name(const std::string& name, double from_s) {
  const int s = static_cast<int>(from_s);
  return name + "-" + std::to_string(s / 60) + "m" + std::to_string(s % 60) + "s";
}

// The maps' pictures for DEMOS, of the game loaded now.
void pictures_frame(MainRun& r, double t) {
  const cl::SearchPath& files = r.early.files;
  if (r.adapter.game == nullptr) return;
  const std::string of =
      r.args.profile + "|" + r.args.basedir + "|" + r.args.game + (files.multiplayer ? "|mp" : "");
  if (of != r.early.map_pictures_of) {
    r.early.map_pictures_of = of;
    r.early.map_pictures.show_game(place_now(r), files);
  }
  const bool level = r.early.listen.server || r.early.remote.active || r.early.bench.active;
  r.early.map_pictures.frame(t, level && !r.early.game_menu.open());
}

void take_wish(MainRun& r) {
  cl::DemoPlayback& p = r.early.playback;
  const cl::VideoWish wish = std::exchange(p.video_wish, {});
  if (wish.of == cl::VideoWish::Of::none) return;
  ge::console::Console& con = r.early.console;
  const cl::Timedemo& t = r.early.bench;
  if (!t.active) {
    con.print("There is no demo to make a video of. Play one first, or press V on it in DEMOS.");
    return;
  }
  std::optional<cl::VideoAsk> ask = watched_file(r);
  if (!ask) {
    con.print("The video could not be started: there is no room for the recording on this disk.");
    return;
  }
  // The timeline of a replay's own recording, and of a series' later ones, begins further on.
  const double begins = t.entry_timeline.t;
  const double length = r.tv_watch.on ? t.timeline.t : p.scan.length_s;
  if (wish.of != cl::VideoWish::Of::all) {
    cl::VideoMoment m{wish.from_s, wish.to_s};
    if (wish.of == cl::VideoWish::Of::moment)
      m = cl::video_moment(cl::replay_on(p.replays) ? &p.replays.view.on : nullptr,
                           p.highlights.list, t.timeline.t, length);
    ask->from_s = std::max(0.0, m.from_s - begins);
    ask->to_s = std::max(ask->from_s + 1, m.to_s - begins);
    if (!ask->name.empty()) ask->name = moment_name(ask->name, m.from_s);
    ask->track = t.demo.track;
  } else {
    ask->length_s = std::max(0.0, length - begins);
    if (p.autotrack == 0) ask->track = t.demo.track;
  }
  r.save_settings();  // the video is made with the player's settings as they are now
  con.print(r.early.videos.save(std::move(*ask), place_now(r)));
}

}  // namespace

void wire_videos(MainEarly& early) {
  cl::VideoSaver& videos = early.videos;
  early.game_menu.demos().set_videos(
      {.words = [&videos](const std::string& path) { return videos.words(path); },
       .saved = [&videos](const std::string& path) { return videos.saved(path); }});
  early.game_menu.demos().set_pictures(
      [&pictures = early.map_pictures](const std::string& map) { return pictures.of(map); });
  early.game_menu.servers().preview.picture =
      [&pictures = early.map_pictures](const std::string& map) { return pictures.of(map); };
  early.game_menu.servers().preview.apart =
      [&pictures = early.map_pictures](const std::string& map) { return pictures.apart(map); };
  early.console.add_command(
      "demo_video",
      "demo_video [all|<from> <to>|stop]: Saves the moment of the demo you are watching as a video "
      "with its sound, in the videos folder. all saves the whole demo, two times (1:20 1:45) save "
      "that piece of it, stop stops every video being saved.",
      [&videos, &p = early.playback](ge::console::Console& c, const ge::console::Args& a) {
        using Of = cl::VideoWish::Of;
        if (a.size() < 2) {
          p.video_wish = {.of = Of::moment};
        } else if (a[1] == "all") {
          p.video_wish = {.of = Of::all};
        } else if (a[1] == "stop") {
          c.print(videos.stop_all());
        } else {
          const double from = ge::shooter::parse_clock(a[1]);
          const double to = a.size() > 2 ? ge::shooter::parse_clock(a[2]) : -1;
          if (from < 0 || to <= from)
            c.print("Usage: demo_video [all|<from> <to>|stop], the times as 1:20 or in seconds.");
          else
            p.video_wish = {.of = Of::piece, .from_s = from, .to_s = to};
        }
      });
  early.console.set_command_related("demo_video",
                                    "demo_video_size demo_video_fps demo_video_codec playdemo");
}

void videos_frame(MainRun& r, double t) {
  cl::VideoSaver& videos = r.early.videos;
  ge::console::Console& con = r.early.console;
  shooters_edge::menu::GameMenu& menu = r.early.game_menu;
  if (const std::string demo = menu.take_video(); !demo.empty()) {
    if (videos.making(demo)) {
      con.print(videos.stop(demo));
    } else {
      r.save_settings();
      const ge::replay::RecordingFacts* f = menu.demos().selection();
      cl::VideoAsk ask{.demo = demo};
      if (f != nullptr && f->path == demo && f->duration_ms > 0)
        ask.length_s = static_cast<double>(f->duration_ms) / 1000;
      con.print(videos.save(std::move(ask), place_now(r)));
    }
  }
  if (const auto share = menu.take_share()) {  // X on DEMOS
    using What = shooters_edge::menu::DemosShare::What;
    if (share->what == What::moment) {
      r.save_settings();
      con.print(videos.save({.demo = share->path,
                             .name = share->name,
                             .from_s = share->from_s,
                             .to_s = share->to_s,
                             .track = share->slot},
                            place_now(r)));
    } else {
      std::string why;
      // Beside the game's own folder: in it, the copy would be listed as a second recording.
      const fs::path to = fs::path(r.early.files.own).parent_path() / "shared";
      const std::string file = cl::share_demo(*share, r.early.files.vfs, to, why);
      if (!file.empty()) ge::platform::reveal(file, false, &why);  // shown, to be sent on
      menu.demos().tell(file.empty() ? why  // the foot has room for the name alone
                                     : "Copied as " + fs::path(file).filename().string());
      con.print(file.empty() ? why : "Copied to " + file);
    }
  }
  if (const std::string file = menu.take_video_shown(); !file.empty()) {
    std::string why;
    if (!ge::platform::reveal(file, false, &why)) con.print(why);
  }
  pictures_frame(r, t);
  take_wish(r);
  for (const std::string& line : videos.frame(t)) con.print(line);
}

}  // namespace shooters_edge::client::detail::main_window
