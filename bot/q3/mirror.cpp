// ge:summary A fighter's world rebuilt from what its Quake III Arena client was sent
// ge:keywords q3-mirror put_q3 pool-trace item-models numbers-of view-height
// ge:skill bots net shooter
#include "bot/q3/mirror.hpp"

#include "bot/brain/blow_look.hpp"
#include "bot/q3/ctf_q3.hpp"

#include <algorithm>
#include <cstdlib>
#include <span>

#include "shooter/entity.hpp"
#include "shooter/pmove.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_config_strings.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_entity.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"

namespace shooters_edge::net {

namespace {

namespace gc = ge::classic;

// The game's player box.
constexpr sh::Vec3f kQ3PlayerMins{-15, -15, -24}, kQ3PlayerMaxs{15, 15, 32};
// An item's box on the game's own server.
constexpr sh::Vec3f kQ3ItemMins{-15, -15, -15}, kQ3ItemMaxs{15, 15, 15};

// The map and its doors and lifts as a shot meets them (`sh::Server::world_trace`): the hit as its
// pool row (0 the map) or -1.
sh::HullTrace pool_trace(const void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                         sh::Vec3f end) {
  const auto& m = *static_cast<const Q3ClientMirror*>(ctx);
  sh::HullTrace tr;
  if (m.world.trace == nullptr) return tr;
  const gc::Q3Trace t =
      m.world.trace(m.world.ctx, start, mins, maxs, end, gc::kQ3EntityNone, gc::kQ3MaskSolid);
  tr.allsolid = t.all_solid;
  tr.startsolid = t.start_solid;
  tr.inopen = !t.all_solid;
  tr.fraction = t.fraction;
  tr.endpos = t.all_solid ? start : t.end;
  tr.plane.normal = t.normal;
  tr.plane.dist = t.normal.x * t.end.x + t.normal.y * t.end.y + t.normal.z * t.end.z;
  tr.plane.type = sh::plane_type(t.normal);
  tr.ent = t.entity == gc::kQ3EntityWorld ? 0 : t.entity == gc::kQ3EntityNone ? -1 : t.entity + 1;
  return tr;
}

int index_of(std::vector<std::string>& list, std::string_view name) {
  for (size_t i = 1; i < list.size(); i++)
    if (list[i] == name) return static_cast<int>(i);
  list.emplace_back(name);
  return static_cast<int>(list.size()) - 1;
}

sh::WorldShot shot_of(int32_t weapon) {
  switch (weapon) {
    case gc::kQ3RocketLauncher:
      return sh::WorldShot::rocket;
    case gc::kQ3GrenadeLauncher:
      return sh::WorldShot::grenade;
    case gc::kQ3PlasmaGun:
      return sh::WorldShot::bolt;
    case gc::kQ3Bfg:
      return sh::WorldShot::ball;
    default:
      return sh::WorldShot::none;
  }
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
  w.shot = sh::WorldShot::none;
  w.turns = false;
}

// Entity `e` of a snapshot taken at `at_ms` into its pool row (the entity's number and one).
// False for one the fighter has no use for.
bool put(Q3ClientMirror& m, const gc::Q3EntityState& e, int32_t at_ms, sh::WorldShot& shot) {
  sh::Server& sv = m.s.sv;
  const int row = e.number + 1;
  if (row <= 0 || row >= static_cast<int>(sv.edicts.size())) return false;
  sh::Edict& x = sv.edicts[static_cast<size_t>(row)];
  int model = 0;
  sh::Vec3f mins{}, maxs{};
  shot = sh::WorldShot::none;
  if (e.type == gc::kQ3KindItem) {
    if ((e.flags & gc::kQ3EfNoDraw) != 0 || e.model <= 0 ||
        static_cast<size_t>(e.model) >= m.item_models.size())
      return false;
    model = m.item_models[static_cast<size_t>(e.model)];
    mins = kQ3ItemMins;
    maxs = kQ3ItemMaxs;
  } else if (e.type == gc::kQ3KindMissile) {
    shot = shot_of(e.weapon);
    if (shot == sh::WorldShot::none) return false;
    model = shot == sh::WorldShot::rocket    ? m.rocket_model
            : shot == sh::WorldShot::grenade ? m.grenade_model
                                             : 0;
  } else if (e.type == gc::kQ3KindMover && e.solid == server::kQ3SolidBrushModel &&
             m.map != nullptr && e.model > 0 &&
             static_cast<size_t>(e.model) < m.map->models.size()) {
    model = e.model + 1;  // inline model N is the list's N + 1th (the map is the first)
    const ge::bsp::Model& bm = m.map->models[static_cast<size_t>(e.model)];
    mins = {bm.mins[0], bm.mins[1], bm.mins[2]};
    maxs = {bm.maxs[0], bm.maxs[1], bm.maxs[2]};
  } else {
    return false;
  }
  x.free = false;
  x.origin = gc::q3_at(e.pos, at_ms);
  x.velocity = gc::q3_rate_at(e.pos, at_ms);
  x.angles = gc::q3_at(e.apos, at_ms);
  x.modelindex = model;
  x.health = 0;
  x.flags = 0;
  x.solid = sh::kSolidNot;
  x.mins = mins;
  x.maxs = maxs;
  x.size = maxs - mins;
  x.absmin = x.origin + mins;
  x.absmax = x.origin + maxs;
  if (row >= sv.num_edicts) sv.num_edicts = row + 1;
  return true;
}

// The player of snapshot entity `e` into his slot's row.
void put_player(Q3ClientMirror& m, const gc::Q3EntityState& e, int32_t at_ms) {
  sh::Server& sv = m.s.sv;
  const int row = e.number + 1;
  sh::Edict& x = sv.edicts[static_cast<size_t>(row)];
  const bool dead = (e.flags & gc::kQ3EfDead) != 0;
  x.free = false;
  x.origin = gc::q3_at(e.pos, at_ms);
  x.velocity = gc::q3_rate_at(e.pos, at_ms);
  x.v_angle = gc::q3_vec(e.apos.base);
  x.angles = {0, x.v_angle.y, 0};
  x.modelindex = (e.flags & gc::kQ3EfNoDraw) != 0 ? 0 : m.player_model;
  x.health = dead ? 0.f : 100.f;
  x.flags = e.ground_entity != gc::kQ3EntityNone ? sh::kFlagOnGround : 0;
  x.solid = sh::kSolidNot;
  x.mins = kQ3PlayerMins;
  x.maxs = kQ3PlayerMaxs;
  x.size = x.maxs - x.mins;
  x.absmin = x.origin + x.mins;
  x.absmax = x.origin + x.maxs;
  if (row >= sv.num_edicts) sv.num_edicts = row + 1;
}

// The client's own numbers off its player state, as the game's server fills them for its bots.
void numbers_of(const gc::Q3PlayerState& ps, sh::PlayerNumbers& n) {
  n = {};
  n.health = static_cast<float>(ps.stats[gc::kQ3StatHealth]);
  n.armour = static_cast<float>(ps.stats[gc::kQ3StatArmor]);
  n.armour_type = 0.66f;
  const int shown[4] = {gc::kQ3Shotgun, gc::kQ3Machinegun, gc::kQ3RocketLauncher, gc::kQ3PlasmaGun};
  for (int k = 0; k < 4; ++k) n.ammo[k] = static_cast<float>(ps.ammo[shown[k]]);
  n.current_ammo = static_cast<float>(ps.ammo[ps.weapon]);
  n.held = int32_t{1} << ps.weapon;
  n.carried = ps.stats[gc::kQ3StatWeapons];
  n.weapon = static_cast<float>(n.held);
  for (int k = 1; k < gc::kQ3WeaponCount; ++k) n.stock[k - 1] = static_cast<float>(ps.ammo[k]);
  n.frags = static_cast<float>(ps.persistant[gc::kQ3PersScore]);
  n.view_z = static_cast<float>(ps.view_height);
}

}  // namespace

bool Q3ClientMirror::start(const SquadMap& sm, std::string& error) {
  const Q3ServerStream& st = c->stream;
  if (!sm.spec.brushes || sm.spec.brushes->family != ge::bsp::Family::v46) {
    error = "the map the server named (" + sm.name + ") is not a Quake III Arena map";
    return false;
  }
  map = sm.spec.brushes.get();
  tracer = std::make_unique<ge::bsp::BrushTracer>(*map, ge::bsp::TraceRules::q3);
  solids = Q3SolidWorld{};
  solids.map = server::q3_brush_collide(*tracer);
  world = solids.world();

  // The lists: no model, the map, its inline models, the items', a player's, the shots'.
  s.models.assign(1, "");
  s.models.push_back("maps/" + sm.name + ".bsp");
  for (size_t i = 1; i < map->models.size(); ++i) s.models.push_back("*" + std::to_string(i));
  const std::span<const gc::Q3Item> items = gc::q3_items();
  item_models.assign(items.size(), 0);
  for (size_t i = 1; i < items.size(); ++i)
    if (!items[i].models[0].empty()) item_models[i] = index_of(s.models, items[i].models[0]);
  player_model = index_of(s.models, "models/players/sarge/lower.md3");
  rocket_model = index_of(s.models, "models/ammo/rocket/rocket.md3");
  grenade_model = index_of(s.models, "models/ammo/grenade1.md3");
  s.sounds.assign(1, "");
  s.map_name = sm.name;
  s.world.map_name = sm.name;
  s.world.models = s.models;
  s.world.sounds = s.sounds;

  // The brush models by the list's index: their bounds alone (the map is traced through its
  // brushes, never hulls).
  std::vector<sh::BrushModel> by_index;
  for (size_t i = 1; i < s.models.size(); i++) {
    sh::BrushModel b;
    const size_t k = i - 1;  // the map is model 0, then its inline models
    if (k < map->models.size()) {
      const ge::bsp::Model& bm = map->models[k];
      b.mins = {bm.mins[0], bm.mins[1], bm.mins[2]};
      b.maxs = {bm.maxs[0], bm.maxs[1], bm.maxs[2]};
    }
    by_index.push_back(b);
  }
  sh::ServerSettings set;
  const std::string& info = st.game.strings[kQ3CsServerInfo];
  int most = sh::kMaxClients;
  if (const size_t at = info.find("\\sv_maxclients\\"); at != std::string::npos)
    most = std::atoi(info.c_str() + at + 15);
  set.maxclients = std::clamp(most, 1, sh::kMaxClients);
  set.max_edicts = sh::kMaxEdicts;
  set.move.maxspeed = static_cast<float>(gc::kQ3DefaultSpeed);
  set.move.friction = gc::kQ3Friction;
  sh::create_server(s.sv, set, by_index, sh::Program{});
  const ge::bsp::Model& w = map->models[0];
  world_solid = sh::brushes_solid(*tracer, 0, {}, {w.mins[0], w.mins[1], w.mins[2]},
                                  {w.maxs[0], w.maxs[1], w.maxs[2]});
  s.sv.brushes = &world_solid;
  s.sv.world_ctx = this;
  s.sv.world_trace = &pool_trace;
  s.world.max_clients = set.maxclients;
  s.world.entities.assign(s.sv.edicts.size(), sh::WorldEntity{});

  have_ctf_bases = q3_ctf_bases(*map, ctf_bases);
  ctf = {};
  ahead = Q3Predict{};
  ahead.solids = &solids;
  ahead.world = world;
  ahead.items = false;  // the bot reads what the server says it took
  solids_of = -1;
  last_now = -1;
  return true;
}

void Q3ClientMirror::update() {
  const Q3ServerStream& st = c->stream;
  const Q3Snapshot& snap = st.newest;
  sh::Server& sv = s.sv;
  updates++;
  const int32_t now_ms = server_time != nullptr ? *server_time : snap.server_time;
  const double now = static_cast<double>(now_ms) * 0.001;
  sv.time = now;
  s.world.time = now;
  for (int e = 1; e < sv.num_edicts; e++) {
    sv.edicts[static_cast<size_t>(e)].free = true;
    sv.edicts[static_cast<size_t>(e)].modelindex = 0;
  }
  sv.num_edicts = sv.set.maxclients + 1;
  if (!snap.valid && !at_rest) return;

  // The names and the frags.
  const int me = st.has_game ? st.game.client : -1;
  for (int i = 0; i < sv.set.maxclients; i++) {
    const std::string& p =
        st.game.strings[static_cast<size_t>(server::kQ3CsPlayers) + static_cast<size_t>(i)];
    const bool in = !p.empty();
    sv.clients[static_cast<size_t>(i)].active = in;
    sh::WorldClient& w = s.world.clients[i];
    w.active = in;
    const size_t t = p.find("\\t\\");
    w.spectator = t != std::string::npos && std::atoi(p.c_str() + t + 3) == gc::kQ3TeamSpectator;
    sv.clients[static_cast<size_t>(i)].spectator = w.spectator;
    w.numbers = {};
    const int32_t told = scores != nullptr ? (*scores)[static_cast<size_t>(i)] : 0;
    w.numbers.frags = static_cast<float>(i == me ? snap.player.persistant[gc::kQ3PersScore] : told);
  }

  // The newest snapshot's entities, and with `baselines` the level's baselines for the rest.
  std::vector<sh::WorldShot> shots(sv.edicts.size(), sh::WorldShot::none);
  if (!at_rest && snap.valid) {
    for (int i = 0; i < snap.entity_count; i++) {
      const gc::Q3EntityState& e = st.entity(snap, i);
      if (e.type == gc::kQ3KindPlayer && e.number < sv.set.maxclients) {
        if (sv.clients[static_cast<size_t>(e.number)].active) put_player(*this, e, now_ms);
        continue;
      }
      sh::WorldShot shot;
      if (put(*this, e, now_ms, shot)) shots[static_cast<size_t>(e.number) + 1] = shot;
    }
  }
  if (baselines) {
    for (size_t n = static_cast<size_t>(sv.set.maxclients); n < st.game.baselines.size(); n++) {
      const gc::Q3EntityState& b = st.game.baselines[n];
      if (b.type == gc::kQ3KindPlayer || n + 1 >= sv.edicts.size() || !sv.edicts[n + 1].free)
        continue;
      sh::WorldShot shot;
      gc::Q3EntityState at = b;
      at.number = static_cast<int32_t>(n);
      put(*this, at, now_ms, shot);
    }
  }

  // The client's own player, run ahead to now.
  if (snap.valid && me >= 0 && me < sv.set.maxclients) {
    const gc::Q3PlayerState seen = q3_player_of(st);
    const gc::Q3PlayerState* ps = &seen;
    const double dt = last_now < 0 ? 0 : std::max(0.0, now - last_now);
    last_now = now;
    sh::Vec3f drawn;
    if (predict && map != nullptr && q3_predict_step(ahead, *c, dt, drawn) && ahead.predicted) {
      ps = &ahead.state;
      predicted++;
    } else if (solids_of != snap.message) {
      q3_solids_from(st, snap, me, solids.solids);
    }
    solids_of = snap.message;
    const bool watching = ps->stats[gc::kQ3StatHealth] <= 0 && ps->move_type != 0;
    sh::Edict& x = sv.edicts[static_cast<size_t>(me) + 1];
    x.free = false;
    x.origin = gc::q3_vec(ps->origin);
    x.velocity = gc::q3_vec(ps->velocity);
    x.v_angle = gc::q3_vec(ps->view_angles);
    x.angles = {0, x.v_angle.y, 0};
    x.flags = ps->ground_entity != gc::kQ3EntityNone ? sh::kFlagOnGround : 0;
    x.health = static_cast<float>(ps->stats[gc::kQ3StatHealth]);
    x.modelindex = watching ? 0 : player_model;
    x.solid = sh::kSolidNot;
    x.mins = kQ3PlayerMins;
    x.maxs = kQ3PlayerMaxs;
    x.size = x.maxs - x.mins;
    x.absmin = x.origin + x.mins;
    x.absmax = x.origin + x.maxs;
    x.view_ofs = {0, 0, static_cast<float>(ps->view_height)};
    if (me + 1 >= sv.num_edicts) sv.num_edicts = me + 2;
    numbers_of(*ps, s.world.clients[me].numbers);
    // Which side he was hit from since the last snapshot: told as the way the blow went.
    hurt_from.clear();
    if (seen.damage_event != blow_event) {
      const bool first = blow_event < 0;
      blow_event = seen.damage_event;
      constexpr int32_t kNoWay = 255;  // both bytes: the world's own harm
      if (!first && (seen.damage_yaw != kNoWay || seen.damage_pitch != kNoWay)) {
        const auto degrees = [](int32_t byte) { return static_cast<float>(byte) * (360.0f / 256); };
        const sh::Vec3f went =
            sh::angle_vectors({degrees(seen.damage_pitch), degrees(seen.damage_yaw), 0}).forward;
        hurt_from.push_back(ge::shooterbots::blow_spot(x.origin, went * -1.0f));
      }
    }
    sv.clients[static_cast<size_t>(me)].active = true;
    s.world.clients[me].active = true;
  }

  sv.sound_count = 0;
  s.world.entity_count = sv.num_edicts;
  for (int e = 0; e < sv.num_edicts; e++) {
    sh::WorldEntity& w = s.world.entities[static_cast<size_t>(e)];
    show(w, sv.edicts[static_cast<size_t>(e)]);
    w.shot = shots[static_cast<size_t>(e)];
  }
  q3_read_ctf(st, now_ms, ctf_bases, have_ctf_bases, ctf);
}

}  // namespace shooters_edge::net
