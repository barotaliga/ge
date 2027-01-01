// ge:summary Quake II's side of recording the player watched: his moments, commands, keys and move
// ge:keywords watched-row q2_watched_row controls_record watched-player quake2
// ge:skill input shooter
// ge:test tests/shooters_edge_watched_moments_test.cpp
#include "shooters_edge/games/q2/client/q2_watched.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "bsp/trace.hpp"
#include "core/num.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/q2/client/q2_demo_dm2_internal.hpp"
#include "shooters_edge/games/q2/defs/q2_item_table.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q2/net/q2_net_server.hpp"
#include "shooters_edge/games/q2/net/q2_predict.hpp"

namespace shooters_edge::client {
namespace {

namespace gi = ge::input;
namespace gc = ge::classic;
namespace sh = ge::shooter;

constexpr double kFull = 400;  // what a held key asks for: past the server's 300, so flat out

gi::WatchHands hands() {
  gi::WatchHands h;
  h.settings = {{"sensitivity", "3"},     {"m_accel", "0"},        {"m_filter", "0"},
                {"m_yaw", "0.022"},       {"m_pitch", "0.022"},    {"cl_forwardspeed", "400"},
                {"cl_backspeed", "400"},  {"cl_sidespeed", "400"}, {"cl_upspeed", "400"},
                {"cl_movespeedkey", "2"}, {"cl_run", "0"},         {"freelook", "1"},
                {"lookstrafe", "0"}};
  h.degrees_a_count = {0.066, 0.066};
  return h;
}

// The newest frame's own player state; null before one came.
const Q2View* view_of(const Demo& d) {
  if (d.last_frame < 0) return nullptr;
  const Q2View& v = d.views[static_cast<size_t>(d.last_frame) % d.views.size()];
  return v.frame == d.last_frame ? &v : nullptr;
}

// Following someone on a server: his own entity says where he is, the chaser's view how he looks.
bool chased(const DemoState& s, const Q2View& v, gi::Watched& w) {
  const int slot = q2_followed(s);
  if (slot < 0 || static_cast<size_t>(slot) + 1 >= s.entities.size()) return false;
  const DemoEntity& e = s.entities[static_cast<size_t>(slot) + 1];
  if (!e.present) return false;
  w.player = slot;
  w.dead = static_cast<gc::Q2Type>(v.pm_type) == gc::Q2Type::dead;
  const sh::Vec3f at = s.watched.at.value_or(e.origin);
  w.place.at = {at.x, at.y, at.z};
  w.place.angles = {s.angles.x, s.angles.y, 0};
  // The box's height, in eighths over 32: a crouched player's is 4, a standing one's 32.
  if (((e.solid >> 10 & 63) * 8) - 32 < 16) w.held |= gi::kWatchCrouch;
  return true;
}

bool moment(const Demo& d, gi::Watched& w) {
  const DemoState& s = d.state;
  const Q2View* const v = view_of(d);
  if (v == nullptr || s.map.empty() || s.intermission) return false;
  if (s.q2_stats[16] != 0) return chased(s, *v, w);
  const auto type = static_cast<gc::Q2Type>(std::clamp(v->pm_type, 0, 4));
  if (type == gc::Q2Type::spectator || type == gc::Q2Type::freeze) return false;
  w.dead = type != gc::Q2Type::normal;
  for (size_t i = 0; i < 3; i++) {
    w.place.at[i] = v->origin[i] / 8.0;
    w.place.velocity[i] = v->velocity[i] / 8.0;
  }
  w.place.angles = {s.angles.x, s.angles.y, 0};
  // A match of every player tells neither speed nor footing. Told, one of them is always there: who
  // does not stand falls.
  w.knows_speed =
      v->pm_flags != 0 || v->velocity[0] != 0 || v->velocity[1] != 0 || v->velocity[2] != 0;
  w.on_ground = (v->pm_flags & gc::kSqOnGround) != 0;
  w.own[0] = v->pm_flags & ~gc::kSqOnGround & 255;
  w.own[1] = v->pm_time;
  if ((v->pm_flags & gc::kSqDucked) != 0) w.held |= gi::kWatchCrouch;
  return true;
}

// "rocket_launcher" as `use` takes it.
std::string use_of(std::string name) {
  std::ranges::replace(name, '_', ' ');
  if (name == "bfg") name = "bfg10k";
  if (name == "hand grenade") name = "grenades";
  return "use " + name;
}

ge::replay::CommandLayout layout() {
  ge::replay::CommandLayout l;
  l.buttons = net::kQ2CommandButtons;
  l.weapons = net::kQ2CommandWeapons;
  return l;
}

gi::WatchedCommand command(const ge::replay::PlayerCommand& c,
                           const ge::replay::CommandLayout& layout, int& chosen) {
  gi::WatchedCommand out;
  out.seconds = c.msec / 1000.0;
  out.pitch = c.view[0];
  out.yaw = c.view[1];
  const WatchedWays ways = watched_ways(c.move[0], c.move[1], kFull);
  out.forward = ways.forward;
  out.side = ways.side;
  if (watched_button(c, layout, "attack")) out.held |= gi::kWatchAttack;
  if (watched_button(c, layout, "use")) out.held |= gi::kWatchUse;
  if (c.move[2] >= 10) out.held |= gi::kWatchJump;
  if (c.move[2] < 0) out.held |= gi::kWatchCrouch;
  // The weapon in hand tells which he asked for; the one he began with he has already.
  if (const auto weapon = static_cast<int>(c.weapon); weapon > 0 && weapon != chosen) {
    if (chosen >= 0)
      if (std::string name = ge::replay::weapon_name(layout, c.weapon); !name.empty())
        out.also = use_of(std::move(name));
    chosen = weapon;
  }
  return out;
}

// He was turned at a spawn or a teleporter by some, which every command of his is added to. A
// spectator's server tells the commands as they turned him; a match of every player leaves it out.
std::optional<std::array<double, 2>> turned(const Demo& d) {
  if (d.state.q2_stats[16] != 0) return std::array<double, 2>{};
  return std::nullopt;
}

class Move final : public WatchedMove {
 public:
  Move(const ge::bsp::Map& map, const Demo& d) : tracer_(map) { at_frame(d); }

