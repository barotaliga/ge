// LAB `se-botml`: BOTS TRAINED FROM RECORDED PLAYERS (docs/goals/M82.md). Three things in one
// run, each on real recordings when a folder is named:
//
// 1. THE ROWS: every client recording under `--demos` read into the net's training rows
//    (client/demos/demo_rows.hpp: a row a command the player sent while playing; what he could see
//    of his place in the map, what his hands did), each on its own map from `--basedir`/`--game`.
//    Tabled a map: recordings, minutes played, rows, and how the hands' picks spread. With
//    `--rows=<file>` the rows are written as a rows file for the trainer
//    (kits/shooterbots/train/botml_train.py).
// 2. THE NET HELD AGAINST PEOPLE (`--net=<file.genet>`): each head's pick on every row against
//    the person's (the share it agrees), beside the share the most common pick alone would get.
// 3. THE NET AT THE CONTROLS (`--net`, `--drives`): on stretches spread over the recordings
//    the net drives a body through the move (genres/shooter/pmove.hpp) from where the person
//    started, steered by goals taken off the person's own path (the first places past the
//    farthest one come by that are 192 and 768 units from the body), for `--drive-s` seconds of
//    his path. A place is come by within `kDriveBy` of it, so a body that runs in circles beside
//    the path gets no farther. Three pairs of hands drive each: the net's best picks, its picks
//    drawn by their odds, and a plain walker's, which says how much of the path anyone can get
//    along with keys and a view alone. Tabled a drive: how far along the path it got, in how long
//    against the person, its speed against his, how far off the path it strayed, and what the
//    person did where it came no farther; drawn from above, the person's path and the body's. The
//    world is the map alone: a stretch ends where a lift, a pad or a blast moved the person.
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
#include <cstdint>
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
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_rows.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/labs/move_study.hpp"
#include "shooters_edge/labs/wire_view.hpp"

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
  double came_s = 0;  // when the body last came on
  std::string lost;   // what the person did next where the body came no farther
  std::vector<sh::Vec3f> path;
};

double flat_speed(sh::Vec3f v) { return sh::length(sh::Vec3f{v.x, v.y, 0}); }

// The hands decide every `kDecide` commands (about `kNetTurnS`) and hold between, as a person's do.
constexpr int kDecide = 8;
constexpr double kDriveBy = 72;      // a place of his path this near is come by, units
constexpr double kDriveOn = 384;     // how far on along the path one is looked for, units
constexpr double kDriveLeast = 150;  // a stretch slower than this is a person waiting, units/s

// Whether his own move took him from `a` to `b`: not a blast or a pad (more speed at once than a
// jump gives), nor a lift (carried up while his own speed says he stands on it). The world driven
// in is the map alone, so a path is cut where something else moved him.
bool by_hand(const cl::RowSample& a, const cl::RowSample& b) {
  const double up = b.velocity.z - a.velocity.z;
  if (up > 300 || flat_speed(b.velocity) - flat_speed(a.velocity) > 90) return false;
  const double dt = b.t - a.t, rose = b.origin.z - a.origin.z;
  return !(rose > 0.5 && rose < 8 && b.velocity.z <= 0 && a.velocity.z <= 0 && rose > 60 * dt &&
           flat_speed(a.velocity) < 30);
}

// What the person did in the second after `at`: `jump`, `climb` (a stair or a ramp), `drop`, else
// `run`, with the place.
std::string did_next(const std::vector<cl::RowSample>& v, size_t at, size_t last) {
  float most = -1e9f, least = 1e9f;
  bool jumped = false;
  for (size_t k = at; k <= last && v[k].t - v[at].t < 1; ++k) {
    jumped = jumped || v[k].velocity.z > 150;
    most = std::max(most, v[k].origin.z - v[at].origin.z);
    least = std::min(least, v[k].origin.z - v[at].origin.z);
  }
  const char* what = jumped ? "jump" : most > 20 ? "climb" : least < -40 ? "drop" : "run";
  const auto n = [](float x) { return to_fixed(static_cast<double>(x), 0); };
  return std::string(what) + " " + n(v[at].origin.x) + " " + n(v[at].origin.y) + " " +
         n(v[at].origin.z);
}

// Whose hands: the net's picks drawn by its odds (`net_draw`, a fixed seed), its best alone, or a
// plain walker's (ahead, the view turned straight at the near goal, a jump where he gets nowhere):
// what the way itself allows a body with no lift, door or blast to help it.
enum class Hands : uint8_t { drawn, best, walker };

constexpr float kWalkerTurn = 600;  // his hand's fastest turn, degrees/s

sb::NetAction walker(const sb::NetSelf& self) {
  const sh::Vec3f to = self.goal_near - self.origin,
                  eyes = sh::angle_vectors({0, self.yaw, 0}).forward;
  const float reach = std::max(1.0f, sh::length(sh::Vec3f{to.x, to.y, 0}));
  // How far the goal lies to his left and ahead of him, as shares of the way there.
  const float left = (eyes.x * to.y - eyes.y * to.x) / reach;
  const float ahead = (eyes.x * to.x + eyes.y * to.y) / reach;
  sb::NetAction a;
  a.yaw_rate = kWalkerTurn * (ahead > 0 ? left : left < 0 ? -1.0f : 1.0f);
  a.forward = ahead > 0.4f ? 1 : 0;
  a.jump = flat_speed(self.velocity) < kDriveLeast / 2;
  return a;
}

