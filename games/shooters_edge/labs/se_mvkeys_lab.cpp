// The `se-mvkeys` lab (docs/goals/M82.md § M82f): every player's keys guessed off a multiview
// recording, scored where the truth is known. A game recorded both as a multiview recording (every
// player's frames, no commands) and as one player's client recording (his commands) is read
// twice: the client recording's player found among the multiview's tracks and each of his
// stretches labelled with the commands that ran in it (client/demos/mvd_keys.hpp's `pair_truth`),
// then his keys guessed from the multiview alone, by the simulation's search (every key choice run
// through our move, the nearest landing kept) and, given a keys model (`--keys`, written by
// `secli bots keys train`), by the model. Per guesser: the move keys exact, jump (exact, and the
// share of true jumps found), fire held, and for the model the share of stretches kept at each
// sureness with their move keys exact there. The view is the recording's own: its error against
// the commands' view is reported once.
//
// With no recording it makes one in the fixture halls: known keys through the move, a frame each
// command as a multiview keeps them, and the truth paired by hand (the smoke).
//
// ge:summary Lab: every player's keys guessed off a multiview, scored against a client recording
// ge:keywords lab mvd multiview keys-model key-recovery reverse-training pairing m82f bot-ml
// ge:keywords simulation-search hidden-keys keys-confidence
// ge:skill shooterbots labs
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "core/num_text.hpp"
#include "core/prng.hpp"
#include "lab/lab.hpp"
#include "shooter/pmove.hpp"
#include "shooterbots/net.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/mvd_keys.hpp"
#include "shooters_edge/labs/move_study.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace cl = shooters_edge::client;
namespace la = shooters_edge::labs;
using ge::core::num::to_fixed;

float turn(float from, float to) {
  float d = to - from;
  while (d > 180) d -= 360;
  while (d <= -180) d += 360;
  return d < 0 ? -d : d;
}

// A made-up multiview track in the fixture halls: known keys held 2 to 12 frames each, a frame
// each four 13 ms commands (a multiview at about 20 frames a second), and its truth.
void made_up(const sh::MoveWorld& world, const sh::MoveSettings& settings, cl::MvTrack& track,
             cl::KeysPairing& pairing) {
  ge::core::Rng rng = ge::core::make_rng(7);
  sh::MoveState body;
  body.origin = {256, 192, 24};  // a floor of the halls (the se-moves walk starts there)
  track = {0, "made-up", "halls", {}};
  int choice = 0, hold = 0;
  float yaw = 0;
  double t = 0;
  const auto frame = [&]() {
    cl::MvFrame f;
    f.t = t;
    f.origin = body.origin;
    f.angles = {0, yaw, 0};
    f.weapon = 1;
    f.playing = true;
    track.frames.push_back(f);
  };
  frame();
  for (int i = 0; i < 200; i++) {
    if (hold-- <= 0) {
      choice = ge::core::int_in(rng, 0, cl::kKeysChoices - 1);
      hold = ge::core::int_in(rng, 2, 12);
    }
    yaw += static_cast<float>(ge::core::int_in(rng, -6, 6));
    const int move = choice % 9;
    sh::MoveCmd c;
    c.msec = 13;
    c.angles = {0, yaw, 0};
    c.forward = static_cast<int16_t>((move / 3 - 1) * 400);
    c.side = static_cast<int16_t>((move % 3 - 1) * 400);
    c.buttons = choice >= 9 ? sh::kButtonJump : 0;
    for (int k = 0; k < 4; k++) {
      sh::run_command(body, c, settings, world);
      t += 0.013;
    }
    cl::KeysTruth k;
    k.known = true;
    k.forward = move / 3 - 1;
    k.side = move % 3 - 1;
    k.jump = choice >= 9;
    k.angles = c.angles;
    k.msec = 52;
    k.cmds = 4;
    k.exact = true;
    pairing.truth.push_back(k);
    frame();
  }
  pairing.truth.push_back({});
  pairing.slot = 0;
  pairing.matched = pairing.exact = pairing.moving = static_cast<int64_t>(track.frames.size());
}

struct Tally {
  int64_t n = 0, move = 0, jump = 0, jumps = 0, jumps_found = 0, fire = 0, fires = 0,
          fires_found = 0;
  void add(int move_pick, bool jump_pick, bool fire_pick, const cl::KeysTruth& t) {
    n++;
    move += move_pick == 3 * (t.forward + 1) + (t.side + 1);
    jump += jump_pick == t.jump;
    jumps += t.jump;
    jumps_found += t.jump && jump_pick;
    fire += fire_pick == t.fire;
    fires += t.fire;
    fires_found += t.fire && fire_pick;
  }
};

std::string pc(int64_t a, int64_t b) {
  return b > 0 ? to_fixed(100.0 * static_cast<double>(a) / static_cast<double>(b), 1) + "%" : "-";
}
double share(int64_t a, int64_t b) {
  return b > 0 ? static_cast<double>(a) / static_cast<double>(b) : 0;
}

