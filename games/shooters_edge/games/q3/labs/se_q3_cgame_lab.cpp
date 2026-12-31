// The se-q3-cgame lab: a Quake III Arena client game module hosted
// (games/q3/client/q3_cgame_host.hpp) over a recording, as the window would host a mod's: the
// module (`--module`, or the packs' own `vm/cgame.qvm`) starts on the recording's game state and
// draws frames at moments of it; each frame's 2D layer is drawn with the packs' pictures
// (q3_cgame_draw.hpp) over a dark field where the 3D view would be, with the views it asked for
// outlined and counted. The table says what each frame asked for: pictures, views, things in them,
// sounds, lines sent.
//
// Without packs there is no module to run: the lab says so and draws nothing.
//
// ge:summary The se-q3-cgame lab: a Quake III Arena client game module hosted over a recording
// ge:keywords lab se-q3-cgame q3 cgame cgame-host mod-hud recording hosted-module stretch-pic
// ge:skill labs quakec ui
// ge:test tests/shooters_edge_q3_cgame_host_test.cpp
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "console/cvar.hpp"
#include "gen3/oob.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/games/q3/client/q3_cgame_draw.hpp"
#include "shooters_edge/games/q3/client/q3_cgame_host.hpp"
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/games/q3/net/q3_serve_level.hpp"
#include "ui/raster.hpp"

