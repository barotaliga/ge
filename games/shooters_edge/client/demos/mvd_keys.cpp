// Every player's keys off a multiview recording (mvd_keys.hpp): the tracks, the client
// recording's truth and its pairing, the keys view with its search, the rows and the guess.
//
// voice: agent (keys rows and guesses are read by `secli bots` and the labs: their errors land in
// a tool's answer, never in front of a player)
//
// ge:summary mvd_keys' passes: tracks off a multiview, a client recording paired, the search, rows
// ge:keywords mvd multiview keys-model pairing clock-offset quantized-origin search softmax
// ge:skill shooterbots bots replay
// ge:test tests/shooters_edge_mvd_keys_test.cpp
#include "shooters_edge/client/demos/mvd_keys.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

#include "core/libm/libm.hpp"
#include "shooters_edge/client/demos/demo_caption.hpp"

namespace shooters_edge::client {

namespace {

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;

constexpr double kRadians = 3.14159265358979323846 / 180.0;
constexpr int kKeySpeed = 400;  // the move keys' axis speed (the speed cap holds the run to 320)

float turn(float from, float to) {
  float d = to - from;
  while (d > 180) d -= 360;
  while (d <= -180) d += 360;
  return d;
}

int sign_of(int v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }

// `v` in the frame of a view's yaw: ahead, to its left, up.
sh::Vec3f local(sh::Vec3f v, float yaw) {
  const float c = static_cast<float>(ge::core::libm::cos(yaw * kRadians));
  const float s = static_cast<float>(ge::core::libm::sin(yaw * kRadians));
  return {v.x * c + v.y * s, -v.x * s + v.y * c, v.z};
}

// A place on the server's grid of 1/8 unit: equal places are the same snapshot of the player.
using Grid = std::tuple<int32_t, int32_t, int32_t>;
Grid grid_of(sh::Vec3f p) {
  return {static_cast<int32_t>(std::lround(p.x * 8)), static_cast<int32_t>(std::lround(p.y * 8)),
          static_cast<int32_t>(std::lround(p.z * 8))};
}

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

// The velocity over the stretch from frame `i` to `i + 1` (false when there is none to read).
// The search starts at the stretch before's: measured on paired recordings, it finds the move keys
// more often than the velocity the search itself carried on (63% against 57%).
bool stretch_velocity(const MvTrack& t, size_t i, sh::Vec3f& out) {
  if (i + 1 >= t.frames.size() || !keys_stretch_ok(t, i)) return false;
  const float dt = static_cast<float>(t.frames[i + 1].t - t.frames[i].t);
  out = (t.frames[i + 1].origin - t.frames[i].origin) * (1.0f / dt);
  return true;
}

bool ammo_fell(const MvTrack& t, size_t i) {
  return i + 1 < t.frames.size() && t.frames[i + 1].weapon == t.frames[i].weapon &&
         t.frames[i + 1].ammo < t.frames[i].ammo;
}

sh::MoveCmd keys_cmd(const MvFrame& b, int msec, int choice) {
  sh::MoveCmd c;
  c.msec = static_cast<uint8_t>(std::clamp(msec, 1, 255));
  c.angles = b.angles;
  const int move = choice % 9;
  c.forward = static_cast<int16_t>((move / 3 - 1) * kKeySpeed);
  c.side = static_cast<int16_t>((move % 3 - 1) * kKeySpeed);
  c.buttons = choice >= 9 ? sh::kButtonJump : 0;
  return c;
}

}  // namespace

bool mvd_tracks(const Demo& opened, std::vector<MvTrack>& out, std::string& error) {
  out.clear();
  if (opened.state.format != DemoFormat::multiview) {
    error =
        "every player's keys are guessed off a multiview recording (.mvd), and this is another "
        "format; next: name a multiview recording";
    return false;
  }
  Demo d = opened;
  d.track = 0;  // the view held on one slot: nothing the pass reads depends on it
  d.every_player = true;
  int levels = -1;
  std::array<int, 32> at{};
  std::array<MatchClock, 32> clocks{};
  at.fill(-1);
  for (;;) {
    // A player present after the frame was updated in it.
    for (DemoEntity& p : d.state.players) p.present = false;
    const DemoRead r = next_frame(d, error);
    if (r == DemoRead::error) return false;
    if (r == DemoRead::end) break;
    const DemoState& s = d.state;
    if (s.levels != levels) {
      levels = s.levels;
      at.fill(-1);
      clocks = {};
    }
    if (s.map.empty()) continue;
    const size_t n = std::min({s.players.size(), d.player_stats.size(), size_t{32}});
    for (size_t k = 0; k < n; ++k) {
      const DemoEntity& p = s.players[k];
      if (!p.present || s.names[k].empty() || s.spectator[k]) continue;
      if (at[k] < 0) {
        at[k] = static_cast<int>(out.size());
        out.push_back({static_cast<int>(k), plain_text(s.names[k]), lower(s.map), {}});
      }
      int32_t stats[kStatCount];
      std::copy(d.player_stats[k].begin(), d.player_stats[k].end(), stats);
      MvFrame f;
      f.t = s.time;
      f.origin = p.origin;
      f.angles = p.angles;
      f.model_frame = p.frame;
      f.weapon_frame = p.weapon_frame;
      f.weapon = weapon_slot_of_stats(stats);
      f.ammo = stats[kStatAmmo];
      f.arms = arms_of_stats(stats);
      f.playing = !s.intermission && !s.paused && !p.dead && !p.gib && stats[kStatHealth] > 0;
      f.match = match_of(s, static_cast<int>(k), clocks[k]);
      out[static_cast<size_t>(at[k])].frames.push_back(f);
    }
  }
  return true;
}

bool qwd_truth(const Demo& opened, QwdTruth& out, std::string& error) {
  out = {};
  if (opened.state.format != DemoFormat::client) {
    error = "the truth of a player's keys is a client recording's (.qwd); next: name one";
    return false;
  }
  Demo d = opened;
  int levels = -1;
  int64_t watching = 0;
  for (;;) {
    const DemoRead r = next_frame(d, error);
    if (r == DemoRead::error) return false;
    if (r == DemoRead::end) break;
    const DemoState& s = d.state;
    if (levels < 0 && !s.map.empty()) levels = s.levels;
    if (levels < 0) continue;
    if (s.levels != levels) break;
    watching += d.recorder_watches;
    out.map = lower(s.map);
    for (const DemoCmd& c : s.commands) out.cmds.push_back(c);
    const size_t slot = static_cast<size_t>(s.player);
    const bool own = slot < s.players.size() && s.players[slot].present;
    if (slot < s.names.size() && !s.names[slot].empty()) out.name = plain_text(s.names[slot]);
    QwdFrame f;
    f.t = s.time;
    f.origin = own ? s.players[slot].origin : s.eye - sh::Vec3f{0, 0, s.view_height};
    f.acked = s.acked;
    f.playing = !s.intermission && !d.recorder_watches && !s.paused && s.stats[kStatHealth] > 0 &&
                (slot >= s.spectator.size() || !s.spectator[slot]);
    out.frames.push_back(f);
  }
  std::stable_sort(out.cmds.begin(), out.cmds.end(),
                   [](const DemoCmd& a, const DemoCmd& b) { return a.sequence < b.sequence; });
  if (out.cmds.empty()) {
    error = "the client recording holds no commands; next: name a player's own recording";
    return false;
  }
  if (watching * 2 > static_cast<int64_t>(out.frames.size())) {
    error =
        "a spectator's recording: its commands moved a watcher, not a player; next: name a "
        "player's own recording";
    return false;
  }
  return true;
}

bool pair_truth(const std::vector<MvTrack>& tracks, const QwdTruth& qwd, KeysPairing& out,
                double nudge_s) {
  out = {};
  // The client recording's frames by place (each list in time order).
  std::map<Grid, std::vector<size_t>> by_place;
  for (size_t q = 0; q < qwd.frames.size(); ++q)
    if (qwd.frames[q].playing) by_place[grid_of(qwd.frames[q].origin)].push_back(q);
  // Each track's moving frames that land on one of his places, each a vote for the offset of the
  // clocks; the track whose votes gather most in one 20 ms window is his.
  size_t best = tracks.size();
  int64_t best_votes = 0, best_offset_ms = 0, best_moving = 0;
  for (size_t k = 0; k < tracks.size(); ++k) {
    const MvTrack& t = tracks[k];
    if (t.map != qwd.map) continue;
    int64_t moving = 0;
    std::map<int64_t, int64_t> votes;  // the offset in ms -> votes
    for (size_t j = 1; j < t.frames.size(); ++j) {
      const MvFrame& f = t.frames[j];
      if (!f.playing || grid_of(f.origin) == grid_of(t.frames[j - 1].origin)) continue;
      moving++;
      const auto it = by_place.find(grid_of(f.origin));
      if (it != by_place.end() && it->second.size() <= 2)
        for (size_t q : it->second) votes[std::llround((f.t - qwd.frames[q].t) * 1000)]++;
    }
    for (const auto& [ms, n] : votes) {
      int64_t sum = 0;
      for (auto it = votes.lower_bound(ms - 10); it != votes.end() && it->first <= ms + 10; ++it)
        sum += it->second;
      if (sum > best_votes) {
        best = k;
        best_votes = sum;
        best_offset_ms = ms;
        best_moving = moving;
      }
    }
  }
  if (best == tracks.size() || best_votes < 50) return false;
  const MvTrack& t = tracks[best];
  out.slot = static_cast<int>(best);
  out.offset = static_cast<double>(best_offset_ms) / 1000 + nudge_s;
  out.moving = best_moving;
  // Each frame's commands run: the sequence acknowledged by the client recording's frame of the
  // same place within `kNear` of the offset's time (exact: the same snapshot), else by the last of
  // its frames before that time (it may miss the commands of one of his frames). The offset
  // follows the exact matches as the clocks drift.
  constexpr double kNear = 0.04;
  std::vector<int64_t> acked(t.frames.size(), -1);
  std::vector<uint8_t> same(t.frames.size(), 0);
  double offset = out.offset;
  const auto before = [&](double want) {  // the last of his frames at or before `want`
    const auto it = std::upper_bound(qwd.frames.begin(), qwd.frames.end(), want,
                                     [](double v, const QwdFrame& f) { return v < f.t; });
    return it == qwd.frames.begin() ? -1 : static_cast<int64_t>(it - qwd.frames.begin()) - 1;
  };
  for (size_t j = 0; j < t.frames.size(); ++j) {
    const MvFrame& f = t.frames[j];
    if (!f.playing) continue;
    const double want = f.t - offset;
    int64_t found = -1;
    if (const auto it = by_place.find(grid_of(f.origin)); it != by_place.end()) {
      double gap = kNear;
      for (size_t q : it->second) {
        const double g = std::fabs(qwd.frames[q].t - want);
        if (g <= gap) {
          gap = g;
          found = static_cast<int64_t>(q);
        }
      }
    }
    if (found >= 0) {
      out.exact++;
      same[j] = 1;
      offset += 0.05 * ((f.t - qwd.frames[static_cast<size_t>(found)].t) - offset);
    } else {
      // No frame of his on this snapshot: of his frames near the time, the one whose place is
      // nearest (his frames come about a command apart, so it names the boundary to a command).
      const int64_t last = before(want + kNear);
      float near = 1e9f;
      for (int64_t q = last; q >= 0 && qwd.frames[static_cast<size_t>(q)].t >= want - kNear; --q) {
        const float d = sh::length(qwd.frames[static_cast<size_t>(q)].origin - f.origin);
        if (d < near) {
          near = d;
          found = q;
        }
      }
      if (found < 0) found = before(want);
    }
    if (found < 0 || !qwd.frames[static_cast<size_t>(found)].playing) continue;
    acked[j] = qwd.frames[static_cast<size_t>(found)].acked;
    out.matched++;
  }
  // Each stretch's commands: those acknowledged by the second frame and not by the first.
  out.truth.assign(t.frames.size(), {});
  const auto seq_at = [&](int64_t seq) {
    return static_cast<size_t>(
        std::upper_bound(qwd.cmds.begin(), qwd.cmds.end(), seq,
                         [](int64_t v, const DemoCmd& c) { return v < c.sequence; }) -
        qwd.cmds.begin());
  };
  for (size_t j = 0; j + 1 < t.frames.size(); ++j) {
    if (acked[j] < 0 || acked[j + 1] < acked[j]) continue;
    const size_t from = seq_at(acked[j]), to = seq_at(acked[j + 1]);
    KeysTruth& k = out.truth[j];
    k.first = from;
    k.exact = same[j] != 0 && same[j + 1] != 0;
    int most_ms = -1;
    for (size_t c = from; c < to; ++c) {
      const DemoCmd& cmd = qwd.cmds[c];
      k.cmds++;
      k.msec += cmd.msec;
      k.jump = k.jump || (cmd.buttons & 2) != 0;
      k.fire = k.fire || (cmd.buttons & 1) != 0;
      k.angles = cmd.angles;
      if (cmd.msec >= most_ms) {
        most_ms = cmd.msec;
        k.forward = sign_of(cmd.forward);
        k.side = sign_of(cmd.side);
      }
    }
    k.known = k.cmds > 0;
  }
  return true;
}

bool keys_stretch_ok(const MvTrack& track, size_t i) {
  if (i + 1 >= track.frames.size()) return false;
  const MvFrame& a = track.frames[i];
  const MvFrame& b = track.frames[i + 1];
  const double dt = b.t - a.t;
  return a.playing && b.playing && dt > 0.0005 && dt <= kKeysLongestS &&
         sh::length(b.origin - a.origin) < kRowTeleport;
}

bool keys_fire_hint(const MvTrack& track, size_t i) {
  const auto& f = track.frames;
  if (i + 1 >= f.size()) return false;
  const bool moved = f[i + 1].weapon_frame != f[i].weapon_frame && f[i + 1].weapon_frame != 0;
  return moved || ammo_fell(track, i) || ammo_fell(track, i + 1);
}

void keys_view(const sh::MoveWorld& world, const sh::MoveSettings& settings, const MvTrack& track,
               size_t i, KeysCarry& carry, KeysSearch& search, std::span<float> out) {
  std::fill(out.begin(), out.end(), 0.0f);
  const auto& f = track.frames;
  const MvFrame& a = f[i];
  const MvFrame& b = f[i + 1];
  const float dt = static_cast<float>(b.t - a.t);
  const float yaw = b.angles.y;
  sh::Vec3f before, over, after;
  const bool has_before = i > 0 && stretch_velocity(track, i - 1, before);
  stretch_velocity(track, i, over);
  const bool has_after = stretch_velocity(track, i + 1, after);
  // The search's start: the velocity the search carried, else the stretch before's.
  sh::MoveState start;
  start.origin = a.origin;
  const sh::Vec3f carried = carry.have ? carry.velocity : sh::Vec3f{};
  start.velocity = has_before ? before : carried;
  start.angles = a.angles;
  start.jump_held = carry.jump_held;
  // The stretch as commands of a player's usual length (`kKeysCommandS`), the time shared out.
  search.start = start;
  const int msec = static_cast<int>(std::lround(dt * 1000));
  const int parts = std::max(1, static_cast<int>(std::lround(dt / kKeysCommandS)));
  float best = 1e9f;
  for (int c = 0; c < kKeysChoices; ++c) {
    sh::MoveState s = start;
    for (int k = 0; k < parts; ++k)
      sh::run_command(s, keys_cmd(b, msec * (k + 1) / parts - msec * k / parts, c), settings,
                      world);
    const float off = sh::length(s.origin - b.origin);
    search.off[static_cast<size_t>(c)] = off;
    if (c == 4) search.ground = s.ground >= 0;  // no keys: where he stood
    if (off < best - 1e-3f) {
      best = off;
      search.pick = c;
      search.end = s;
    }
  }
  carry.have = true;
  carry.velocity = search.end.velocity;
  carry.jump_held = search.end.jump_held;

  size_t k = 0;
  const auto put = [&](float v) { out[k++] = v; };
  const auto put3 = [&](sh::Vec3f v) {
    const sh::Vec3f l = local(v, yaw);
    put(l.x / 400);
    put(l.y / 400);
    put(l.z / 400);
  };
  put(dt / 0.05f);
  put3(has_before ? before : sh::Vec3f{});
  put(has_before ? 1.0f : 0.0f);
  put3(over);
  put3(has_after ? after : sh::Vec3f{});
  put(has_after ? 1.0f : 0.0f);
  put(search.ground ? 1.0f : 0.0f);
  put(b.angles.x / 90);
  put(turn(a.angles.y, b.angles.y) / 10);
  put(turn(a.angles.x, b.angles.x) / 10);
  for (float off : search.off) put(static_cast<float>(ge::core::libm::log(1.0 + off)) / 3);
  put3(carried);
  put(static_cast<float>(ge::core::libm::log(1.0 + best)) / 3);
  put(static_cast<float>(a.weapon_frame) / 8);
  put(static_cast<float>(b.weapon_frame) / 8);
  put(i + 2 < f.size() ? static_cast<float>(f[i + 2].weapon_frame) / 8 : 0.0f);
  put(b.model_frame != a.model_frame ? 1.0f : 0.0f);
  put(static_cast<float>(b.model_frame) / 100);
  put(ammo_fell(track, i) ? 1.0f : 0.0f);
  put(ammo_fell(track, i + 1) ? 1.0f : 0.0f);
  put(ammo_fell(track, i + 2) ? 1.0f : 0.0f);
  for (int w = 1; w <= 8; ++w) put(b.weapon == w ? 1.0f : 0.0f);
  put(static_cast<float>(search.end.waterlevel) / 3);
  put(has_before ? (over.z - before.z) / 270 : 0.0f);
}

void keys_rows(const sh::MoveWorld& world, const sh::MoveSettings& settings, const MvTrack& track,
               const KeysPairing& pairing, int every, RowSet& out) {
  KeysCarry carry;
  KeysSearch search;
  std::array<float, kKeysInputs> view{};
  int64_t n = 0;
  for (size_t i = 0; i + 1 < track.frames.size(); ++i) {
    if (!keys_stretch_ok(track, i)) {
      carry = {};
      continue;
    }
    keys_view(world, settings, track, i, carry, search, view);
    const KeysTruth& t = pairing.truth[i];
    if (!t.known || n++ % std::max(1, every) != 0) continue;
    out.views.insert(out.views.end(), view.begin(), view.end());
    out.picks.push_back(static_cast<uint8_t>(3 * (t.forward + 1) + (t.side + 1)));
    out.picks.push_back(t.jump ? 1 : 0);
    out.picks.push_back(t.fire ? 1 : 0);
    out.picks.push_back(static_cast<uint8_t>(search.pick));
    out.picks.push_back(keys_fire_hint(track, i) ? 1 : 0);
    out.picks.push_back(t.exact ? 1 : 0);
  }
}

std::vector<uint8_t> keys_rows_header() {
  return rows_header_of(kKeysViewVersion, kKeysInputs, kKeysHeadSizes);
}

void append_keys_rows(const RowSet& rows, std::vector<uint8_t>& file) {
  append_rows_of(rows, kKeysInputs, kKeysHeads, file);
}

bool guess_track(const sh::MoveWorld& world, const sh::MoveSettings& settings, const sb::Net& net,
                 const MvTrack& track, RowTrack& out, std::string& error) {
  out = {};
  out.map = track.map;
  if (net.view_version != kKeysViewVersion || net.inputs != kKeysInputs ||
      net.outputs() != kKeysOutputs) {
    error = "the net is not a keys model of this build (view " + std::to_string(net.view_version) +
            ", " + std::to_string(net.inputs) +
            " inputs); next: train one with secli bots keys train";
    return false;
  }
  sb::NetScratch scratch;
  sb::net_prepare(net, scratch);
  KeysCarry carry;
  KeysSearch search;
  std::array<float, kKeysInputs> view{};
  std::array<float, kKeysOutputs> scores{};
  bool cut = true;
  // A head's best pick and its odds.
  const auto best_of = [&](size_t from, size_t size, float& odds) {
    size_t top = from;
    for (size_t j = from; j < from + size; ++j)
      if (scores[j] > scores[top]) top = j;
    double sum = 0;
    for (size_t j = from; j < from + size; ++j)
      sum += ge::core::libm::exp(static_cast<double>(scores[j] - scores[top]));
    odds = static_cast<float>(1 / sum);
    return static_cast<int>(top - from);
  };
  for (size_t i = 0; i + 1 < track.frames.size(); ++i) {
    if (!keys_stretch_ok(track, i)) {
      carry = {};
      cut = true;
      continue;
    }
    const sh::Vec3f start_velocity = carry.have ? carry.velocity : sh::Vec3f{};
    const bool had = carry.have;
    keys_view(world, settings, track, i, carry, search, view);
    sb::net_run(net, view, scores, scratch);
    if (cut) {
      out.segments++;
      cut = false;
    }
    const MvFrame& a = track.frames[i];
    const MvFrame& b = track.frames[i + 1];
    float p_move = 0, p_jump = 0, p_fire = 0;
    const int move = best_of(0, 9, p_move);
    const int jump = best_of(9, 2, p_jump);
    const int fire = best_of(11, 2, p_fire);
    RowSample m;
    m.t = a.t;
    m.origin = a.origin;
    m.velocity = had ? start_velocity : sh::Vec3f{};
    if (!had && i > 0) stretch_velocity(track, i - 1, m.velocity);
    m.pitch = a.angles.x;
    m.yaw = a.angles.y;
    m.action.forward = move / 3 - 1;
    m.action.side = move % 3 - 1;
    m.action.jump = jump == 1;
    m.action.fire = fire == 1 ? (b.weapon > 0 ? b.weapon : -1) : 0;
    const float dt = static_cast<float>(b.t - a.t);
    m.action.yaw_rate = turn(a.angles.y, b.angles.y) / dt;
    m.action.pitch_rate = turn(a.angles.x, b.angles.x) / dt;
    m.match = a.match;
    m.arms = a.arms;
    m.segment = out.segments - 1;
    m.sure = p_move * p_jump;
    out.samples.push_back(m);
  }
  return true;
}

}  // namespace shooters_edge::client
