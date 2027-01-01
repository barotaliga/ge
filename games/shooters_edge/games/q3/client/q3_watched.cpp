// ge:summary Quake III Arena's side of recording the player watched: his moments, commands and move
// ge:keywords watched-row q3_watched_row controls_record watched-player quake3
// ge:skill input shooter
// ge:test tests/shooters_edge_watched_moments_test.cpp
#include "shooters_edge/games/q3/client/q3_watched.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>

#include "bsp/trace.hpp"
#include "core/num.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/games/q3/net/q3_predict_solids.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"

namespace shooters_edge::client {
namespace {

namespace gi = ge::input;
namespace gc = ge::classic;

constexpr double kFull = 127, kWalk = 64;  // what a held key asks for, running and walking

gi::WatchHands hands() {
  gi::WatchHands h;
  h.settings = {{"sensitivity", "3"}, {"cl_mouseAccel", "0"}, {"m_filter", "0"},
                {"m_yaw", "0.022"},   {"m_pitch", "0.022"},   {"cl_run", "1"},
                {"cl_freelook", "1"}};
  h.degrees_a_count = {0.066, 0.066};
  return h;
}

bool moment(const Demo& d, gi::Watched& w) {
  const Q3DemoView* const v = q3_demo_view(d.state);
  if (v == nullptr || d.state.map.empty()) return false;
  const gc::Q3PlayerState& p = v->player;
  if (p.move_type != gc::kQ3MoveNormal && p.move_type != gc::kQ3MoveDead) return false;
  w.dead = p.move_type == gc::kQ3MoveDead;
  for (size_t i = 0; i < 3; i++) {
    w.place.at[i] = p.origin[i];
    w.place.velocity[i] = p.velocity[i];
  }
  w.place.angles = {p.view_angles[0], p.view_angles[1], 0};
  w.knows_speed = true;
  w.on_ground = p.ground_entity != gc::kQ3EntityNone;
  w.own[0] = p.move_flags;
  w.own[1] = p.move_time;
  w.own[2] = p.view_height;
  if ((p.move_flags & gc::kQ3MfDucked) != 0) w.held |= gi::kWatchCrouch;
  return true;
}

ge::replay::CommandLayout layout() {
  ge::replay::CommandLayout l;
  l.buttons = net::kQ3CommandButtons;
  l.weapons = net::kQ3CommandWeapons;
  return l;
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
  if (watched_button(c, layout, "use_holdable")) out.held |= gi::kWatchUse;
  if (c.move[2] > 0) out.held |= gi::kWatchJump;
  if (c.move[2] < 0) out.held |= gi::kWatchCrouch;
  // Every command names the weapon wanted; the one he began with he has already.
  if (c.select > 0 && c.select != chosen) {
    if (chosen >= 0) out.also = "weapon " + std::to_string(c.select);
    chosen = c.select;
  }
  return out;
}

// He was turned at a spawn or a teleporter by this much, which every command of his is added to.
std::optional<std::array<double, 2>> turned(const Demo& d) {
  const Q3DemoView* const v = q3_demo_view(d.state);
  if (v == nullptr) return std::array<double, 2>{};
  return std::array{v->player.delta_angles[0] * 360.0 / 65536.0,
                    v->player.delta_angles[1] * 360.0 / 65536.0};
}

int64_t ran_to(const Demo& d) {
  const Q3DemoView* const v = q3_demo_view(d.state);
  return v != nullptr ? v->player.command_time : -1;
}

class Move final : public WatchedMove {
 public:
  Move(const ge::bsp::Map& map, const Demo& d) : tracer_(map, ge::bsp::TraceRules::q3) {
    solids_.map = server::q3_brush_collide(tracer_);
    at_frame(d);
  }

