// LAB `se-botml`: BOTS TRAINED FROM RECORDED PLAYERS (docs/goals/M82.md). Three things in one
// run, each on real recordings when a folder is named:
//
// 1. THE ROWS: every client recording under `--demos` read into the net's training rows
//    (client/demo_rows.hpp: a row a command the player sent while playing; what he could see of
//    his place in the map, what his hands did), each on its own map from `--basedir`/`--game`.
//    Tabled a map: recordings, minutes played, rows, and how the hands' picks spread. With
//    `--rows=<file>` the rows are written as a rows file for the trainer
//    (kits/shooterbots/train/botml_train.py).
// 2. THE NET HELD AGAINST PEOPLE (`--net=<file.genet>`): each head's pick on every row against
//    the person's (the share it agrees), beside the share the most common pick alone would get.
// 3. THE NET AT THE CONTROLS (`--net`, `--drives`): on the longest stretches of the recordings
//    the net drives a body through the move (genres/shooter/pmove.hpp) from where the person
//    started, steered by goals taken off the person's own path (the first places past the
//    nearest point reached that are 192 and 768 units from the body), for `--drive-s` seconds of
//    his path. Tabled a drive: how far along the path it got, in how long against the person, its
//    speed against his, how far off the path it strayed; drawn from above, the person's path and
//    the body's. The world is the map alone: doors and lifts are not in it yet.
//
// With no `--demos`: a scripted walk round the fixture halls, written as a client recording.
// Deterministic: the digest holds the counts.
//
// ge:summary Lab se-botml: recordings into training rows, a trained net held against people's
// ge:summary picks and put at the controls along their paths
// ge:keywords lab se-botml bot-ml imitation behaviour-cloning training-rows gerows genet net
// ge:keywords agreement closed-loop drive hindsight-goal client-recording
// ge:skill shooterbots bots labs
// ge:test tests/shooters_edge_demo_rows_test.cpp
// Its fixtures are Quake's (its rules, maps or recordings): a build without Quake has no such lab
// (SE_GAMES).
#if SE_BUILT_Q1
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "shooter/pmove.hpp"
#include "shooterbots/net.hpp"
#include "shooterbots/net_view.hpp"
#include "shooters_edge/classic/locs.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/demo_rows.hpp"
#include "shooters_edge/labs/move_study.hpp"
#include "shooters_edge/labs/wire_view.hpp"
#include "shooters_edge/q1/client/q1_demo_write.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace cl = shooters_edge::client;
namespace la = shooters_edge::labs;
using ge::core::num::to_fixed;

const char* const kHeadName[sb::kNetHeads] = {"move", "jump", "fire", "yaw", "pitch"};

struct MapTally {
  int demos = 0;
  double seconds = 0;
  int64_t rows = 0;
  std::array<std::array<int64_t, 32>, sb::kNetHeads> picks{};
  std::array<int64_t, sb::kNetHeads> agree{};
};

// A stretch of a person's play kept for a drive.
struct Stretch {
  std::string map, demo;
  std::vector<cl::RowSample> samples;
  double seconds() const { return samples.empty() ? 0 : samples.back().t - samples.front().t; }
};

struct Drive {
  double share = 0;                // of the person's path reached
  double bot_s = 0, person_s = 0;  // the time each took for what the body reached
  double bot_speed = 0, person_speed = 0, off = 0;
  std::vector<sh::Vec3f> path;
};

double flat_speed(sh::Vec3f v) { return sh::length(sh::Vec3f{v.x, v.y, 0}); }

// `drawn`: each pick drawn by the net's odds (`net_draw`, a fixed seed), else its best. The hands
// decide every `kDecide` commands (about `kNetTurnS`) and hold between, as a person's do.
constexpr int kDecide = 8;

