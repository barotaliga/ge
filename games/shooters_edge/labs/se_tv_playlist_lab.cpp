// LAB `se-tv-playlist`: A PLAYLIST ON THE AIR (docs/tv.md § A playlist on the air, M57k). A TV
// node broadcasts a list of recordings on one clock (three written in code by default; the
// player's own with `--files=<a.mvd,b.qwd,...>`, any format the game plays), and three viewers
// watch it through the viewer's own code (client/tv/tv_program.hpp), the messages moved by hand:
//
//   ann joins and stays on the broadcast to the end;
//   bo joins later (on a clock of his own), steps to the next recording, then comes back to live;
//   cy opens the link ann's address bar read at one moment: that recording at that time.
//
// The numbers: how far each viewer is from the broadcast's moment while live, how far the two
// live viewers are from each other, and where cy's link started. The pictures: every viewer's
// place in the round against the broadcast's over the run (live is on the broadcast's line), and
// the viewer's strip and playlist as the page draws them, on the CPU raster.
//
// ge:summary Lab: a TV playlist's shared clock held by three viewers; skip, back to live, a link
// ge:keywords lab se-tv-playlist tv playlist broadcast shared-clock live skip share link strip
// ge:skill replay net labs
// ge:test tests/shooters_edge_tv_program_test.cpp
// Its fixtures are Quake's (its rules, maps or recordings): a build without Quake has no such lab
// (SE_GAMES).
#if SE_BUILT_Q1
#include <algorithm>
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

std::vector<std::string> split_list(const std::string& s) {
  std::vector<std::string> out;
  size_t at = 0;
  while (at <= s.size() && !s.empty()) {
    const size_t comma = s.find(',', at);
    const std::string w = s.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
    if (!w.empty()) out.push_back(w);
    if (comma == std::string::npos) break;
    at = comma + 1;
  }
  return out;
}

struct Viewer {
  std::string name;
  int link = 0;
  double clock_off = 0;  // its clock reads the node's plus this
  bool joined = false;
  tv::Watch watch;
  cl::TvProgram program;
  cl::Timedemo t;
  cl::DemoPlayback playback;
  std::vector<std::vector<uint8_t>> up;
  // Measured.
  double worst_live_s = 0;  // the furthest from the broadcast's moment while live
  int64_t live_frames = 0, frames = 0;
  gl::Trace place;  // its place in the round over the run
};

// The seconds into the round that entry `e` at `t_s` is.
double round_place(const tv::Playlist& p, int e, double t_s) {
  double before = 0;
  for (int i = 0; i < e && i < static_cast<int>(p.entries.size()); i++)
    before += static_cast<double>(p.entries[static_cast<size_t>(i)].length_ms) / 1000.0;
  return before + t_s;
}

// The strip (and the playlist when `open`) as the viewer draws them, over `under` when a picture
// was given (a frame of the recording), else over a plain ground.
gl::Picture overlay_picture(const Viewer& v, double now_s, bool open, const gl::Picture* under) {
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
  cl::TvProgram p = v.program;
  p.open = open;
  p.cursor = std::max(p.entry, 0);
  p.shown_until = now_s + 1;
  ge::ui::DrawList list;
  list.begin(w, h);
  cl::program_draw(list, p, v.t, w, h, now_s);
  ge::ui::render(list, img);
  gl::Picture pic;
  pic.width = img.width;
  pic.height = img.height;
  pic.rgba = img.rgba;
  return pic;
}

