// What the window reads off the listen server (listen.hpp): the player's state, aim points, the
// area bits, missiles, and entities' and globals' fields by name.
//
// ge:summary The listen server read by the window: player state, missiles, fields by name
// ge:keywords listen-server player_state missiles_of field_named global_named area-bits
// ge:keywords aim_turn_points
// ge:skill shooter quakec
// ge:test tests/shooters_edge_listen_test.cpp
#include "prof/zones.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/remix/remix.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <utility>
#include <vector>

#include "core/num.hpp"
#include "quakec/layout.hpp"
#include "quakec/vm.hpp"
#include "server/net_restart.hpp"
#include "shooter/client.hpp"
#include "shooters_edge/classic/app/q2_fx_switches.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/view/view_jolt.hpp"
#include "shooters_edge/server/announce.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace sb = ge::shooterbots;
#include "shooters_edge/client/listen/listen_internal.hpp"

namespace shooters_edge::client {

namespace pg = ge::quakec;

using namespace detail::listen;

PlayerState player_state(const Listen& l) {
  PlayerState p;
  const sh::Edict& me = l.server->sv.edicts[1];
  p.origin = me.origin;
  p.velocity = me.velocity;
  p.v_angle = me.v_angle;
  p.health = me.health;
  p.dead = me.health <= 0;
  p.on_ground = (me.flags & sh::kFlagOnGround) != 0;
  p.noclip = me.movetype == sh::kMovetypeNoclip;
  p.view_ofs = me.view_ofs;
  if (const sv::PlayerNumbers& n = l.server->world.clients[0].numbers; n.view_set) {
    p.rules_view = true;
    p.eye_nudge = 1.0f / 16;
    p.view_ofs = {n.view_offset[0], n.view_offset[1], n.view_offset[2]};
    p.kick = {n.kick[0], n.kick[1], n.kick[2]};
    p.fov = n.fov;
    if (view_jolt_strength() > 0) {  // v_jolt in place of the rules' hit kick and landing dip
      p.kick = p.kick - l.own_kick_angles;
      p.view_ofs.z -= l.own_dip;
    }
    p.own_walk = n.own_walk;
  }
  if (const sv::RunnerCalls* rc = runner_calls(l); rc != nullptr && rc->clock != nullptr)
    rc->clock(l.rules->rules, 0, p.rules_frame, p.rules_age, p.pushed);
  const pg::Vm* program = program_vm(l);
  if (program == nullptr) return p;
  const pg::Vm& vm = *program;
  const uint32_t* view_ofs = pg::entity_field(vm, 1, pg::vm_layout(vm).f.view_ofs);
  p.view_ofs = {pg::as_float(view_ofs[0]), pg::as_float(view_ofs[1]), pg::as_float(view_ofs[2])};
  p.punch = me.punchangle;
  if (const int f = pg::vm_layout(vm).f.idealpitch; f >= 0)
    p.ideal_pitch = pg::as_float(*pg::entity_field(vm, 1, f));
  return p;
}

bool aim_turn_points(const Listen& l, int target, sh::Vec3f& eye, sh::Vec3f& middle) {
  const sv::RulesWorld& w = l.server->world;
  if (w.entities.size() < 2) return false;
  const sv::WorldEntity& me = w.entities[1];
  const float view_z = w.clients[0].numbers.view_z;
  eye = me.origin + sh::Vec3f{0, 0, view_z != 0 ? view_z : 22};
  if (target < 1 || static_cast<size_t>(target) >= w.entities.size()) return false;
  const sv::WorldEntity& t = w.entities[static_cast<size_t>(target)];
  if (t.free || t.health <= 0) return false;
  middle = (t.absmin + t.absmax) * 0.5f;
  return true;
}

void listen_area_bits(const Listen& l, std::vector<uint8_t>& out) {
  out.clear();
  const sv::RunnerCalls* rc = runner_calls(l);
  if (rc == nullptr || rc->area_bits == nullptr || l.server == nullptr ||
      l.server->world.entities.size() < 2)
    return;
  const sv::RulesWorld& w = l.server->world;
  const float view_z = w.clients[0].numbers.view_z;
  rc->area_bits(l.rules->rules, w.entities[1].origin + sh::Vec3f{0, 0, view_z != 0 ? view_z : 22},
                out);
}

void missiles_of(const Listen& l, std::vector<Missile>& out) {
  out.clear();
  // The shots in flight as the rules' world names them, whatever runs the rules (a player's or a
  // monster's alike).
  if (l.rules == nullptr || !*l.rules) return;
  const std::vector<sv::WorldEntity>& rows = (*l.rules)->world.entities;
  const bool q2_arms = game_fires_q2_arms(l) || listen_q2_arms(l);
  const ClientModule* arms = game_fires_q2_arms(l) ? listen_module(l) : client_module("q2");
  for (size_t e = 0; e < rows.size(); e++) {
    const sv::WorldEntity& r = rows[e];
    if (r.free) continue;
    Missile o;
    if (r.shot == sv::WorldShot::none) {  // a module's marks by their bits (a game library's)
      const ClientModule* m = listen_module(l);
      if (m == nullptr || m->effects_mark == nullptr || !m->effects_mark(r.effects, o)) continue;
      o.entity = static_cast<int>(e);
      o.origin = r.origin;
      o.yaw = r.angles.y;
      out.push_back(o);
      continue;
    }
    o.entity = static_cast<int>(e);
    o.origin = r.origin;
    o.yaw = r.angles.y;
    o.rocket = r.shot == sv::WorldShot::rocket || r.shot == sv::WorldShot::grenade;
    o.grenade = r.shot == sv::WorldShot::grenade;
    o.bolt = r.shot == sv::WorldShot::bolt;
    o.bfg = r.shot == sv::WorldShot::ball;
    const bool q2_bolt = o.bolt && q2_arms;
    o.streak = q2_bolt && (r.effects & 8) != 0;
    // The bolt's colour by its effect bits, read by the module whose arms threw it.
    if (Missile as_sent; q2_bolt && arms != nullptr && arms->effects_missile != nullptr &&
                         arms->effects_missile(r.effects, as_sent))
      o.tint = as_sent.tint, o.plasma = as_sent.plasma;
    out.push_back(o);
  }
}

pg::Vm* program_vm(const Listen& l) {
  if (l.rules == nullptr || !*l.rules || l.rules->calls->program == nullptr) return nullptr;
  return l.rules->calls->program(l.rules->rules);
}

bool model_shown(const Listen& l, int entity) {
  if (l.rules != nullptr && *l.rules && l.rules->calls->shown != nullptr)
    return l.rules->calls->shown(l.rules->rules, entity);
  return l.server != nullptr && l.server->sv.edicts[static_cast<size_t>(entity)].modelindex > 0;
}

namespace {

// The program's field `name`; null when the rules are the game's own, with no program (a save of
// Quake II loaded from the title).
const pg::Def* program_field(const Listen& l, const char* name) {
  return l.progs != nullptr ? pg::find_field(*l.progs, name) : nullptr;
}

}  // namespace

float field_named(const Listen& l, int entity, const char* name) {
  const pg::Def* d = program_field(l, name);
  if (d == nullptr) return 0;
  const pg::Vm* vm = program_vm(l);
  if (vm == nullptr) return 0;
  return pg::as_float(*pg::entity_field(*vm, entity, d->offset));
}

std::string_view string_field_named(const Listen& l, int entity, const char* name) {
  const pg::Def* d = program_field(l, name);
  if (d == nullptr) return {};
  const pg::Vm* vm = program_vm(l);
  if (vm == nullptr) return {};
  const char* text =
      pg::vm_string(*vm, std::bit_cast<int32_t>(*pg::entity_field(*vm, entity, d->offset)));
  return text != nullptr ? std::string_view(text) : std::string_view{};
}

bool vector_field_named(const Listen& l, int entity, const char* name, float out[3]) {
  const pg::Def* d = program_field(l, name);
  if (d == nullptr) return false;
  const pg::Vm* vm = program_vm(l);
  if (vm == nullptr) return false;
  const uint32_t* v = pg::entity_field(*vm, entity, d->offset);
  for (int k = 0; k < 3; k++) out[k] = pg::as_float(v[k]);
  return true;
}

void set_field_named(Listen& l, int entity, const char* name, float value) {
  const pg::Def* d = program_field(l, name);
  if (d == nullptr) return;
  pg::Vm* vm = program_vm(l);
  if (vm == nullptr) return;
  *pg::entity_field(*vm, entity, d->offset) = std::bit_cast<uint32_t>(value);
}

float global_named(const Listen& l, const char* name, bool* found) {
  if (found != nullptr) *found = false;
  const pg::Vm* vm = program_vm(l);
  if (vm == nullptr || l.progs == nullptr) return 0;
  const pg::Def* d = pg::find_global(*l.progs, name);
  if (d == nullptr) return 0;
  if (found != nullptr) *found = true;
  return pg::global_float(*vm, d->offset);
}

}  // namespace shooters_edge::client