void run(gl::Lab& lab) {
  const std::string mvd = lab.arg("mvd"), qwd = lab.arg("qwd"), keys = lab.arg("keys");
  sh::MoveSettings settings;
  settings.ktjump = static_cast<float>(lab.arg_num("ktjump"));
  la::StudyMap map;
  std::string error;
  std::vector<cl::MvTrack> tracks;
  cl::KeysPairing pairing;
  cl::QwdTruth qwd_cmds;
  std::string pov;
  if (mvd.empty()) {
    if (!la::load_study_map("", "", "", "", map, error)) {
      lab.fail("se-mvkeys: " + error, "next: check the fixture halls (move_study.hpp)");
      return;
    }
    tracks.resize(1);
    made_up(*map.world, settings, tracks[0], pairing);
    pov = "made-up";
  } else {
    cl::Demo m, q;
    cl::QwdTruth& truth = qwd_cmds;
    if (!cl::open_demo(la::read_whole(mvd), m, error) || !cl::mvd_tracks(m, tracks, error) ||
        !cl::open_demo(la::read_whole(qwd), q, error) || !cl::qwd_truth(q, truth, error)) {
      lab.fail("se-mvkeys: " + error,
               "next: pass --mvd=<a multiview recording> --qwd=<a client recording of the same "
               "game> --basedir=<the folder holding id1>");
      return;
    }
    if (!cl::pair_truth(tracks, truth, pairing)) {
      lab.fail("se-mvkeys: " + truth.name + " of " + qwd + " is not found among the " +
                   std::to_string(tracks.size()) + " tracks of " + mvd,
               "next: check both recordings are of the same game and level");
      return;
    }
    if (!la::load_study_map("", lab.arg("basedir"), lab.arg("game"), truth.map, map, error)) {
      lab.fail("se-mvkeys: " + error, "next: pass --basedir=<the folder holding id1>");
      return;
    }
    pov = truth.name;
  }
  const cl::MvTrack& track = tracks[static_cast<size_t>(pairing.slot)];
  sb::Net net;
  if (!keys.empty() && !sb::read_net(la::read_whole(keys), net, error)) {
    lab.fail("se-mvkeys: " + error, "next: pass --keys=<a keys model secli bots keys train wrote>");
    return;
  }

  // Every stretch with its truth: the search's guess, the model's, the view's error.
  constexpr std::array<float, 5> kSure = {0, 0.5f, 0.7f, 0.85f, 0.95f};
  Tally sim, model;
  std::array<int64_t, kSure.size()> kept{}, kept_move{};
  int64_t stretches = 0, one_cmd = 0, cmds = 0, ms_off = 0, true_near = 0;
  int64_t exact_n = 0, exact_near = 0;
  double yaw_off = 0, pitch_off = 0;
  cl::KeysCarry carry;
  cl::KeysSearch search;
  std::array<float, cl::kKeysInputs> view{};
  std::array<float, cl::kKeysOutputs> scores{};
  sb::NetScratch scratch;
  if (!keys.empty()) sb::net_prepare(net, scratch);
  for (size_t i = 0; i + 1 < track.frames.size(); ++i) {
    if (!cl::keys_stretch_ok(track, i)) {
      carry = {};
      continue;
    }
    cl::keys_view(*map.world, settings, track, i, carry, search, view);
    const cl::KeysTruth& t = pairing.truth[i];
    if (!t.known) continue;
    stretches++;
    cmds += t.cmds;
    one_cmd += t.cmds == 1;
    const int dt_ms =
        static_cast<int>(std::lround((track.frames[i + 1].t - track.frames[i].t) * 1000));
    ms_off += std::abs(dt_ms - t.msec) > 2;
    yaw_off += turn(track.frames[i + 1].angles.y, t.angles.y);
    pitch_off += turn(track.frames[i + 1].angles.x, t.angles.x);
    if (!qwd_cmds.cmds.empty()) {
      // The true commands run from the same start: how well the pairing named them (and how
      // near the search's start is to the truth).
      sh::MoveState body = search.start;
      for (size_t c = t.first; c < t.first + static_cast<size_t>(t.cmds); ++c) {
        const cl::DemoCmd& d = qwd_cmds.cmds[c];
        sh::MoveCmd mc;
        mc.msec = static_cast<uint8_t>(std::clamp(d.msec, 0, 255));
        mc.angles = d.angles;
        mc.forward = static_cast<int16_t>(d.forward);
        mc.side = static_cast<int16_t>(d.side);
        mc.up = static_cast<int16_t>(d.up);
        mc.buttons = static_cast<uint8_t>(d.buttons);
        sh::run_command(body, mc, settings, *map.world);
      }
      const float off = sh::length(body.origin - track.frames[i + 1].origin);
      true_near += off < 1;
      if (t.exact) {
        exact_n++;
        exact_near += off < 1;
      }
    }
    sim.add(search.pick % 9, search.pick >= 9, cl::keys_fire_hint(track, i), t);
    if (keys.empty()) continue;
    sb::net_run(net, view, scores, scratch);
    const auto best = [&](size_t from, size_t size, float& odds) {
      size_t top = from;
      for (size_t j = from; j < from + size; ++j)
        if (scores[j] > scores[top]) top = j;
      double sum = 0;
      for (size_t j = from; j < from + size; ++j)
        sum += ge::core::libm::exp(static_cast<double>(scores[j] - scores[top]));
      odds = static_cast<float>(1 / sum);
      return static_cast<int>(top - from);
    };
    float pm = 0, pj = 0, pf = 0;
    const int m = best(0, 9, pm), j = best(9, 2, pj), f = best(11, 2, pf);
    model.add(m, j == 1, f == 1, t);
    for (size_t s = 0; s < kSure.size(); ++s)
      if (pm * pj >= kSure[s]) {
        kept[s]++;
        kept_move[s] += m == 3 * (t.forward + 1) + (t.side + 1);
      }
  }

  gl::LabTable pair{"the pairing: " + pov + " found among the multiview's players",
                    {"track", "frames given commands", "on the same snapshot", "clock offset (s)",
                     "stretches with truth", "one command a stretch", "commands a stretch",
                     "time off > 2 ms", "view off: yaw (deg)", "pitch (deg)",
                     "true commands land within 1 u", "of those on the same snapshot"},
                    {}};
  pair.rows.push_back(
      {track.name + " (slot " + std::to_string(track.slot) + ")", std::to_string(pairing.matched),
       pc(pairing.exact, pairing.matched), to_fixed(pairing.offset, 3), std::to_string(stretches),
       pc(one_cmd, stretches),
       to_fixed(stretches > 0 ? static_cast<double>(cmds) / static_cast<double>(stretches) : 0, 2),
       pc(ms_off, stretches),
       to_fixed(stretches > 0 ? yaw_off / static_cast<double>(stretches) : 0, 3),
       to_fixed(stretches > 0 ? pitch_off / static_cast<double>(stretches) : 0, 3),
       pc(true_near, qwd_cmds.cmds.empty() ? 0 : stretches), pc(exact_near, exact_n)});
  lab.table(pair);
  gl::LabTable score{
      "keys guessed on " + track.map + " (" + std::to_string(stretches) + " stretches with truth)",
      {"guesser", "move keys exact", "jump exact", "true jumps found", "fire exact",
       "true fire found"},
      {}};
  const auto row = [&](const std::string& who, const Tally& t) {
    score.rows.push_back({who, pc(t.move, t.n), pc(t.jump, t.n), pc(t.jumps_found, t.jumps),
                          pc(t.fire, t.n), pc(t.fires_found, t.fires)});
  };
  row("search (fire: the weapon's hint)", sim);
  if (!keys.empty()) row("keys model", model);
  lab.table(score);
  lab.metric("sim-move-exact", share(sim.move, sim.n), "share");
  lab.metric("sim-jumps-found", share(sim.jumps_found, sim.jumps), "share");
  lab.metric("hint-fire-exact", share(sim.fire, sim.n), "share");
  lab.metric("stretches", static_cast<double>(stretches), "stretches");
  if (!qwd_cmds.cmds.empty()) {
    lab.metric("true-near", share(true_near, stretches), "share");
    lab.metric("true-near-exact", share(exact_near, exact_n), "share");
  }
  if (keys.empty()) return;
  lab.metric("model-move-exact", share(model.move, model.n), "share");
  lab.metric("model-jumps-found", share(model.jumps_found, model.jumps), "share");
  lab.metric("model-fire-exact", share(model.fire, model.n), "share");
  gl::LabTable sure{"the model's stretches kept by how sure it is (move odds x jump odds)",
                    {"at least", "kept", "move keys exact there"},
                    {}};
  for (size_t s = 0; s < kSure.size(); ++s)
    sure.rows.push_back({to_fixed(kSure[s], 2), pc(kept[s], stretches), pc(kept_move[s], kept[s])});
  lab.table(sure);
}

const gl::LabSpec kSpec{
    "se-mvkeys",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/client/demos/mvd_keys.hpp (games/shooters_edge/labs/se_mvkeys_lab.cpp)",
    "bots",
    "How well are a player's keys guessed off a multiview recording, by the simulation's search "
    "and "
    "by the keys model, against his own client recording of the same game?",
    {
        {"mvd", "", "a multiview recording (empty: one made up in the fixture halls)"},
        {"qwd", "", "a client recording of the same game (its player's commands are the truth)"},
        {"keys", "", "a keys model (.genet, secli bots keys train) scored beside the search"},
        {"basedir", "", "a folder holding the game folder, for the recording's map"},
        {"game", "id1", "the game folder under --basedir"},
        {"ktjump", "1", "the server's weak-jump pull (pm_ktjump 0..1)"},
    },
    "",
    run,
};

GE_LAB(kSpec);

}  // namespace
