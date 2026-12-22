// The window joined to a server of Quake III Arena (q3_remote.hpp).
//
// ge:summary Quake III Arena's join from the window: start, the step and the hands' move
// ge:keywords q3 remote join step hands move growing-recording stage dropped
// ge:skill net shooter
#include "shooters_edge/q3/net/q3_remote.hpp"

#include "gen3/text.hpp"

#include "hud/net_graph.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

#include "brush/map.hpp"
#include "brush/trace.hpp"
#include "core/num_text.hpp"
#include "gen3/oob.hpp"
#include "shooter/collision_sets.hpp"
#include "shooters_edge/net/match_record.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/q3/client/q3_cvars.hpp"
#include "shooters_edge/q3/client/q3_demo_play.hpp"
#include "shooters_edge/q3/client/q3_loading.hpp"
#include "shooters_edge/q3/client/q3_scene.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/q3/net/q3_packs.hpp"
#include "shooters_edge/q3/net/q3_server_sheet.hpp"
#include "shooters_edge/q3/server/q3_game.hpp"
#include "shooters_edge/q3/server/q3_worn_arms.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::net {

extern const NetModule q3_net_module;

namespace {

namespace gc = ge::classic;

constexpr int kMostMs = 250;      // a stalled window pays down a quarter second, no more
constexpr float kFullKey = 320;   // a movement key held: the hands' units a second
constexpr int kNoFootsteps = 32;  // the server's flag that silences steps
constexpr int kImpulseNext = 10, kImpulseBefore = 12;  // the shared command's weapon steps
constexpr int32_t kLoadingMoveMs = 50;  // while the level loads the server wants little
constexpr int32_t kNumberedButtons = (1 << 15) - 1;  // `+button0` .. `+button14`

ClientStage shared_stage(Q3ClientStage s) {
  switch (s) {
    case Q3ClientStage::idle:
      return ClientStage::dropped;
    case Q3ClientStage::asking:
      return ClientStage::challenge;
    case Q3ClientStage::connecting:
      return ClientStage::connect;
    case Q3ClientStage::connected:
    case Q3ClientStage::primed:
      return ClientStage::signon;
    case Q3ClientStage::active:
      return ClientStage::active;
  }
  return ClientStage::dropped;
}

// A walk asks for at most half the run, whatever the keys add up to.
int8_t key_axis(int units, bool walking) {
  const float share = std::clamp(float(units) / kFullKey, -1.0f, 1.0f);
  const int cap = walking ? 64 : 127;
  return int8_t(std::clamp(int(std::lround(share * 127)), -cap, cap));
}

// The hands' command as the game's: for the server time the newest snapshot has reached by now.
Q3Command hands_move(const Remote& r, const Q3Remote& q, int32_t now_ms) {
  const Q3ClientEnd& end = q.join->end;
  const Q3Snapshot& snap = end.stream.newest;
  Q3Command move = {};
  // Never earlier than the last: a snapshot that came late must not turn the clock back.
  move.server_time = std::max(snap.server_time + (now_ms - q.snapshot_ms), q.move_time + 1);
  move.angles[0] = gc::q3_angle_to_short(r.view.x) & 65535;
  move.angles[1] = gc::q3_angle_to_short(r.view.y) & 65535;
  move.angles[2] = gc::q3_angle_to_short(r.view.z) & 65535;
  move.forward_move = key_axis(r.hands.forward, r.walking);
  move.right_move = key_axis(r.hands.side, r.walking);
  move.up_move = key_axis(r.hands.up, r.walking);
  const int buttons = r.hands.buttons | r.taps;
  if (buttons & sh::kButtonJump) move.up_move = 127;
  if (buttons & sh::kButtonAttack) move.buttons |= gc::kQ3ButtonAttack;
  if (buttons & sh::kButtonUse) move.buttons |= gc::kQ3ButtonUseHoldable;
  client::Q3HeldButtons& numbered = client::q3_held_buttons();
  move.buttons |= (numbered.held | numbered.pressed) & kNumberedButtons;
  numbered.pressed = 0;
  // Anything held is "any key" to the rules: it brings a dead player back and ends a wait. Keys a
  // console, a menu or a chat line has are not held; the talk button says one is up.
  const bool any =
      move.buttons != 0 || move.forward_move != 0 || move.right_move != 0 || move.up_move != 0;
  if (r.keys_caught)
    move.buttons |= gc::kQ3ButtonTalk;
  else if (any)
    move.buttons |= gc::kQ3ButtonAny;
  // Walking keeps the figure's steps quiet and its legs at a walk even while it speeds up.
  if (r.walking) move.buttons |= gc::kQ3ButtonWalking;
  move.weapon = uint8_t(q.hand.wanted > 0 ? q.hand.wanted : snap.player.weapon);
  return move;
}

// The blocks the end kept since the last call, read into the drawn recording. True when a frame
// came out.
bool read_kept(Remote& r, Q3Remote& q, std::vector<std::string>& said) {
  client::Demo& d = r.demo;
  std::vector<uint8_t>& kept = q.join->end.recording.bytes;
  if (d.pos > 0) {  // what is read is let go: the file is only what is still to read
    d.bytes.erase(d.bytes.begin(),
                  d.bytes.begin() + std::ptrdiff_t(std::min(d.pos, d.bytes.size())));
    d.pos = 0;
  }
  d.bytes.insert(d.bytes.end(), kept.begin(), kept.end());
  // The level so far for `record` (net/match_record.hpp): the same blocks, from the newest
  // game state on.
  Q3Recording& rec = q.join->end.recording;
  if (std::vector<uint8_t>* level = q.shared.level_record) {
    if (rec.state_at >= 0) q.shared.level_from = level->size() + size_t(rec.state_at);
    level->insert(level->end(), kept.begin(), kept.end());
  }
  rec.state_at = -1;
  kept.clear();
  bool fresh = false;
  for (;;) {
    std::string error;
    d.ended = false;  // its end is only as far as the server has sent
    const client::DemoRead read = client::next_q3(d, error);
    if (read == client::DemoRead::frame) {
      fresh = true;
      continue;
    }
    if (read == client::DemoRead::error)
      said.push_back("The server's message could not be read: " + error);
    break;
  }
  d.ended = false;
  return fresh;
}

}  // namespace

Q3Remote& q3_remote(Remote& r) { return *static_cast<Q3Remote*>(remote_state(r, q3_net_module)); }

