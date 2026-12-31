// LAB `se-tv-playlists`: PLAYLISTS TO BROWSE (docs/tv.md § Playlists to browse, M57l). A TV node
// holds a folder of playlist files, each with a title and a description (two written in code by
// default, with one recording on the air beside them; the player's own folder with
// `--folder=<dir>`, and `--list=<file>` for what is on the air), and three viewers use the
// viewer's own code (client/tv/tv_program.hpp), the messages moved by hand:
//
//   dee joins on the broadcast, brings the Playlists page up, picks the first playlist and watches
//       it from its start to its end, where the page comes back;
//   eve opens the link dee's address bar read inside that playlist: the same playlist, recording
//       and time;
//   fay stays on the broadcast, and nobody's picking moves her.
//
// The numbers: the playlists the node offered, the recordings dee's playlist walked in order,
// where eve's link started, how much of the run fay was live. The pictures: the Playlists page and
// the strip inside a playlist as the page draws them, on the CPU raster, and each viewer's
// recording over the run.
//
// ge:summary Lab: a TV node's playlists browsed, one watched start to end, a link into one
// ge:keywords lab se-tv-playlists tv playlists browse shelf title description page link watch
// ge:skill replay net labs
// ge:test tests/shooters_edge_tv_program_test.cpp
// Its fixtures are Quake's (its rules, maps or recordings): a build without Quake has no such lab
// (SE_GAMES).
#if SE_BUILT_Q1
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "lab/png.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/tv/tv_playlist_host.hpp"
#include "shooters_edge/client/tv/tv_program.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "tv/node.hpp"
#include "tv/playlist.hpp"
#include "ui/draw.hpp"
#include "ui/image.hpp"
#include "ui/raster.hpp"

namespace {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;
namespace tv = ge::tv;
using ge::core::num::to_fixed;

constexpr double kDt = 1.0 / 60;
constexpr int kKeyPage = 4;  // A: the Playlists page
constexpr int kKeyDown = 81, kKeyEnter = 40;

struct Viewer {
  std::string name;
  int link = 0;
  bool joined = false;
  tv::Watch watch;
  cl::TvProgram program;
  cl::Timedemo t;
  cl::DemoPlayback playback;
  std::vector<std::vector<uint8_t>> up;
  int64_t live_frames = 0, frames = 0;
  gl::Trace place;  // which recording it plays over the run: the broadcast's 0, a playlist's 1..
};

double length_s(const tv::Playlist& p) {
  return static_cast<double>(tv::playlist_round_ms(p)) / 1000.0;
}

// The viewer's overlay as the page draws it, over `under` when a picture was given.
gl::Picture overlay_picture(const cl::TvProgram& p, const cl::Timedemo& t, double now_s,
                            const gl::Picture* under) {
  const int w = 1280, h = 720;
  ge::ui::Image img = ge::ui::make_image(w, h, ge::ui::hex(0x1b2430));
  if (under && under->width > 0 && under->height > 0)
    for (int y = 0; y < h; y++)
      for (int x = 0; x < w; x++) {
        const size_t from =
            (static_cast<size_t>(y * under->height / h) * static_cast<size_t>(under->width) +
             static_cast<size_t>(x * under->width / w)) *
            4;
        const size_t to = (static_cast<size_t>(y) * w + static_cast<size_t>(x)) * 4;
        for (size_t c = 0; c < 3; c++) img.rgba[to + c] = under->rgba[from + c];
      }
  cl::TvProgram shown = p;
  shown.shown_until = now_s + 1;
  ge::ui::DrawList list;
  list.begin(w, h);
  cl::program_draw(list, shown, t, w, h, now_s);
  ge::ui::render(list, img);
  gl::Picture pic;
  pic.width = img.width;
  pic.height = img.height;
  pic.rgba = img.rgba;
  return pic;
}

void run(gl::Lab& lab) {
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ge-se-tv-playlists";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir / "shelf");
  std::string folder = lab.arg("folder"), on_air = lab.arg("list");
  if (folder.empty()) {
    const auto put = [&](const char* name, const std::vector<uint8_t>& bytes) {
      std::ofstream out(dir / name, std::ios::binary);
      out.write(reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size()));
    };
    put("halls.qwd", cl::write_client_demo(cl::loop_script("halls", {0, 0, 24}, 64, 72 * 5)));
    put("yard.mvd", cl::write_multiview_demo(cl::loop_script("yard", {256, 192, 24}, 120, 360)));
    put("pit.qwd", cl::write_client_demo(cl::loop_script("pit", {0, 0, 24}, 48, 72 * 6)));
    put("loop.qwd", cl::write_client_demo(cl::loop_script("loop", {0, 0, 24}, 80, 72 * 30)));
    std::ofstream(dir / "shelf" / "grand final.txt")
        << "title: Reds vs Blues, the grand final\n"
           "description: The whole final, map by map, as it was played\n"
           "../halls.qwd  Map one\n"
           "../yard.mvd   Map two\n"
           "../pit.qwd    The decider\n";
    std::ofstream(dir / "shelf" / "warm-up.txt") << "title: Warm-up\n../pit.qwd\n";
    folder = (dir / "shelf").string();
    if (on_air.empty()) {
      std::ofstream(dir / "air.txt") << "loop.qwd  The house loop\n";
      on_air = (dir / "air.txt").string();
    }
  }
  tv::Node node;
  std::vector<std::string> log;
  std::string error;
  if (!on_air.empty() && !cl::playlist_tv_load(on_air, node, log, error)) {
    lab.fail("se-tv-playlists: " + error, "next: pass --list=<a playlist file> that loads");
    return;
  }
  if (!cl::playlist_tv_shelf(folder, node, log, error) || node.shelf.empty()) {
    std::string what = "se-tv-playlists: no playlist to browse in ";
    what += folder;
    what += ": ";
    what += error;
    lab.fail(what, "next: pass --folder=<a folder of playlist files (*.txt)>");
    return;
  }
  for (const std::string& l : log) lab.note(l);
  const bool air = !node.playlist.entries.empty();
  const tv::NamedPlaylist& picked = node.shelf.front();
  const double picked_s = length_s(picked.list);

