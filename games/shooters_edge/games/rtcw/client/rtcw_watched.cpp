// ge:summary Wolfenstein's side of recording the player watched: his moments, commands and move
// ge:keywords rtcw watched-row krtcwwatchedrow controls_record watched-player sprint lean own-keys
// ge:skill input shooter
// ge:test tests/rtcw_watched_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_watched.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "bsp/trace.hpp"
#include "core/num.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_grounds.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_hud.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_match_pages.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_ahead.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_space.hpp"

namespace shooters_edge::client {
namespace {

namespace gi = ge::input;
namespace gc = ge::classic;
using gc::RtcwRelease;

constexpr size_t kKeptSide = 3;            // where the player's side is kept
constexpr double kFull = 127, kWalk = 64;  // what a held key asks for, running and walking

// The keys only this game has: the button's name in a command, the word it is bound to.
struct Own {
  std::string_view button, word;
};
constexpr Own kOwn[] = {{"use_holdable", "useitem"}, {"gesture", "salute"},
                        {"sprint", "sprint"},        {"attack2", "secondfire"},
                        {"zoom", "binoculars"},      {"quick_grenade", "quickgren"},
                        {"reload", "reload"},        {"lean_left", "leanleft"},
                        {"lean_right", "leanright"}, {"drop", "dropweapon"}};
// Begins a line of several keys: one that starts with a `+` would be let go as that key alone.
constexpr std::string_view kLetsGo = "-kick";

gi::WatchHands hands() {
  gi::WatchHands h;
  h.settings = {{"sensitivity", "3"}, {"cl_mouseAccel", "0"}, {"m_filter", "0"},
                {"m_yaw", "0.022"},   {"m_pitch", "0.022"},   {"cl_run", "1"},
                {"cl_freelook", "1"}};
  h.degrees_a_count = {0.066, 0.066};
  h.use = "+activate";
  return h;
}

bool moment(const Demo& d, gi::Watched& w) {
  const RtcwDemoView* const v = rtcw_demo_view(d.state);
  if (v == nullptr || d.state.map.empty() || v->camera || v->waits) return false;
  const gc::RtcwPlayerState& p = v->player;
  if (p.move_type != gc::kRtcwMoveNormal && p.move_type != gc::kRtcwMoveDead) return false;
  if ((p.move_flags & gc::kRtcwFlagLimbo) != 0) return false;
  w.dead = p.move_type == gc::kRtcwMoveDead;
  for (size_t i = 0; i < 3; i++) {
    w.place.at[i] = p.origin[i];
    w.place.velocity[i] = p.velocity[i];
  }
  w.place.angles = {p.view_angles[0], p.view_angles[1], 0};
  w.knows_speed = true;
  w.on_ground = p.ground_entity != gc::kRtcwEntityNone;
  w.own[0] = p.move_flags & ~gc::kRtcwFlagFollow;
  w.own[1] = p.move_time;
  w.own[2] = p.view_height;
  if ((p.move_flags & gc::kRtcwFlagDucked) != 0) w.held |= gi::kWatchCrouch;
  // For a recording with no commands in it; where there are any, they say it themselves.
  if (v->sprints)
    w.also = std::string(kLetsGo) + "; +sprint";
  else if (v->sprinted)
    w.also = "-sprint";
  return true;
}

ge::replay::CommandLayout layout() {
  ge::replay::CommandLayout l;
  l.buttons = net::kRtcwCommandButtons;
  l.weapons = net::kRtcwCommandWeapons;
  return l;
}

std::string word_of(char way, size_t own) {
  std::string out(1, way);
  out += kOwn[own].word;
  return out;
}

// What he gives with a command beside moving: `weapon` wanted and the own keys `down`, a bit each.
// `chosen` keeps the weapon in its low byte and above it the keys a line of several left held.
std::string given(int weapon, uint32_t down, int& chosen) {
  const bool first = chosen < 0;
  const int had = first ? 0 : chosen & 255;
  const uint32_t kept = first ? 0 : static_cast<uint32_t>(chosen) >> 8;
  const int holds = weapon > 0 ? weapon : had;
  const bool another = !first && had > 0 && holds != had;
  std::string out;
  const auto put = [&out](const std::string& word) {
    if (!out.empty()) out += "; ";
    out += word;
  };
  if (another) put("weapon " + std::to_string(holds));
  // One alone: its key is let go after this command, and pressed again with the next.
  if (kept == 0 && (down & (down - 1)) == 0) {
    chosen = holds;
    for (size_t n = 0; n < std::size(kOwn) && !another; n++)
      if ((down >> n & 1u) != 0) put(word_of('+', n));
    return out;
  }
  for (size_t n = 0; n < std::size(kOwn); n++)
    if (((kept & ~down) >> n & 1u) != 0) put(word_of('-', n));
  for (size_t n = 0; n < std::size(kOwn); n++)
    if (((down & ~kept) >> n & 1u) != 0) {
      if (out.empty()) put(std::string(kLetsGo));
      put(word_of('+', n));
    }
  chosen = holds | static_cast<int>(down << 8);
  return out;
}

gi::WatchedCommand command(const ge::replay::PlayerCommand& c,
                           const ge::replay::CommandLayout& layout, int& chosen) {
  gi::WatchedCommand out;
  out.seconds = c.msec / 1000.0;
  out.pitch = c.view[0];
  out.yaw = c.view[1];
  const bool walks = watched_button(c, layout, "walking");
  const WatchedWays ways = watched_ways(c.move[0], c.move[1], walks ? kWalk : kFull);
  out.forward = ways.forward;
  out.side = ways.side;
  if (walks) out.held |= gi::kWatchWalk;
  if (watched_button(c, layout, "attack")) out.held |= gi::kWatchAttack;
  if (watched_button(c, layout, "activate")) out.held |= gi::kWatchUse;
  if (c.move[2] > 0) out.held |= gi::kWatchJump;
  if (c.move[2] < 0) out.held |= gi::kWatchCrouch;
  uint32_t down = 0;
  for (size_t n = 0; n < std::size(kOwn); n++)
    if (watched_button(c, layout, kOwn[n].button)) down |= 1u << n;
  out.also = given(c.select, down, chosen);
  return out;
}

// He was turned by a level's start, a teleporter or a scene by this much, which every command of
// his is added to.
std::optional<std::array<double, 2>> turned(const Demo& d) {
  const RtcwDemoView* const v = rtcw_demo_view(d.state);
  if (v == nullptr) return std::array<double, 2>{};
  return std::array{v->player.delta_angles[0] * 360.0 / 65536.0,
                    v->player.delta_angles[1] * 360.0 / 65536.0};
}

int64_t ran_to(const Demo& d) {
  const RtcwDemoView* const v = rtcw_demo_view(d.state);
  return v != nullptr ? v->player.command_time : -1;
}

// The snapshot's own list, as the kit reads what stands in the way off a stream.
struct Shown {
  bool valid = true;
  int entity_count = 0;
  int32_t server_time = 0;
};
struct Standing {
  const std::vector<gc::RtcwEntityState>& all;
  const gc::RtcwEntityState& entity(const Shown& /*snap*/, int i) const {
    return all[static_cast<size_t>(i)];
  }
};

template <RtcwRelease kRelease>
class Move final : public WatchedMove {
 public:
  Move(const ge::bsp::Map& map, const Demo& d) : tracer_(map, ge::bsp::TraceRules::q3) {
    solids_.map = server::rtcw_brush_collide(tracer_);
    at_frame(d);
  }

