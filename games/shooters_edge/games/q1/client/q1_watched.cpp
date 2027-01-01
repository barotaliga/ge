// ge:summary Quake's side of recording the player watched: his moments, commands, keys and move
// ge:keywords watched-row q1_watched_row controls_record watched-player quakeworld
// ge:skill input shooter
// ge:test tests/shooters_edge_watched_moments_test.cpp
#include "shooters_edge/games/q1/client/q1_watched.hpp"

#include <array>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "core/num.hpp"
#include "shooter/frame_recording.hpp"
#include "shooter/framemove.hpp"
#include "shooter/pmove.hpp"
#include "shooter/predict.hpp"
#include "shooters_edge/classic/predict_original.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/q1/defs/q1_framemove.hpp"
#include "shooters_edge/games/q1/defs/q1_move.hpp"
#include "shooters_edge/games/q1/net/qw_game_tv.hpp"
#include "shooters_edge/games/q1/server/campaign.hpp"
#include "shooters_edge/profiles/items.hpp"
#include "shooters_edge/server/commands_ran.hpp"

namespace shooters_edge::client {
namespace {

namespace gi = ge::input;
namespace sh = ge::shooter;

// What a held key asks for: over any server's top speed (320), so he runs flat out, and a range a
// recorded command's own speed keeps its part of.
constexpr double kFull = 400;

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

std::string info(const DemoState& s, std::string_view key) {
  for (const auto& [k, v] : s.serverinfo)
    if (k == key) return v;
  return "";
}

bool moment(const Demo& d, gi::Watched& w) {
  const DemoState& s = d.state;
  if (s.map.empty() || s.intermission || s.eye_unset) return false;
  sh::Vec3f at;
  if (s.format == DemoFormat::single) {
    const auto e = static_cast<size_t>(s.view_entity);
    if (s.view_entity <= 0 || e >= s.entities.size() || !s.entities[e].present) return false;
    at = s.entities[e].origin;
    w.dead = s.stats[kStatHealth] <= 0;
  } else {
    const auto p = static_cast<size_t>(s.player);
    if (s.player < 0 || p >= s.players.size() || !s.players[p].present || s.spectator[p])
      return false;
    const DemoEntity& him = s.players[p];
    at = s.watched.at.value_or(him.origin);
    w.dead = him.dead || him.gib;  // his health comes a while after he is followed
    // The player's own state carries his speed; the one a spectator follows sends it too.
    if (s.format == DemoFormat::client && (s.player_velocity_read >> p & 1u) != 0) {
      const sh::Vec3f v = s.player_velocity[p];
      w.place.velocity = {v.x, v.y, v.z};
      w.knows_speed = true;
    }
  }
  w.place.at = {at.x, at.y, at.z};
  w.place.angles = {s.angles.x, s.angles.y, 0};
  return true;
}

ge::replay::CommandLayout layout() {
  ge::replay::CommandLayout l;
  l.buttons = shooters_edge::server::kLoopButtons;
  l.weapons = net::kQwCommandWeapons;
  return l;
}

gi::WatchedCommand command(const ge::replay::PlayerCommand& c,
                           const ge::replay::CommandLayout& layout, int&) {
  gi::WatchedCommand out;
  out.seconds = c.msec / 1000.0;
  out.pitch = c.view[0];
  out.yaw = c.view[1];
  const WatchedWays ways = watched_ways(c.move[0], c.move[1], kFull);
  out.forward = ways.forward;
  out.side = ways.side;
  const auto held = [&](std::string_view name, uint32_t bit) {
    if (watched_button(c, layout, name)) out.held |= bit;
  };
  held("attack", gi::kWatchAttack);
  held("jump", gi::kWatchJump);
  held("use", gi::kWatchUse);
  if (c.move[2] >= kFull / 2) out.held |= gi::kWatchUp;
  if (c.move[2] <= -kFull / 2) out.held |= gi::kWatchDown;
  if (c.select > 0) out.also = "impulse " + std::to_string(c.select);
  return out;
}

sh::Vec3f vec(const std::array<double, 3>& v) {
  return {static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])};
}