  void at_frame(const Demo& d) override {
    const Q3DemoView* const v = q3_demo_view(d.state);
    if (v == nullptr) return;
    base_ = v->player;
    const net::Q3ServerStream* const stream = q3_demo_stream(d);
    solids_.solids.clear();
    if (stream != nullptr)
      net::q3_solids_from(*stream, stream->newest, base_.client, solids_.solids);
    // The other players' boxes stand still between frames and would hold him: doors and lifts only.
    std::erase_if(solids_.solids,
                  [](const net::Q3Solid& s) { return s.number < gc::kQ3MaxClients; });
  }

  gi::FitBody run(const gi::FitBody& body, const gi::WatchedCommand& c) override {
    gc::Q3PlayerState p = base_;
    for (size_t i = 0; i < 3; i++) {
      p.origin[i] = static_cast<float>(body.place.at[i]);
      p.velocity[i] = static_cast<float>(body.place.velocity[i]);
      p.delta_angles[i] = 0;
    }
    p.move_type = gc::kQ3MoveNormal;
    p.move_flags = static_cast<int32_t>(body.own[0]);
    p.move_time = static_cast<int32_t>(body.own[1]);
    if (body.own[2] != 0) p.view_height = static_cast<int32_t>(body.own[2]);
    p.ground_entity = body.on_ground ? gc::kQ3EntityWorld : gc::kQ3EntityNone;
    gc::Q3Move m;
    m.cmd.server_time =
        p.command_time + static_cast<int32_t>(ge::core::num::round(c.seconds * 1000));
    const auto turn = [](double degrees) {
      return static_cast<int32_t>(std::lround(degrees * 65536.0 / 360.0)) & 65535;
    };
    m.cmd.angles[0] = turn(c.pitch);
    m.cmd.angles[1] = turn(c.yaw);
    const bool walks = (c.held & gi::kWatchWalk) != 0;
    const double full = walks ? kWalk : kFull;
    m.cmd.forward_move = static_cast<int8_t>(ge::core::num::round(c.forward * full));
    m.cmd.right_move = static_cast<int8_t>(ge::core::num::round(c.side * full));
    if ((c.held & gi::kWatchJump) != 0) m.cmd.up_move = 127;
    if ((c.held & gi::kWatchCrouch) != 0) m.cmd.up_move = -127;
    if (walks) m.cmd.buttons |= gc::kQ3ButtonWalking;
    m.cmd.weapon = static_cast<uint8_t>(p.weapon);
    m.no_footsteps = true;
    gc::q3_move(p, m, solids_.world());
    gi::FitBody out;
    for (size_t i = 0; i < 3; i++) {
      out.place.at[i] = p.origin[i];
      out.place.velocity[i] = p.velocity[i];
    }
    out.place.angles = {c.pitch, c.yaw, 0};
    out.on_ground = p.ground_entity != gc::kQ3EntityNone;
    out.own[0] = p.move_flags;
    out.own[1] = p.move_time;
    out.own[2] = p.view_height;
    return out;
  }

 private:
  ge::bsp::BrushTracer tracer_;
  net::Q3SolidWorld solids_;
  gc::Q3PlayerState base_{};  // what a command's keys don't move: his speed, gravity, powers
};

std::unique_ptr<WatchedMove> make_move(const LoadedMap& map, const Demo& d) {
  if (map.bsp.map.brushes.empty()) return nullptr;
  return std::make_unique<Move>(map.bsp.map, d);
}

// The words the map's own server is started with, after its map.
std::string rules(const Demo&) { return ""; }

// Its armours go by their colours among people, which their own names leave out.
std::string item(std::string_view class_name, int) {
  const int32_t n = ge::classic::q3_find_item(class_name, true);
  if (n <= 0) return "";
  std::string name(ge::classic::q3_items(true)[static_cast<size_t>(n)].pickup_name);
  if (class_name == "item_armor_body") name += " (red armor)";
  if (class_name == "item_armor_combat") name += " (yellow armor)";
  return name;
}

}  // namespace

const WatchedRow kQ3WatchedRow{.hands = &hands,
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