  void at_frame(const Demo& d) override {
    feel_ = net::q2_feel_of(d);
    if (const Q2View* const v = view_of(d); v != nullptr) gravity_ = v->gravity;
    movers_.clear();
    const DemoState& s = d.state;
    for (const DemoEntity& e : s.entities) {
      if (!e.present || e.solid != 31 || e.model <= 0 ||
          static_cast<size_t>(e.model) >= s.models.size())
        continue;
      const std::string& name = s.models[static_cast<size_t>(e.model)];
      if (name.size() < 2 || name[0] != '*' || sh::length(e.angles) > 0) continue;
      movers_.push_back({static_cast<uint32_t>(std::atoi(name.c_str() + 1)), e.origin});
    }
  }

  gi::FitBody run(const gi::FitBody& body, const gi::WatchedCommand& c) override {
    gc::Q2Move pm;
    gc::q2_feel(pm, feel_);
    for (int i = 0; i < 3; i++) {
      const auto k = static_cast<size_t>(i);
      pm.s.origin[i] = static_cast<int32_t>(ge::core::num::round(body.place.at[k] * 8));
      pm.s.velocity[i] = static_cast<int32_t>(ge::core::num::round(body.place.velocity[k] * 8));
    }
    pm.s.flags = static_cast<uint16_t>(body.own[0]);
    if (body.on_ground) pm.s.flags |= gc::kSqOnGround;
    pm.s.time = static_cast<uint16_t>(body.own[1]);
    pm.s.gravity = static_cast<int16_t>(gravity_);
    sh::MoveCmd m;
    m.msec = static_cast<uint8_t>(ge::core::num::round(c.seconds * 1000));
    m.angles = {static_cast<float>(c.pitch), static_cast<float>(c.yaw), 0};
    m.forward = static_cast<int16_t>(c.forward * kFull);
    m.side = static_cast<int16_t>(c.side * kFull);
    if ((c.held & gi::kWatchCrouch) != 0) m.up = static_cast<int16_t>(-kFull);
    if ((c.held & gi::kWatchJump) != 0) m.buttons |= sh::kButtonJump;
    pm.cmd = gc::q2_command(m);
    gc::q2_move(pm, {.ctx = this, .trace = &trace, .contents = &contents});
    gi::FitBody out;
    for (int i = 0; i < 3; i++) {
      const auto k = static_cast<size_t>(i);
      out.place.at[k] = pm.s.origin[i] / 8.0;
      out.place.velocity[k] = pm.s.velocity[i] / 8.0;
    }
    out.place.angles = {c.pitch, c.yaw, 0};
    out.on_ground = (pm.s.flags & gc::kSqOnGround) != 0;
    out.own[0] = pm.s.flags & ~gc::kSqOnGround;
    out.own[1] = pm.s.time;
    return out;
  }

