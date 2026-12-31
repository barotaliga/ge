// The `se-keys` lab (docs/goals/M82.md § M82f): a player's keys found again from his moves alone.
// A client recording keeps the commands its player sent, so it can be read twice: once with the
// keys, once with them hidden. Hidden, each stretch between two frames is searched: from the
// first frame's state (origin, velocity, the view the commands carried), every choice of move
// keys (forward, back or none; left, right or none) and jump is run through our move over that
// stretch's commands, and the choice whose end lands nearest the next frame is taken. Thinned
// frames (a recording at 25 or 10 a second, as a multiview or a broadcast keeps them) make a
// stretch longer: the keys may change once inside it, and both halves are searched.
//
// What it answers, per recording: how well the true commands themselves land on the next frame
// (the floor for any search: the server's frames come a few commands after the commands that
// made them, paired by the packets' sequences), and the share of commands whose keys the search
// gives back exactly, plus those whose wrong pick moves the player the same (keys that do nothing
// there: no jump in the air, a key into a wall). With no recording it makes one in the fixture
// halls: known keys through the move, then found again (the smoke).
//
// ge:summary Lab: a player's move keys found again from his frames alone, scored on recordings
// ge:keywords lab keys-from-moves key-recovery simulation-search hidden-keys client-recording
// ge:keywords thinned-frames acked-sequence command-search m82f bot-ml
// ge:skill shooterbots labs
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "core/num_text.hpp"
#include "core/prng.hpp"
#include "lab/lab.hpp"
#include "shooter/pmove.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/labs/move_study.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace cl = shooters_edge::client;
namespace la = shooters_edge::labs;
using ge::core::num::to_fixed;

// A frame of the player's own: where the server had him once it had run his commands up to the
// sequence `acked` (the packet's acknowledgement).
struct Frame {
  sh::Vec3f origin, velocity;
  int64_t acked = -1;
  bool playing = false;
};

struct Recording {
  std::string map, name;
  std::vector<sh::MoveCmd> cmds;
  std::vector<int64_t> cmd_seq;  // each command's packet sequence, rising
  std::vector<Frame> frames;
};

int sign_of(int v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }

// The keys a command holds: forward -1..1, side -1..1, jump.
struct Keys {
  int forward = 0, side = 0;
  bool jump = false;
  bool operator==(const Keys&) const = default;
};
Keys keys_of(const sh::MoveCmd& c) {
  return {sign_of(c.forward), sign_of(c.side), (c.buttons & sh::kButtonJump) != 0};
}
std::array<Keys, 18> all_keys() {
  std::array<Keys, 18> out{};
  int i = 0;
  for (int j = 0; j < 2; j++)
    for (int f = -1; f <= 1; f++)
      for (int s = -1; s <= 1; s++) out[static_cast<size_t>(i++)] = {f, s, j == 1};
  return out;
}

// A command with its keys set to `k` (the axes at the player's own speeds).
sh::MoveCmd with_keys(sh::MoveCmd c, Keys k, int fwd_speed, int side_speed) {
  c.forward = static_cast<int16_t>(k.forward * fwd_speed);
  c.side = static_cast<int16_t>(k.side * side_speed);
  c.buttons = static_cast<uint8_t>((c.buttons & ~sh::kButtonJump) | (k.jump ? sh::kButtonJump : 0));
  return c;
}