const Q3Remote& q3_remote(const Remote& r) { return q3_remote(const_cast<Remote&>(r)); }

std::string q3_user_info(const JoinConfig& cfg) {
  std::string info;
  const std::string figure = cfg.model.empty() ? std::string("sarge") : cfg.model;
  ge::gen3::packet_info_set(info, "name", cfg.name);
  ge::gen3::packet_info_set(info, "rate", std::to_string(std::max(cfg.rate, 1000)));
  ge::gen3::packet_info_set(info, "snaps", "40");
  ge::gen3::packet_info_set(info, "model", figure);
  ge::gen3::packet_info_set(info, "headmodel", figure);
  ge::gen3::packet_info_set(info, "team_model", "james");
  ge::gen3::packet_info_set(info, "team_headmodel", "*james");
  ge::gen3::packet_info_set(info, "handicap", "100");
  ge::gen3::packet_info_set(info, "color1", "4");
  ge::gen3::packet_info_set(info, "color2", "5");
  ge::gen3::packet_info_set(info, "cg_predictItems", "1");
  ge::gen3::packet_info_set(info, "teamtask", "0");
  ge::gen3::packet_info_set(info, "sex", "male");
  if (!cfg.team.empty()) ge::gen3::packet_info_set(info, "team", cfg.team);
  if (cfg.spectator) ge::gen3::packet_info_set(info, "team", "spectator");
  if (!cfg.password.empty()) ge::gen3::packet_info_set(info, "password", cfg.password);
  return info;
}

std::string q3_report_line(std::string_view report, std::string_view map,
                           const std::function<std::string(int client)>& name_of) {
  // A word put in quotes on a console line: no quote and no line break of its own in it.
  const auto quoted = [](std::string_view text) {
    std::string out = " \"";
    for (const char c : ge::gen3::clean_text(text))
      if (c != '"' && c != ';') out += c;
    return out + '"';
  };
  const std::vector<std::string_view> words = ge::gen3::split_words(report);
  std::string line = "menu_own";
  for (const std::string_view w : words) line += " " + std::string(w);
  line += quoted(map);
  const int32_t listed = words.size() > 1 ? ge::gen3::read_int(words[1]) : 0;
  for (int32_t k = 0; k < listed && 9 + 3 * size_t(k) < words.size(); k++)
    line += quoted(name_of(ge::gen3::read_int(words[9 + 3 * size_t(k)])));
  return line;
}

bool q3_remote_user_info(Remote& r) {
  Q3Remote& q = q3_remote(r);
  if (q.join == nullptr || !r.setting) return false;
  std::string info = q.join->end.config.info;
  bool moved = false;
  const auto tell = [&](const char* key, const std::string& value) {
    if (value.empty() || ge::gen3::info_get(info, key) == value) return;
    moved = ge::gen3::packet_info_set(info, key, value) || moved;
  };
  tell("name", r.setting("name"));
  if (const int rate = std::atoi(r.setting("rate").c_str()); rate > 0)
    tell("rate", std::to_string(std::max(rate, 1000)));
  const std::string figure = r.setting("model");
  tell("model", figure);
  // A head of its own, else the figure's.
  const std::string head = r.setting("headmodel");
  tell("headmodel", head.empty() ? figure : head);
  tell("password", r.setting("password"));
  for (const char* key : {"snaps", "handicap", "color1", "color2", "cl_anonymous", "team_model",
                          "team_headmodel", "cg_predictItems", "teamtask", "sex"})
    tell(key, r.setting(key));
  // The team overlay wants the mates' places and health sent; without it they need not be.
  const std::string overlay = std::atoi(r.setting("cg_drawteamoverlay").c_str()) > 0 ? "1" : "0";
  tell("teamoverlay", overlay);
  if (r.told && r.setting("teamoverlay") != overlay) r.told("teamoverlay", overlay);
  // And every user info setting the player made, a mod's own keys among them.
  if (r.made_user_info)
    for (const auto& [key, value] : r.made_user_info()) tell(key.c_str(), value);
  if (moved) q3_client_set_info(q.join->end, info);
  // And what the end itself reads: the packets a second and the drawn time's nudge.
  if (r.c2spps > 0) q.join->end.config.max_packets = r.c2spps;
  q.time_nudge_ms = std::clamp(std::atoi(r.setting("cl_timenudge").c_str()), -30, 30);
  // An unset setting reads empty and leaves the end's own value.
  Q3ClientConfig& own = q.join->end.config;
  const auto number = [&r](const char* name, int unset) {
    const std::string value = r.setting(name);
    return value.empty() ? unset : std::atoi(value.c_str());
  };
  own.packet_repeats = std::clamp(number("cl_packetdup", own.packet_repeats), 0, 5);
  own.no_delta = number("cl_nodelta", own.no_delta ? 1 : 0) != 0;
  // The window's own `showpackets` is this game's two at their least; `showdrop` its drops.
  const bool packets = number("showpackets", 0) != 0;
  own.show_net = std::max(number("cl_shownet", 0), packets ? 1 : 0);
  own.show_send = packets || number("cl_showsend", 0) != 0;
  own.show_drop = number("showdrop", 0) != 0;
  if (const int seconds = number("cl_timeout", -1); seconds >= 0)
    own.timeout_ms = seconds == 0 ? 0x7fffffff : int32_t(std::min(seconds, 86400)) * 1000;
  return moved;
}

