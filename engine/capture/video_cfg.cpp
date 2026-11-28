// video.cfg for any game: the settings a demo video is made with (video_cfg.hpp).
//
// ge:summary video.cfg's cvars, its built-in defaults and the order it is read in
// ge:keywords video-cfg demo_video_size demo_video_fps demo_video_codec demo_video_text reset
// ge:skill replay console
// ge:test tests/shooters_edge_demo_caption_test.cpp
#include "capture/video_cfg.hpp"

#include <system_error>
#include <utility>

namespace ge::capture {

namespace con = ge::console;

void add_video_cvars(con::Console& c, VideoSettings* out) {
  con::Cvars& cv = c.cvars();
  cv.bind({.name = "demo_video_size",
           .fallback = "1080p",
           .help = "-demovideo's picture: WxH or 480p, 720p, 1080p, 1440p, 4k (--resolution wins)",
           .kind = con::CvarKind::text},
          &out->size);
  cv.bind({.name = "demo_video_fps",
           .fallback = "60",
           .help = "-demovideo's pictures a second (--fps wins)",
           .min = 1,
           .max = 240},
          &out->fps);
  cv.bind({.name = "demo_video_codec",
           .fallback = "auto",
           .help = "-demovideo's codec: auto, h264, hevc, av1, none (--codec wins)",
           .kind = con::CvarKind::text},
          &out->codec);
  cv.bind({.name = "demo_video_text",
           .fallback = "1",
           .help = "1: -demovideo writes the map, the clock, whose eyes and the score in the upper "
                   "left, in the packs' console font when they have one",
           .kind = con::CvarKind::boolean},
          &out->text);
  cv.bind({.name = "demo_video_messages",
           .fallback = "1",
           .help = "1: -demovideo shows what the recorded player read: the chat (say, say_team), "
                   "the pickups and deaths under the words, the centre prints in the middle",
           .kind = con::CvarKind::boolean},
          &out->messages);
  cv.bind({.name = "demo_video_hud",
           .fallback = "1",
           .help = "1: -demovideo draws the status bar off the demo's stats",
           .kind = con::CvarKind::boolean},
          &out->hud);
}

std::string video_defaults(const con::Cvars& cvars, const VideoLook& look) {
  std::string out = "// video.cfg's built-in defaults: the newer look, as the engine ships it\n";
  for (std::string_view name : look.cvars)
    if (cvars.find(name) != nullptr) out += "reset " + std::string(name) + "\n";
  if (!look.prefix.empty())
    for (const con::Cvar* v : cvars.sorted())
      if (v->name.rfind(look.prefix, 0) == 0) out += "reset " + v->name + "\n";
  return out;
}

std::filesystem::path apply_video_cfg(con::Console& c, const VideoLook& look,
                                      const std::vector<std::filesystem::path>& dirs,
                                      const std::vector<std::string>& plus) {
  c.execute(video_defaults(c.cvars(), look));
  std::filesystem::path read;
  for (const std::filesystem::path& d : dirs) {
    std::error_code ec;
    if (d.empty() || !std::filesystem::is_regular_file(d / kVideoCfgFile, ec)) continue;
    // Read through the console, so a mistake in it is named by file and line like any cfg's.
    std::vector<std::filesystem::path> search = c.search_path();
    c.set_search_path({d});
    c.exec_file(kVideoCfgFile);
    c.run();
    c.set_search_path(std::move(search));
    read = d / kVideoCfgFile;
    break;
  }
  c.append_command_line(plus);
  c.run();
  c.cvars().apply_latched();
  return read;
}

}  // namespace ge::capture