void run(gl::Lab& lab) {
  // The list: the files given, or three written in code, in a folder of the lab's own.
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ge-se-tv-playlist";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir);
  std::vector<std::string> files = split_list(lab.arg("files"));
  const std::string own_list = lab.arg("list");
  if (files.empty() && own_list.empty()) {
    const auto put = [&](const char* name, const std::vector<uint8_t>& bytes) {
      std::ofstream out(dir / name, std::ios::binary);
      out.write(reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size()));
      files.push_back((dir / name).string());
    };
    put("halls.qwd", cl::write_client_demo(cl::loop_script("halls", {0, 0, 24}, 64, 72 * 14)));
    put("yard.mvd", cl::write_multiview_demo(cl::loop_script("yard", {256, 192, 24}, 120, 720)));
    put("pit.qwd", cl::write_client_demo(cl::loop_script("pit", {0, 0, 24}, 48, 72 * 12)));
  }
  {
    std::ofstream list(dir / "list.txt");
    for (const std::string& f : files) list << '"' << f << "\"\n";
  }
  tv::Node node;
  std::vector<std::string> log;
  std::string error;
  if (!cl::playlist_tv_load(own_list.empty() ? (dir / "list.txt").string() : own_list, node, log,
                            error)) {
    lab.fail("se-tv-playlist: " + error,
             "next: pass --files=<recordings' paths> or --list=<a playlist file>");
    return;
  }
  for (const std::string& l : log) lab.note(l);
  const tv::Playlist& list = node.playlist;
  const double round_s = static_cast<double>(tv::playlist_round_ms(list)) / 1000.0;

  // The run: the node's clock starts `start` s into the round.
  const double start = lab.arg_num("start"), seconds = lab.arg_num("seconds");
  const std::optional<gl::Picture> under =
      lab.arg("under").empty() ? std::nullopt : gl::read_png(lab.arg("under"));
  node.playlist.epoch_ms = -static_cast<int64_t>(start * 1000);
  Viewer ann, bo, cy;
  ann.name = "ann";
  bo.name = "bo";
  cy.name = "cy";
  std::vector<Viewer*> viewers{&ann, &bo, &cy};
  const double bo_joins = seconds * 0.15, bo_skips = seconds * 0.35, bo_back = seconds * 0.6;
  const double link_read = seconds * 0.45, cy_joins = seconds * 0.5;
  bool skipped = false, back = false;
  std::string link;
  double link_t = 0, cy_started = -1, pair_worst = 0;
  int link_entry = -1, cy_entry = -1;
  gl::Trace air{"the broadcast", {}, {}};
  double shot_at = -1;

  const auto join = [&](Viewer& v, int link_no, double clock_off) {
    v.link = link_no;
    v.clock_off = clock_off;
    v.joined = true;
    tv::tv_join(node, link_no);
    tv::tv_receive(node, link_no, tv::tv_hello(v.name, false));
    cl::program_ask([&v](std::span<const uint8_t> m) { v.up.emplace_back(m.begin(), m.end()); });
  };
  join(ann, 1, 0);
  for (int n = 0; n * kDt < seconds; n++) {
    const double now = n * kDt;
    if (!bo.joined && now >= bo_joins) join(bo, 2, 5000);
    if (!skipped && now >= bo_skips) {
      cl::program_skip(bo.program, 1);
      skipped = true;
    }
    if (!back && now >= bo_back) {
      cl::program_go_live(bo.program);
      back = true;
    }
    if (link.empty() && now >= link_read) {
      link = cl::program_share(ann.program, ann.t);
      link_t = ann.t.timeline.t;
      link_entry = ann.program.entry;
    }
    if (!cy.joined && now >= cy_joins && !link.empty()) {
      cl::program_open_share(cy.program, "#" + link);
      join(cy, 3, -77);
    }
    for (Viewer* v : viewers) {
      for (const auto& m : v->up)
        if (!tv::tv_receive(node, v->link, m))
          lab.fail("se-tv-playlist: the node refused " + v->name + "'s message",
                   "next: read engine/tv/node.cpp's tv_receive");
      v->up.clear();
    }
    tv::tv_update(node, static_cast<int64_t>(now * 1000), [&](int to, std::span<const uint8_t> m) {
      for (Viewer* v : viewers)
        if (v->link == to) return tv::watch_receive(v->watch, m);
      return false;
    });
    const tv::PlaylistAt on = tv::playlist_at(list, static_cast<int64_t>(now * 1000));
    const double on_s = static_cast<double>(on.offset_ms) / 1000.0;
    const bool sample = n % 15 == 0;
    if (sample) {
      air.x.push_back(now);
      air.y.push_back(round_place(list, on.entry, on_s));
    }
    for (Viewer* v : viewers) {
      if (!v->joined) continue;
      const double at = now + v->clock_off;
      std::string line;
      const cl::ProgramNews news = cl::program_step(
          v->program, v->watch, v->t, v->playback, at,
          [v](std::span<const uint8_t> m) { v->up.emplace_back(m.begin(), m.end()); }, line, error);
      if (news == cl::ProgramNews::failed) {
        std::string what = "se-tv-playlist: ";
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
          cl::playback_step(v->playback, v->t, {}, 1280, 720, kDt, at, say, error);
      if (st == cl::TimedemoStep::error) {
        lab.fail("se-tv-playlist: " + v->name + "'s recording stopped: " + error,
                 "next: read client/demos/timedemo.cpp");
        return;
      }
      if (st == cl::TimedemoStep::end) cl::program_ended(v->program, at);
      if (v == &cy && cy_started < 0 && news == cl::ProgramNews::none && v->playback.seek_ask < 0) {
        cy_started = v->t.timeline.t;
        cy_entry = v->program.entry;
      }
      v->frames++;
      if (cl::program_live(v->program, v->t, at)) {
        v->live_frames++;
        if (v->program.entry == on.entry)
          v->worst_live_s = std::max(v->worst_live_s, std::fabs(v->t.timeline.t - on_s));
      }
      if (sample) {
        v->place.x.push_back(now);
        v->place.y.push_back(round_place(list, v->program.entry, v->t.timeline.t));
      }
    }
    if (ann.program.entry >= 0 && ann.program.entry == bo.program.entry &&
        cl::program_live(ann.program, ann.t, now) &&
        cl::program_live(bo.program, bo.t, now + bo.clock_off))
      pair_worst = std::max(pair_worst, std::fabs(ann.t.timeline.t - bo.t.timeline.t));
    if (shot_at < 0 && skipped && !back && bo.program.entry >= 0 && bo.program.want < 0 &&
        now >= bo_back - 1)
      shot_at = now;
    if (shot_at == now) {
      const std::vector<std::pair<std::string, std::string>> in = {
          {"viewer", "bo, one recording ahead of the broadcast"}};
      if (lab.wants("strip"))
        lab.shot({"strip", "THE VIEWER'S STRIP, OFF THE BROADCAST",
                  "Bo's strip after Next: the first button brings him back to live, the title "
                  "names what he plays, then previous, next, shuffle and the playlist",
                  "the first button reads BACK TO LIVE (grey), not LIVE (red)", in},
                 overlay_picture(bo, now + bo.clock_off, false, under ? &*under : nullptr));
      if (lab.wants("playlist"))
        lab.shot({"playlist", "THE PLAYLIST OPEN",
                  "The playlist over the picture: every recording with its game, map and "
                  "length; the row he plays in blue, the row the broadcast shows marked ON AIR",
                  "ON AIR is on another row than the blue one: he stepped off the broadcast", in},
                 overlay_picture(bo, now + bo.clock_off, true, under ? &*under : nullptr));
    }
  }

  gl::LabTable entries{"the playlist", {"entry", "title", "game", "map", "length s", "KiB"}, {}};
  for (size_t i = 0; i < list.entries.size(); i++) {
    const tv::PlaylistEntry& e = list.entries[i];
    entries.rows.push_back({std::to_string(i + 1), tv::playlist_title(e), e.game, e.map,
                            to_fixed(static_cast<double>(e.length_ms) / 1000.0, 1),
                            std::to_string((e.bytes + 512) / 1024)});
  }
  lab.table(entries);
  gl::LabTable who{"the viewers",
                   {"viewer", "did", "live share", "furthest from the broadcast while live s"},
                   {}};
  const auto row = [&](const Viewer& v, const std::string& did) {
    who.rows.push_back(
        {v.name, did,
         to_fixed(
             v.frames ? static_cast<double>(v.live_frames) / static_cast<double>(v.frames) : 0.0,
             2),
         to_fixed(v.worst_live_s, 2)});
  };
  row(ann, "watched the broadcast");
  row(bo, "joined later, stepped to the next, came back");
  row(cy, "opened ann's link (" + link + ")");
  lab.table(who);
  lab.metric("playlist.entries", static_cast<double>(list.entries.size()), "count");
  lab.metric("playlist.round", round_s, "s");
  lab.metric("live.ann-furthest", ann.worst_live_s, "s");
  lab.metric("live.bo-furthest", bo.worst_live_s, "s");
  lab.metric("live.ann-bo-apart", pair_worst, "s");
  lab.metric(
      "live.ann-share",
      ann.frames ? static_cast<double>(ann.live_frames) / static_cast<double>(ann.frames) : 0,
      "share");
  lab.metric("link.started-off", cy_started < 0 ? -1 : std::fabs(cy_started - link_t), "s");
  if (ann.worst_live_s > 0.5 || bo.worst_live_s > 0.5 || pair_worst > 0.5)
    lab.fail("se-tv-playlist: a live viewer was " +
                 to_fixed(std::max({ann.worst_live_s, bo.worst_live_s, pair_worst}), 2) +
                 " s off the broadcast's moment (0.5 s allowed)",
             "next: read client/tv/tv_program.cpp's program_step (the live start and its true-up)");
  if (ann.frames == 0 || ann.live_frames * 10 < ann.frames * 9)
    lab.fail("se-tv-playlist: ann left the broadcast without asking to",
             "next: read client/tv/tv_program.cpp's program_ended");
  if (!cl::program_live(bo.program, bo.t, seconds + bo.clock_off))
    lab.fail("se-tv-playlist: bo did not come back to live",
             "next: read client/tv/tv_program.cpp's program_go_live");
  if (cy_entry != link_entry || cy_started < 0 || std::fabs(cy_started - link_t) > 1.5)
    lab.fail("se-tv-playlist: cy's link did not open ann's moment",
             "next: read client/tv/tv_program.cpp's program_open_share");

  if (lab.wants("round")) {
    gl::LineChart c;
    c.spikes = false;
    c.frame = {"EVERY VIEWER'S PLACE IN THE ROUND",
               "seconds into the playlist's round; a viewer on the broadcast's line is live",
               "the node's clock (s)",
               "place in the round (s)",
               1200,
               720};
    c.traces.push_back(air);
    for (Viewer* v : viewers) {
      v->place.label = v->name;
      c.traces.push_back(v->place);
    }
    lab.shot(
        {"round",
         "ONE CLOCK FOR EVERYONE",
         "The broadcast's place in the round against each viewer's: ann on it throughout; "
         "bo on it from when he joins, a recording ahead after Next, back on it after Back "
         "to live; cy at the moment of ann's link, behind the broadcast",
         "ann's and bo's lines lie on the broadcast's but for bo's step; cy's runs beside it",
         {{"files", lab.arg("files").empty() && lab.arg("list").empty() ? "(three written in code)"
                                                                        : "the player's own"},
          {"start", lab.arg("start")},
          {"seconds", lab.arg("seconds")}}},
        gl::to_picture(gl::line_chart(c).plot));
  }
  std::filesystem::remove_all(dir);
}

const gl::LabSpec kSpec{
    "se-tv-playlist",
    gl::LabKind::sim,
    "game:shooters_edge",
    "engine/tv/playlist.hpp (the shared clock), client/tv/tv_playlist_host.hpp (setv --playlist) "
    "and "
    "client/tv/tv_program.hpp (the viewer's end)",
    "replay",
    "Do viewers of a TV node's playlist see the same recording at the same moment, step off the "
    "broadcast and back without moving anyone else, and open a shared link at its moment?",
    {
        {"files", "",
         "recordings' paths, comma-separated, in play order (any format the game plays); empty: "
         "three written in code"},
        {"list", "", "a playlist file (a recording a line, then its title) in place of --files"},
        {"start", "3", "how far into the round the broadcast stands when the run starts, s"},
        {"seconds", "40", "the run's length, s"},
        {"under", "",
         "a PNG drawn under the strip in the shots (a frame of the recording the viewer plays); "
         "empty: a plain ground"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace

#endif  // SE_BUILT_Q1