  void at_frame(const Demo& d) override {
    const RtcwDemoView* const v = rtcw_demo_view(d.state);
    if (v == nullptr) return;
    base_ = v->player;
    sprints_ = v->sprints;
    ahead_ = {};
    ahead_.solids = &solids_;
    ahead_.tracer = &tracer_;
    if (v->texts != nullptr && v->texts->size() > size_t(ge::gen3::kCsSystemInfo))
      net::rtcw_ahead_told(ahead_, *v->texts);
    const Shown shown{.valid = true,
                      .entity_count = static_cast<int>(v->entities.size()),
                      .server_time = v->time_ms};
    ge::gen3::solids_from<net::RtcwAheadGame<kRelease>>(Standing{v->entities}, shown, base_.client,
                                                        solids_.solids);
    // The others' boxes stand still between frames and would hold him: doors and lifts only. The
    // ground round an objective is marked by a brush the server lets everyone through.
    std::erase_if(solids_.solids, [v](const ge::gen3::RunSolid& s) {
      if (s.number < kPlayers) return true;
      const auto it = std::ranges::find(v->entities, s.number, &gc::RtcwEntityState::number);
      return kRelease == RtcwRelease::kMulti && it != v->entities.end() &&
             it->type == kRtcwTypeGround;
    });
  }

