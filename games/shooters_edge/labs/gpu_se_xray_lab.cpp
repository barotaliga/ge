// LAB `se-xray`: THE PLAYERS THE WALLS HIDE, SHOWN TO A WATCHER (demo_xray, client/tv/xray.hpp over
// render/xray.hpp). A real game folder's recording (`--basedir`, `--game`, `--demo`) is drawn at
// `--at` seconds as a demo exported as a video draws it, once with each mode: nothing, the
// outlines, the wireframes, both, and both in `--color` within `--range`. What changed from the
// plain picture is counted.
//
// What to look for: a line one pixel wide round each player behind a wall and nothing round one in
// the open; the wireframes only where the wall hides them; no player past the range.
//
// With no --basedir (the smoke run, which has no game's files) it reads nothing.
//
// ge:summary Lab: a real recording drawn with demo_xray's outlines and wireframes, each mode
// ge:keywords lab se-xray demo_xray through-walls outline wireframe spectator tv demo-video
// ge:skill shooter render labs
// ge:test tests/shooters_edge_xray_test.cpp
#include <cstdio>
#include <string>
#include <vector>

#include "core/output.hpp"
#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;

struct Mode {
  const char* id;
  int mode;
  bool coloured;
  const char* words;
};

constexpr Mode kModes[] = {
    {"plain", 0, false, "demo_xray 0: the picture as it is"},
    {"outline", 1, false, "demo_xray 1: a line round each hidden player"},
    {"wire", 2, false, "demo_xray 2: each hidden player's wireframe"},
    {"both", 3, false, "demo_xray 3: outline and wireframe"},
    {"colour", 3, true, "demo_xray 3 in demo_xray_color, out to demo_xray_range"},
};

void run(gl::Lab& lab) {
  auto device = ge::gpu::create_device({.label = "se-xray", .validation = 0});
  if (!device) {
    lab.note("no GPU device: nothing drawn");
    return;
  }
  lab.note("adapter: " + ge::gpu::adapter_line(*device));
  const std::string basedir = lab.arg("basedir");
  if (basedir.empty()) {
    lab.note("no --basedir: no game's recording to draw (the smoke run)");
    return;
  }
  cl::SearchPath files;
  std::string error;
  if (!cl::open_game_dir(basedir, lab.arg("game"), files, error)) {
    lab.fail(error, "Pass --basedir=<the folder that holds the game folder>. Skill: shooter.");
    return;
  }
  const auto size = lab.arg_nums("size");
  const shooters_edge::profiles::GameProfile* q2 = shooters_edge::profiles::find_game("q2");
  gl::Picture plain;
  for (const Mode& m : kModes) {
    cl::XraySettings xray;
    xray.mode = m.mode;
    xray.range = lab.arg_num("range");
    if (m.coloured) {
      xray.colour = lab.arg("color");
    } else {
      xray.range = 0;
    }
    cl::DemoVideoOptions o;
    o.demo = lab.arg("demo");
    o.width = size.size() > 0 ? static_cast<int>(size[0]) & ~1 : 960;
    o.height = size.size() > 1 ? static_cast<int>(size[1]) & ~1 : 540;
    o.fps = 30;
    o.from_s = lab.arg_num("at");
    o.seconds = 0.2;
    o.track = static_cast<int>(lab.arg_num("track"));
    o.codec = "";
    o.container = "mkv";
    o.sound = false;
    o.xray = &xray;
    if (q2 != nullptr && lab.arg("game") == shooters_edge::profiles::content_of(*q2).base_dir)
      o.game = &cl::adapter_of(*q2);
    std::vector<uint8_t> bytes;
    o.memory = &bytes;
    gl::Picture last;
    const auto keep = [&](int64_t, double, const gl::Picture& p) { last = p; };
    cl::DemoVideoReport r;
    if (!cl::demo_video(*device, files, o, r, error, keep) || last.rgba.empty()) {
      lab.fail("se-xray: " + o.demo + ": " + (error.empty() ? "no picture" : error),
               "Read the reason above. Skill: shooter.");
      return;
    }
    if (m.mode == 0) plain = last;
    size_t changed = 0;
    if (plain.rgba.size() == last.rgba.size())
      for (size_t i = 0; i < last.rgba.size(); i += 4)
        changed += plain.rgba[i] != last.rgba[i] || plain.rgba[i + 1] != last.rgba[i + 1] ||
                   plain.rgba[i + 2] != last.rgba[i + 2];
    lab.metric(std::string(m.id) + ".changed-pixels", static_cast<double>(changed), "count",
               gl::Det::measured);
    char at[32];
    std::snprintf(at, sizeof at, "%.1f", o.from_s);
    lab.shot({m.id,
              std::string("DEMO_XRAY ") + std::to_string(m.mode) + (m.coloured ? " COLOURED" : ""),
              std::string(m.words) + ", " + r.found + " at " + at + " s, " +
                  std::to_string(changed) + " pixels changed from the plain picture.",
              "players behind walls outlined or wireframed; players in the open untouched",
              {{"demo", o.demo},
               {"at", at},
               {"color", m.coloured ? xray.colour : "255 255 255"},
               {"range", m.coloured ? lab.arg("range") : "0"}}},
             last, gl::Det::measured);
  }
}

const gl::LabSpec kSpec{
    "se-xray",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/client/tv/xray, engine/render/xray (players through walls for watchers)",
    "shooter",
    "Does a watcher see the players the walls hide, outlined or as wireframes, and only those?",
    {{"basedir", "", "a folder holding a game folder (none: the smoke run draws nothing)"},
     {"game", ge::classic::content::kProfiles[0].base_dir.data(),
      "the game folder under --basedir"},
     {"demo", "demo1", "the recording, by name or path"},
     {"at", "30", "the moment drawn, s on the recording's timeline"},
     {"track", "-1", "the slot a multiview recording's view rides (-1: the lowest playing)"},
     {"size", "960,540", "the picture's width and height, px"},
     {"color", "255 64 64", "the coloured picture's demo_xray_color"},
     {"range", "1500", "the coloured picture's demo_xray_range, map units"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
