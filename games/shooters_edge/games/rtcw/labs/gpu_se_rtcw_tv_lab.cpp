// LAB `se-rtcw-tv`: a Return to Castle Wolfenstein match watched live. One match server, bots on
// both sides, and three who see it: a PLAYER with the game's own client, who fights in it; a
// WATCHER with the same client, joined to our TV node a few seconds behind, riding with that
// player; and OUR WINDOW on the node's wire, through the same player's eyes. The three share a
// simulated network. Every snapshot the two watchers are shown is held against the one the player
// had at that moment of the match, field by field; then the three recordings are drawn at the same
// moments, side by side.
//
//   make lab LAB=se-rtcw-tv ARGS="--content=<folder of main/> --bot-maps=<folder of .aas files>"
//
// Without --content (the smoke run) the match is played on a floor with crates, nothing is drawn,
// and the numbers are the digest's.
//
// ge:summary Lab: a Return to Castle Wolfenstein match with bots on a real map, as the player sees
// ge:summary it beside a watcher at the TV node and our window, compared and drawn
// ge:keywords lab se-rtcw-tv rtcw tv watch live node window eye bots mp_beach side-by-side
// ge:keywords watcher follow demo-video dm_60
// ge:skill net labs replay
// ge:test tests/rtcw_tv_node_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <numbers>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "console/console.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/num_text.hpp"
#include "gen3/demo_file.hpp"
#include "gen3/tv.hpp"
#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "net/sim_network.hpp"
#include "server/record.hpp"
#include "server/spectators.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/tv/tv_live.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_adapter.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_server_game.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_tv_node.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/net/gen3_host.hpp"
#include "tv/net_link.hpp"