  const double seconds = lab.arg_num("seconds");
  const std::optional<gl::Picture> under =
      lab.arg("under").empty() ? std::nullopt : gl::read_png(lab.arg("under"));
  Viewer dee, eve, fay;
  dee.name = "dee";
  eve.name = "eve";
  fay.name = "fay";
  std::vector<Viewer*> viewers{&dee, &eve, &fay};
  const double page_at = 2.0, pick_at = 3.0, link_at = pick_at + std::min(picked_s * 0.4, 8.0);
  bool paged = false, pick_done = false, page_shot = false, strip_shot = false;
  std::string link;
  double link_t = 0, eve_started = -1;
  int link_entry = -1, eve_entry = -1, eve_in = -2;
  std::vector<int> walked;  // the entries of the picked playlist dee played, in order
  bool page_back = false;

  const auto join = [&](Viewer& v, int link_no) {
    v.link = link_no;
    v.joined = true;
    tv::tv_join(node, link_no);
    tv::tv_receive(node, link_no, tv::tv_hello(v.name, false));
    cl::program_ask([&v](std::span<const uint8_t> m) { v.up.emplace_back(m.begin(), m.end()); });
  };
  join(dee, 1);
  join(fay, 3);
  for (int n = 0; n * kDt < seconds; n++) {
    const double now = n * kDt;
    std::array<bool, 128> keys{};
    cl::PlaybackInput tapped;
    if (!paged && now >= page_at && dee.program.have_shelf) {
      // On a node with nothing on the air the page is up already.
      if (!dee.program.browse) {
        keys[kKeyPage] = true;
        tapped.pressed = keys;
        cl::program_input(dee.program, dee.t, tapped, 1280, 720, now);
      }
      paged = true;
    }
    if (paged && !page_shot && dee.program.browse && lab.wants("page")) {
      cl::TvProgram shown = dee.program;
      shown.browse_cursor = air ? 1 : 0;
      lab.shot({"page",
                "THE PLAYLISTS PAGE",
                "Every playlist the node offers with its title, its description, how many "
                "recordings it holds and how long it runs; the broadcast is the first row when "
                "something is on the air",
                "the marked row is the first playlist; the broadcast's row carries ON AIR",
                {{"playlists", std::to_string(node.shelf.size())},
                 {"on the air", air ? "yes" : "nothing"}}},
               overlay_picture(shown, dee.t, now, under ? &*under : nullptr));
      page_shot = true;
    }
    if (paged && !pick_done && now >= pick_at) {
      // Her keys: down to the first playlist when the broadcast's row is above it, then Enter.
      const auto tap = [&](int scancode) {
        std::array<bool, 128> down{};
        down[static_cast<size_t>(scancode)] = true;
        cl::PlaybackInput in;
        in.pressed = down;
        cl::program_input(dee.program, dee.t, in, 1280, 720, now);
      };
      dee.program.browse_cursor = 0;
      if (air) tap(kKeyDown);
      tap(kKeyEnter);
      pick_done = true;
    }
    if (pick_done && link.empty() && now >= link_at && dee.program.in == 0 &&
        dee.program.entry >= 0 && dee.program.want < 0) {
      link = cl::program_share(dee.program, dee.t);
      link_t = dee.t.timeline.t;
      link_entry = dee.program.entry;
      cl::program_open_share(eve.program, "#" + link);
      join(eve, 2);
      if (lab.wants("strip")) {
        lab.shot({"strip",
                  "THE STRIP INSIDE A PLAYLIST",
                  "Dee's strip while she watches the playlist she picked: its title before the "
                  "recording's, Back to live in place of Live, and the Playlists button beside "
                  "the playlist's",
                  "the title starts with the playlist's own title",
                  {{"link", link}}},
                 overlay_picture(dee.program, dee.t, now, under ? &*under : nullptr));
        strip_shot = true;
      }
    }
    for (Viewer* v : viewers) {
      for (const auto& m : v->up)
        if (!tv::tv_receive(node, v->link, m)) {
          std::string what = "se-tv-playlists: the node refused ";
          what += v->name;
          what += "'s message";
          lab.fail(what, "next: read engine/tv/node.cpp's tv_receive");
        }
      v->up.clear();
    }
    tv::tv_update(node, static_cast<int64_t>(now * 1000), [&](int to, std::span<const uint8_t> m) {
      for (Viewer* v : viewers)
        if (v->link == to) return tv::watch_receive(v->watch, m);
      return false;
    });
    const bool sample = n % 15 == 0;
    for (Viewer* v : viewers) {
      if (!v->joined) continue;
      std::string line;
      const cl::ProgramNews news = cl::program_step(
          v->program, v->watch, v->t, v->playback, now,
          [v](std::span<const uint8_t> m) { v->up.emplace_back(m.begin(), m.end()); }, line, error);
      if (news == cl::ProgramNews::failed) {
        std::string what = "se-tv-playlists: ";
        what += v->name;
        what += ": ";
        what += line;
        what += " ";
        what += error;
        lab.fail(what, "next: read client/tv/tv_program.cpp's program_step");
        return;
      }
      if (v->program.entry < 0) continue;
      std::vector<std::string> say;
      const cl::TimedemoStep st =
          cl::playback_step(v->playback, v->t, {}, 1280, 720, kDt, now, say, error);
      if (st == cl::TimedemoStep::error) {
        std::string what = "se-tv-playlists: ";
        what += v->name;
        what += "'s recording stopped: ";
        what += error;
        lab.fail(what, "next: read client/demos/timedemo.cpp");
        return;
      }
      if (st == cl::TimedemoStep::end) cl::program_ended(v->program, now);
      if (v == &dee && pick_done && v->program.in == 0 && v->program.want < 0 &&
          (walked.empty() || walked.back() != v->program.entry))
        walked.push_back(v->program.entry);
      if (v == &dee && pick_done && v->program.at_end && v->program.browse) page_back = true;
      if (v == &eve && eve_started < 0 && news == cl::ProgramNews::none &&
          v->playback.seek_ask < 0) {
        eve_started = v->t.timeline.t;
        eve_entry = v->program.entry;
        eve_in = v->program.in;
      }
      v->frames++;
      if (cl::program_live(v->program, v->t, now)) v->live_frames++;
      if (sample) {
        v->place.x.push_back(now);
        v->place.y.push_back(v->program.in < 0 ? 0.0 : 1.0 + v->program.entry);
      }
    }
  }

