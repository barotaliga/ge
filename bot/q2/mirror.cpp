// ge:summary A fighter's world rebuilt from what its Quake II client was sent, for any server
// ge:keywords q2-mirror put_q2 mover_trace q2_item_box armour-kind view-model held carried stock
// ge:skill bots net shooter
#include "bot/q2/mirror.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "bot/brain/ctf_map.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/q2/ctf_q2.hpp"
#include "shooter/entity.hpp"
#include "shooter/pmove.hpp"
#include "shooters_edge/games/q2/defs/q2_item_table.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_kinds.hpp"
#include "shooters_edge/games/q2/defs/q2_poses.hpp"
#include "shooters_edge/games/q2/defs/q2_weapon_table.hpp"

namespace shooters_edge::net {

namespace {

namespace dc = shooters_edge::client;
namespace sv2 = shooters_edge::server;

constexpr int kStatArmourIcon = 4;  // the bar's armour picture, an index into the image list
constexpr int kStatFrags = 14;

const dc::Demo& demo_of(const Q2ClientEnd& c) {
  return c.cfg.into != nullptr ? *c.cfg.into : c.demo;
}

// The map and the brush entities of the newest frame, as a shot meets them (`sh::Server::
// world_trace`): the nearest hit of all; the entity is the mover's number, 0 the world, -1 none.
sh::HullTrace mover_trace(const void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                          sh::Vec3f end) {
  const auto& m = *static_cast<const Q2ClientMirror*>(ctx);
  sh::HullTrace best = sh::solid_box_trace(m.world_solid, start, mins, maxs, end);
  best.ent = best.fraction < 1 || best.startsolid ? 0 : -1;
  for (size_t k = 0; k < m.movers.size() && !best.allsolid; k++) {
    sh::HullTrace t = sh::solid_box_trace(m.movers[k], start, mins, maxs, end);
    if (t.fraction < best.fraction || (t.startsolid && !best.startsolid)) {
      t.ent = m.mover_ents[k];
      best = t;
    }
  }
  return best;
}

// The box an item of Quake II stands in.
constexpr sh::Vec3f kItemMins{-15, -15, -15}, kItemMaxs{15, 15, 15};

const std::string& name_at(const std::vector<std::string>& list, int i) {
  static const std::string none;
  return i > 0 && static_cast<size_t>(i) < list.size() ? list[static_cast<size_t>(i)] : none;
}

// A monster's figure (its kind by its model, q2_monster_kinds.hpp): flagged as one, solid while it
// stands and fights, down on a frame of its deaths (q2_poses.hpp; a kind of the packs by the one it
// looks like). Its body is left out of the mirror's traces: its box is the server's to clip.
void mark_monster(sh::Edict& x, const std::string& model, int frame) {
  namespace ro = ge::classic::roster;
  for (const ro::Kind& k : ro::kKinds) {
    if (k.model == nullptr || model != k.model) continue;
    bool down = false;
    if (const ge::classic::SqMonsterPoses* p = ge::classic::sq_monster_poses(ro::looks_like(k)))
      for (const ge::classic::SqSpan& d : p->death)
        down = down || (!d.none() && frame >= d.first && frame <= d.last);
    x.flags |= sh::kFlagMonster;
    x.solid = down ? sh::kSolidNot : sh::kSolidSlidebox;
    x.health = down ? 0.0f : 1.0f;
    return;
  }
}

void put(Q2ClientMirror& m, int e, const dc::DemoEntity& d) {
  sh::Server& sv = m.s.sv;
  sh::Edict& x = sv.edicts[static_cast<size_t>(e)];
  x.free = false;
  x.origin = d.origin;
  x.angles = d.angles;
  x.modelindex = d.model;
  x.health = 0;
  x.flags = 0;
  x.solid = sh::kSolidNot;
  const std::string& name = name_at(m.s.models, d.model);
  if (e <= sv.set.maxclients) {
    x.mins = sh::kPlayerMins;
    x.maxs = sh::kPlayerMaxs;
  } else if (!name.empty() && name[0] == '*') {
    const int k = std::atoi(name.c_str() + 1);
    if (m.map != nullptr && k > 0 && static_cast<size_t>(k) < m.map->models.size()) {
      const ge::bsp::Model& bm = m.map->models[static_cast<size_t>(k)];
      x.mins = {bm.mins[0], bm.mins[1], bm.mins[2]};
      x.maxs = {bm.maxs[0], bm.maxs[1], bm.maxs[2]};
      // A solid mover (packed 31): traced at its place by the pool's trace.
      if (d.solid == 31) {
        m.movers.push_back(
            sh::brushes_solid(*m.tracer, static_cast<uint32_t>(k), d.origin, x.mins, x.maxs));
        m.mover_ents.push_back(e);
      }
    }
  } else {
    x.mins = kItemMins;
    x.maxs = kItemMaxs;
    if (e > sv.set.maxclients) mark_monster(x, name, d.frame);
  }
  x.size = x.maxs - x.mins;
  x.absmin = x.origin + x.mins;
  x.absmax = x.origin + x.maxs;
  // A laser's beam, which he sees and keeps out of (bot/brain/beams.hpp).
  sh::WorldEntity& row = m.s.world.entities[static_cast<size_t>(e)];
  row.render_fx = d.render_fx;
  row.beam_end = d.beam_end;
  if (e >= sv.num_edicts) sv.num_edicts = e + 1;
}

void show(sh::WorldEntity& w, const sh::Edict& d) {
  w.free = d.free;
  w.origin = d.origin;
  w.angles = d.angles;
  w.velocity = d.velocity;
  w.mins = d.mins;
  w.maxs = d.maxs;
  w.absmin = d.absmin;
  w.absmax = d.absmax;
  w.view_angles = d.v_angle;
  w.flags = d.flags;
  w.waterlevel = d.waterlevel;
  w.modelindex = d.modelindex;
  w.health = d.health;
}

float armour_kind(const dc::DemoState& st) {
  const std::string& pic = name_at(st.images, st.q2_stats[kStatArmourIcon]);
  if (pic.find("body") != std::string::npos) return 0.8f;
  if (pic.find("combat") != std::string::npos) return 0.6f;
  if (pic.find("jacket") != std::string::npos) return 0.3f;
  return 0.f;
}

// The weapons carried and the ammunition from the last inventory: each named item matched to the
// rules' own table by the name a player reads.
void read_inventory(const dc::DemoState& st, sh::PlayerNumbers& n) {
  const size_t count = std::min(st.inventory.size(), st.item_names.size());
  for (size_t i = 1; i < count; i++) {
    const int16_t have = st.inventory[i];
    if (have <= 0 || st.item_names[i].empty()) continue;
    const std::string& name = st.item_names[i];
    for (int w = 0; w < sv2::kSqWeaponCount; w++)
      if (name == sv2::kSqWeapons[w].name) n.carried |= int32_t(1) << w;
    for (int k = 0; k < sv2::kSqItemCount; k++) {
      const sv2::SqItem& it = sv2::kSqItems[k];
      if (it.kind != sv2::SqKind::ammo || it.ammo == sv2::SqAmmo::none || name != it.pickup)
        continue;
      const int a = static_cast<int>(it.ammo);
      if (a >= 1 && a <= static_cast<int>(std::size(n.stock))) n.stock[a - 1] = have;
    }
  }
}

}  // namespace

void Q2Moves::watch(sh::Server& sv, int32_t frame, int me) {
  constexpr double kFrame_s = 0.1;  // the server's frame
  constexpr int32_t kGapMost = 3;   // frames out of sight he still ties the two places over
  constexpr float kFastest = 2000;  // units/s
  if (frame < 0) return;
  for (int e = 1; e < sv.num_edicts; e++) {
    sh::Edict& x = sv.edicts[static_cast<size_t>(e)];
    if (x.free || e == me + 1) continue;
    Seen& was = seen[static_cast<size_t>(e)];
    const int32_t gap = frame - was.frame;
    if (gap != 0 || was.modelindex != x.modelindex) {
      sh::Vec3f v;
      if (was.frame >= 0 && gap > 0 && gap <= kGapMost && was.modelindex == x.modelindex)
        v = (x.origin - was.origin) * static_cast<float>(1.0 / (kFrame_s * gap));
      if (dot(v, v) > kFastest * kFastest) v = {};
      sh::Vec3f turn;
      if (was.frame >= 0 && gap > 0 && gap <= kGapMost && was.modelindex == x.modelindex &&
          x.solid == sh::kSolidNot)
        for (int k = 0; k < 3; k++)
          turn[k] = std::remainder(x.angles[k] - was.angles[k], 360.f) /
                    static_cast<float>(kFrame_s * gap);
      was = {frame, x.modelindex, x.origin, v, x.angles, turn};
    }
    x.velocity = was.velocity;
    x.avelocity = was.avelocity;
  }
}

int q2_row_of_view_model(const std::string& model) {
  for (int w = 0; w < sv2::kSqWeaponCount; w++)
    if (model == sv2::kSqWeapons[w].view_model) return w;
  return -1;
}

bool Q2ClientMirror::start(const SquadMap& sm, std::string& error) {
  const dc::Demo& d = demo_of(*c);
  const dc::DemoState& st = d.state;
  if (!sm.spec.brushes) {
    error = "the map the server named (" + st.map + ") is not a map of brushes";
    return false;
  }
  map = sm.spec.brushes.get();
  have_ctf_bases = ge::shooterbots::ctf_bases(*map, ctf_bases);
  ctf = {};
  tracer = std::make_unique<ge::bsp::BrushTracer>(*map);
  const ge::bsp::Model& w = map->models[0];
  world_solid = sh::brushes_solid(*tracer, 0, {}, {w.mins[0], w.mins[1], w.mins[2]},
                                  {w.maxs[0], w.maxs[1], w.maxs[2]});
  s.models = st.models;
  s.sounds = st.sounds;
  s.map_name = st.map;
  s.world.map_name = st.map;
  s.world.models = st.models;
  s.world.sounds = st.sounds;
  // The brush models by the model list's index: their bounds alone (the map is traced through its
  // brushes, never hulls).
  std::vector<sh::BrushModel> by_index;
  for (size_t i = 1; i < st.models.size(); i++) {
    sh::BrushModel b;
    const std::string& name = st.models[i];
    const int k = i == 1 ? 0 : name.size() > 1 && name[0] == '*' ? std::atoi(name.c_str() + 1) : -1;
    if (k >= static_cast<int>(map->models.size())) {
      error = "the server names model " + name + " but maps/" + st.map + ".bsp has " +
              std::to_string(map->models.size() - 1) + " submodels: your copy differs from the " +
              "server's";
      return false;
    }
    if (k >= 0) {
      const ge::bsp::Model& bm = map->models[static_cast<size_t>(k)];
      b.mins = {bm.mins[0], bm.mins[1], bm.mins[2]};
      b.maxs = {bm.maxs[0], bm.maxs[1], bm.maxs[2]};
    }
    by_index.push_back(b);
  }
  if (by_index.empty()) {
    error = "the server has not sent its model list yet";
    return false;
  }
  sh::ServerSettings set;
  set.maxclients = std::clamp(d.max_clients, 1, sh::kMaxClients);
  set.max_edicts = sh::kMaxEdicts;
  set.move = ge::shooterbots::q2_nav_move(st.air_accelerate);
  sh::create_server(s.sv, set, by_index, sh::Program{});
  s.sv.brushes = &world_solid;
  s.sv.world_ctx = this;
  s.sv.world_trace = &mover_trace;
  s.world.max_clients = set.maxclients;
  s.world.entities.assign(s.sv.edicts.size(), sh::WorldEntity{});
  moves.clear(s.sv.edicts.size());
  q2_predict_map(ahead, map);
  last_now = -1;
  return true;
}

void Q2ClientMirror::update() {
  const dc::Demo& d = demo_of(*c);
  const dc::DemoState& st = d.state;
  sh::Server& sv = s.sv;
  updates++;
  sv.time = c->now;
  s.world.time = c->now;
  // The server's gravity comes with every frame (space's is 100).
  if (d.last_frame >= 0)
    if (const int pull = d.views[static_cast<size_t>(d.last_frame & 15)].gravity; pull > 0)
      sv.set.move.gravity = static_cast<float>(pull);
  movers.clear();
  mover_ents.clear();
  for (int e = 1; e < sv.num_edicts; e++) {
    sv.edicts[static_cast<size_t>(e)].free = true;
    sv.edicts[static_cast<size_t>(e)].modelindex = 0;
  }
  sv.num_edicts = sv.set.maxclients + 1;

  // The names and the frags.
  const int me = st.player;
  for (int i = 0; i < sv.set.maxclients; i++) {
    const bool in = !st.names[static_cast<size_t>(i)].empty();
    sv.clients[static_cast<size_t>(i)].active = in;
    sv.clients[static_cast<size_t>(i)].spectator = false;
    sh::WorldClient& w = s.world.clients[i];
    w.active = in;
    w.spectator = false;
    w.name = st.names[static_cast<size_t>(i)];
    w.numbers = {};
    const int frags = st.scores_told ? st.frags[static_cast<size_t>(i)]
                      : i == me      ? st.q2_stats[kStatFrags]
                                     : 0;
    w.numbers.frags = static_cast<float>(frags);
  }

  // The newest frame's entities, and with `baselines` the rest at their baselines.
  const int first = sv.set.maxclients + 1;
  if (!at_rest) {
    for (size_t n = static_cast<size_t>(first); n < st.entities.size(); n++) {
      const dc::DemoEntity& e = st.entities[n];
      if (!e.present || e.model == 0 || n >= sv.edicts.size()) continue;
      put(*this, static_cast<int>(n), e);
    }
  }
  if (baselines) {
    for (size_t n = static_cast<size_t>(first); n < d.baselines.size() && n < sv.edicts.size();
         n++) {
      const dc::DemoEntity& b = d.baselines[n];
      if (b.model == 0 || !sv.edicts[n].free) continue;
      put(*this, static_cast<int>(n), b);
    }
  }

  // The players of the newest frame; the client's own always.
  for (int i = 0; i < sv.set.maxclients && static_cast<size_t>(i) < st.players.size(); i++) {
    const dc::DemoEntity& p = st.players[static_cast<size_t>(i)];
    if (!p.present || !sv.clients[static_cast<size_t>(i)].active) continue;
    put(*this, i + 1, p);
    sh::Edict& x = sv.edicts[static_cast<size_t>(i) + 1];
    if (i == me) {
      x.health = static_cast<float>(st.stats[dc::kStatHealth]);
      x.v_angle = st.angles;
      x.angles = {st.angles.x / 3, st.angles.y, st.angles.z};
      x.velocity = st.q2_velocity;
    } else {
      x.health = p.solid != 0 ? 100.f : 0.f;
      x.v_angle = {p.angles.x * 3, p.angles.y, p.angles.z};
    }
  }

  moves.watch(s.sv, d.last_frame, me);

  // The client's own player, run ahead to now.
  if (me >= 0 && me < sv.set.maxclients && !sv.edicts[static_cast<size_t>(me) + 1].free) {
    sh::Edict& x = sv.edicts[static_cast<size_t>(me) + 1];
    const double dt = last_now < 0 ? 0 : std::max(0.0, c->now - last_now);
    last_now = c->now;
    sh::Vec3f drawn;
    if (predict && map != nullptr && q2_predict_step(ahead, *c, d, dt, drawn)) {
      x.origin = ahead.origin;
      x.velocity = ahead.velocity;
      x.waterlevel = ahead.water_level;
      x.flags = ahead.on_ground ? (x.flags | sh::kFlagOnGround) : (x.flags & ~sh::kFlagOnGround);
      x.absmin = x.origin + x.mins;
      x.absmax = x.origin + x.maxs;
      predicted++;
    }
    sh::PlayerNumbers& n = s.world.clients[me].numbers;
    n.health = static_cast<float>(st.stats[dc::kStatHealth]);
    n.armour = static_cast<float>(st.stats[dc::kStatArmour]);
    n.armour_type = n.armour > 0 ? armour_kind(st) : 0.f;
    n.weapon_model = st.stats[dc::kStatWeapon];
    const int held = q2_row_of_view_model(name_at(st.models, st.stats[dc::kStatWeapon]));
    n.held = held >= 0 && held < 31 ? int32_t(1) << held : 0;
    n.carried = n.held | 1;  // the blaster is never lost
    if (d.arsenal_told) {
      n.carried |= static_cast<int32_t>(d.arsenal_weapons[0] & 0x7fffffffu);
      for (int k = 1; k < sv2::kSqAmmoKinds; k++) n.stock[k - 1] = d.arsenal_ammo[k];
    } else if (!st.inventory.empty()) {
      // A stock server tells the weapons and the ammunition only in the inventory it sends on
      // `inven` (the squad's client asks every few seconds): counts by item number, the items
      // named by the server's item list.
      read_inventory(st, n);
    }
    if (held >= 0) {  // the frame's own count, newer than any arsenal
      const int a = static_cast<int>(sv2::kSqWeapons[held].ammo);
      if (a > 0) n.stock[a - 1] = static_cast<float>(st.stats[dc::kStatAmmo]);
    }
    using A = sv2::SqAmmo;
    const A shown[4] = {A::shells, A::bullets, A::rockets, A::cells};
    for (int k = 0; k < 4; k++) n.ammo[k] = n.stock[static_cast<int>(shown[k]) - 1];
    n.current_ammo = static_cast<float>(st.stats[dc::kStatAmmo]);
  }

  // Which side he was hit from since the last frame, by the kick his view took.
  hurt_from.clear();
  if (d.last_frame >= 0 && d.last_frame != blow_frame && me >= 0 && me < sv.set.maxclients) {
    blow_frame = d.last_frame;
    const dc::Q2View& view = d.views[static_cast<size_t>(d.last_frame & 15)];
    const auto degrees = [&](int k) { return static_cast<float>(view.kick[k]) * 0.25f; };
    const sh::Edict& x = sv.edicts[static_cast<size_t>(me) + 1];
    const auto left = static_cast<float>(st.stats[dc::kStatHealth] + st.stats[dc::kStatArmour]);
    sh::Vec3f from;
    if (blow.read(left, x.origin, x.velocity, st.angles.y, {degrees(0), degrees(1), degrees(2)},
                  from))
      hurt_from.push_back(from);
  }

  // The sounds the payloads started since the last update.
  sv.sound_count = 0;
  for (const dc::DemoSound& h : c->news.started) {
    if (sv.sound_count >= sh::kMaxSounds) break;
    sh::SoundEvent& se = sv.sounds[sv.sound_count++];
    se.ent = h.entity;
    se.channel = h.channel;
    se.sample = name_at(s.sounds, h.sound).c_str();
    se.volume = h.volume;
    se.attenuation = h.attenuation;
    se.placed = true;
    se.at = h.origin;
    if (h.entity >= sv.num_edicts && h.entity < static_cast<int>(sv.edicts.size()))
      sv.num_edicts = h.entity + 1;
  }

  s.world.entity_count = sv.num_edicts;
  for (int e = 0; e < sv.num_edicts; e++)
    show(s.world.entities[static_cast<size_t>(e)], sv.edicts[static_cast<size_t>(e)]);
  q2_read_ctf(st, ctf_bases, have_ctf_bases, ctf);
}

}  // namespace shooters_edge::net