// The client recording read: its first level's commands and own frames.
bool read_recording(const std::string& path, size_t most, Recording& out, std::string& error) {
  std::vector<uint8_t> bytes = la::read_whole(path);
  if (bytes.empty()) {
    error = "cannot read " + path;
    return false;
  }
  cl::Demo d;
  if (!cl::open_demo(std::move(bytes), d, error)) return false;
  int levels = -1;
  for (;;) {
    const cl::DemoRead r = cl::next_frame(d, error);
    if (r == cl::DemoRead::error) return false;
    if (r == cl::DemoRead::end) break;
    const cl::DemoState& s = d.state;
    if (levels < 0 && !s.map.empty()) levels = s.levels;
    if (levels < 0) continue;
    if (s.levels != levels || out.frames.size() >= most) break;
    out.map = s.map;
    for (const cl::DemoCmd& c : s.commands) {
      sh::MoveCmd m;
      m.msec = static_cast<uint8_t>(std::clamp(c.msec, 0, 255));
      m.angles = c.angles;
      m.forward = static_cast<int16_t>(c.forward);
      m.side = static_cast<int16_t>(c.side);
      m.up = static_cast<int16_t>(c.up);
      m.buttons = static_cast<uint8_t>(c.buttons);
      out.cmds.push_back(m);
      out.cmd_seq.push_back(c.sequence);
    }
    const size_t slot = static_cast<size_t>(s.player);
    const bool own = slot < s.players.size() && s.players[slot].present;
    if (slot < s.names.size()) out.name = s.names[slot];
    Frame f;
    f.origin = own ? s.players[slot].origin : s.eye - sh::Vec3f{0, 0, s.view_height};
    f.velocity = s.velocity;
    f.acked = s.acked;
    f.playing = !s.intermission && !s.following && !d.recorder_watches && !s.paused &&
                s.velocity_read && s.stats[cl::kStatHealth] > 0 &&
                (slot >= s.spectator.size() || !s.spectator[slot]);
    out.frames.push_back(f);
  }
  if (out.cmds.empty()) {
    error = path + " holds no commands (only a client recording keeps them)";
    return false;
  }
  return true;
}

// A made-up recording in the fixture halls: known keys, held 0.1 to 0.6 s each, through the move.
void made_up(const sh::MoveWorld& world, const sh::MoveSettings& settings, Recording& out) {
  ge::core::Rng rng = ge::core::make_rng(7);
  sh::MoveState body;
  body.origin = {256, 192, 24};  // a floor of the halls (the se-moves walk starts there)
  float yaw = 0;
  Keys k;
  int hold = 0;
  out.map = "fixture";
  for (int i = 0; i < 400; i++) {
    if (hold-- <= 0) {
      k = all_keys()[static_cast<size_t>(ge::core::int_in(rng, 0, 17))];
      hold = ge::core::int_in(rng, 8, 47);
    }
    yaw += static_cast<float>(ge::core::int_in(rng, -3, 3));
    sh::MoveCmd c;
    c.msec = 13;
    c.angles = {0, yaw, 0};
    c = with_keys(c, k, 400, 350);
    out.cmds.push_back(c);
    out.cmd_seq.push_back(i);
    sh::run_command(body, c, settings, world);
    out.frames.push_back({body.origin, body.velocity, i, true});
  }
}

// The state a frame gives, ready for the next command (`jump_held` from the command before).
sh::MoveState state_at(const Frame& f, bool jump_held, const sh::MoveCmd& last) {
  sh::MoveState s;
  s.origin = f.origin;
  s.velocity = f.velocity;
  s.angles = last.angles;
  s.jump_held = jump_held;
  return s;
}

struct Score {
  int64_t steps = 0, near = 0;  // stretches run, and those landing within 1 unit with true keys
  int64_t cmds = 0, exact = 0, same = 0;
  int64_t move_exact = 0, airborne = 0;
  int64_t jumps = 0, jumps_found = 0;  // stretches where the true jump changed the move
  double off = 0;
};

// How many commands a frame shows the result of: those up to the sequence its packet acknowledged
// (`shift` more, to test the pairing). Commands and frames are written as their packets go and
// come, often a frame after the command that follows it, so they are paired by sequence, never by
// their order in the file.
size_t sent_by(const Recording& r, const Frame& f, int shift) {
  if (f.acked < 0) return 0;
  return static_cast<size_t>(std::upper_bound(r.cmd_seq.begin(), r.cmd_seq.end(), f.acked + shift) -
                             r.cmd_seq.begin());
}