  gl::LabTable shelf{"the playlists", {"id", "title", "description", "recordings", "length s"}, {}};
  for (const tv::NamedPlaylist& p : node.shelf)
    shelf.rows.push_back({p.id, p.title, p.description, std::to_string(p.list.entries.size()),
                          to_fixed(length_s(p.list), 1)});
  lab.table(shelf);
  gl::LabTable entries{
      "the playlist dee picked", {"entry", "title", "game", "map", "length s"}, {}};
  for (size_t i = 0; i < picked.list.entries.size(); i++) {
    const tv::PlaylistEntry& e = picked.list.entries[i];
    entries.rows.push_back({std::to_string(i + 1), tv::playlist_title(e), e.game, e.map,
                            to_fixed(static_cast<double>(e.length_ms) / 1000.0, 1)});
  }
  lab.table(entries);
  const double fay_live =
      fay.frames ? static_cast<double>(fay.live_frames) / static_cast<double>(fay.frames) : 0.0;
  lab.metric("shelf.playlists", static_cast<double>(node.shelf.size()), "count");
  lab.metric("picked.recordings", static_cast<double>(picked.list.entries.size()), "count");
  lab.metric("picked.length", picked_s, "s");
  lab.metric("dee.walked", static_cast<double>(walked.size()), "count");
  lab.metric("dee.page-back", page_back ? 1 : 0, "bool");
  lab.metric("link.started-off", eve_started < 0 ? -1 : std::fabs(eve_started - link_t), "s");
  if (air) lab.metric("fay.live-share", fay_live, "share");

