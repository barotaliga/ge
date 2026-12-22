// ge:summary The campaign's half of the shared join: the move, the choice, the zoom and the eye
// ge:keywords rtcw remote join hands-move own-events weapon-switch zoom view_own server-words
// ge:skill net shooter
// ge:test tests/rtcw_remote_test.cpp
#include "shooters_edge/rtcw/net/rtcw_remote.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string_view>
#include <utility>

#include "brush/map.hpp"
#include "brush/trace.hpp"
#include "gen3/oob.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/rtcw/client/rtcw_own_hands.hpp"
#include "shooters_edge/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_items.hpp"

namespace shooters_edge::net {

extern const NetModule rtcw_net_module;

namespace {

namespace gc = ge::classic;
namespace cl = shooters_edge::client;

using Player = gc::RtcwPlayerState;

// What the shared hands hand over, in this game's terms.
struct Keys {
  float full = 320;  // a movement key held, in units a second
  int32_t run = 127, walk = 64;
  int next = 10, before = 12;  // the weapon keys' two steps
};
constexpr Keys kKeys;

struct Lens {
  float height = 0.75f;  // the game's picture, over its width
  float fov = 90;
};
constexpr Lens kLens;

constexpr int32_t kEventCount = 0x300;  // turned each time, so the same event twice is seen
constexpr char kToServer = '\x01';      // a scene's word on its way through the drawn stream
constexpr std::string_view kOver = "endgame";

bool counts_as_read(std::string_view name) {
  constexpr std::string_view kBesides[] = {".shader", ".txt", ".cfg", ".menu", ".script", ".arena"};
  return std::none_of(std::begin(kBesides), std::end(kBesides),
                      [name](std::string_view end) { return name.ends_with(end); });
}

int8_t step_of(int units, int32_t most) {
  const float share = std::clamp(float(units) / kKeys.full, -1.0f, 1.0f);
  return int8_t(std::lround(share * float(most)));
}

// The server's clock as it has run on since the newest snapshot.
int32_t server_now(const RtcwRemote& q, int32_t now_ms) {
  return q.join->end.stream.newest.server_time + (now_ms - q.snapshot_ms);
}

RtcwCommand hands_move(const Remote& r, const RtcwRemote& q, int32_t now_ms) {
  const Player& me = q.join->end.stream.newest.player;
  RtcwCommand move;
  move.server_time = std::max(server_now(q, now_ms), q.move_time + 1);
  const float view[3] = {r.view.x, r.view.y, r.view.z};
  for (size_t k = 0; k < 3; ++k) move.angles[k] = gc::rtcw_angle_to_short(view[k]);
  const int32_t most = r.walking ? kKeys.walk : kKeys.run;
  move.forward_move = step_of(r.hands.forward, most);
  move.right_move = step_of(r.hands.side, most);
  move.up_move = step_of(r.hands.up, most);
  const int buttons = r.hands.buttons | r.taps;
  int32_t down = r.walking ? gc::kRtcwButtonWalking : 0;
  if ((buttons & sh::kButtonJump) != 0) move.up_move = int8_t(kKeys.run);
  if ((buttons & sh::kButtonAttack) != 0) down |= gc::kRtcwButtonAttack;
  if ((buttons & sh::kButtonUse) != 0) down |= gc::kRtcwButtonActivate;
  move.buttons = uint8_t(down);
  cl::rtcw_hands_command(cl::rtcw_own_hands(), move);
  if (me.persistant[gc::rtcw_player_look(gc::RtcwRelease::kSingle).gun_kept] != 0)
    move.forward_move = move.right_move = move.up_move = move.kick = 0;
  // A key held brings the dead back; one that a page or the console has is not held.
  const bool any = (move.buttons & ~gc::kRtcwButtonWalking) != 0 || move.weapon_buttons != 0 ||
                   move.forward_move != 0 || move.right_move != 0 || move.up_move != 0;
  if (r.keys_caught)
    move.buttons |= uint8_t(gc::kRtcwButtonTalk);
  else if (any)
    move.buttons |= uint8_t(gc::kRtcwButtonAny);
  move.weapon = uint8_t(q.select.chosen);
  move.holdable = uint8_t(q.select.held);
  return move;
}

// One word of the player's for a weapon, an item or the zoom.
void take_word(RtcwRemote& q, const cl::RtcwHandsWord& w, const cl::RtcwSelectSeen& seen) {
  const cl::RtcwOwnHands& hands = cl::rtcw_own_hands();
  const auto zooms = [&](bool closer) {
    cl::rtcw_zoom_key(q.zoom, hands.zoom, seen.ps.weapon, closer);
  };
  if (w.word == "zoomin" || w.word == "zoomout") return zooms(w.word == "zoomin");
  if (cl::rtcw_select_key(q.select, seen, hands.keys, q.zoom.width != 0, w.word, w.number)) return;
  const bool next = w.word == "weapnext";
  if (q.zoom.width != 0 && (next || w.word == "weapprev"))
    zooms(next == (hands.keys.wheel_zooms == 1));
}

// What the snapshot says happened to the player, for the choice of weapon.
void own_events(RtcwRemote& q, const cl::RtcwSelectSeen& seen) {
  const Player& me = seen.ps;
  if (q.events_taken < 0 || q.events_taken > me.event_sequence) q.events_taken = me.event_sequence;
  const int32_t first = std::max(q.events_taken, me.event_sequence - gc::kRtcwMaxEvents);
  for (int32_t n = first; n < me.event_sequence; ++n) {
    const auto slot = size_t(n & (gc::kRtcwMaxEvents - 1));
    const int32_t event = me.events[slot] & ~kEventCount;
    if (event >= gc::kRtcwSpEventFire && event <= gc::kRtcwSpEventFireLast)
      cl::rtcw_select_fired(q.select, me.weapon);
    else if (event == gc::kRtcwSpEventNoAmmo)
      cl::rtcw_select_empty(q.select, seen);
    else if (event == gc::kRtcwSpEventNoItem)
      cl::rtcw_select_item_gone(q.select, seen);
    else if (event == gc::kRtcwSpEventChangeWeapon)
      cl::rtcw_select_reloads(q.select, seen);
    else if (event == server::kRtcwSpEventPickup || event == server::kRtcwSpEventPickupQuiet)
      cl::rtcw_select_picked(q.select, seen, cl::rtcw_own_hands().keys, me.event_parms[slot]);
  }
  q.events_taken = me.event_sequence;
}

// The choice as it now stands: each change of weapon zooms, and is kept to be heard.
void choice_made(RtcwRemote& q, int32_t now) {
  for (const cl::RtcwSwitch& s : q.select.switches) {
    cl::rtcw_zoom_weapon(q.zoom, cl::rtcw_own_hands().zoom, s.from, s.to, now);
    q.heard.push_back(s);
  }
  q.select.switches.clear();
}

// The mouse's turn since the last step made slower by the lens.
void slow_turn(Remote& r, RtcwRemote& q) {
  if (q.view_known && q.lens.turn != 1) {
    constexpr float kRound = 360;
    const auto slowed = [&q](float was, float is) {
      const float by = is - was;
      return was + (by - kRound * std::round(by / kRound)) * q.lens.turn;
    };
    r.view.x = slowed(q.view_was.x, r.view.x);
    r.view.y = slowed(q.view_was.y, r.view.y);
  }
  q.view_was = r.view;
  q.view_known = true;
}

struct RtcwRemoteGame : Gen3RemoteGame<RtcwSpEndGame, RtcwRemote> {
  static constexpr const ge::gen3::PackGame& kPacks = kRtcwPackGame;