Drive drive(const sb::Net& net, const sh::MoveWorld& world, const Stretch& st, double most_s,
            Hands hands) {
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
  double came = 0;    // when the body last came on
  size_t before = 0;  // and how far it was
  int64_t steps = 0;
  while (at < last && t < 2 * person_window) {
    // The farthest point of his path the body has come by, never going back: a corner cut or a
    // turn the person took on the spot is passed, a stretch he ran is not skipped.
    double along = 0;
    for (size_t k = at + 1; k <= last && along < kDriveOn; ++k) {
      along += sh::length(v[k].origin - v[k - 1].origin);
      if (sh::length(v[k].origin - body.origin) < kDriveBy) at = k, along = 0;
    }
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
    if (steps % kDecide == 0) {
      if (hands == Hands::walker) {
        a = walker(self);
      } else {
        sb::net_view(world, self, view);
        sb::net_run(net, view, scores, scratch);
        a = hands == Hands::drawn ? sb::net_draw(scores, rng) : sb::net_action(scores);
      }
    }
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
    if (at != before) before = at, came = t;
    if (steps % 4 == 0) out.path.push_back(body.origin);
  }
  out.share = person_window > 0 ? (v[at].t - v[0].t) / person_window : 0;
  out.bot_s = t;
  out.person_s = v[at].t - v[0].t;
  out.bot_speed = steps > 0 ? speed_sum / static_cast<double>(steps) : 0;
  out.off = steps > 0 ? off_sum / static_cast<double>(steps) : 0;
  out.came_s = came;
  if (at < last) out.lost = did_next(v, at, last);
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
  const cl::RowKnock knock{static_cast<float>(lab.arg_num("knock"))};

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
      cl::rows_of_track(*m->world, track, set, 0, knock);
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
      // Its long stretches, each cut into drives.
      if (have_net && drives > 0) {
        const std::vector<cl::RowSample>& v = track.samples;
        for (size_t begin = 0, end = 0; begin < v.size(); begin = end) {
          while (end < v.size() && v[end].segment == v[begin].segment &&
                 v[end].t - v[begin].t <= drive_s && (end == begin || by_hand(v[end - 1], v[end])))
            ++end;
          end = std::max(end, begin + 1);
          Stretch st{track.map,
                     name,
                     {v.begin() + static_cast<std::ptrdiff_t>(begin),
                      v.begin() + static_cast<std::ptrdiff_t>(end)}};
          double fast = 0;
          for (const cl::RowSample& s : st.samples) fast += flat_speed(s.velocity);
          if (st.seconds() >= 5 && fast >= kDriveLeast * static_cast<double>(st.samples.size()))
            stretches.push_back(std::move(st));
        }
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
    // Spread evenly over every recording's stretches.
    if (const size_t all = stretches.size(), most_n = static_cast<size_t>(drives); all > most_n) {
      std::vector<Stretch> some;
      for (size_t k = 0; k < most_n; ++k) some.push_back(std::move(stretches[k * all / most_n]));
      stretches = std::move(some);
    }
    gl::LabTable dt{
        "the net at the controls along people's paths (" + to_fixed(drive_s, 0) + " s of each)",
        {"map", "recording", "hands", "path reached %", "body s", "person s", "body u/s",
         "person u/s", "off the path u", "lost where he"},
        {}};
    double share_sum = 0, best_share = 0, walked = 0, speed_ratio = 0;
    double person_s = 0, body_s = 0, person_speed = 0, body_speed = 0;  // the best picks' sums
    int pictured = 0;
    for (const Stretch& st : stretches) {
      la::StudyMap* m = maps.by_name[st.map].get();
      const Drive best = drive(net, *m->world, st, drive_s, Hands::best);
      const Drive d = drive(net, *m->world, st, drive_s, Hands::drawn);
      const Drive w = drive(net, *m->world, st, drive_s, Hands::walker);
      walked += w.share;
      person_s += best.person_s;
      body_s += best.came_s;
      person_speed += best.person_speed;
      body_speed += best.bot_speed;
      for (const Drive* r : {&best, &d, &w})
        dt.rows.push_back({st.map, st.demo,
                           r == &d   ? "drawn"
                           : r == &w ? "walker"
                                     : "best",
                           to_fixed(100 * r->share, 0), to_fixed(r->came_s, 1),
                           to_fixed(r->person_s, 1), to_fixed(r->bot_speed, 0),
                           to_fixed(r->person_speed, 0), to_fixed(r->off, 0), r->lost});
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
    lab.metric("drive.walker-path-share", walked / n, "share");
    // The person's time over the body's for all the path the body came along.
    lab.metric("drive.best-pace", body_s > 0 ? person_s / body_s : 0, "ratio");
    lab.metric("drive.best-speed-ratio", person_speed > 0 ? body_speed / person_speed : 0, "ratio");
    lab.metric("drive.speed-ratio", speed_ratio / n, "ratio");
  }
}

const gl::LabSpec kSpec{
    "se-botml",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/client/demos/demo_rows.hpp, kits/shooterbots/net_view.hpp and net.hpp "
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
        {"drives", "6", "with --net: how many stretches are driven, spread over the recordings"},
        {"knock", "0",
         "with --rows: the share of the rows that give one more, knocked off the person's way"},
        {"drive-s", "20", "seconds of a person's path a drive follows"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace

#endif  // SE_BUILT_Q1