namespace {

namespace br = ge::bsp;
namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace fs = std::filesystem;
namespace g3 = ge::gen3;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace gn = ge::net;
namespace gs = ge::server;
namespace ls = ge::lab::liquid_scene;
namespace sv = shooters_edge::server;
using ge::core::num::to_fixed;
using gl::Det;
using Join = cn::Gen3Join<cn::RtcwMpEndGame>;
using Player = gc::RtcwPlayerState;

constexpr const char* kPlayer = "Player";

// The lab's own ground: a floor with crates on it, a side's spots at each end.
bool write_floor(const fs::path& file, std::string& why) {
  br::BrushWorld world;
  world.models.resize(1);
  const auto box = [&world](std::array<float, 3> lo, std::array<float, 3> hi) {
    world.models[0].push_back(br::box_brush(lo.data(), hi.data()));
  };
  box({-640, -384, -16}, {640, 384, 0});
  box({-60, -200, 0}, {60, -100, 64});
  box({-160, 90, 0}, {-40, 210, 64});
  for (const char* y : {" -240 24", " 0 24", " 240 24"})
    for (const auto& [side, x] : {std::pair{"red", "-560"}, std::pair{"blue", "560"}})
      for (const char* kind : {"player", "spawn"}) {
        std::string what = "team_CTF_";
        what.append(side).append(kind);
        world.entities.push_back({{{"classname", what}, {"origin", std::string(x) + y}}});
      }
  std::vector<uint8_t> bytes;
  if (!br::write_brush_world(world, &bytes, &why, br::Family::v46)) return false;
  std::ofstream(file, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  return true;
}

// A game folder of the lab's own: the packs of `content` and the bot maps linked into it, or the
// floor written there.
bool stage(const fs::path& root, const std::string& content, const std::string& bot_maps,
           const std::string& map, std::string& why) {
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path game = root / "main";
  fs::create_directories(game / "maps", ec);
  if (content.empty()) return write_floor(game / "maps" / (map + ".bsp"), why);
  const fs::path given = content;
  for (const auto& e :
       fs::directory_iterator(fs::exists(given / "main") ? given / "main" : given, ec))
    if (e.path().extension() == ".pk3")
      fs::create_symlink(fs::absolute(e.path()), game / e.path().filename(), ec);
  if (!ec && !bot_maps.empty()) fs::create_symlink(fs::absolute(bot_maps), game / "botmaps", ec);
  if (ec) why = "the packs were not linked into " + game.string() + ": " + ec.message();
  return !ec;
}

struct Asked {
  std::string root, map;
  int bots = 0;  // a side
  double seconds = 0, server_delay = 0, node_delay = 0;
  uint64_t seed = 1;
};

// One of the three's recording, and the followed player as each of its snapshots had it.
struct Seen {
  std::vector<uint8_t> recording;
  std::map<int32_t, Player> at;  // by the match's time, ms
};

struct Watched {
  Seen player, watcher, window;
  std::map<int32_t, float> nearest;  // how far the nearest enemy in the player's sight was, u
  int64_t others = 0;                // snapshots a watcher was shown of somebody else
  double behind_s = 0;               // how long after the player the watcher saw the same moment
  std::string fault;
};

// Another body of the match, as the server has it.
struct Other {
  std::array<float, 3> at{};
  bool enemy = false;
};

// The player's hands: he goes where the comrade nearest him went, step for step, and turns on an
// enemy he can see, firing; empty he reloads, and killed he asks to come back.
class Hands {
 public:
  explicit Hands(const br::Map& map) : tracer_(map) {}

  cn::RtcwCommand move(const Player& me, const std::map<int, Other>& others, int32_t now_ms) {
    cn::RtcwCommand c{};
    c.server_time = now_ms;
    c.weapon = uint8_t(me.weapon);
    if (me.stats[gc::kRtcwStatHealth] <= 0) {
      way_.clear();
      c.up_move = now_ms / 400 % 2 == 0 ? 127 : 0;
      return c;
    }
    keep_way(me, others);
    if (!way_.empty()) {
      look(me, way_.front(), c);
      c.forward_move = 127;
      if (stands_ > kStuck) c.up_move = 127, c.right_move = now_ms / 500 % 2 == 0 ? 127 : -127;
    }
    float far = 0;
    if (const std::array<float, 3>* foe = seen(me, others, far)) {
      look(me, *foe, c);
      c.forward_move = 0;
      c.right_move = now_ms / 900 % 2 == 0 ? 90 : -90;
      if (now_ms / 500 % 3 != 2) c.buttons = gc::kRtcwButtonAttack;
    }
    if (me.ammo_clip[size_t(me.weapon)] == 0) {
      c.buttons = 0;
      c.weapon_buttons = gc::kRtcwWeaponReload;
    }
    return c;
  }

  // The nearest enemy before `me`'s eyes with nothing between, and how far; null: none.
  const std::array<float, 3>* seen(const Player& me, const std::map<int, Other>& others,
                                   float& far) {
    constexpr float kSees = 2000, kChest = 16, kNoBox[3] = {};
    const std::array<float, 3>* best = nullptr;
    far = kSees;
    const float eye[3] = {me.origin[0], me.origin[1], me.origin[2] + float(me.view_height)};
    for (const auto& [slot, o] : others) {
      const float d = apart(me, o.at);
      if (!o.enemy || d >= far) continue;
      const float chest[3] = {o.at[0], o.at[1], o.at[2] + kChest};
      if (tracer_.trace(eye, chest, kNoBox, kNoBox, gc::kRtcwMaskSolid).fraction < 1) continue;
      far = d;
      best = &o.at;
    }
    return best;
  }

 private:
  static constexpr int kStuck = 20;  // steps on one spot

  static float apart(const Player& me, const std::array<float, 3>& to) {
    return float(
        ge::core::hypot3(to[0] - me.origin[0], to[1] - me.origin[1], to[2] - me.origin[2]));
  }

  static void look(const Player& me, const std::array<float, 3>& at, cn::RtcwCommand& c) {
    constexpr float kTurn = 65536.f / 360, kDegrees = 180 / std::numbers::pi_v<float>;
    const float x = at[0] - me.origin[0], y = at[1] - me.origin[1], z = at[2] - me.origin[2];
    const float flat = float(ge::core::hypot(x, y));
    const float turn[2] = {float(-ge::core::libm::atan2(z, flat)) * kDegrees,
                           float(ge::core::libm::atan2(y, x)) * kDegrees};
    for (int i = 0; i < 2; ++i)
      c.angles[i] = (int32_t(std::lround(turn[i] * kTurn)) - me.delta_angles[i]) & 0xffff;
  }

  // The leader's steps still to be taken; a leader gone, or put elsewhere, is left for another.
  void keep_way(const Player& me, const std::map<int, Other>& others) {
    constexpr float kStep = 24, kLeap = 200, kReached = 28;
    const auto led = others.find(leader_);
    const bool lost = led == others.end() || led->second.enemy ||
                      (!way_.empty() && gap(way_.back(), led->second.at) > kLeap);
    if (lost) {
      way_.clear();
      leader_ = -1;
      float near = std::numeric_limits<float>::max();
      for (const auto& [slot, o] : others)
        if (!o.enemy && apart(me, o.at) < near) near = apart(me, o.at), leader_ = slot;
      if (leader_ < 0) return;
      way_.push_back(others.at(leader_).at);
    } else if (way_.empty() || gap(way_.back(), led->second.at) > kStep) {
      way_.push_back(led->second.at);
    }
    // Not into the leader's back: the last steps are left.
    constexpr size_t kBehind = 4;
    while (way_.size() > kBehind && apart(me, way_.front()) < kReached) way_.pop_front();
    if (way_.size() <= kBehind && apart(me, way_.front()) < kReached * 2) way_.clear();
    stands_ = gap(stood_, {me.origin[0], me.origin[1], me.origin[2]}) < 1 ? stands_ + 1 : 0;
    stood_ = {me.origin[0], me.origin[1], me.origin[2]};
  }

  static float gap(const std::array<float, 3>& a, const std::array<float, 3>& b) {
    return float(ge::core::hypot3(a[0] - b[0], a[1] - b[1], a[2] - b[2]));
  }

  br::BrushTracer tracer_;
  std::deque<std::array<float, 3>> way_;
  std::array<float, 3> stood_{};
  int leader_ = -1, stands_ = 0;
};

// The snapshots that came to `join` since the last look, in turn.
template <class See>
void take_snapshots(Join& join, See see) {
  for (const g3::ClientEvent& e : join.end.events) {
    if (e.kind != g3::ClientEvent::Kind::snapshot) continue;
    const auto& snap = join.end.stream.newest;
    if ((snap.flags & g3::kSnapNotActive) == 0) see(snap.server_time, snap.player);
  }
  join.end.events.clear();
}

Watched watch(const Asked& asked, const br::Map& map) {
  Watched out;
  gs::ServerConfig c;
  c.root = asked.root;
  c.map = asked.map;
  c.maxclients = asked.bots * 2 + 2;
  c.rules["bot_map_waits"] = "1";
  c.seed = uint32_t(asked.seed);
  c.tv_delay_s = asked.server_delay;
  c.rules["g_warmup"] = "0";
  gs::Server server;
  if (!gs::server_open(server, cn::rtcw_server_game(), c, nullptr, nullptr, out.fault)) return out;

  gn::SimNetwork net = gn::make_sim_network(uint32_t(asked.seed), {});
  enum Port : uint8_t { kGame, kTv, kUp, kFace, kWire, kPlays, kWatches, kWindow, kPorts };
  std::array<gn::Transport, kPorts> ports;
  static constexpr std::array<std::pair<int, int>, kPorts> kAt = {{{1, 27960},
                                                                   {1, 27970},
                                                                   {2, 27971},
                                                                   {2, cn::RtcwTvNode::kTvPort},
                                                                   {2, 27999},
                                                                   {3, 27960},
                                                                   {4, 27960},
                                                                   {5, 27900}}};
  for (size_t i = 0; i < ports.size(); ++i)
    gn::open_sim_transport(ports[i], net,
                           gn::sim_address(uint32_t(kAt[i].first), uint16_t(kAt[i].second)));
  if (!server.game->serve(server.state, ports[kGame], out.fault)) {
    gs::server_close(server);
    return out;
  }
  for (int n = 0; n < asked.bots * 2; ++n) {
    static constexpr const char* kClasses[] = {"soldier", "medic", "engineer", "lieutenant"};
    const bool axis = n % 2 == 0;
    std::string line = axis ? "addbot Axis" : "addbot Ally";
    line.append(std::to_string(n / 2 + 1)).append(axis ? " 3 axis " : " 3 allies ");
    server.game->console(server.state, line.append(kClasses[n / 2 % 4]));
  }

  gs::Recording rec;
  rec.keyframe_seconds = 2;
  gs::ServerTv tv;
  cn::RtcwTvState match;
  std::vector<uint8_t> key;
  server.game->tv_keyframe(server.state, key);
  if (!g3::tv_read(match, key, out.fault) || !gs::record_begin(rec, server, out.fault)) {
    gs::server_close(server);
    return out;
  }
  gs::server_tv_open(tv, server, ports[kTv]);
  auto relay = std::make_unique<cn::RtcwTvRelay>();
  cn::Gen3TvRelayConfig how;
  how.delay_s = asked.node_delay;
  cn::gen3_tv_relay_open(*relay, ports[kUp], ports[kFace], ports[kTv].local, how, server.now_us);
  cn::gen3_tv_relay_serve_wire(*relay, ports[kWire], 4);

  auto player = std::make_unique<Join>(), watcher = std::make_unique<Join>();
  g3::ClientConfig who;
  who.info = std::string("\\name\\") + kPlayer + "\\rate\\25000\\snaps\\20";
  cn::gen3_join_start(*player, ports[kPlays], who, ports[kGame].local, false, 3, server.now_us);
  g3::client_record(player->end);
  ge::tv::TvClient window;
  ge::tv::tv_client_init(window, ports[kWindow], ports[kWire].local, "window", false, 7,
                         server.now_us);
  cl::TvLive live;
  cl::Timedemo shown;

  int slot = -1;  // the player's seat
  bool asked_side = false;
  std::map<int32_t, int64_t> when;  // the match's time as the player's client was shown it
  int64_t behind_us = 0, behind_n = 0;
  bool joined = false;  // the watcher, once the node has the match
  int32_t pressed_ms = 0;
  std::map<int, Other> others;  // by their seats
  Hands hand(map);
  const int64_t end_us =
      server.now_us + int64_t((asked.seconds + asked.server_delay + asked.node_delay) * 1e6);
  while (server.now_us < end_us && out.fault.empty()) {
    gs::server_frame(server);
    const int64_t now_us = server.now_us;
    const auto now_ms = int32_t(now_us / 1000);
    gn::sim_advance(net, now_us);
    gs::record_frame(rec, server);
    if (!g3::tv_read(match, server.tv_frame_bytes, out.fault)) break;
    others.clear();
    for (size_t p = 0; p < match.players.size(); ++p) {
      const auto& seat = match.players[p];
      if (!seat.present || int(p) == slot || seat.state.stats[gc::kRtcwStatHealth] <= 0) continue;
      const float(&o)[3] = seat.state.origin;
      const bool axis = seat.state.persistant[sv::kRtcwKeptTeam] == sv::kRtcwTeamAxis;
      others[int(p)] = {{o[0], o[1], o[2]}, !axis};
    }
    gs::server_tv_frame(tv, gs::record_fresh(rec), now_us);
    cn::gen3_tv_relay_update(*relay, now_us);

    cn::gen3_join_frame(*player, now_us);
    take_snapshots(*player, [&](int32_t time_ms, const Player& ps) {
      slot = player->end.stream.game.client;
      if (ps.client != slot || ps.persistant[sv::kRtcwKeptTeam] == sv::kRtcwTeamSpectator) return;
      out.player.at[time_ms] = ps;
      hand.seen(ps, others, out.nearest[time_ms]);
      when[time_ms] = now_us;
    });
    if (player->end.stage == g3::ClientStage::active && !asked_side) {
      g3::client_command(player->end, "team r 0 3 0 0");  // the Axis, a soldier, the MP40
      asked_side = true;
    }
    if (player->end.stage >= g3::ClientStage::primed)
      g3::client_move(player->end, hand.move(player->end.stream.newest.player, others, now_ms),
                      now_ms);
    cn::gen3_join_flush(*player, now_us);

    if (relay->started && !std::exchange(joined, true)) {
      who.info = "\\name\\Watcher\\rate\\25000\\snaps\\20";
      cn::gen3_join_start(*watcher, ports[kWatches], who, ports[kFace].local, false, 5, now_us);
      g3::client_record(watcher->end);
    }
    if (joined) cn::gen3_join_frame(*watcher, now_us);
    // A match started anew is a new level at the node: the file begins with the newest.
    if (int64_t& at = watcher->end.recording.state_at; at > 0) {
      auto& file = watcher->end.recording.bytes;
      file.erase(file.begin(), file.begin() + std::ptrdiff_t(at));
      at = 0;
      out.watcher.at.clear();
    }
    bool elsewhere = false;
    take_snapshots(*watcher, [&](int32_t time_ms, const Player& ps) {
      elsewhere = ps.client != slot;
      if (elsewhere) {
        ++out.others;
        return;
      }
      out.watcher.at[time_ms] = ps;
      if (const auto then = when.find(time_ms); then != when.end())
        behind_us += now_us - then->second, ++behind_n;
    });
    if (watcher->end.stage >= g3::ClientStage::primed) {
      cn::RtcwCommand press{};
      press.server_time = now_ms;
      constexpr int32_t kApart = 1000, kHeld = 200;  // a press changes whom it rides with
      if (elsewhere && !out.player.at.empty() && now_ms > pressed_ms + kApart) pressed_ms = now_ms;
      if (now_ms < pressed_ms + kHeld) press.buttons = gc::kRtcwButtonAttack;
      g3::client_move(watcher->end, press, now_ms);
    }
    if (joined) cn::gen3_join_flush(*watcher, now_us);

    ge::tv::tv_client_update(window, now_us);
    std::string line, why;
    if (cl::tv_live_take(live, window.watch, shown, line, why) == cl::TvLiveTake::failed)
      out.fault.assign("our window: ").append(line).append(" ").append(why);
    if (!live.open) continue;
    shown.demo.track = slot;
    while (cl::next_frame(shown.demo, why) == cl::DemoRead::frame)
      if (const cl::RtcwDemoView* v = cl::rtcw_demo_view(shown.demo.state);
          v != nullptr && v->player.client == slot)
        out.window.at[v->time_ms] = v->player;
  }
  if (out.fault.empty()) out.fault = relay->error;
  g3::client_record_stop(player->end);
  g3::client_record_stop(watcher->end);
  out.player.recording = std::move(player->end.recording.bytes);
  out.watcher.recording = std::move(watcher->end.recording.bytes);
  out.window.recording = std::move(shown.demo.bytes);
  g3::demo_end(out.window.recording);
  out.behind_s = behind_n > 0 ? double(behind_us) / double(behind_n) * 1e-6 : 0;
  gs::server_close(server);
  return out;
}

// What a player reads off the screen of itself: the same in both, or not.
bool same_view(const Player& a, const Player& b) {
  return std::ranges::equal(a.origin, b.origin) &&
         std::ranges::equal(a.view_angles, b.view_angles) && a.view_height == b.view_height &&
         a.weapon == b.weapon && a.weapon_state == b.weapon_state &&
         a.stats[gc::kRtcwStatHealth] == b.stats[gc::kRtcwStatHealth] &&
         std::ranges::equal(a.persistant, b.persistant) &&
         std::ranges::equal(a.ammo_clip, b.ammo_clip);
}

struct Held {
  int64_t shown = 0, differ = 0, unknown = 0;
};
Held hold(const Seen& player, const Seen& other) {
  Held h;
  for (const auto& [time_ms, ps] : other.at) {
    const auto own = player.at.find(time_ms);
    if (own == player.at.end()) {
      ++h.unknown;
      continue;
    }
    ++h.shown;
    h.differ += same_view(own->second, ps) ? 0 : 1;
  }
  return h;
}

// A moment in each of `n` parts of the match when an enemy in the player's sight was nearest,
// among those all three were shown.
std::vector<int32_t> moments(const Watched& w, int n) {
  std::vector<int32_t> all;
  for (const auto& [time_ms, ps] : w.player.at)
    if (ps.stats[gc::kRtcwStatHealth] > 0 && w.watcher.at.contains(time_ms) &&
        w.window.at.contains(time_ms))
      all.push_back(time_ms);
  std::vector<int32_t> out;
  for (size_t i = 0; i < size_t(n) && all.size() >= size_t(n); ++i) {
    const auto part = std::span(all).subspan(all.size() * i / size_t(n), all.size() / size_t(n));
    out.push_back(*std::ranges::min_element(part, {}, [&w](int32_t t) { return w.nearest.at(t); }));
  }
  return out;
}

// Where on its own clock the recording `name` has the match's moment `time_ms`, s; negative: it
// has it not. The clock as a film's: from the first frame, a gap no longer than the film's most.
double clock_at(const cl::SearchPath& files, const std::string& name, int32_t time_ms,
                std::string& error) {
  cl::Timedemo t;
  if (!cl::timedemo_start(files, name, t, error, cl::rtcw_adapter())) return -1;
  double clock = 0, last = -1;
  for (;;) {
    const cl::TimedemoStep step = cl::timedemo_step(t, error);
    if (step == cl::TimedemoStep::error || step == cl::TimedemoStep::end) return -1;
    if (step == cl::TimedemoStep::new_level) last = -1;
    clock += last < 0 ? 0 : std::clamp(t.time - last, 0.0, cl::kMostDemoGap);
    last = t.time;
    const cl::RtcwDemoView* v = cl::rtcw_demo_view(t.demo.state);
    if (v != nullptr && v->time_ms == time_ms) return clock;
  }
}

// The picture the recording `name` gives at the match's time `time_ms`.
bool draw_at(ge::gpu::Device& d, const cl::SearchPath& files, const std::string& name,
             int32_t time_ms, const shooters_edge::look::Picture& look, int w, int h,
             gl::Picture& out, std::string& error) {
  const double from = clock_at(files, name, time_ms, error);
  if (from < 0) {
    if (error.empty()) error = "the recording has no such moment";
    return false;
  }
  cl::DemoVideoOptions o;
  o.demo = name;
  o.game = &cl::rtcw_adapter();
  o.container = "mkv";
  o.codec = "";
  o.sound = false;
  o.width = w, o.height = h;
  o.fps = 20;
  o.from_s = from;
  o.seconds = 0.1;
  o.picture = &look;
  std::vector<uint8_t> film;
  o.memory = &film;
  cl::DemoVideoReport report;
  bool have = false;
  return cl::demo_video(d, files, o, report, error, [&](int64_t, double, const gl::Picture& p) {
    if (!std::exchange(have, true)) out = p;
  });
}

void draw(gl::Lab& lab, const cl::SearchPath& files, const Watched& w, const fs::path& scratch,
          const std::string& map) {
  auto device = ge::gpu::create_device({.label = "se-rtcw-tv", .validation = 0});
  if (!device) {
    if (ls::gpu_required())
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    lab.note("No GPU adapter on this machine: no pictures.");
    return;
  }
  std::string error;
  shooters_edge::look::Picture look;
  ge::console::Console con;
  shooters_edge::look::add_picture_cvars(con, look);
  shooters_edge::menu::add_quality(con);
  con.execute(lab.arg("look"));
  const int width = int(lab.arg_num("width")), height = int(lab.arg_num("height"));
  struct Whose {
    const char* id;
    const Seen& seen;
    const char* title;
    const char* words;
  };
  const Whose whose[] = {
      {"player", w.player, "THE PLAYER", "the player's own client, on the server"},
      {"watcher", w.watcher, "THE WATCHER", "the game's own client at the TV node, riding along"},
      {"window", w.window, "OUR WINDOW", "our window on the TV node's wire, in the player's eyes"}};
  for (const Whose& one : whose) {
    const std::vector<uint8_t>& bytes = one.seen.recording;
    const std::string name = std::string(one.id) + ".dm_60";
    std::ofstream(scratch / name, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    lab.attach(name, bytes, Det::measured);
  }
  int n = 0;
  for (const int32_t time_ms : moments(w, std::max(1, int(lab.arg_num("moments"))))) {
    ++n;
    for (const Whose& one : whose) {
      const std::string id = "moment-" + std::to_string(n) + "-" + one.id;
      if (!lab.wants(id)) continue;
      gl::Picture picture;
      const std::string name = (scratch / (std::string(one.id) + ".dm_60")).string();
      if (!draw_at(*device, files, name, time_ms, look, width, height, picture, error)) {
        std::string what = "se-rtcw-tv: ";
        what.append(id).append(" was not drawn: ").append(error);
        lab.fail(what, "next: play the recording with se -demovideo. Skill: replay.");
        return;
      }
      std::string said = map;
      said.append(" at ").append(to_fixed(double(time_ms) / 1000, 2));
      said.append(" s of the match: ").append(one.words).append(".");
      lab.shot({id,
                std::string(one.title) + ", MOMENT " + std::to_string(n),
                said,
                "the same place, view, weapon, health and bodies in all three of a moment",
                {}},
               picture, Det::measured);
    }
  }
}

void run(gl::Lab& lab) {
  const std::string content = lab.arg("content");
  Asked asked;
  asked.map = content.empty() ? "mp_floor" : lab.arg("map");
  asked.bots = std::clamp(int(lab.arg_num("bots")), 1, 15);
  asked.seconds = lab.arg_num("seconds");
  asked.server_delay = lab.arg_num("server-delay");
  asked.node_delay = lab.arg_num("delay");
  asked.seed = uint64_t(lab.arg_num("seed"));
  const fs::path root = fs::temp_directory_path() / "ge_se_rtcw_tv";
  asked.root = root.string();
  Watched w;
  cl::SearchPath files;
  std::unique_ptr<cl::LoadedMap> map;
  if (!stage(root, content, lab.arg("bot-maps"), asked.map, w.fault) ||
      !shooters_edge::labs::rtcw_lab_files(asked.root, true, files, w.fault)) {
    // told below
  } else if (map = cl::load_named_map(files, asked.map, w.fault); map) {
    w = watch(asked, map->bsp.map);
  }
  if (!w.fault.empty() || w.player.at.empty()) {
    lab.fail("se-rtcw-tv: the match on " + asked.map +
                 " was not watched: " + (w.fault.empty() ? "the player never got in" : w.fault),
             "next: run tests/rtcw_tv_node_test.cpp, which holds each part alone. Skill: net.");
    return;
  }
  gl::LabTable table{"What each was shown, held against the player's own",
                     {"who", "snapshots", "that differ", "the player had not"},
                     {}};
  for (const auto& [who, seen] :
       {std::pair{"watcher", &w.watcher}, std::pair{"window", &w.window}}) {
    const Held h = hold(w.player, *seen);
    table.rows.push_back(
        {who, std::to_string(h.shown), std::to_string(h.differ), std::to_string(h.unknown)});
    lab.metric(std::string(who) + ".snapshots", double(h.shown), "count");
    lab.metric(std::string(who) + ".differ", double(h.differ), "count");
    if (h.shown == 0 || h.differ > 0)
      lab.fail(std::string("se-rtcw-tv: the ") + who + " was shown " + std::to_string(h.shown) +
                   " of the player's snapshots, " + std::to_string(h.differ) + " unlike his own",
               "next: compare games/rtcw/net/rtcw_tv.hpp's players with the client's. Skill: net.");
  }
  lab.table(std::move(table));
  lab.metric("behind", w.behind_s, "s");
  lab.metric("before-the-follow", double(w.others), "count");
  if (!content.empty()) draw(lab, files, w, root, asked.map);
  std::error_code ec;
  fs::remove_all(root, ec);  // links, and what this run wrote
}

const gl::LabSpec kSpec{
    "se-rtcw-tv",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/games/rtcw/net/rtcw_tv.hpp, rtcw_tv_node.hpp, rtcw_tv_eye.hpp, "
    "games/rtcw/client/rtcw_match_eyes.hpp",
    "net",
    "Do the game's own client at our TV node and our window see a match as the player they follow "
    "saw it?",
    {
        {"content", "", "the folder that holds the game's main/; empty: a floor, no pictures"},
        {"map", "mp_beach", "with --content: the map played"},
        {"bot-maps", "", "the folder of built bot maps (.aas); empty: built here, which is slow"},
        {"bots", "4", "bots a side"},
        {"seconds", "40", "how long the match is played, the delays left out"},
        {"server-delay", "1", "seconds the server holds its broadcast back"},
        {"delay", "2", "seconds the node holds it back again"},
        {"seed", "1", "the server's and the network's seed"},
        {"moments", "3", "how many moments are drawn"},
        {"look", "r_quality 0", "console lines that set the picture"},
        {"width", "640", "the frame's width"},
        {"height", "480", "the frame's height"},
    },
    "--seconds=12 --bots=1",
    run,
};
GE_LAB(kSpec);

}  // namespace