  static RtcwRemote& state(Remote& r) { return rtcw_remote(r); }

  static std::string user_info(Remote& r, const JoinConfig& cfg) {
    std::string info;
    ge::gen3::packet_info_set(info, "name", cfg.name);
    ge::gen3::packet_info_set(info, "rate", std::to_string(std::max(cfg.rate, 1000)));
    ge::gen3::packet_info_set(info, "snaps", "20");
    ge::gen3::packet_info_set(info, "model", "bj2");
    ge::gen3::packet_info_set(info, "head", "default");
    ge::gen3::packet_info_set(info, "handicap", "100");
    ge::gen3::packet_info_set(info, "cg_autoactivate", "1");
    if (!cfg.password.empty()) ge::gen3::packet_info_set(info, "password", cfg.password);
    if (r.setting)
      if (const std::string takes = r.setting("cg_autoactivate"); !takes.empty())
        ge::gen3::packet_info_set(info, "cg_autoactivate", takes);
    return info;
  }
  static void tell_info(Remote& r, const Tell& tell) {
    if (const std::string takes = r.setting("cg_autoactivate"); !takes.empty())
      tell("cg_autoactivate", takes);
  }

  static void read_begin(cl::Demo& d) { cl::rtcw_play_begin(d, gc::RtcwRelease::kSingle); }
  // A step may read several snapshots and draws the last: what each has for the server is kept.
  static cl::DemoRead read(cl::Demo& d, std::string& error) {
    const cl::DemoRead got = cl::rtcw_play_next(d, error);
    if (got == cl::DemoRead::frame)
      if (const cl::RtcwDemoView* view = cl::rtcw_demo_view(d.state))
        for (const std::string& line : view->to_server) d.stuffed.push_back(kToServer + line);
    return got;
  }