 private:
  struct Mover {
    uint32_t model = 0;
    sh::Vec3f at;
  };

  // The nearest of the level and the doors and lifts where the frame has them.
  static gc::Q2Trace trace(void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                           sh::Vec3f end) {
    Move& m = *static_cast<Move*>(ctx);
    const float lo[3] = {mins.x, mins.y, mins.z}, hi[3] = {maxs.x, maxs.y, maxs.z};
    gc::Q2Trace best;
    const auto meet = [&](uint32_t model, sh::Vec3f at, int entity) {
      const sh::Vec3f from = start - at, to = end - at;
      const float a[3] = {from.x, from.y, from.z}, b[3] = {to.x, to.y, to.z};
      const ge::bsp::Trace t = m.tracer_.trace(a, b, lo, hi, sh::kSqMaskPlayerSolid, model);
      best.all_solid |= t.all_solid;
      best.start_solid |= t.start_solid;
      if (entity != 0 && t.fraction >= best.fraction) return;
      best.fraction = t.fraction;
      best.end = {t.end[0] + at.x, t.end[1] + at.y, t.end[2] + at.z};
      best.normal = {t.plane.n[0], t.plane.n[1], t.plane.n[2]};
      best.surface_flags = t.flags;
      best.contents = t.contents;
      best.entity = entity;
    };
    meet(0, {}, 0);
    int n = 1;
    for (const Mover& at : m.movers_) meet(at.model, at.at, ++n);
    return best;
  }
  static int32_t contents(void* ctx, sh::Vec3f p) {
    const float at[3] = {p.x, p.y, p.z};
    return static_cast<Move*>(ctx)->tracer_.contents(at);
  }

  ge::bsp::BrushTracer tracer_;
  gc::Q2Feel feel_;
  int gravity_ = 800;
  std::vector<Mover> movers_;
};

std::unique_ptr<WatchedMove> make_move(const LoadedMap& map, const Demo& d) {
  if (map.bsp.map.brushes.empty()) return nullptr;
  return std::make_unique<Move>(map.bsp.map, d);
}

std::string rules(const Demo& d) {
  // A match has seats for more than one, whoever is in yet; a campaign's demo is played alone. Its
  // levels differ: a match's stands a pad where each player comes in.
  const DemoState& s = d.state;
  std::string out = d.max_clients > 1 ? "deathmatch 1; fraglimit 0; timelimit 0" : "deathmatch 0";
  if (s.air_accelerate > 0)
    out += "; sv_airaccelerate " + std::to_string(static_cast<int>(s.air_accelerate));
  return out;
}

// Its armours go by other names than their colours, which is what people say.
std::string item(std::string_view class_name, int) {
  if (class_name == "item_health_mega") return "Megahealth";
  for (const server::SqItem& i : server::kSqItems) {
    if (class_name != i.classname) continue;
    std::string name = i.pickup;
    if (class_name == "item_armor_body") name += " (red armor)";
    if (class_name == "item_armor_combat") name += " (yellow armor)";
    if (class_name == "item_armor_jacket") name += " (green armor)";
    return name;
  }
  return "";
}

}  // namespace

int q2_followed(const DemoState& s) {
  const int line = s.q2_stats[16];
  namespace dm2 = detail::q2_demo_dm2;
  for (const dm2::CsLayout& cs : {dm2::kClassicCs, dm2::kExtendedCs})
    if (line >= cs.skins && line < cs.skins + sh::kMaxClients) return line - cs.skins;
  return -1;
}

const WatchedRow kQ2WatchedRow{.hands = &hands,
                               .moment = &moment,
                               .command = &command,
                               .layout = &layout,
                               .turned = &turned,
                               .ran_to = nullptr,
                               .move = &make_move,
                               .rules = &rules,
                               .item = &item};

}  // namespace shooters_edge::client