// One reading of a recording: every `stride`-th frame kept, each paired with its commands.
Score search(const Recording& r, const sh::MoveWorld& world, const sh::MoveSettings& settings,
             int offset, int stride, int fwd_speed, int side_speed, bool find_keys) {
  Score sc;
  const std::array<Keys, 18> choices = all_keys();
  std::vector<sh::MoveCmd> run;
  for (size_t i = 0; i + static_cast<size_t>(stride) < r.frames.size();
       i += static_cast<size_t>(stride)) {
    const Frame& a = r.frames[i];
    const Frame& b = r.frames[i + static_cast<size_t>(stride)];
    bool playing = true;
    for (size_t k = i; k <= i + static_cast<size_t>(stride); k++)
      playing = playing && r.frames[k].playing;
    const size_t from = sent_by(r, a, offset), to = sent_by(r, b, offset);
    if (!playing || from < 1 || to <= from || to - from > 40) continue;
    const sh::MoveCmd& before = r.cmds[from - 1];
    const bool held = (before.buttons & sh::kButtonJump) != 0;
    // How far a run ends from the next frame: its place, and its velocity a tenth as much (one
    // command moves the player a fraction of a unit but changes his velocity by tens of units/s,
    // so the velocity tells the keys apart).
    sh::MoveState end;
    const auto land = [&](const std::vector<sh::MoveCmd>& cmds) {
      end = state_at(a, held, before);
      for (const sh::MoveCmd& c : cmds) sh::run_command(end, c, settings, world);
      return sh::length(end.origin - b.origin) + 0.1f * sh::length(end.velocity - b.velocity);
    };
    run.assign(r.cmds.begin() + static_cast<std::ptrdiff_t>(from),
               r.cmds.begin() + static_cast<std::ptrdiff_t>(to));
    {
      sh::MoveState probe = state_at(a, held, before);
      sh::run_command(probe, run[0], settings, world);
      sc.airborne += probe.ground < 0 ? static_cast<int64_t>(run.size()) : 0;
    }
    const float truth = land(run);
    const sh::MoveState true_end = end;
    sc.steps++;
    // Did the jump matter here? The true commands again with the jump let go.
    bool jumped = false;
    {
      std::vector<sh::MoveCmd> no_jump = run;
      for (sh::MoveCmd& c : no_jump) c.buttons = static_cast<uint8_t>(c.buttons & ~sh::kButtonJump);
      land(no_jump);
      jumped = sh::length(end.velocity - true_end.velocity) > 1;
      end = true_end;
    }
    sc.near += sh::length(true_end.origin - b.origin) < 1;
    sc.off += truth;
    if (!find_keys) continue;
    // The keys: one choice over the stretch, or (a long stretch) one choice then another from a
    // command inside it. Ties keep the first found, constant keys first.
    const size_t n = run.size();
    std::vector<Keys> best(n), trial(n);
    float best_off = 1e9f;
    sh::MoveState best_end;
    std::vector<sh::MoveCmd> cmds = run;
    const auto try_keys = [&](size_t split, Keys k1, Keys k2) {
      for (size_t c = 0; c < n; c++) {
        trial[c] = c < split ? k1 : k2;
        cmds[c] = with_keys(run[c], trial[c], fwd_speed, side_speed);
      }
      const float off = land(cmds);
      if (off < best_off - 1e-3f) {
        best_off = off;
        best = trial;
        best_end = end;
      }
    };
    for (const Keys& k : choices) try_keys(n, k, k);
    if (n > 2)
      for (size_t split = 1; split < n; split += std::max<size_t>(1, n / 4))
        for (const Keys& k1 : choices)
          for (const Keys& k2 : choices)
            if (!(k1 == k2)) try_keys(split, k1, k2);
    // Scored command by command; a wrong pick whose run ends where the true keys' does (keys that
    // do nothing there) counts as moving the same.
    const bool same_end = sh::length(best_end.origin - true_end.origin) < 0.01f &&
                          sh::length(best_end.velocity - true_end.velocity) < 0.5f;
    if (jumped) {
      sc.jumps++;
      bool any = false;
      for (const Keys& k : best) any = any || k.jump;
      sc.jumps_found += any;
    }
    for (size_t c = 0; c < n; c++) {
      sc.cmds++;
      const Keys t = keys_of(run[c]);
      sc.move_exact += best[c].forward == t.forward && best[c].side == t.side;
      if (best[c] == t)
        sc.exact++;
      else if (same_end)
        sc.same++;
    }
  }
  return sc;
}

int mode_speed(const Recording& r, bool forward) {
  std::map<int, int> count;
  for (const sh::MoveCmd& c : r.cmds) {
    const int v = std::abs(forward ? c.forward : c.side);
    if (v > 0) count[v]++;
  }
  int best = 400, most = 0;
  for (const auto& [v, n] : count)
    if (n > most) {
      most = n;
      best = v;
    }
  return best;
}