  static sh::Vec3f turn(const Player& me) {
    constexpr float kDegrees = 360.0f / 65536.0f;
    return {float(me.delta_angles[0]) * kDegrees, float(me.delta_angles[1]) * kDegrees,
            float(me.delta_angles[2]) * kDegrees};
  }

  static RtcwCommand move(Remote& r, RtcwRemote& q, int32_t now_ms) {
    return hands_move(r, q, now_ms);
  }

  static bool view_ms(const cl::DemoModuleView* view, double& ms) {
    const auto* own = dynamic_cast<const cl::RtcwDemoView*>(view);
    if (own != nullptr) ms = own->time_ms;
    return own != nullptr;
  }
  static void between(const cl::DemoModuleView& was, const cl::DemoModuleView& is, float t,
                      std::shared_ptr<cl::DemoModuleView>& out) {
    cl::rtcw_view_between(was, is, t, out, {});
  }

  static void weapon_key(Remote&, RtcwRemote&, int key) {
    auto& words = cl::rtcw_own_hands().words;
    if (key == kKeys.next || key == kKeys.before)
      words.push_back({key == kKeys.next ? "weapnext" : "weapprev", 0});
    else
      words.push_back({"weaponbank", key});
  }

  static void snapshot(Remote& r, RtcwRemote& q) {
    const Player& me = q.join->end.stream.newest.player;
    const int32_t now = server_now(q, int32_t(r.now_us / 1000));
    own_events(q, {me, now});
    cl::rtcw_select_frame(q.select, {me, now});
    choice_made(q, now);
  }

  static void playing(Remote& r, RtcwRemote& q, double /*wall_s*/) {
    slow_turn(r, q);
    const cl::RtcwSelectSeen seen{q.join->end.stream.newest.player,
                                  server_now(q, int32_t(r.now_us / 1000))};
    for (const cl::RtcwHandsWord& w : std::exchange(cl::rtcw_own_hands().words, {}))
      take_word(q, w, seen);
    choice_made(q, seen.now_ms);
  }

  // A level begins, or a save is loaded: the choice, the zoom and the run ahead with it.
  static void level(Remote& r, RtcwRemote& q) {
    // The server turns the player the way a level or a save has him from a view of nought.
    r.view = {};
    q.view_was = {};
    q.select = {};
    q.zoom = {};
    q.lens = {};
    q.events_taken = -1;
    q.view_known = false;
    q.heard.clear();
    q.solids = {};
    q.tracer.reset();
    q.ahead = {};
    cl::rtcw_own_hands().words.clear();
    cl::rtcw_own_hands().playing = true;
  }

  static void stuffed(Remote& r, RtcwRemote& q, const std::string& line) {
    if (line.starts_with(kToServer))
      ge::gen3::client_command(q.join->end, line.substr(1));
    else if (line == kOver)
      r.own_run.emplace_back("credits");
  }