// The command as either move reads it.
sh::MoveCmd move_cmd(const gi::WatchedCommand& c) {
  sh::MoveCmd m;
  m.msec = static_cast<uint8_t>(ge::core::num::round(c.seconds * 1000));
  m.angles = {static_cast<float>(c.pitch), static_cast<float>(c.yaw), 0};
  m.forward = static_cast<int16_t>(c.forward * kFull);
  m.side = static_cast<int16_t>(c.side * kFull);
  if ((c.held & gi::kWatchUp) != 0) m.up = static_cast<int16_t>(m.up + kFull);
  if ((c.held & gi::kWatchDown) != 0) m.up = static_cast<int16_t>(m.up - kFull);
  if ((c.held & gi::kWatchJump) != 0) m.buttons |= sh::kButtonJump;
  return m;
}

// Told for each of the map's own brush models (doors, lifts) the recording shows: `*k`, and where.
template <typename Fn>
void each_mover(const DemoState& s, size_t models, const Fn& fn) {
  for (const DemoEntity& e : s.entities) {
    if (!e.present || e.model <= 0 || static_cast<size_t>(e.model) >= s.models.size()) continue;
    const std::string& name = s.models[static_cast<size_t>(e.model)];
    if (name.size() < 2 || name[0] != '*') continue;
    const int k = std::atoi(name.c_str() + 1);
    if (k > 0 && static_cast<size_t>(k) < models) fn(k, e.origin);
  }
}

// A match's move: QuakeWorld's.
class Move final : public WatchedMove {
 public:
  Move(const LoadedMap& map, const Demo& d) : models_(map.spec.models) {
    const auto told = [&](const char* key, float& v) {
      if (const std::string s = info(d.state, key); !s.empty())
        v = static_cast<float>(std::atof(s.c_str()));
    };
    told("maxspeed", set_.maxspeed);
    told("pm_ktjump", set_.ktjump);
    told("pm_bunnyspeedcap", set_.bunnyspeedcap);
    const auto on = [&](const char* key) { return std::atoi(info(d.state, key).c_str()) != 0; };
    set_.slidefix = on("pm_slidefix");
    set_.airstep = on("pm_airstep");
    set_.pground = on("pm_pground");
    ge::classic::q1_plays(set_);
    at_frame(d);
  }

  void at_frame(const Demo& d) override {
    movers_.clear();
    each_mover(d.state, models_.size(), [&](int k, sh::Vec3f at) {
      movers_.push_back({&models_[static_cast<size_t>(k)], at, {}, 1e30f});
    });
    sh::client_world(models_[0], movers_.data(), static_cast<int>(movers_.size()), nullptr, 0,
                     world_);
  }

  gi::FitBody run(const gi::FitBody& body, const gi::WatchedCommand& c) override {
    sh::MoveState s;
    s.origin = vec(body.place.at);
    s.velocity = vec(body.place.velocity);
    s.maxspeed = set_.maxspeed;
    s.ground = body.on_ground ? 0 : -1;
    s.jump_held = body.own[0] != 0;
    s.waterjump_time = static_cast<float>(body.own[1]);
    sh::run_command(s, move_cmd(c), set_, world_);
    gi::FitBody out;
    out.place.at = {s.origin.x, s.origin.y, s.origin.z};
    out.place.velocity = {s.velocity.x, s.velocity.y, s.velocity.z};
    out.place.angles = {c.pitch, c.yaw, 0};
    out.on_ground = s.ground >= 0;
    out.own[0] = s.jump_held ? 1 : 0;
    out.own[1] = s.waterjump_time;
    return out;
  }

 private:
  const std::vector<sh::BrushModel>& models_;
  std::vector<sh::ClientModel> movers_;
  sh::MoveSettings set_;
  sh::MoveWorld world_;
};

// The single-player game's: the original move, a step a frame of its host, on a stand-in server.
class AloneMove final : public WatchedMove {
 public:
  AloneMove(const LoadedMap& map, const Demo& d) : models_(map.spec.models.size()) {
    sh::ServerSettings set;
    ge::classic::q1_plays(set);
    ge::classic::original_prediction_level(stand_, map.spec.models, set);
    stand_.sv.set.single_player_clock = true;
    at_frame(d);
  }