std::string pc(int64_t a, int64_t b) {
  return b > 0 ? to_fixed(100.0 * static_cast<double>(a) / static_cast<double>(b), 1) + "%" : "-";
}

void run(gl::Lab& lab) {
  const std::string demo = lab.arg("demo");

  sh::MoveSettings settings;
  settings.ktjump = static_cast<float>(lab.arg_num("ktjump"));
  Recording r;
  la::StudyMap map;
  std::string error;
  if (demo.empty()) {
    if (!la::load_study_map("", "", "", "", map, error)) {
      lab.fail("se-keys: " + error, "next: check the fixture halls (move_study.hpp)");
      return;
    }
    made_up(*map.world, settings, r);
  } else if (!read_recording(demo, static_cast<size_t>(lab.arg_num("most")), r, error) ||
             !la::load_study_map("", lab.arg("basedir"), lab.arg("game"), r.map, map, error)) {
    lab.fail("se-keys: " + error,
             "next: pass --demo=<a client recording> --basedir=<the folder holding id1>");
    return;
  }
  const int fwd = mode_speed(r, true), side = mode_speed(r, false);
  // The offset that lets the true commands land best.
  gl::LabTable lags{"the true commands run from each frame to the next, by the pairing's shift",
                    {"shift", "within 1 u", "mean off (u)"},
                    {}};
  int best_lag = 0;
  double best_near = -1;
  for (int lag = -2; lag <= 2; lag++) {
    const Score s = search(r, *map.world, settings, lag, 1, fwd, side, false);
    const double near =
        s.steps > 0 ? static_cast<double>(s.near) / static_cast<double>(s.steps) : 0;
    lags.rows.push_back({std::to_string(lag), pc(s.near, s.steps),
                         to_fixed(s.steps > 0 ? s.off / static_cast<double>(s.steps) : 0, 2)});
    if (near > best_near) {
      best_near = near;
      best_lag = lag;
    }
  }
  lab.table(lags);
  gl::LabTable keys{
      "keys found again on " + r.map + " (" + std::to_string(r.cmds.size()) + " commands, shift " +
          std::to_string(best_lag) + ", speeds " + std::to_string(fwd) + "/" +
          std::to_string(side) + ")",
      {"frames kept", "commands scored", "move keys exact", "all keys exact", "or moving the same",
       "jumps that mattered", "found", "in the air", "true keys land within 1 u"},
      {}};
  for (const int stride : {1, 3, 8}) {
    const Score s = search(r, *map.world, settings, best_lag, stride, fwd, side, true);
    keys.rows.push_back({stride == 1 ? "every frame" : "1 in " + std::to_string(stride),
                         std::to_string(s.cmds), pc(s.move_exact, s.cmds), pc(s.exact, s.cmds),
                         pc(s.exact + s.same, s.cmds), std::to_string(s.jumps),
                         pc(s.jumps_found, s.jumps), pc(s.airborne, s.cmds), pc(s.near, s.steps)});
    const std::string tag = stride == 1 ? "all" : std::to_string(stride);
    lab.metric("move-exact-" + tag,
               s.cmds > 0 ? static_cast<double>(s.move_exact) / static_cast<double>(s.cmds) : 0,
               "share");
    lab.metric("jumps-found-" + tag,
               s.jumps > 0 ? static_cast<double>(s.jumps_found) / static_cast<double>(s.jumps) : 0,
               "share");
  }
  lab.table(keys);
  lab.metric("shift", best_lag, "commands");
  lab.metric("true-near", best_near, "share");
}

const gl::LabSpec kSpec{
    "se-keys",
    gl::LabKind::sim,
    "game:shooters_edge",
    "genres/shooter/pmove.hpp (games/shooters_edge/labs/se_keys_lab.cpp)",
    "bots",
    "Can a player's move keys be found again from his frames alone, by running every choice of "
    "keys through our move and keeping the one that lands on the next frame?",
    {
        {"demo", "", "a client recording (empty: one made up in the fixture halls)"},
        {"basedir", "", "a folder holding the game folder, for the recording's map"},
        {"game", "id1", "the game folder under --basedir"},
        {"ktjump", "1", "the server's weak-jump pull (pm_ktjump 0..1)"},
        {"most", "4000", "read at most this many of the recording's frames"},
    },
    "",
    run,
};

GE_LAB(kSpec);

}  // namespace