  static bool ahead(Remote& r, RtcwRemote& q, bool fresh, double wall_s,
                    std::vector<std::string>& said);
};

// The lens as it stands now, and what the HUD shows of it, on the drawn view's own clock.
void see_through(const Remote& r, RtcwRemote& q, const Player& me, int32_t now,
                 cl::RtcwDemoView& v) {
  const std::string told = r.setting ? r.setting("fov") : std::string();
  const float own = told.empty() ? kLens.fov : std::strtof(told.c_str(), nullptr);
  q.lens = cl::rtcw_zoom_view(q.zoom, cl::rtcw_own_hands().zoom, me, own, kLens.height, now);
  v.lens = q.lens.fov_x != own ? q.lens.fov_x : 0;
  v.hud.chosen = q.select.chosen;
  v.hud.held = q.select.held;
  v.hud.bar = cl::rtcw_weapon_bar(q.select, me);
  const auto drawn_at = [&](int32_t at) { return at == 0 ? 0 : at - (now - v.time_ms); };
  v.hud.bar_since = drawn_at(q.select.chosen_at);
  v.hud.held_bar_since = drawn_at(q.select.held_at);
  v.hud.binoculars = q.zoom.binoculars;
  if (q.zoom.since != 0) {
    v.hud.zoom_since = std::max(v.hud.zoom_since, q.zoom.since - (now - v.time_ms));
    v.hud.zoom_ms = q.zoom.flash_ms;
  }
}

bool RtcwRemoteGame::ahead(Remote& r, RtcwRemote& q, bool /*fresh*/, double wall_s,
                           std::vector<std::string>& /*said*/) {
  cl::DemoState& st = r.demo.state;
  const auto* told = cl::rtcw_demo_view(st);
  if (told == nullptr) return false;
  if (!q.view_own || q.view_own.use_count() != 1) q.view_own = std::make_shared<cl::RtcwDemoView>();
  cl::RtcwDemoView& v = *q.view_own;
  v = *told;
  st.module_view = q.view_own;
  for (const cl::RtcwSwitch& s : std::exchange(q.heard, {})) cl::rtcw_switch_heard(st, s);

  const auto number = [&r](const char* name, int unset) {
    return gen3_remote_detail::setting_number(r, name, unset);
  };
  q.ahead.off = number("cg_nopredict", 0) != 0 || !r.predict;
  q.ahead.error_decay_ms = number("cg_errordecay", 100);
  sh::Vec3f drawn;
  const bool ran = ge::gen3::run_ahead_step<RtcwAheadGame>(q.ahead, q.join->end, wall_s, drawn);
  if (v.camera) {
    st.eye = v.camera_at;
    st.angles = v.camera_angles;
    st.kick = {};
    v.scene.hand.shown = false;
    return true;
  }
  const bool on = ran && q.ahead.predicted && !st.intermission;
  if (on) {
    r.replayed = q.ahead.replayed;
    const float* at = q.ahead.state.origin;
    r.prediction = {at[0], at[1], at[2]};
    cl::rtcw_look_ahead(r.demo, q.ahead.state, drawn, v);
  }
  see_through(r, q, v.player, server_now(q, int32_t(r.now_us / 1000)), v);
  if (!st.intermission) {
    st.angles.x += q.lens.sway_pitch;
    st.angles.y += q.lens.sway_yaw;
  }
  v.scene.hand.shown = !cl::rtcw_held_hidden(v.player, {.chosen = q.select.chosen});
  return on;
}

}  // namespace

const ge::gen3::PackGame kRtcwPackGame{.server_program = {},
                                       .client_program = {},
                                       .menus_program = {},
                                       .stock = &rtcw_stock_pack,
                                       .read_counts = &counts_as_read};

RtcwRemote& rtcw_remote(Remote& r) {
  return *static_cast<RtcwRemote*>(remote_state(r, rtcw_net_module));
}
const RtcwRemote& rtcw_remote(const Remote& r) { return rtcw_remote(const_cast<Remote&>(r)); }

bool rtcw_remote_user_info(Remote& r) { return gen3_remote_settings<RtcwRemoteGame>(r); }

void rtcw_remote_start(Remote& r, const JoinConfig& cfg) {
  rtcw_remote(r) = RtcwRemote{};
  gen3_remote_start<RtcwRemoteGame>(r, cfg);
}

RemoteStep rtcw_remote_step(Remote& r, double wall_s, std::vector<std::string>& said) {
  return gen3_remote_step<RtcwRemoteGame>(r, wall_s, said);
}

void rtcw_remote_world(Remote& r, const ge::brush::Map* level) {
  RtcwRemote& q = rtcw_remote(r);
  q.ahead = {};
  q.solids = {};
  q.tracer.reset();
  if (level == nullptr || level->models.empty()) return;
  q.tracer = std::make_shared<ge::brush::BrushTracer>(*level, ge::brush::TraceRules::q3);
  q.solids.map = server::rtcw_brush_collide(*q.tracer);
  q.ahead.solids = &q.solids;
}

void rtcw_remote_stop(Remote& r) {
  cl::rtcw_own_hands().playing = false;
  gen3_remote_stop<RtcwRemoteGame>(r);
}

}  // namespace shooters_edge::net