Drive drive(const sb::Net& net, const sh::MoveWorld& world, const Stretch& st, double most_s,
            bool drawn) {
  Drive out;
  ge::core::Rng rng = ge::core::make_rng(0x5eed);
  sb::NetAction a;
  const std::vector<cl::RowSample>& v = st.samples;
  size_t last = 0;
  while (last + 1 < v.size() && v[last].t - v[0].t < most_s) ++last;
  sb::NetScratch scratch;
  sb::net_prepare(net, scratch);
  std::array<float, sb::kNetInputs> view{};
  std::array<float, sb::kNetOutputs> scores{};
  sh::MoveState body;
  body.origin = v[0].origin;
  body.velocity = v[0].velocity;
  float yaw = v[0].yaw, pitch = v[0].pitch;
  const sh::MoveSettings settings;
  const int msec = 13;
  const double person_window = v[last].t - v[0].t;
  size_t at = 0;
  double t = 0, speed_sum = 0, off_sum = 0;
  int64_t steps = 0;
  while (at < last && t < 2 * person_window) {
    // The nearest point of his path the body has reached, never going back, looking 0.5 s on.
    for (size_t k = at + 1; k <= last && v[k].t - v[at].t < 0.5; ++k)
      if (sh::length(v[k].origin - body.origin) < sh::length(v[at].origin - body.origin)) at = k;
    size_t near = at, far = at;
    while (near < last && sh::length(v[near].origin - body.origin) < sb::kNetGoalNear) ++near;
    while (far < last && sh::length(v[far].origin - body.origin) < sb::kNetGoalFar) ++far;
    sb::NetSelf self;
    self.origin = body.origin;
    self.velocity = body.velocity;
    self.yaw = yaw;
    self.pitch = pitch;
    self.goal_near = v[near].origin;
    self.goal_far = v[far].origin;
    self.match = v[std::min(at, last)].match;
    sb::net_view(world, self, view);
    sb::net_run(net, view, scores, scratch);
    if (steps % kDecide == 0) a = drawn ? sb::net_draw(scores, rng) : sb::net_action(scores);
    const float dt = static_cast<float>(msec) * 0.001f;
    yaw += a.yaw_rate * dt;
    while (yaw > 180) yaw -= 360;
    while (yaw <= -180) yaw += 360;
    pitch = std::clamp(pitch + a.pitch_rate * dt, -70.0f, 80.0f);
    sh::MoveCmd cmd;
    cmd.msec = static_cast<uint8_t>(msec);
    cmd.angles = {pitch, yaw, 0};
    cmd.forward = static_cast<int16_t>(400 * a.forward);
    cmd.side = static_cast<int16_t>(400 * a.side);
    cmd.buttons = static_cast<uint8_t>((a.jump ? sh::kButtonJump : 0));
    sh::run_command(body, cmd, settings, world);
    t += dt;
    ++steps;
    speed_sum += flat_speed(body.velocity);
    off_sum += sh::length(v[at].origin - body.origin);
    if (steps % 4 == 0) out.path.push_back(body.origin);
  }
  out.share = person_window > 0 ? (v[at].t - v[0].t) / person_window : 0;
  out.bot_s = t;
  out.person_s = v[at].t - v[0].t;
  out.bot_speed = steps > 0 ? speed_sum / static_cast<double>(steps) : 0;
  out.off = steps > 0 ? off_sum / static_cast<double>(steps) : 0;
  double ps = 0;
  for (size_t k = 0; k <= at; ++k) ps += flat_speed(v[k].velocity);
  out.person_speed = ps / static_cast<double>(at + 1);
  return out;
}

struct Maps {
  std::string basedir, game;
  std::map<std::string, std::unique_ptr<la::StudyMap>> by_name;
  la::StudyMap* get(const std::string& name, std::string& error) {
    auto it = by_name.find(name);
    if (it != by_name.end()) return it->second.get();
    auto m = std::make_unique<la::StudyMap>();
    const bool fixture = basedir.empty();
    const bool ok = la::load_study_map("", fixture ? "" : basedir, game, name, *m, error) &&
                    (!fixture || name == m->name);
    if (!ok && error.empty()) error = "the recording's map " + name + " is not the fixture halls";
    la::StudyMap* raw = ok ? m.get() : nullptr;
    by_name[name] = ok ? std::move(m) : nullptr;
    return raw;
  }
};