  double picture() const override { return shooters_edge::server::kCampaignStep; }

  void at_frame(const Demo& d) override {
    movers_.clear();
    each_mover(d.state, models_, [&](int k, sh::Vec3f at) { movers_.push_back({k, at, {}}); });
    ge::classic::original_prediction_place(stand_, movers_.data(), static_cast<int>(movers_.size()),
                                           nullptr, 0);
  }

  gi::FitBody run(const gi::FitBody& body, const gi::WatchedCommand& c) override {
    sh::Server& sv = stand_.sv;
    constexpr int kHim = 1;
    sh::unlink_edict(sv, kHim);
    sh::stand_frame_player(sv, kHim, vec(body.place.at), vec(body.place.velocity));
    sh::Edict& ed = sv.edicts[kHim];
    if (body.on_ground) ed.flags |= sh::kFlagOnGround;
    if (body.own[0] != 0) ed.flags &= ~sh::kFlagJumpReleased;
    const sh::FrameMoveSettings set = sh::frame_settings(sv.set);
    // As the host runs a frame: the program's part before the think, then the move.
    sh::frame_program_move(sv, kHim, (c.held & gi::kWatchJump) != 0, c.seconds);
    sh::frame_think(sv, kHim, sh::frame_command(move_cmd(c)), set, c.seconds);
    sh::frame_move(sv, kHim, set, c.seconds);
    gi::FitBody out;
    out.place.at = {ed.origin.x, ed.origin.y, ed.origin.z};
    out.place.velocity = {ed.velocity.x, ed.velocity.y, ed.velocity.z};
    out.place.angles = {c.pitch, c.yaw, 0};
    out.on_ground = (ed.flags & sh::kFlagOnGround) != 0;
    out.own[0] = (ed.flags & sh::kFlagJumpReleased) == 0 ? 1 : 0;
    return out;
  }

 private:
  size_t models_;
  std::vector<ge::classic::ModelAt> movers_;
  ge::classic::OriginalPrediction stand_;
};

// A match was a server's; what else a single-player program recorded is a level played alone.
bool is_match(const DemoState& s) { return s.format != DemoFormat::single || s.game_type == 1; }

std::unique_ptr<WatchedMove> make_move(const LoadedMap& map, const Demo& d) {
  if (map.spec.models.empty()) return nullptr;
  if (!is_match(d.state)) return std::make_unique<AloneMove>(map, d);
  return std::make_unique<Move>(map, d);
}

// A match's map is played as a match, by the move its server ran; a single-player demo's alone.
std::string rules(const Demo& d) {
  const DemoState& s = d.state;
  if (!is_match(s)) return "deathmatch 0";
  std::string out = "deathmatch 1; teamplay 0; fraglimit 0; timelimit 0";
  for (const char* key :
       {"pm_ktjump", "pm_bunnyspeedcap", "pm_slidefix", "pm_airstep", "pm_pground"})
    if (const std::string v = info(s, key);
        !v.empty() && v.find_first_not_of("0123456789.") == std::string::npos)
      out += "; " + std::string(key) + " " + v;
  if (const std::string v = info(s, "maxspeed");
      !v.empty() && v.find_first_not_of("0123456789.") == std::string::npos)
    out += "; sv_maxspeed " + v;
  return out;
}

// Its boxes of health are one class, told apart by their flags.
std::string item(std::string_view class_name, int flags) {
  if (class_name == "item_health") return (flags & 2) != 0 ? "Megahealth" : "health";
  for (const profiles::ItemName& n : profiles::kQ1Names)
    if (class_name == n.class_name) return std::string(n.name);
  return "";
}

}  // namespace

const WatchedRow kQ1WatchedRow{.hands = &hands,
                               .moment = &moment,
                               .command = &command,
                               .layout = &layout,
                               .turned = nullptr,
                               .ran_to = nullptr,
                               .move = &make_move,
                               .rules = &rules,
                               .item = &item};

}  // namespace shooters_edge::client