namespace {

namespace cl = ge::classic;
namespace gl = ge::lab;
namespace client = shooters_edge::client;
namespace net = shooters_edge::net;
namespace ui = ge::ui;

bool read_whole(const std::string& path, std::vector<uint8_t>& out) {
  std::FILE* f = std::fopen(path.c_str(), "rb");
  if (f == nullptr) return false;
  uint8_t chunk[65536];
  for (size_t n; (n = std::fread(chunk, 1, sizeof chunk, f)) > 0;)
    out.insert(out.end(), chunk, chunk + n);
  std::fclose(f);
  return true;
}

std::vector<int> times_of(const std::string& list) {
  std::vector<int> out;
  for (size_t at = 0; at < list.size();) {
    const size_t comma = std::min(list.find(',', at), list.size());
    out.push_back(std::atoi(list.substr(at, comma - at).c_str()));
    at = comma + 1;
  }
  return out;
}

// The frame's picture: a dark field, the 2D layer and the HUD's figures, the views outlined.
gl::Picture draw(client::Q3HudArt& art, client::Q3HudFigures& figures, const client::Q3Cgame& cg,
                 const client::Q3CgameFrame& frame, int w, int h, int& missing) {
  ui::Image target = ui::make_image(w, h, ui::Color{0.09F, 0.1F, 0.12F, 1});
  ui::DrawList dl;
  dl.begin(w, h);
  missing += client::draw_q3_cgame_frame(dl, figures, art, client::q3_cgame_module(cg), frame);
  for (const client::Q3CgameScene& s : frame.scenes) {
    ui::Box b;
    b.rect = {static_cast<float>(s.x), static_cast<float>(s.y), static_cast<float>(s.w),
              static_cast<float>(s.h)};
    b.fill = ui::solid({0, 0, 0, 0});
    b.border = 1;
    b.border_color = {0.4F, 0.6F, 0.9F, (s.flags & 1) != 0 ? 0.35F : 0.8F};
    b.feather = 0;
    dl.box(b);
  }
  ui::render(dl, target);
  gl::Picture pic;
  pic.width = target.width, pic.height = target.height, pic.rgba = std::move(target.rgba);
  return pic;
}

void run(gl::Lab& lab) {
  cl::content::SearchPath files;
  bool have_pack = false;
  for (std::string rest = lab.arg("pack"); !rest.empty();) {
    const size_t comma = rest.find(',');
    const std::string path = rest.substr(0, comma);
    rest = comma == std::string::npos ? std::string() : rest.substr(comma + 1);
    std::vector<uint8_t> bytes;
    std::string error;
    if (!read_whole(path, bytes) ||
        !cl::content::add_archive(files, path, std::move(bytes), error)) {
      lab.fail("se-q3-cgame: the pack " + path + " does not read" +
                   (error.empty() ? std::string() : ": " + error),
               "next: pass --pack=<the game's pak0.pk3,...>");
      return;
    }
    have_pack = true;
  }
  gl::LabTable table{"What each frame of the hosted client game asked for",
                     {"moment", "server time", "pictures", "no picture", "views", "things",
                      "sounds", "lines sent"},
                     {}};
  if (!have_pack) {
    lab.note("No packs given (--pack): there is no client game module to host.");
    lab.table(std::move(table), gl::Det::deterministic);
    return;
  }
  std::vector<uint8_t> module_bytes;
  std::vector<uint8_t> store;
  if (const std::string path = lab.arg("module"); !path.empty()) {
    if (!read_whole(path, module_bytes)) {
      lab.fail("se-q3-cgame: the module " + path + " does not read", "next: pass a .qvm file");
      return;
    }
  } else {
    const std::span<const uint8_t> found = cl::content::find_file(files, "vm/cgame.qvm", store);
    module_bytes.assign(found.begin(), found.end());
  }
  std::string demo_name = lab.arg("demo");
  if (demo_name.empty())
    for (const char* ext : {".dm_68", ".dm_67", ".dm_66"})
      if (const auto names = cl::content::files_in(files, "demos/", ext); !names.empty()) {
        demo_name = names.front();
        break;
      }
  std::vector<uint8_t> demo_store;
  const std::span<const uint8_t> demo = cl::content::find_file(files, demo_name, demo_store);
  if (module_bytes.empty() || demo.empty()) {
    lab.fail("se-q3-cgame: the packs hold no client game module or no recording",
             "next: pass --module=<cgame.qvm> and --demo=<demos/name.dm_68>");
    return;
  }
  cl::content::MaterialSet materials = cl::content::open_materials(files);
  client::Q3HudArt art;
  client::Q3HudFigures figures;
  art.files = &files;
  art.materials = &materials.book;

  ge::console::Cvars cvars(false);
  client::Q3CgameHost host;
  host.core.cvars = &cvars;
  host.core.read = cl::content::file_reader(files);
  host.core.date_seconds = 1733400000;
  host.width = 640, host.height = 480;
  host.bounds = [&figures, &art](std::string_view model, ge::shooter::Vec3f& lo,
                                 ge::shooter::Vec3f& hi) {
    return client::q3_figure_bounds(figures, art, model, lo, hi);
  };
  host.has = [&files](std::string_view name) {
    std::vector<uint8_t> scratch;
    return !cl::content::peek_file(files, name, scratch).empty();
  };
  client::Q3DemoReader reader;
  reader.file = demo;
  // Up to the first whole snapshot: the module starts from the game state it follows.
  std::string error;
  client::Q3DemoRead read = client::Q3DemoRead::message;
  while ((read = client::q3_demo_next(reader, error)) == client::Q3DemoRead::message &&
         !reader.news.snapshot_valid) {
  }
  if (read != client::Q3DemoRead::message) {
    lab.fail("se-q3-cgame: the recording " + demo_name + " holds no snapshot: " + error,
             "next: pass another --demo");
    return;
  }
  const net::Q3ServerStream& st = reader.stream;
  // The map the module traces through (the names over the crosshair, its own marks).
  const std::string map_name = ge::gen3::packet_info_value(st.game.strings[0], "mapname");
  net::Q3ServeLevel level;
  std::vector<uint8_t> map_store;
  const std::span<const uint8_t> map_bytes =
      cl::content::find_file(files, "maps/" + map_name + ".bsp", map_store);
  if (!map_bytes.empty() && net::q3_serve_read_level(map_bytes, map_name, level, error)) {
    host.map = &level.collide;
    host.inline_models = static_cast<int32_t>(level.map.models.size());
  }
  lab.note("The map traced through: " + (host.map != nullptr ? map_name : "none (traces clear)"));
  client::Q3Cgame cg;
  if (!client::q3_cgame_load(cg, module_bytes, host, error)) {
    lab.fail("se-q3-cgame: the module does not load: " + error, "next: pass a cgame.qvm");
    return;
  }
  client::Q3CgameFrame frame;
  const bool started = client::q3_cgame_start(cg, st, reader.sequence, st.game.command_sequence,
                                              st.game.client, frame);
  lab.metric("start.printed_lines",
             static_cast<double>(std::count(frame.printed.begin(), frame.printed.end(), '\n')),
             "count");
  if (!started) {
    lab.fail("se-q3-cgame: the module stopped while starting: " + cg.fault,
             "next: read the call it names in q3_cgame_host.cpp");
    return;
  }
  const int32_t first = st.newest.server_time;
  const std::vector<std::pair<std::string, std::string>> inputs = {
      {"demo", demo_name},
      {"module", lab.arg("module").empty() ? "the packs'" : lab.arg("module")}};
  int shot = 0;
  std::vector<std::string> unseen;  // materials drawn that have no picture
  // --listen: a frame every 50 ms of the recording between the shots, as the window draws them,
  // and every sound the module started counted by name (what a player hears from a mod's HUD).
  const bool listen = lab.arg("listen") == "1";
  std::vector<std::pair<std::string, int>> heard;  // by name, in the order first heard
  int local_heard = 0, placed_heard = 0, total_heard = 0;
  const auto count_sounds = [&] {
    for (const client::Q3CgameSound& c : frame.sounds) {
      const std::string name(client::q3_cgame_name(cg, client::Q3CgameName::sound, c.sound));
      auto it = std::find_if(heard.begin(), heard.end(),
                             [&](const auto& row) { return row.first == name; });
      if (it == heard.end()) it = heard.insert(heard.end(), {name, 0});
      ++it->second;
      ++total_heard;
      local_heard += c.local ? 1 : 0;
      placed_heard += c.placed ? 1 : 0;
    }
  };
  int listened_to = 0;
  for (const int offset : times_of(lab.arg("times"))) {
    const int32_t at = first + offset;
    while (listen && listened_to + 50 < offset) {
      listened_to += 50;
      while (st.newest.server_time < first + listened_to &&
             (read = client::q3_demo_next(reader, error)) == client::Q3DemoRead::message) {
      }
      frame.clear();
      if (!client::q3_cgame_frame(cg, st, std::min(first + listened_to, st.newest.server_time),
                                  listened_to, true, frame)) {
        lab.fail("se-q3-cgame: the module stopped in a frame: " + cg.fault,
                 "next: read the call it names in q3_cgame_host.cpp");
        return;
      }
      count_sounds();
      if (read != client::Q3DemoRead::message) break;
    }
    listened_to = offset;
    while (st.newest.server_time < at &&
           (read = client::q3_demo_next(reader, error)) == client::Q3DemoRead::message) {
    }
    frame.clear();
    if (!client::q3_cgame_frame(cg, st, std::min(at, st.newest.server_time), offset, true, frame)) {
      lab.fail("se-q3-cgame: the module stopped in a frame: " + cg.fault,
               "next: read the call it names in q3_cgame_host.cpp");
      return;
    }
    if (listen) count_sounds();
    int missing = 0;
    const gl::Picture pic = draw(art, figures, cg, frame, host.width, host.height, missing);
    size_t things = 0;
    for (const client::Q3CgameScene& s : frame.scenes) things += s.things.size();
    const std::string id = "frame-" + std::to_string(++shot);
    lab.shot({id, "THE HOSTED CLIENT GAME, " + std::to_string(offset / 1000) + " S IN",
              "The client game module's own 2D layer at " + std::to_string(offset) + " ms into " +
                  demo_name +
                  ", drawn with the packs' pictures; the views it "
                  "asked for are outlined (a faint box is a figure on the HUD, its models turned "
                  "in it).",
              "The game's own status bar, crosshair, scores and clock where the game draws them; "
              "the head, "
              "the ammunition's box and the armour turned beside the numbers.",
              inputs},
             pic, gl::Det::measured);
    table.rows.push_back({id, std::to_string(st.newest.server_time),
                          std::to_string(frame.pictures.size()), std::to_string(missing),
                          std::to_string(frame.scenes.size()), std::to_string(things),
                          std::to_string(frame.sounds.size()),
                          std::to_string(frame.console.size() + frame.to_server.size())});
    for (const client::Q3CgamePicture& p : frame.pictures) {
      const std::string name(client::q3_cgame_name(cg, client::Q3CgameName::picture, p.material));
      if (name != "white" && client::q3_hud_picture(art, name) == nullptr &&
          std::find(unseen.begin(), unseen.end(), name) == unseen.end())
        unseen.push_back(name);
    }
    if (read != client::Q3DemoRead::message) break;
  }
  lab.table(std::move(table), gl::Det::measured);
  if (listen) {
    // The sounds it started, heard in place of the window's own event sounds and announcer.
    std::stable_sort(heard.begin(), heard.end(),
                     [](const auto& a, const auto& b) { return a.second > b.second; });
    gl::LabTable sounds{
        "The sounds the hosted client game started, by name", {"sound", "times"}, {}};
    for (const auto& [name, n] : heard) sounds.rows.push_back({name, std::to_string(n)});
    lab.table(std::move(sounds), gl::Det::measured);
    lab.metric("heard.sounds", static_cast<double>(total_heard), "count");
    lab.metric("heard.names", static_cast<double>(heard.size()), "count");
    lab.metric("heard.local", static_cast<double>(local_heard), "count");
    lab.metric("heard.placed", static_cast<double>(placed_heard), "count");
  }
  std::string list;
  for (const std::string& n : unseen)
    list += (list.empty() ? "" : ", ") + (n.empty() ? "(none)" : n);
  lab.note("Materials asked for with no picture in the packs: " + (list.empty() ? "none" : list));
}

const gl::LabSpec kSpec{
    "se-q3-cgame",
    gl::LabKind::picture,
    "game:shooters_edge",
    "A Quake III Arena client game module hosted (games/q3/client/q3_cgame_host.hpp) over a "
    "recording",
    "ui",
    "Does a client game module (a mod's, or the game's own) start, read the recording's snapshots "
    "and server commands, and draw its own HUD with the packs' pictures?",
    {{"pack", "", "the game's packs (comma-separated paths to .pk3 files)"},
     {"module", "", "a cgame.qvm to host; the packs' own when empty"},
     {"demo", "", "the recording in the packs; the first one when empty"},
     {"times", "1000,6000,12000", "ms after the first snapshot to draw a frame at"},
     {"listen", "0", "1: a frame every 50 ms between the shots, and the sounds it starts counted"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