  double picture() const override { return ahead_.fixed_ms / 1000.0; }

  gi::FitBody run(const gi::FitBody& body, const gi::WatchedCommand& c) override {
    gc::RtcwPlayerState p = base_;
    for (size_t i = 0; i < 3; i++) {
      p.origin[i] = static_cast<float>(body.place.at[i]);
      p.velocity[i] = static_cast<float>(body.place.velocity[i]);
      p.delta_angles[i] = 0;
    }
    p.move_type = gc::kRtcwMoveNormal;
    p.move_flags = static_cast<int32_t>(body.own[0]);
    p.move_time = static_cast<int32_t>(body.own[1]);
    if (body.own[2] != 0) p.view_height = static_cast<int32_t>(body.own[2]);
    p.ground_entity = body.on_ground ? gc::kRtcwEntityWorld : gc::kRtcwEntityNone;
    gc::RtcwMoveKeep keep;
    keep.jump_time = p.command_time - kLongAgo + static_cast<int32_t>(body.own[3]);
    gc::RtcwCommand cmd;
    cmd.server_time = p.command_time + static_cast<int32_t>(ge::core::num::round(c.seconds * 1000));
    const auto turn = [](double degrees) {
      return static_cast<int32_t>(std::lround(degrees * 65536.0 / 360.0)) & 65535;
    };
    cmd.angles[0] = turn(c.pitch);
    cmd.angles[1] = turn(c.yaw);
    const bool walks = (c.held & gi::kWatchWalk) != 0;
    const double full = walks ? kWalk : kFull;
    cmd.forward_move = static_cast<int8_t>(ge::core::num::round(c.forward * full));
    cmd.right_move = static_cast<int8_t>(ge::core::num::round(c.side * full));
    if ((c.held & gi::kWatchJump) != 0) cmd.up_move = 127;
    if ((c.held & gi::kWatchCrouch) != 0) cmd.up_move = -127;
    if (walks) cmd.buttons |= gc::kRtcwButtonWalking;
    if (sprints_ || c.also.find("+sprint") != std::string::npos)
      cmd.buttons |= gc::kRtcwButtonSprint;
    cmd.weapon = static_cast<uint8_t>(p.weapon);
    net::rtcw_ahead_body(ahead_, p, keep, cmd);
    gi::FitBody out;
    for (size_t i = 0; i < 3; i++) {
      out.place.at[i] = p.origin[i];
      out.place.velocity[i] = p.velocity[i];
    }
    out.place.angles = {c.pitch, c.yaw, 0};
    out.on_ground = p.ground_entity != gc::kRtcwEntityNone;
    out.own[0] = p.move_flags;
    out.own[1] = p.move_time;
    out.own[2] = p.view_height;
    // How much of the wait between two jumps is left, told from a jump long ago.
    out.own[3] = std::max(0, keep.jump_time - (p.command_time - kLongAgo));
    return out;
  }

 private:
  static constexpr int32_t kPlayers = 64;
  static constexpr int32_t kLongAgo = 1000;  // ms; no jump waits for one as old as this

