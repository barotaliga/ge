// The report of a demo made into a video, and `-demovideo`'s run on the command line, for a person
// there or for the window beside it that asked for the video (video_save.hpp).
//
// ge:summary demo_video_lines and demo_video_main: -demovideo's flags, settings, report, progress
// ge:keywords demo-video demovideo demo_video_main demo_video_lines beside progress video-cfg
// ge:skill shooter replay
// ge:test tests/shooters_edge_video_save_test.cpp
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include "capture/phone.hpp"
#include "capture/video.hpp"
#include "core/output.hpp"
#include "core/side_work.hpp"
#include "gpu/device.hpp"
#include "server/process.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/demos/video_save.hpp"

namespace shooters_edge::client {

std::vector<std::string> demo_video_lines(const DemoVideoOptions& o, const DemoVideoReport& r) {
  const auto num = [](double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%g", v);
    return std::string(b);
  };
  const auto clock = [](double s) {
    const auto t = static_cast<long long>(std::floor(std::max(0.0, s) + 1e-3));
    char b[32];
    std::snprintf(b, sizeof b, "%lld:%02lld", t / 60, t % 60);
    return std::string(b);
  };
  std::vector<std::string> out;
  out.push_back("demovideo: " + r.found + " (" + r.format + ") -> " +
                (o.file.empty() ? std::string("memory") : o.file));
  if (!r.highlight.empty() || r.from_s > 0)
    out.push_back("demovideo: the clip " + clock(r.from_s) + " to " + clock(r.to_s) +
                  (r.highlight.empty() ? "" : ": " + r.highlight));
  if (o.autotrack || !r.autotrack.cuts.empty())
    out.push_back("demovideo: autotrack: " + std::to_string(r.autotrack.cuts.size()) +
                  " cuts to the hottest player over " + clock(r.autotrack.length_s));
  out.push_back("demovideo: " + std::to_string(r.frames) + " pictures, " + num(r.seconds) + " s, " +
                std::to_string(r.levels) + " levels, " + std::to_string(o.width) + "x" +
                std::to_string(o.height) + " at " + num(o.fps) + " fps, " + r.container + " " +
                r.codec + ", " + std::to_string(r.bytes) + " bytes, on " + r.adapter);
  out.push_back("demovideo: " + std::to_string(r.sounds) + " sounds, " + std::to_string(r.loops) +
                " loops, " + std::to_string(r.missing_sounds) + " names no pack has; voice " +
                std::to_string(r.voice_frames) + " frames in " + std::to_string(r.voice_messages) +
                " messages, " + std::to_string(r.voice_concealed) + " concealed");
  if (r.anywhere) out.emplace_back(kPlaysAnywhere);
  for (const std::string& note :
       upload_notes(o.file, r.seconds, ge::capture::upright(o.width, o.height)))
    out.push_back("demovideo: " + note);
  const std::string words = r.text_font == "cache"   ? "the packs' console font, enhanced"
                            : r.text_font == "packs" ? "the packs' console font"
                            : r.text_font.empty()    ? ""
                                                     : "the engine's charset";
  out.push_back("demovideo: the words " + (words.empty() ? "off" : "in " + words) +
                ", the status bar " +
                (o.hud ? (r.hud_art == "packs" ? "in the packs' pictures" : "in the free pictures")
                       : std::string("off")));
  return out;
}

namespace out = ge::core::output;
namespace fs = std::filesystem;

namespace {

// THE VIDEO MADE FOR A WINDOW (`--beside`, video_save.hpp): what this program tells it, and where
// the file stands until it is whole. Does nothing for a person's own `-demovideo`.
struct Beside {
  long window = 0;
  fs::path folder = {}, part = {};
  std::string name = {}, ext = {};
  std::chrono::steady_clock::time_point told = {}, looked = {};