namespace {

// The pack coming down, its size and the bytes held, written into the window's settings when
// they moved, for a connect screen that reads them.
void tell_fetch(Remote& r, Q3Remote& q) {
  if (!r.told) return;
  const Q3ClientEnd::Fetch& f = q.join->end.fetch;
  const std::string name = q.fetching.empty() || f.name.empty() ? std::string() : f.name;
  const int32_t size = name.empty() ? 0 : std::max(f.size, 0);
  const int32_t count = name.empty() ? 0 : int32_t(f.bytes.size());
  Q3Remote::ToldFetch& was = q.told_fetch;
  if (name != was.name) {
    r.told("cl_downloadname", name);
    r.told("cl_downloadtime", name.empty() ? "0" : std::to_string(r.now_us / 1000));
  }
  if (size != was.size) r.told("cl_downloadsize", std::to_string(size));
  if (count != was.count) r.told("cl_downloadcount", std::to_string(count));
  was = {name, size, count};
}

// How long the drawn clock takes to close most of a gap to where it should be, in seconds: long
// enough that one snapshot come early or late is not seen as a lurch, short enough that a changed
// ping or rate is caught up within a fraction of a second.
constexpr double kDrawnEaseS = 0.2;

// How long the view's tilt and stride take to close most of a jump, in seconds: a few frames, too
// short to blunt the stride's own swing.
constexpr double kKickEaseS = 0.03;

// Where the frame drawn now falls between the last two snapshots (0: the older, 1: the newest),
// off the drawn clock (Q3Remote::drawn_ms) moved to `now_s`; the newest came at `arrived_s`.
double drawn_share(Q3Remote& q, double arrived_s, double now_s) {
  const auto* older = dynamic_cast<const client::Q3DemoView*>(q.view_old.get());
  const auto* newer = dynamic_cast<const client::Q3DemoView*>(q.view_new.get());
  if (older == nullptr || newer == nullptr) return 1;
  const double old_ms = older->scene.time_ms, new_ms = newer->scene.time_ms;
  const double span = new_ms - old_ms;
  if (!(span > 0)) return 1;
  // Where it should be: one snapshot behind the newest and running on since it came;
  // cl_timenudge moves it (below zero draws later than told, nearer the newest).
  const double target = new_ms - span + (now_s - arrived_s) * 1e3 - q.time_nudge_ms;
  if (q.drawn_ms < 0 || std::fabs(target - q.drawn_ms) > 2 * span + 100) {
    q.drawn_ms = target;  // the first frame, or too far off to ease: there at once
  } else {
    const double dt = std::clamp(now_s - q.drawn_wall_s, 0.0, 0.25);
    const double run = q.drawn_ms + dt * 1e3;
    const double eased = run + (target - run) * std::min(1.0, dt / kDrawnEaseS);
    q.drawn_ms = std::max(q.drawn_ms, eased);  // never backwards
  }
  q.drawn_wall_s = now_s;
  return std::clamp((q.drawn_ms - old_ms) / span, 0.0, 1.0);
}

}  // namespace

void q3_remote_start(Remote& r, const JoinConfig& cfg) {
  Q3Remote& q = q3_remote(r);
  std::shared_ptr<Q3Sweep> sweep = std::move(q.sweep);  // a sweep outlives the join
  q = Q3Remote{};
  q.sweep = std::move(sweep);
  q.join = std::make_unique<Q3Join>();
  r.demo = client::Demo{};  // the last join's level left behind
  // SERVER INFO reads the server's own info (q3_server_sheet.hpp), never asks it in words.
  r.sheet.info = [&r] { return q3_remote_server_info(r); };
  r.sheet.from_info = &q3_sheet_from_info;
  client::q3_play_begin(r.demo);
  if (r.told) r.told("cl_currentserveraddress", gn::to_string(r.server));
  const auto clock = uint64_t(std::chrono::steady_clock::now().time_since_epoch().count());
  Q3ClientConfig cc;
  cc.qport = uint16_t(clock ^ (clock >> 16));
  if (const int asked = r.setting ? std::atoi(r.setting("net_qport").c_str()) : 0;
      asked > 0 && asked < 65536)
    cc.qport = uint16_t(asked);  // net_qport: the player's own number
  cc.info = q3_user_info(cfg);
  // The game's own settings of the player, where the window holds them.
  if (r.setting)
    for (const char* key : {"snaps", "handicap", "color1", "color2", "cl_anonymous"})
      if (const std::string value = r.setting(key); !value.empty())
        ge::gen3::packet_info_set(cc.info, key, value);
  if (r.packs_from != nullptr) {
    cc.packs.packs = q3_packs_mounted(*r.packs_from);
    ge::gen3::packs_want(cc.packs.packs, *r.packs_from, "");
  }
  // Through forwarders (`cl_proxyaddr`): the shared connect made the first hop the address and
  // put the rest of the route, the server last, in `prx`.
  std::vector<ge::net::Address> rest;
  std::string route_error;
  if (!cfg.prx.empty() && ge::forward::parse_route(cfg.prx, rest, route_error) && !rest.empty()) {
    std::vector<ge::net::Address> hops = {r.server};
    hops.insert(hops.end(), rest.begin(), rest.end() - 1);
    q3_join_start_through(*q.join, *r.transport, cc, hops, rest.back(), true, clock | 1, 0);
  } else {
    q3_join_start(*q.join, *r.transport, cc, r.server, true, clock | 1, 0);
    if (!cfg.prx.empty()) {
      q.join->failed = true;
      q.join->route_failed = "The route in cl_proxyaddr does not read: " + route_error;
    }
  }
  r.join_shown = [&r](client::JoinShown& shown) {
    return q3_join_shown(q3_remote(r), r.server_name, r.now_us, shown);
  };
  q.join->end.notes.push_back(r.server_name + " resolved to " + gn::to_string(r.server));
  (void)q3_remote_user_info(r);   // the game's own settings, before the connect carries the info
  q3_client_record(q.join->end);  // from the first game state on: what the window draws
  q.shared.stage = ClientStage::challenge;
  remote_record_restart(r);  // the level kept for `record`
  r.active = true;
  r.now_us = 0;
  r.owed_s = 0;
  r.levels = 0;
  r.said = ClientStage::challenge;
  r.why.clear();
  r.world = nullptr;
  r.predicted = false;
  r.lerped = 0;
  r.ents_old.clear();
  r.ents_new.clear();
  r.players_old.clear();
  r.players_new.clear();
  r.frame_old_s = r.frame_new_s = -1;
}

std::string q3_remote_foot(const Q3Remote& q, double& progress) {
  progress = -1;
  if (!q.join) return {};
  const Q3ClientEnd& end = q.join->end;
  if (const Q3ClientEnd::Fetch& pack = end.fetch; !pack.name.empty()) {
    if (pack.size > 0)
      progress = std::clamp(double(pack.bytes.size()) / double(pack.size), 0.0, 1.0);
    return pack.name;  // the console draws the bar and the share after it
  }
  if (end.stage != Q3ClientStage::connected && end.stage != Q3ClientStage::primed) return {};
  return q.loading.empty() ? "Loading..." : "Loading " + q.loading + "...";
}