  ge::bsp::BrushTracer tracer_;
  net::RtcwSolids<kRelease> solids_;
  net::RtcwAhead<kRelease> ahead_;
  gc::RtcwPlayerState base_{};  // what a command's keys don't move: his speeds, gravity, powers
  bool sprints_ = false;
};

std::unique_ptr<WatchedMove> make_move(const LoadedMap& map, const Demo& d) {
  const RtcwDemoView* const v = rtcw_demo_view(d.state);
  if (v == nullptr || map.bsp.map.brushes.empty()) return nullptr;
  if (v->release == RtcwRelease::kSingle)
    return std::make_unique<Move<RtcwRelease::kSingle>>(map.bsp.map, d);
  return std::make_unique<Move<RtcwRelease::kMulti>>(map.bsp.map, d);
}

// The gun he picked: the one in his hands where a class may pick it, else such a one he carries.
int32_t picked_gun(const gc::RtcwPlayerState& p) {
  const auto pick = [](int32_t n) {
    return menu::RtcwMatchPick::kept("0", "0", std::to_string(n)).gun;
  };
  if (const int32_t held = pick(p.weapon); held != 0) return held;
  for (int32_t n = 1; n < 32; n++)
    if ((static_cast<uint32_t>(p.weapons[0]) >> n & 1u) != 0 && pick(n) != 0) return n;
  return 0;
}

// A match played again as it was: its kind, what its server said of itself that changes the play,
// and the side, class and gun he had. A level of the campaign needs nothing said.
std::string rules(const Demo& d) {
  constexpr std::string_view kSame[] = {"g_warmup", "g_friendlyFire", "g_redlimbotime",
                                        "g_bluelimbotime"};
  const RtcwDemoView* const v = rtcw_demo_view(d.state);
  if (v == nullptr || v->release != RtcwRelease::kMulti) return "";
  const auto said = [&d](std::string_view key) -> std::string {
    for (const auto& [name, value] : d.state.serverinfo)
      if (name == key && !value.empty() && value.size() < 8 &&
          value.find_first_not_of("0123456789") == std::string::npos)
        return value;
    return "";
  };
  std::string out;
  const auto put = [&out](std::string_view name, const std::string& value) {
    if (value.empty()) return;
    if (!out.empty()) out += ' ';
    out.append(name).append(" \"").append(value).append("\"");
  };
  put("g_gametype", said("g_gametype"));
  for (const std::string_view name : kSame) put(name, said(name));
  const gc::RtcwPlayerState& p = v->player;
  const int32_t side = p.persistant[kKeptSide];
  // Of a recording of everyone with nobody picked, whose eyes these are says nothing.
  const bool everyone = d.state.format == DemoFormat::multiview || !d.multiview_source.empty() ||
                        d.eyes_source != nullptr;
  if ((!everyone || d.track >= 0) && (side == hud::kRtcwAxis || side == hud::kRtcwAllies))
    put("g_hostPlays", std::to_string(side - hud::kRtcwAxis) + " " +
                           std::to_string(p.stats[gc::kRtcwStatPlayerClass]) + " " +
                           std::to_string(picked_gun(p)));
  return out;
}

// The two releases' things of one class go by one name.
std::string item(std::string_view class_name, int) {
  if (const int32_t n = gc::rtcw_mp_find_item(class_name); n > 0)
    return std::string(gc::rtcw_mp_items()[static_cast<size_t>(n)].pickup_name);
  const int32_t n = gc::rtcw_sp_find_item(class_name);
  return n > 0 ? std::string(gc::rtcw_sp_items()[static_cast<size_t>(n)].pickup_name) : "";
}

}  // namespace

const WatchedRow kRtcwWatchedRow{.hands = &hands,
                                 .moment = &moment,
                                 .command = &command,
                                 .layout = &layout,
                                 .turned = &turned,
                                 .ran_to = &ran_to,
                                 .move = &make_move,
                                 .rules = &rules,
                                 .item = &item,
                                 .longest_ms = 66};

}  // namespace shooters_edge::client