  void say(const VideoLine& l) const {
    if (window == 0) return;
    out::status(video_line(l));
    std::fflush(nullptr);  // into the log now, not when a buffer is full
  }
  int refuse(std::string why) const {
    for (const std::string_view agents : {"; next", "; see docs/"})  // the player reads the rest
      if (const size_t at = why.find(agents); at != std::string::npos) why.resize(at);
    say({.kind = VideoLine::Kind::failed, .words = std::move(why)});
    return 2;
  }
  // The file to write in place of `args.video`, `codec` picking its kind.
  std::string begin(const Args& args, const std::string& codec, const DemoVideoOptions& o) {
    window = args.beside;
    if (window == 0) return args.video;
    ge::core::give_way();  // before the device: the threads it starts give way too
    const fs::path asked = args.video;
    folder = asked.parent_path(), name = asked.filename().string();
    ext = "mkv";  // uncompressed
    if (const std::string named = asked.extension().string();
        named == ".mp4" || named == ".webm" || named == ".mkv" || named == ".gif") {
      ext = named.substr(1), name = asked.stem().string();  // the kind asked for
    } else if (!codec.empty()) {
      ge::capture::VideoEncoder probe;  // what `auto` is on this machine
      std::string why;
      probe.open(codec, {.width = o.width, .height = o.height, .fps = o.fps}, why);
      ext = probe.codec() == ge::capture::VideoCodec::kAv1 ? "webm" : "mp4";
    }
    std::error_code ec;
    fs::create_directories(folder, ec);
    part = video_part(folder, this_process(), ext);
    return part.string();
  }
  void picture(double at_s, double of_s) {
    if (window == 0) return;
    const auto now = std::chrono::steady_clock::now();
    if (now - told >= std::chrono::milliseconds(300)) {
      told = now;
      say({.kind = VideoLine::Kind::at, .at_s = at_s, .of_s = of_s});
    }
    if (now - looked < std::chrono::seconds(1)) return;
    looked = now;
    if (ge::server::process_alive(window)) return;
    std::error_code ec;  // the window is gone, and nobody waits for this
    fs::remove(part, ec);
    std::_Exit(3);
  }
  int end(bool made, const std::string& error) const {
    std::error_code ec;
    if (window == 0) return made ? 0 : 2;
    if (!made) {
      fs::remove(part, ec);
      return refuse(error);
    }
    const fs::path file = video_file(folder, name, ext);
    fs::rename(part, file, ec);
    if (ec) return refuse("Its file could not be put in " + folder.string() + ".");
    say({.kind = VideoLine::Kind::saved, .words = file.string()});
    return 0;
  }
};

}  // namespace

int demo_video_main(ge::console::Console& console, const Args& args, const SearchPath& files,
                    const shooters_edge::look::Picture& picture, const DemoPlayback& playback,
                    const ::shooters_edge::hud::Hud* hud,
                    const ::shooters_edge::view::ViewSettings* hand) {
  const VideoSettings& video = playback.video;
  // A video draws in the newer look, then video.cfg, then the + words again (video_cfg.hpp).
  std::error_code ec;
  const std::filesystem::path cfg = apply_video_cfg(
      console, {std::filesystem::path(files.folder), std::filesystem::current_path(ec)}, args.plus);
  out::status(std::string("shooters_edge: -demovideo in vid_classic ") +
              (picture.classic ? "1" : "0") + ", " +
              (cfg.empty() ? std::string("video.cfg's built-in defaults (no video.cfg in the game "
                                         "folder or here)")
                           : "video.cfg from " + cfg.string()));
  Beside beside{.window = args.beside};
  DemoVideoOptions o;
  o.demo = args.demovideo;
  o.basedir = args.basedir;
  o.folder = args.game;
  // The flags given win; video.cfg's cvars (video_cfg.hpp) fill the rest.
  int width = args.width, height = args.height;
  if (!args.size_given && !size_named(video.size, width, height)) {
    out::error("shooters_edge: demo_video_size \"" + video.size +
               "\" is not WxH or 480p, 720p, 1080p, 1440p, 4k, upright; next: fix it in video.cfg");
    beside.refuse("The size in video.cfg, demo_video_size " + video.size + ", is none it knows.");
    return 2;
  }
  const std::string codec = args.codec_given ? args.codec : video.codec;
  o.width = width & ~1;
  o.height = height & ~1;
  o.fps = args.fps_given ? args.fps : video.fps;
  o.fov = playback.video_fov;
  o.codec = codec == "none" ? "" : codec;
  o.file = beside.begin(args, o.codec, o);
  auto device = ge::gpu::create_device({.label = "demovideo", .validation = 0});
  if (!device) {
    out::error("shooters_edge: no GPU device for -demovideo; see docs/rendering.md");
    beside.refuse("The graphics card could not be used for it.");
    return 1;
  }
  o.hud = video.hud;
  o.hud_from = hud;
  o.hand = hand;
  const shooters_edge::profiles::GameProfile* game =
      shooters_edge::profiles::find_game(args.profile);
  if (game != nullptr) o.game = &adapter_of(*game);  // its own recordings (Quake II's too)
  o.text = video.text;
  o.messages = video.messages;
  o.seconds = args.to > args.from ? args.to - args.from : args.seconds;
  o.from_s = args.from;
  o.highlight = args.highlight;
  o.gif_width = args.gif_width;
  o.track = playback.track;
  o.lerp = playback.lerp != 0;
  o.curve = playback.lerp >= 2;
  o.even = !picture.classic;
  o.autotrack = args.autotrack;
  o.autotrack_many = args.beside != 0 && playback.track < 0;  // nobody picked: the action
  o.picture = &picture;
  o.xray = &playback.xray;  // a recording is watched: demo_xray as in the window
  if (const ge::console::Cvar* c = console.cvars().find("v_deathcam"))  // as in the window
    o.death_cam = c->integer();
  const auto share_of = [&console](const char* name) {
    const ge::console::Cvar* c = console.cvars().find(name);
    return c != nullptr ? c->number : 0.0;
  };
  o.jolt = share_of("v_jolt") * share_of("v_motion");
  DemoVideoReport r;
  std::string error;
  const auto shown = [&](int64_t frame, double t, const ge::lab::Picture&) {
    beside.picture(t - r.from_s, r.length_s);
    if (beside.window == 0 && frame % 300 == 0)
      out::status("demovideo: picture " + std::to_string(frame) + " at " +
                  std::to_string(static_cast<int>(t)) + " s");
  };
  if (!demo_video(*device, files, o, r, error, shown)) {
    out::error("shooters_edge: -demovideo " + args.demovideo + ": " + error +
               "; see docs/shooters-edge.md § A demo as a video");
    return beside.end(false, error);
  }
  for (const std::string& line : demo_video_lines(o, r)) out::status(line);
  return beside.end(true, error);
}

}  // namespace shooters_edge::client