bool q3_join_shown(Q3Remote& q, const std::string& server, int64_t now_us,
                   client::JoinShown& shown) {
  if (!q.join) return false;
  const Q3ClientEnd& end = q.join->end;
  using Step = client::JoinShown::Step;
  shown = {};
  shown.server = server;
  shown.map = q.loading;
  shown.asked = end.tries;
  if (q.join->dialling || end.stage <= Q3ClientStage::asking) {
    shown.step = Step::challenge;
  } else if (end.stage == Q3ClientStage::connecting) {
    shown.step = Step::connection;
  } else if (end.stage == Q3ClientStage::active) {
    return false;
  } else {
    shown.step = Step::level;
  }
  const Q3ClientEnd::Fetch& pack = end.fetch;
  if (pack.name != q.fetch_seen) q.fetch_seen = pack.name, q.fetch_since_us = now_us;
  if (!pack.name.empty()) {
    shown.file = pack.name;
    shown.got = int64_t(pack.bytes.size());
    shown.size = pack.size;
    shown.for_s = double(now_us - q.fetch_since_us) / 1e6;
    return true;
  }
  // The level named and nothing coming: its own loading picture is drawn from here on.
  return shown.step != Step::level || q.loading.empty();
}

void q3_remote_world(Remote& r, const ge::brush::Map* level) {
  Q3Remote& q = q3_remote(r);
  q.tracer.reset();
  q.solids.reset();
  Q3Predict fresh;  // what the server told of the level stays
  fresh.fixed_msec = q.predict.fixed_msec;
  fresh.no_footsteps = q.predict.no_footsteps;
  fresh.game_type = q.predict.game_type;
  fresh.worn = q.predict.worn;
  fresh.worn_items = q.predict.worn_items;
  fresh.feel = q.predict.feel;
  fresh.collision = q.predict.collision;
  fresh.body = q.predict.body;
  q.predict = fresh;
  if (level == nullptr || level->family != ge::brush::Family::v46) return;
  const ge::shooter::CollisionSet* worn = q.predict.collision;
  q.tracer = std::make_shared<ge::brush::BrushTracer>(
      *level, worn != nullptr ? worn->trace_rules : ge::brush::TraceRules::q3);
  q.solids = std::make_shared<Q3SolidWorld>();
  q.solids->map = server::q3_brush_collide(*q.tracer);
  q.predict.solids = q.solids.get();
  q.predict.world = q.solids->world();
}

int q3_people_in(const Q3ClientEnd& end) {
  int people = 0;
  for (int k = 0; k < gc::kQ3MaxClients; k++) {
    const std::string& info = end.stream.game.strings[size_t(client::kQ3CsPlayers) + size_t(k)];
    if (!info.empty() && ge::gen3::packet_info_value(info, "skill").empty()) people++;
  }
  return people;
}

void q3_remote_stop(Remote& r) {
  Q3Remote& q = q3_remote(r);
  if (r.pure_files != nullptr) *r.pure_files = false;
  r.own_server = r.standing = false;
  r.join_shown = nullptr;
  r.sheet.info = nullptr;
  r.sheet.from_info = nullptr;
  if (!q.join) return;
  q3_client_disconnect(q.join->end, int32_t(r.now_us / 1000));
  q3_join_flush(*q.join, r.now_us);
  q.join.reset();
}

namespace {

// The most a thing moves between two snapshots and is still drawn between them, units: further is
// a teleport or a respawn, drawn where the newest snapshot has it.
constexpr float kMostBetween = 256.0f;

// `shown` placed between `was` and `is` at `t` (0 the older, 1 the newer): those in both with one
// model that moved, and no further than `kMostBetween`. The count placed.
int drawn_between(std::vector<client::DemoEntity>& shown,
                  const std::vector<client::DemoEntity>& was,
                  const std::vector<client::DemoEntity>& is, float t) {
  int placed = 0;
  const size_t count = std::min({shown.size(), was.size(), is.size()});
  for (size_t i = 0; i < count; i++) {
    if (!was[i].present || !is[i].present || !shown[i].present || was[i].model != is[i].model)
      continue;
    const sh::Vec3f step = is[i].origin - was[i].origin;
    const float far = sh::length(step);
    if (far == 0 || far > kMostBetween) continue;
    shown[i].origin = was[i].origin + step * t;
    placed++;
  }
  return placed;
}

// A debugging switch of the window's settings is on: set to anything but 0.
bool switched_on(const Remote& r, const char* name) {
  if (!r.setting) return false;
  const std::string value = r.setting(name);
  return !value.empty() && value != "0";
}

// How often a fading game speed is told to the window's own server, in seconds of the wall clock.
constexpr double kFadeTellS = 0.05;

// cg_timescaleFadeSpeed: while set, the game speed of the server this window runs fades toward
// cg_timescaleFadeEnd, told to it a few times a second and once more on arriving. Only the
// window's own server: another's speed is not the player's to change.
void fade_timescale(Remote& r, Q3Remote& q, double wall_s, double now_s) {
  if (!r.own_server || !r.setting || r.ignore.con == nullptr) return;
  const float speed = std::strtof(r.setting("cg_timescaleFadeSpeed").c_str(), nullptr);
  const std::string end_text = r.setting("cg_timescaleFadeEnd");
  const float end = end_text.empty() ? 1.0f : std::strtof(end_text.c_str(), nullptr);
  if (speed == 0 || q.timescale == end) return;
  q.timescale = q3_timescale_fade(q.timescale, end, speed, wall_s * q.timescale);
  if (q.timescale != end && q.timescale_told_s >= 0 && now_s - q.timescale_told_s < kFadeTellS)
    return;
  q.timescale_told_s = now_s;
  char line[48];
  std::snprintf(line, sizeof line, "hostline timescale %g", double(q.timescale));
  r.ignore.con->execute(line);
}

}  // namespace

float q3_timescale_fade(float now, float end, float speed, double game_s) {
  const float by = std::fabs(speed) * float(game_s);
  if (now < end) return std::min(now + by, end);
  return std::max(now - by, end);
}

namespace {

// Whose physics the server's players move by (its `sv_physics`, told in the system info as the
// level starts and whenever it changes): the run ahead's too, its map traced by that set's rules.
void follow_physics(Q3Remote& q, const std::string& system) {
  std::string told = ge::gen3::packet_info_value(system, "sv_physics");
  if (told == q.physics) return;
  q.physics = std::move(told);
  const auto* worn = shooters_edge::profiles::q3_physics_as(q.physics);
  q.predict.feel = worn != nullptr ? worn->feel : ge::classic::Q3Feel{};
  q.predict.collision =
      worn != nullptr ? ge::shooter::collision_by_number(worn->collision) : nullptr;
  if (q.tracer != nullptr)
    q.tracer->set_rules(q.predict.collision != nullptr ? q.predict.collision->trace_rules
                                                       : ge::brush::TraceRules::q3);
}

}  // namespace