  if (dee.program.shelf.size() != node.shelf.size())
    lab.fail(
        "se-tv-playlists: dee was sent " + std::to_string(dee.program.shelf.size()) + " of " +
            std::to_string(node.shelf.size()) + " playlists",
        "next: read engine/tv/node.cpp's shelf message and client/tv/tv_program.cpp's taking it");
  for (size_t i = 0; i < walked.size(); i++)
    if (walked[i] != static_cast<int>(i))
      lab.fail("se-tv-playlists: dee's playlist did not play in its order",
               "next: read client/tv/tv_program.cpp's program_ended");
  // The end is held only when the run is long enough to reach it.
  const bool whole = pick_at + picked_s + 3 < seconds;
  if (whole && (walked.size() != picked.list.entries.size() || !page_back))
    lab.fail("se-tv-playlists: dee played " + std::to_string(walked.size()) + " of " +
                 std::to_string(picked.list.entries.size()) + " recordings, and the page did " +
                 (page_back ? "" : "not ") + "come back",
             "next: read client/tv/tv_program.cpp's program_ended (the end of a picked playlist)");
  if (!whole) lab.note("the run ends before the picked playlist does: its end is not checked");
  if (link.empty() || eve_in != 0 || eve_entry != link_entry || eve_started < 0 ||
      std::fabs(eve_started - link_t) > 1.5)
    lab.fail("se-tv-playlists: eve's link (" + link + ") did not open dee's moment",
             "next: read client/tv/tv_program.cpp's program_open_share (the list word)");
  if (air && fay_live < 0.9)
    lab.fail("se-tv-playlists: fay left the broadcast though only dee picked a playlist",
             "next: read client/tv/tv_program.cpp: a viewer's playlist is its own");
  if (lab.wants("strip") && !strip_shot)
    lab.fail("se-tv-playlists: dee never played the playlist she picked",
             "next: read client/tv/tv_program.cpp's program_open_list");

  if (lab.wants("walk")) {
    gl::LineChart c;
    c.spikes = false;
    c.frame = {"WHAT EACH VIEWER PLAYS",
               "0 is the broadcast; 1, 2, 3 are the recordings of the playlist dee picked",
               "the node's clock (s)",
               "recording",
               1200,
               720};
    for (Viewer* v : viewers) {
      v->place.label = v->name;
      c.traces.push_back(v->place);
    }
    lab.shot({"walk",
              "A PLAYLIST IS ITS VIEWER'S OWN",
              "Dee leaves the broadcast for the playlist and walks it recording by recording; "
              "eve's link drops her into the same playlist where dee stood; fay stays on the "
              "broadcast throughout",
              "dee's line steps 1, 2, 3; eve's starts on dee's step; fay's stays at 0",
              {{"folder", lab.arg("folder").empty() ? "(two written in code)" : "the player's own"},
               {"seconds", lab.arg("seconds")}}},
             gl::to_picture(gl::line_chart(c).plot));
  }
  std::filesystem::remove_all(dir);
}

const gl::LabSpec kSpec{
    "se-tv-playlists",
    gl::LabKind::sim,
    "game:shooters_edge",
    "engine/tv/playlist.hpp (a playlist file's head), client/tv/tv_playlist_host.hpp (setv "
    "--playlists) and client/tv/tv_program.hpp (the viewer's Playlists page)",
    "replay",
    "Does a viewer of a TV node see its playlists with their titles and descriptions, watch one "
    "from its start to its end without moving anyone else, and open a link into one?",
    {
        {"folder", "",
         "a folder of playlist files (*.txt: title:, description:, then a recording a line); "
         "empty: two written in code"},
        {"list", "",
         "the playlist file on the air beside them; empty: one written in code with the default "
         "folder, nothing on the air with the player's own"},
        {"seconds", "30", "the run's length, s"},
        {"under", "",
         "a PNG drawn under the page in the shots (a frame of a recording); empty: a plain ground"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace

#endif  // SE_BUILT_Q1