void run(gl::Lab& lab) {
  const std::string dir = lab.arg("demos"), rows_path = lab.arg("rows"), net_path = lab.arg("net");
  const int most = static_cast<int>(lab.arg_num("most"));
  const int drives = static_cast<int>(lab.arg_num("drives"));
  const double drive_s = lab.arg_num("drive-s");

  std::vector<std::string> paths;
  if (!dir.empty()) {
    std::error_code ec;
    for (std::filesystem::recursive_directory_iterator it(dir, ec), end; !ec && it != end;
         it.increment(ec))
      if (it->is_regular_file()) paths.push_back(it->path().string());
    if (ec) {
      lab.fail("se-botml: the folder " + dir + " does not list: " + ec.message(),
               "next: pass --demos=<a folder of client recordings>");
      return;
    }
    std::sort(paths.begin(), paths.end());
    if (most > 0 && paths.size() > static_cast<size_t>(most))
      paths.resize(static_cast<size_t>(most));
  }
  const bool written = paths.empty();

  sb::Net net;
  const bool have_net = !net_path.empty();
  if (have_net) {
    std::string error;
    const std::vector<uint8_t> bytes = la::read_whole(net_path);
    if (bytes.empty() || !sb::read_net(bytes, net, error)) {
      lab.fail("se-botml: the net " + net_path +
                   " does not read: " + (bytes.empty() ? "the file does not open" : error),
               "next: pass --net=<a .genet file the trainer wrote>");
      return;
    }
    if (net.view_version != sb::kNetViewVersion ||
        net.inputs != static_cast<uint32_t>(sb::kNetInputs) ||
        net.outputs() != static_cast<uint32_t>(sb::kNetOutputs)) {
      lab.fail("se-botml: the net " + net_path + " was trained on another view (version " +
                   std::to_string(net.view_version) + ", " + std::to_string(net.inputs) + " in, " +
                   std::to_string(net.outputs()) + " out)",
               "next: write the rows again with this build and train again");
      return;
    }
  }

  std::ofstream rows_out;
  if (!rows_path.empty()) {
    rows_out.open(rows_path, std::ios::binary | std::ios::trunc);
    const std::vector<uint8_t> head = cl::rows_header();
    rows_out.write(reinterpret_cast<const char*>(head.data()),
                   static_cast<std::streamsize>(head.size()));
    if (!rows_out) {
      lab.fail("se-botml: the rows file " + rows_path + " does not open for writing",
               "next: pass --rows=<a path in a folder that exists>");
      return;
    }
  }

  Maps maps{lab.arg("basedir"), lab.arg("game"), {}};
  // `--locs`: a folder of `<map>.loc` files, the places mates name (else the install's `locs/`).
  const std::string locs_dir = lab.arg("locs");
  const cl::RowLocs locs = [&](const std::string& map, ge::shooter::Locs& out) {
    // Every `--locs` folder's file of the map, together; else the install's.
    std::vector<std::string> tries;
    for (size_t from = 0; from < locs_dir.size();) {
      const size_t comma = std::min(locs_dir.find(',', from), locs_dir.size());
      if (comma > from) tries.push_back(locs_dir.substr(from, comma - from) + "/" + map + ".loc");
      from = comma + 1;
    }
    bool any = false;
    for (const std::string& path : tries) {
      const std::vector<uint8_t> text = la::read_whole(path);
      if (text.empty()) continue;
      ge::classic::parse_locs(
          std::string_view(reinterpret_cast<const char*>(text.data()), text.size()), out);
      any = true;
    }
    if (any || maps.basedir.empty()) return;
    const std::vector<uint8_t> text =
        la::read_whole(maps.basedir + "/" + maps.game + "/locs/" + map + ".loc");
    ge::classic::parse_locs(
        std::string_view(reinterpret_cast<const char*>(text.data()), text.size()), out);
  };
  std::map<std::string, MapTally> tally;
  std::vector<Stretch> stretches;
  sb::NetScratch scratch;
  if (have_net) sb::net_prepare(net, scratch);
  int read = 0, broken = 0, other = 0, no_map = 0;
  int64_t commands = 0;
  int64_t lines = 0, lines_placed = 0, lines_found = 0;  // mates' team lines and their places
  const size_t count = written ? 1 : paths.size();
  for (size_t i = 0; i < count; ++i) {
    cl::Demo d;
    std::string error;
    const std::string name =
        written ? "written" : std::filesystem::path(paths[i]).filename().string();
    std::vector<uint8_t> bytes =
        written ? cl::write_client_demo(cl::loop_script("halls", {256, 192, 24}, 120, 600))
                : la::read_whole(paths[i]);
    if (!cl::open_demo(std::move(bytes), d, error)) {
      if (broken++ < 3) lab.note(std::string("skipped ").append(name).append(": ").append(error));
      continue;
    }
    if (d.state.format != cl::DemoFormat::client) {
      ++other;
      continue;
    }
    cl::RowRead rr;
    if (!cl::demo_row_tracks(d, rr, error, locs)) {
      if (broken++ < 3) lab.note(std::string("skipped ").append(name).append(": ").append(error));
      continue;
    }
    ++read;
    commands += rr.commands;
    lines += rr.lines;
    lines_placed += rr.lines_placed;
    lines_found += rr.lines_found;
    for (const cl::RowTrack& track : rr.tracks) {
      if (track.samples.empty()) continue;
      la::StudyMap* m = maps.get(track.map, error);
      if (m == nullptr) {
        if (no_map++ < 3)
          lab.note(std::string("skipped ")
                       .append(name)
                       .append("'s ")
                       .append(track.map)
                       .append(": ")
                       .append(error));
        continue;
      }
      cl::RowSet set;
      cl::rows_of_track(*m->world, track, set);
      MapTally& t = tally[track.map];
      ++t.demos;
      t.rows += set.rows();
      t.seconds += static_cast<double>(set.rows()) > 0
                       ? track.samples.back().t - track.samples.front().t
                       : 0;
      const size_t heads = static_cast<size_t>(sb::kNetHeads);
      std::array<float, sb::kNetOutputs> scores{};
      for (int64_t r = 0; r < set.rows(); ++r) {
        const size_t row = static_cast<size_t>(r);
        for (size_t h = 0; h < heads; ++h) ++t.picks[h][set.picks[row * heads + h] & 31];
        if (!have_net) continue;
        sb::net_run(
            net,
            std::span<const float>(set.views).subspan(row * static_cast<size_t>(sb::kNetInputs),
                                                      static_cast<size_t>(sb::kNetInputs)),
            scores, scratch);
        size_t o = 0;
        for (size_t h = 0; h < heads; ++h) {
          const size_t size = static_cast<size_t>(sb::kNetHeadSizes[h]);
          size_t best = 0;
          for (size_t k = 1; k < size; ++k)
            if (scores[o + k] > scores[o + best]) best = k;
          if (best == set.picks[row * heads + h]) ++t.agree[h];
          o += size;
        }
      }
      if (rows_out.is_open()) {
        std::vector<uint8_t> file;
        cl::append_rows(set, file);
        rows_out.write(reinterpret_cast<const char*>(file.data()),
                       static_cast<std::streamsize>(file.size()));
      }
      // The track's longest stretch, kept for a drive.
      if (have_net && drives > 0) {
        size_t begin = 0, best_b = 0, best_e = 0;
        const std::vector<cl::RowSample>& v = track.samples;
        while (begin < v.size()) {
          size_t end = begin;
          while (end < v.size() && v[end].segment == v[begin].segment) ++end;
          if (best_e == best_b || v[end - 1].t - v[begin].t > v[best_e - 1].t - v[best_b].t)
            best_b = begin, best_e = end;
          begin = end;
        }
        Stretch st{track.map,
                   name,
                   {v.begin() + static_cast<std::ptrdiff_t>(best_b),
                    v.begin() + static_cast<std::ptrdiff_t>(best_e)}};
        if (st.seconds() >= 5) stretches.push_back(std::move(st));
      }
    }
  }
  if (read == 0) {
    lab.fail("se-botml: no client recording read (" + std::to_string(broken) + " broken, " +
                 std::to_string(other) + " of another format)",
             "next: pass --demos=<a folder of the multiplayer client's own recordings>");
    return;
  }

  gl::LabTable mt{"training rows a map (a row a command the player sent while playing)",
                  {"map", "recordings", "minutes", "rows", "ahead %", "back %", "left %", "right %",
                   "no key %", "jump %", "fire %", "turning %"},
                  {}};
  int64_t all_rows = 0;
  std::array<std::array<int64_t, 32>, sb::kNetHeads> all_picks{};
  std::array<int64_t, sb::kNetHeads> all_agree{};
  const auto pct = [](int64_t n, int64_t of) {
    return to_fixed(of > 0 ? 100.0 * static_cast<double>(n) / static_cast<double>(of) : 0, 1);
  };
  for (const auto& [name, t] : tally) {
    const std::array<int64_t, 32>& m = t.picks[0];  // the move: 3 x (forward + 1) + (side + 1)
    mt.rows.push_back({name, std::to_string(t.demos), to_fixed(t.seconds / 60, 1),
                       std::to_string(t.rows), pct(m[6] + m[7] + m[8], t.rows),
                       pct(m[0] + m[1] + m[2], t.rows), pct(m[0] + m[3] + m[6], t.rows),
                       pct(m[2] + m[5] + m[8], t.rows), pct(m[4], t.rows),
                       pct(t.picks[1][1], t.rows), pct(t.rows - t.picks[2][0], t.rows),
                       pct(t.rows - t.picks[3][0], t.rows)});
    all_rows += t.rows;
    for (size_t h = 0; h < all_picks.size(); ++h) {
      all_agree[h] += t.agree[h];
      for (size_t k = 0; k < 32; ++k) all_picks[h][k] += t.picks[h][k];
    }
  }
  lab.table(mt);
  lab.metric("rows.recordings", read, "count");
  lab.metric("rows.commands", static_cast<double>(commands), "count");
  // Mates' team lines heard, those that say something of a place, and those whose place the
  // recording let us find on the map (an item it shows, a place name it carries).
  lab.metric("rows.team-lines", static_cast<double>(lines), "count");
  lab.metric("rows.team-lines-placed", static_cast<double>(lines_placed), "count");
  lab.metric("rows.team-lines-found", static_cast<double>(lines_found), "count");
  lab.metric("rows.rows", static_cast<double>(all_rows), "count");
  lab.metric("rows.maps", static_cast<double>(tally.size()), "count");
  if (other + broken + no_map > 0)
    lab.note(std::to_string(other) + " files of another format, " + std::to_string(broken) +
             " broken, " + std::to_string(no_map) + " levels whose map was not found");

  if (have_net) {
    gl::LabTable at{"the net's pick against the person's, every row (" +
                        std::to_string(net.weights()) + " weights)",
                    {"head", "agrees %", "the most common pick alone %"},
                    {}};
    for (size_t h = 0; h < all_picks.size(); ++h) {
      const int64_t common = *std::max_element(all_picks[h].begin(), all_picks[h].end());
      at.rows.push_back({kHeadName[h], pct(all_agree[h], all_rows), pct(common, all_rows)});
      lab.metric(
          std::string("agree.") + kHeadName[h],
          all_rows > 0 ? static_cast<double>(all_agree[h]) / static_cast<double>(all_rows) : 0,
          "share");
    }
    lab.table(at);
  }

  if (have_net && drives > 0 && !stretches.empty()) {
    std::stable_sort(stretches.begin(), stretches.end(),
                     [](const Stretch& a, const Stretch& b) { return a.seconds() > b.seconds(); });
    if (stretches.size() > static_cast<size_t>(drives))
      stretches.resize(static_cast<size_t>(drives));
    gl::LabTable dt{
        "the net at the controls along people's paths (" + to_fixed(drive_s, 0) + " s of each)",
        {"map", "recording", "hands", "path reached %", "body s", "person s", "body u/s",
         "person u/s", "off the path u"},
        {}};
    double share_sum = 0, best_share = 0, speed_ratio = 0;
    int pictured = 0;
    for (const Stretch& st : stretches) {
      la::StudyMap* m = maps.by_name[st.map].get();
      const Drive best = drive(net, *m->world, st, drive_s, false);
      const Drive d = drive(net, *m->world, st, drive_s, true);
      for (const Drive* r : {&best, &d})
        dt.rows.push_back({st.map, st.demo, r == &d ? "drawn" : "best", to_fixed(100 * r->share, 0),
                           to_fixed(r->bot_s, 1), to_fixed(r->person_s, 1),
                           to_fixed(r->bot_speed, 0), to_fixed(r->person_speed, 0),
                           to_fixed(r->off, 0)});
      share_sum += d.share;
      best_share += best.share;
      speed_ratio += d.person_speed > 0 ? d.bot_speed / d.person_speed : 0;
      if (pictured++ >= 4) continue;
      const std::vector<la::WireEdge> edges = la::wire_edges(m->map);
      la::WireView v;
      v.fit(la::edge_points(edges));
      gl::Picture p = la::wire_picture(edges, v);
      const auto line = [&](const std::vector<sh::Vec3f>& pts, gl::Rgba c) {
        double px = 0, py = 0, pf = 0;
        for (size_t k = 0; k < pts.size(); ++k) {
          double qx, qy, qf;
          v.pixel(pts[k], qx, qy, qf);
          if (k > 0) gl::draw_line(p, px, py, qx, qy, c, 2);
          px = qx, py = qy, pf = qf;
        }
        (void)pf;
      };
      std::vector<sh::Vec3f> person;
      for (const cl::RowSample& s : st.samples) {
        if (s.t - st.samples.front().t > drive_s) break;
        person.push_back(s.origin);
      }
      line(person, {37, 125, 224, 255});
      line(best.path, {160, 160, 160, 255});
      line(d.path, {244, 114, 48, 255});
      gl::draw_text(p, 10, 9,
                    "blue: the person's path; orange: the net's picks drawn by their odds; grey: "
                    "its best picks alone",
                    {40, 40, 40, 255});
      lab.shot({"drive-" + std::to_string(pictured) + "-" + st.map,
                "THE NET DRIVES A BODY ALONG A PERSON'S PATH ON " + st.map,
                "The map as a wireframe from above. Blue: where the person went in " +
                    to_fixed(drive_s, 0) + " s of " + st.demo +
                    ". Orange: the body the net steered through the move from the same start, "
                    "each pick drawn by the net's odds; grey: the same with its best picks alone. "
                    "Goals: the path's first places 192 and 768 units ahead of the body.",
                "the body reached " + to_fixed(100 * d.share, 0) + "% of the path at " +
                    to_fixed(d.bot_speed, 0) + " u/s against the person's " +
                    to_fixed(d.person_speed, 0),
                {{"net", net_path}, {"drive-s", to_fixed(drive_s, 0)}}},
               p);
    }
    lab.table(dt);
    const double n = static_cast<double>(stretches.size());
    lab.metric("drive.count", n, "count");
    lab.metric("drive.path-share", share_sum / n, "share");
    lab.metric("drive.best-path-share", best_share / n, "share");
    lab.metric("drive.speed-ratio", speed_ratio / n, "ratio");
  }
}

const gl::LabSpec kSpec{
    "se-botml",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/client/demo_rows.hpp, kits/shooterbots/net_view.hpp and net.hpp "
    "(games/shooters_edge/labs/se_botml_lab.cpp)",
    "bots",
    "What do people's client recordings give a bot's net to learn from (rows a map, how the "
    "hands' picks spread), how often does a trained net pick what the person picked, and put at "
    "the controls does it follow a person's path at his speed?",
    {
        {"demos", "", "a folder of client recordings (empty: a scripted walk written in code)"},
        {"most", "0", "read at most this many files of --demos (0: all)"},
        {"basedir", "",
         "a folder holding the game folder the recordings' maps are read from (empty: the "
         "fixture halls)"},
        {"game", "id1", "the game folder under --basedir"},
        {"locs", "",
         "folders of <map>.loc files naming the maps' places, comma-separated, each map's files "
         "read together (empty: <basedir>/<game>/locs)"},
        {"rows", "", "a path: the rows written as a rows file for the trainer"},
        {"net", "", "a .genet file: held against the rows and put at the controls"},
        {"drives", "6", "with --net: the longest stretches driven"},
        {"drive-s", "20", "seconds of a person's path a drive follows"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace

#endif  // SE_BUILT_Q1