RemoteStep q3_remote_step(Remote& r, double wall_s, std::vector<std::string>& said) {
  Q3Remote& q = q3_remote(r);
  Q3ClientEnd& end = q.join->end;
  client::Demo& d = r.demo;
  // A weapon key is the weapon the next moves ask for; 10 and 12 are the next and the one
  // before, as in the series' other games.
  if (const int key = std::exchange(r.hands.impulse, std::uint8_t{0});
      key != 0 && end.snapshots != 0) {
    const gc::Q3PlayerState& me = end.stream.newest.player;
    if (key == kImpulseNext || key == kImpulseBefore)
      gc::q3_hand_step(q.hand, me, key == kImpulseNext ? 1 : -1);
    else if (key < kImpulseNext)
      gc::q3_hand_pick(q.hand, me, key);
  }

  r.owed_s += wall_s;
  int ticks = 0;
  while (r.owed_s >= 1e-3) {
    r.owed_s -= 1e-3;
    if (ticks++ < kMostMs) r.now_us += 1000;
  }
  const int32_t now_ms = int32_t(r.now_us / 1000);
  q3_join_frame(*q.join, r.now_us);
  if (end.snapshots_thrown != q.thrown_seen) {
    for (uint64_t n = q.thrown_seen; n < end.snapshots_thrown; n++)
      ge::hud::net_arrived(q.shared.net, -1, true);
    q.thrown_seen = end.snapshots_thrown;
  }
  if (end.snapshots != q.snapshots_seen) {
    q.snapshots_seen = end.snapshots;
    q.snapshot_ms = now_ms;
    if (r.setting && r.setting("cl_showtimedelta") == "1")
      said.push_back("time delta " + std::to_string(end.stream.newest.server_time - now_ms));
    // What the snapshot says happened to the player: a new life, a weapon picked up, an empty
    // click.
    gc::q3_hand_look(q.hand, end.stream.newest.player,
                     !r.setting || r.setting("cg_autoswitch") != "0");
    // The lagometer's packet: the server's messages that never came since the last snapshot
    // (the channel's sequence moved further than messages were read), then this one.
    const Q3Snapshot& newest = end.stream.newest;
    const int64_t moved = int64_t(end.channel.incoming_sequence) - q.net_sequence;
    const int64_t read = int64_t(end.messages_in) - q.net_read;
    if (q.net_sequence > 0 && moved > read && moved - read < ge::hud::kNetPackets)
      ge::hud::net_lost(q.shared.net, uint32_t(moved - read));
    q.net_sequence = end.channel.incoming_sequence;
    q.net_read = int64_t(end.messages_in);
    ge::hud::net_arrived(q.shared.net, double(end.ping_ms));
    q.rate_delayed = (newest.flags & ge::gen3::kSnapRateDelayed) != 0;
    q.rate_delayed_count += q.rate_delayed ? 1 : 0;
  }
  // The menu's stand: told to a server of ours here; while it stands, so does the window (its
  // clock for the moves held, no move sent, the server's silence not counted).
  r.own_server = q.join->tunnel != nullptr && q3_this_machine(r.server);
  const bool menu = r.own_server && r.menu_up && end.stage == Q3ClientStage::active;
  if (menu != q.told_menu && end.stage >= Q3ClientStage::primed) {
    q3_client_command(end, menu ? "menupause 1" : "menupause 0");
    q.told_menu = menu;
  }
  r.standing = q.told_menu && q3_people_in(end) <= 1;
  if (end.stage == Q3ClientStage::active) fade_timescale(r, q, wall_s, double(r.now_us) * 1e-6);
  if (r.standing) {
    q.snapshot_ms = now_ms;
    end.last_packet_ms = now_ms;
  }
  q.snapshot_age_ms = q.snapshots_seen > 0 ? now_ms - q.snapshot_ms : -1;
  const int32_t gap = end.stage == Q3ClientStage::active ? kQ3MoveGapMs : kLoadingMoveMs;
  // While the window fetches the level's map itself it makes no move, so the server holds the
  // player out of the level; it hears from the window all the same.
  const bool fetching_map = q.repo.state == ge::shooter::MapRepoState::running;
  // Nor on the step a level is told: what the window lacks of it is settled below, and a move
  // sent first would put the player in the level before its map is in.
  const bool level_told = std::any_of(end.events.begin(), end.events.end(), [](const auto& e) {
    return e.kind == Q3ClientEvent::Kind::game_state;
  });
  if (end.stage >= Q3ClientStage::primed && !r.standing && !fetching_map && !level_told &&
      now_ms - q.move_ms >= gap) {
    q.move_ms = now_ms;
    const Q3Command move = hands_move(r, q, now_ms);
    q.move_time = move.server_time;
    q3_client_move(end, move, now_ms);
    r.taps = 0;
  } else if (r.standing || fetching_map) {
    q3_client_idle(end, now_ms);
  }
  q3_join_flush(*q.join, r.now_us);
  // `activeAction`: a command line run once, on the first frame the player is in the level.
  if (end.stage == Q3ClientStage::active && !q.in_level) {
    q.in_level = true;
    if (const std::string act = r.setting ? r.setting("activeaction") : std::string();
        !act.empty()) {
      r.own_run.push_back(act);
      if (r.told) r.told("activeaction", "");
    }
  }

  for (std::string& line : std::exchange(end.notes, {})) said.push_back(std::move(line));
  std::string refused, dropped;
  bool gone = false;
  bool banner = false;  // the game broke the link off itself: told between rows of stars
  // Packs the level needs and the window lacks: fetched before anything of it is read.
  const auto ask_packs = [&](const std::string& system) {
    if (!r.keep_pack || r.packs_from == nullptr) return;
    q.fetching = q3_packs_missing(system, q3_window_packs(r, system, q.loading));
    for (const std::string& name : q.fetching)
      if (std::find(q.fetched.begin(), q.fetched.end(), name) != q.fetched.end()) {
        dropped = "The server's " + name + " is not the one it sent";
        banner = true;
        gone = true;
      }
    // One the server would not send is not asked for twice.
    std::erase_if(q.fetching, [&](const std::string& name) {
      return std::find(q.unsent.begin(), q.unsent.end(), name) != q.unsent.end();
    });
    // cl_allowdownload 0 (the game's default) fetches nothing: the level is played out of
    // the window's own packs when it is in them, and the join ends in words when not.
    if (!q.fetching.empty() && !gone && r.setting && r.setting("cl_allowdownload") == "0") {
      const std::string level = "maps/" + q.loading + ".bsp";
      if (ge::vfs::find(*r.packs_from, level) == nullptr) {
        dropped = "The server plays " + q.loading + " out of " + q.fetching.front() +
                  ", which this game does not have. Set cl_allowdownload to 1 to fetch it.";
        banner = true;
        gone = true;
      } else {
        std::string lacked;
        for (const std::string& name : q.fetching) lacked += (lacked.empty() ? "" : ", ") + name;
        said.push_back("The server reads packs this game does not have: " + lacked +
                       ". The match may differ from the server's.");
        said.push_back("Set cl_allowdownload to 1 to fetch them, or get them elsewhere.");
      }
      q.fetching.clear();
    }
    if (!q.fetching.empty() && !gone) {
      q3_client_fetch(end, q.fetching.front());
      said.push_back("Fetching " + q.fetching.front() + " from the server");
    }
  };
  for (Q3ClientEvent& e : end.events) {
    if (e.kind == Q3ClientEvent::Kind::refused) refused = e.text;
    if (e.kind == Q3ClientEvent::Kind::printed) {
      for (size_t at = 0; at < e.text.size();) {
        const size_t stop = std::min(e.text.find('\n', at), e.text.size());
        if (stop > at) said.push_back(e.text.substr(at, stop - at));
        at = stop + 1;
      }
    }
    if (e.kind == Q3ClientEvent::Kind::dropped) {
      dropped = e.text;
      gone = true;
      banner = e.broken;
    }
    if (e.kind == Q3ClientEvent::Kind::game_state) {
      const auto& strings = end.stream.game.strings;
      q.loading = ge::gen3::packet_info_value(strings[size_t(kQ3CsServerInfo)], "mapname");
      // What the loading picture says of the level: the server's, unless it is the window's own.
      client::q3_loading_told() = {.map = q.loading,
                                   .server_info = strings[size_t(kQ3CsServerInfo)],
                                   .system_info = strings[size_t(kQ3CsSystemInfo)],
                                   .motd = strings[size_t(server::kQ3CsMotd)],
                                   .message = strings[size_t(server::kQ3CsMessage)],
                                   .local = r.own_server};
      // A new level: the old one's brushes are the window's to drop, and the server's step and
      // footsteps are told again.
      q.tracer.reset();
      q.solids.reset();
      q.predict = Q3Predict{};
      const std::string& system = strings[size_t(kQ3CsSystemInfo)];
      // A server that checks packs: the window's loose files are passed over but for its kinds.
      if (r.pure_files != nullptr)
        *r.pure_files = ge::gen3::packet_info_value(system, "sv_pure") == "1";
      // The server's cheat switch is the window's while joined: off holds every cheat setting
      // at its default (let go when the join ends), on lets them move as on a level of one's own.
      if (r.ignore.con != nullptr) {
        ge::console::Cvars& cvars = r.ignore.con->cvars();
        const bool cheats =
            std::atoi(ge::gen3::packet_info_value(system, "sv_cheats").c_str()) != 0;
        cvars.hold_cheats(!cheats);
        if (cheats) cvars.set("sv_cheats", "1", ge::console::Source::local);
      }
      q.synchronous =
          std::atoi(ge::gen3::packet_info_value(system, "g_synchronousClients").c_str()) != 0;
      if (std::atoi(ge::gen3::packet_info_value(system, "pmove_fixed").c_str()) != 0)
        q.predict.fixed_msec = std::atoi(ge::gen3::packet_info_value(system, "pmove_msec").c_str());
      q.predict.worn = nullptr;
      q.predict.worn_items = nullptr;
      q.physics.clear();  // the run ahead was made anew: `follow_physics` reads it again
      q.predict.body = ge::shooter::body_boxes(ge::gen3::packet_info_value(system, "sv_body"));
      if (const auto* wear =
              shooters_edge::server::q3_wear(ge::gen3::packet_info_value(system, "sv_wear"))) {
        q.predict.worn = &wear->clock;
        q.predict.worn_items = wear->items;
      }
      q.predict.no_footsteps =
          (std::atoi(
               ge::gen3::packet_info_value(strings[size_t(kQ3CsServerInfo)], "dmflags").c_str()) &
           kNoFootsteps) != 0;
      q.predict.game_type = std::atoi(
          ge::gen3::packet_info_value(strings[size_t(kQ3CsServerInfo)], "g_gametype").c_str());
      q.move_time = 0;
      q.in_level = false;
      // The map from the server's map repositories first, when it names them and the window
      // lacks it; the packs are asked for once that is over (below).
      if (!q3_repo_start(r, q, system, said)) ask_packs(system);
    }
    if (e.kind == Q3ClientEvent::Kind::unfetched && !q.fetching.empty()) {
      // A pack the server keeps to itself ends the join only when the level is in none of the
      // window's own: a server's extra pack of programs or looks is played without.
      const std::string name = q.fetching.front();
      const std::string level = "maps/" + q.loading + ".bsp";
      if (r.packs_from == nullptr || ge::vfs::find(*r.packs_from, level) == nullptr) {
        dropped = "The server will not send " + name + ": " + e.text;
        banner = true;
        gone = true;
        continue;
      }
      said.push_back("The server will not send " + name + ", so the match is played without it");
      q.unsent.push_back(name);
      q.fetching.erase(q.fetching.begin());
      if (!q.fetching.empty()) {
        q3_client_fetch(end, q.fetching.front());
        said.push_back("Fetching " + q.fetching.front() + " from the server");
      } else {
        if (!q.fetched.empty()) {
          end.config.packs.packs = q3_packs_mounted(*r.packs_from);
          ge::gen3::packs_want(end.config.packs.packs, *r.packs_from, "");
        }
        q3_client_command(end, "donedl");
      }
    }
    if (e.kind == Q3ClientEvent::Kind::fetched && !q.fetching.empty()) {
      const std::string name = q.fetching.front();
      std::string why;
      const std::string& system = end.stream.game.strings[size_t(kQ3CsSystemInfo)];
      if (!r.keep_pack(q3_kept_pack_name(system, q.loading, name), end.fetch.bytes, why)) {
        dropped = name;
        dropped += " came but was not kept: ";
        dropped += why;
        banner = true;
        gone = true;
        continue;
      }
      said.push_back("Fetched " + name + " (" + std::to_string(end.fetch.bytes.size() / 1024) +
                     " KiB)");
      q.fetched.push_back(name);
      q.fetching.erase(q.fetching.begin());
      if (!q.fetching.empty()) {
        q3_client_fetch(end, q.fetching.front());
        said.push_back("Fetching " + q.fetching.front() + " from the server");
      } else {  // all in: the level again, told the packs now held
        end.config.packs.packs = q3_packs_mounted(*r.packs_from);
        ge::gen3::packs_want(end.config.packs.packs, *r.packs_from, "");
        q3_client_command(end, "donedl");
      }
    }
  }
  end.events.clear();
  follow_physics(q, end.stream.game.strings[size_t(kQ3CsSystemInfo)]);
  if (q.repo.state == ge::shooter::MapRepoState::running && q3_repo_step(r, q, said) && !gone)
    ask_packs(end.stream.game.strings[size_t(kQ3CsSystemInfo)]);
  tell_fetch(r, q);
  // The map repositories the server names, for the settings page's map row (remote_sheet.hpp).
  r.sheet.map_repo_told =
      ge::gen3::packet_info_value(end.stream.game.strings[size_t(kQ3CsSystemInfo)], "sv_mapRepo");
  remote_sheet_repo_step(r.sheet, double(r.now_us) * 1e-6);
  if (gone && end.stage != Q3ClientStage::idle) {
    q3_client_disconnect(end, now_ms);
    q3_join_flush(*q.join, r.now_us);
  }
  if (!q.join->route_failed.empty()) {
    dropped = q.join->route_failed;
    gone = true;
    banner = false;
  }
  if (q.join->failed) gone = true;

  // Dialling the route, the game's end has not begun: that is still connecting.
  const ClientStage stage = gone               ? ClientStage::dropped
                            : q.join->dialling ? ClientStage::challenge
                                               : shared_stage(end.stage);
  q.shared.stage = stage;
  q.shared.frames = q.frames;
  if (stage != r.said) {
    const bool news = remote_stage_news(r.said, stage);
    const bool never_joined = r.said == ClientStage::challenge || r.said == ClientStage::connect;
    r.said = stage;
    std::string line = (gone && never_joined ? std::string("couldn't join ")
                                             : std::string(remote_stage_words(stage))) +
                       r.server_name;
    const std::string& words = dropped.empty() ? refused : dropped;
    if (gone && !words.empty()) line += ": " + words;
    if (news && !(gone && banner)) said.push_back(line);
  }
  // As the game tells a link it broke off: the reason alone, between two rows of stars.
  if (gone && banner) {
    said.push_back("********************");
    said.push_back("ERROR: " + dropped);
    said.push_back("********************");
  }
  if (gone) {
    if (r.pure_files != nullptr) *r.pure_files = false;
    r.own_server = r.standing = false;
    const std::string& words = dropped.empty() ? refused : dropped;
    r.why = words.empty() ? "the connection was lost" : words;
    // The reason waits for the main page, which shows it over the root until a key is pressed.
    if (r.told) r.told("com_errorMessage", r.why);
    remote_disconnect(r);
    return RemoteStep::dropped;
  }

  client::DemoState& st = d.state;
  st.prints.clear();
  st.effects.clear();
  st.started.clear();
  st.stopped.clear();
  // The level waits for its map or its packs: nothing of it is read yet.
  if (!q.fetching.empty() || q.repo.state == ge::shooter::MapRepoState::running) {
    end.recording.bytes.clear();
    end.recording.state_at = -1;
    return RemoteStep::waiting;
  }
  const bool fresh = read_kept(r, q, said);
  // The single-player report the server sent this machine's player: shown by the window's console.
  for (const std::string& line : std::exchange(d.stuffed, {}))
    if (line.starts_with("postgame "))
      r.own_run.push_back(q3_report_line(line, st.map, [&st](int client) {
        return client >= 0 && size_t(client) < st.names.size() ? st.names[size_t(client)]
                                                               : std::string();
      }));
  const double now_s = double(r.now_us) * 1e-6 + r.owed_s;
  if (fresh) {  // a snapshot came: the last two kept, as read, for drawing between them
    q.frames++;
    r.ents_old.swap(r.ents_new);
    r.ents_new = st.entities;
    r.players_old.swap(r.players_new);
    r.players_new = st.players;
    q.eye_old = q.eye_new;
    q.eye_new = st.eye;
    q.view_old = q.view_new;
    q.view_new = st.module_view;
    r.frame_old_s = r.frame_new_s;
    r.frame_new_s = now_s;
    if (st.levels != r.levels) {  // a new level: nothing to draw between
      r.ents_old.clear();
      r.players_old.clear();
      r.frame_old_s = -1;
      q.view_old.reset();
      q.drawn_ms = -1;
      q.kick_wall_s = -1;
    }
  }
  if (q.view_new) st.module_view = q.view_new;  // as read, until it is drawn between below
  // The drawn view: the hands' angles and the turn the server holds for the player.
  if (!st.intermission && end.stream.newest.valid) {
    const gc::Q3PlayerState& me = end.stream.newest.player;
    st.angles = r.view + sh::Vec3f{gc::q3_short_to_angle(me.delta_angles[0]),
                                   gc::q3_short_to_angle(me.delta_angles[1]),
                                   gc::q3_short_to_angle(me.delta_angles[2])};
  }
  if (st.map.empty()) return RemoteStep::waiting;
  if (st.levels != r.levels) {
    if (!fresh) return RemoteStep::waiting;
    r.levels = st.levels;
    return RemoteStep::new_level;
  }
  // Everything between the last two snapshots, one snapshot behind the newest (cl_lerp).
  r.lerped = 0;
  if (r.lerp && r.frame_old_s >= 0 && r.frame_new_s > r.frame_old_s) {
    const auto t = static_cast<float>(drawn_share(q, r.frame_new_s, now_s));
    // cg_stats: each frame's snapshot count and how far it is drawn between the last two.
    if (switched_on(r, "cg_stats"))
      said.push_back("Frame " + std::to_string(q.frames) + " drawn " +
                     ge::core::num::to_fixed(t, 2) + " of the way");
    r.lerped = drawn_between(st.entities, r.ents_old, r.ents_new, t) +
               drawn_between(st.players, r.players_old, r.players_new, t);
    // The game's scene: its figures, items, missiles and carried lights.
    if (q.view_old && q.view_new) {
      client::q3_view_between(*q.view_old, *q.view_new, t, q.view_drawn);
      st.module_view = q.view_drawn;
      r.lerped++;
    }
    // The eye too, until the player's own moves place it (below): a step further than a
    // teleport's is drawn where the newest snapshot has it.
    const sh::Vec3f step = q.eye_new - q.eye_old;
    const float far = sh::length(step);
    if (!st.intermission && far > 0 && far <= kMostBetween) {
      st.eye = q.eye_old + step * t;
      r.lerped++;
    } else {
      st.eye = q.eye_new;
    }
  }
  // The player run ahead of the server, every window frame.
  if (fresh) q.kick_told = st.kick;  // the snapshot's own, for a frame not run ahead
  r.predicted = false;
  sh::Vec3f drawn;
  q.predict.items = !r.setting || r.setting("cg_predictItems") != "0";
  q.predict.off = q.synchronous || (r.setting && r.setting("cg_nopredict") == "1");
  const std::string decay = r.setting ? r.setting("cg_errordecay") : std::string();
  q.predict.error_decay_ms = decay.empty() ? 100 : std::atoi(decay.c_str());
  const int64_t misses_were = q.predict.misses, puts_were = q.predict.puts;
  const bool ran = q.tracer && !st.intermission && q3_predict_step(q.predict, end, wall_s, drawn);
  // cg_showmiss: each answer the run ahead missed is printed with its size, and each time the
  // server put the player somewhere at once.
  if (switched_on(r, "cg_showmiss")) {
    if (q.predict.puts != puts_were) said.emplace_back("Run ahead: put somewhere new");
    if (q.predict.misses != misses_were)
      said.push_back("Run ahead missed by " + ge::core::num::to_fixed(q.predict.miss_units, 2));
  }
  if (ran && q.predict.predicted) {
    r.predicted = true;
    r.replayed = q.predict.replayed;
    const float* at = q.predict.state.origin;
    r.prediction = {at[0], at[1], at[2]};
    st.eye = {drawn.x, drawn.y, drawn.z + float(q.predict.state.view_height)};
    // What the run ahead did (a jump, a landing, a step) is heard now, not a snapshot later.
    q.heard_ahead += client::q3_hear_ahead(d, q.predict.state);
    // A landing's dip, a step's and a crouch's glide.
    st.eye.z += client::q3_eye_glide(d, q.predict.state.command_time);
    // The stride, the run's tilt and a blow's kick, off the run ahead every frame.
    float lift = 0;
    st.kick =
        client::q3_view_kick(d, q.predict.state, st.angles, q.predict.state.command_time, lift);
    st.eye.z += lift;
    // And seen: the held weapon sways by the run ahead's stride and speed, every frame, not
    // stepped by the snapshots. With weapons predicted, the weapon in hand, its clock and its
    // rounds are the run ahead's too, so the round a shot takes leaves the count when the
    // button goes down.
    if (st.module_view) {
      if (!q.view_ahead || q.view_ahead.use_count() != 1)
        q.view_ahead = std::make_shared<client::Q3DemoView>();
      *q.view_ahead = static_cast<const client::Q3DemoView&>(*st.module_view);
      const gc::Q3PlayerState& ahead = q.predict.state;
      for (client::Q3SceneFigure& fig : q.view_ahead->scene.figures) {
        if (!fig.own) continue;
        fig.bob_cycle = ahead.bob_cycle;
        // The flash of a shot run ahead, from the frame it was made (a snapshot later otherwise).
        if (const int32_t flash = client::q3_flash_ahead_ms(d, ahead.command_time); flash >= 0)
          fig.flash_ms = flash;
        for (size_t k = 0; k < 3; k++) fig.pose.velocity[k] = ahead.velocity[k];
      }
      // An item the run ahead picked up is gone from the frame until the snapshots say.
      std::erase_if(q.view_ahead->scene.items, [&q](const client::Q3SceneItem& item) {
        return std::find(q.predict.taken.begin(), q.predict.taken.end(), item.entity) !=
               q.predict.taken.end();
      });
      // The player's own lightning, as far towards the view's aim as cg_trueLightning asks.
      if (r.setting)
        client::q3_scene_true_bolt(q.view_ahead->scene, st.angles,
                                   std::strtof(r.setting("cg_trueLightning").c_str(), nullptr));
      st.module_view = q.view_ahead;
    }
    if (r.weapon.predict && st.module_view) {
      gc::Q3PlayerState& shown = q.view_ahead->player;
      const gc::Q3PlayerState& ahead = q.predict.state;
      shown.weapon = ahead.weapon;
      shown.weapon_state = ahead.weapon_state;
      shown.weapon_time = ahead.weapon_time;
      std::copy(std::begin(ahead.ammo), std::end(ahead.ammo), std::begin(shown.ammo));
      st.module_view = q.view_ahead;
      st.stats[client::kStatActiveWeapon] = ahead.weapon;
      st.stats[client::kStatAmmo] = ahead.weapon >= 0 && ahead.weapon < gc::kQ3MaxWeapons
                                        ? ahead.ammo[size_t(ahead.weapon)]
                                        : 0;
    }
  }
  // The run's tilt, the stride and a blow's kick eased to where they should be, so nothing that
  // jumps between two frames jumps on the screen: the stride's count put back to its start as the
  // player stops (its last tilt dropped at once), a run ahead corrected by the server, a frame
  // not run ahead that falls back on the snapshot's.
  const sh::Vec3f wanted = r.predicted ? st.kick : q.kick_told;
  const double since = now_s - q.kick_wall_s;
  if (q.kick_wall_s < 0 || st.intermission || since < 0 || since > 0.25) {
    q.kick_drawn = wanted;
  } else {
    const auto eased = static_cast<float>(since / (kKickEaseS + since));
    q.kick_drawn = q.kick_drawn + (wanted - q.kick_drawn) * eased;
  }
  q.kick_wall_s = now_s;
  st.kick = q.kick_drawn;
  return fresh || r.predicted ? RemoteStep::frame : RemoteStep::waiting;
}

}  // namespace shooters_edge::net
