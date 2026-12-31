// ge:summary A standalone bot's world in Return to Castle Wolfenstein, off what its client got
// ge:keywords sebot-rtcw rtcw-mirror rtcw_told place-player place-thing send-to-job
// ge:skill bots net shooter
// ge:test tests/rtcw_sebot_test.cpp
#include "bot/rtcw/mirror.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>

#include "bot/rtcw/arsenal_rtcw.hpp"
#include "gen3/text.hpp"
#include "shooter/body_boxes.hpp"
#include "shooter/pmove.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_grounds.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"

namespace shooters_edge::net {

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
using Ground = RtcwAheadGame<RtcwRelease::kMulti>;

constexpr int32_t kTypeItem = 2;
constexpr sh::Vec3f kBodyLow{-gc::kRtcwBoxHalf, -gc::kRtcwBoxHalf, gc::kRtcwBoxLow};
constexpr sh::Vec3f kBodyHigh{gc::kRtcwBoxHalf, gc::kRtcwBoxHalf, gc::kRtcwBoxHigh};
constexpr sh::Vec3f kThing{15, 15, 15};

sh::Vec3f vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }
sh::Vec3f low_of(const br::Model& m) { return {m.mins[0], m.mins[1], m.mins[2]}; }
sh::Vec3f high_of(const br::Model& m) { return {m.maxs[0], m.maxs[1], m.maxs[2]}; }

int entry(std::vector<std::string>& names, std::string_view name) {
  const auto at = std::find(names.begin() + 1, names.end(), name);
  if (at != names.end()) return int(at - names.begin());
  names.emplace_back(name);
  return int(names.size()) - 1;
}

// `sh::Server::world_trace`: what a shot would meet, its pool row told (0 the map, -1 nothing).
sh::HullTrace shot_through(const void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                           sh::Vec3f end) {
  const auto& m = *static_cast<const RtcwClientMirror*>(ctx);
  sh::HullTrace out;
  if (m.solids.map.sweep == nullptr) return out;
  const auto hit = ge::gen3::solids_trace<Ground>(m.solids, start, mins, maxs, end,
                                                  gc::kRtcwEntityNone, gc::kRtcwMaskSolid);
  out.fraction = hit.fraction;
  out.allsolid = hit.all_solid;
  out.startsolid = hit.start_solid;
  out.inopen = !hit.all_solid;
  out.endpos = hit.all_solid ? start : hit.end;
  out.plane.normal = hit.normal;
  out.plane.dist = sh::dot(hit.normal, hit.end);
  out.plane.type = sh::plane_type(hit.normal);
  switch (hit.entity) {
    case gc::kRtcwEntityWorld:
      out.ent = 0;
      break;
    case gc::kRtcwEntityNone:
      out.ent = -1;
      break;
    default:
      out.ent = hit.entity + 1;
  }
  return out;
}

sh::WorldShot flying(int32_t weapon) {
  switch (weapon) {
    case gc::kRtcwMpWeaponPanzerfaust:
    case gc::kRtcwMpWeaponRocketLauncher:
      return sh::WorldShot::rocket;
    case gc::kRtcwMpWeaponGrenadeLauncher:
    case gc::kRtcwMpWeaponGrenadePineapple:
    case gc::kRtcwMpWeaponArty:
      return sh::WorldShot::grenade;
    default:  // smoke hurts nobody, and dynamite burns too long to jump from
      return sh::WorldShot::none;
  }
}

// What a row of the pool shows.
struct Shown {
  int model = 0;
  sh::Vec3f mins, maxs;
  sh::WorldShot shot = sh::WorldShot::none;
  float health = 0;
  float flags = 0;
};

struct Filling {
  RtcwClientMirror& m;
  int32_t now;
  std::vector<sh::WorldShot> shots{};

  sh::Edict* row(int32_t number, const Shown& s, sh::Vec3f origin, sh::Vec3f velocity) {
    sh::Server& sv = m.s.sv;
    const int n = number + 1;
    if (n < 1 || n >= int(sv.edicts.size())) return nullptr;
    sh::Edict& x = sv.edicts[size_t(n)];
    x.free = false;
    x.solid = sh::kSolidNot;
    x.origin = origin;
    x.velocity = velocity;
    x.angles = {};
    x.modelindex = decltype(x.modelindex)(s.model);
    x.health = s.health;
    x.flags = decltype(x.flags)(s.flags);
    x.mins = s.mins;
    x.maxs = s.maxs;
    x.size = s.maxs - s.mins;
    x.absmin = origin + s.mins;
    x.absmax = origin + s.maxs;
    shots[size_t(n)] = s.shot;
    sv.num_edicts = std::max(sv.num_edicts, n + 1);
    return &x;
  }

  sh::Vec3f place(const gc::RtcwEntityState& e) const {
    float at[3];
    server::rtcw_path_at(e.pos, now, at);
    return vec(at);
  }

  void player(const gc::RtcwEntityState& e) {
    const bool dead = (e.flags & gc::kRtcwFlagDead) != 0;
    const bool gone = (e.flags & gc::kRtcwFlagNoDraw) != 0;
    const bool stands = e.ground_entity != gc::kRtcwEntityNone;
    sh::Edict* x = row(e.number,
                       {.model = gone ? 0 : m.body_model,
                        .mins = kBodyLow,
                        .maxs = kBodyHigh,
                        .health = dead ? 0.f : 100.f,
                        .flags = stands ? float(sh::kFlagOnGround) : 0.f},
                       place(e), server::rtcw_path_rate_at(e.pos, now));
    if (x == nullptr) return;
    x->v_angle = vec(e.apos.base);
    x->angles.y = x->v_angle.y;
  }

  // What entity `e` is to a fighter, nothing when it is nothing to him.
  std::optional<Shown> thing(const gc::RtcwEntityState& e) const {
    if (e.type == kTypeItem) {
      const bool lies = (e.flags & gc::kRtcwFlagNoDraw) == 0 && e.model > 0 &&
                        size_t(e.model) < m.thing_models.size();
      if (!lies) return std::nullopt;
      return Shown{.model = m.thing_models[size_t(e.model)], .mins = kThing * -1, .maxs = kThing};
    }
    if (e.type == server::kRtcwTypeMissile) {
      const sh::WorldShot shot = flying(e.weapon);
      if (shot == sh::WorldShot::none) return std::nullopt;
      return Shown{.model = shot == sh::WorldShot::rocket ? m.rocket_model : m.grenade_model,
                   .mins = {},
                   .maxs = {},
                   .shot = shot};
    }
    const bool part = e.solid == server::kRtcwSolidBrushModel && e.type != client::kRtcwTypeGround;
    if (!part || e.model < 1 || size_t(e.model) >= m.map->models.size()) return std::nullopt;
    const br::Model& shape = m.map->models[size_t(e.model)];
    return Shown{.model = e.model + 1, .mins = low_of(shape), .maxs = high_of(shape)};
  }

  void other(const gc::RtcwEntityState& e, int32_t number) {
    const std::optional<Shown> shown = thing(e);
    if (!shown) return;
    sh::Edict* x = row(number, *shown, place(e), server::rtcw_path_rate_at(e.pos, now));
    float turned[3];
    server::rtcw_path_at(e.apos, now, turned);
    if (x != nullptr) x->angles = vec(turned);
  }
};

// The bot's own numbers, its guns by the job they do.
sh::PlayerNumbers own_numbers(const gc::RtcwPlayerState& ps, const gc::RtcwMoveRules& rules) {
  sh::PlayerNumbers n{};
  n.health = float(std::max(ps.stats[gc::kRtcwStatHealth], 0));
  n.armour = float(ps.stats[gc::kRtcwStatArmor]);
  n.view_z = float(ps.view_height);
  n.frags = float(ps.persistant[0]);
  for (const bots::RtcwBotGun& gun : bots::rtcw_bot_guns()) {
    const int32_t weapon = bots::rtcw_gun_for(ps, gun.number);
    if (weapon == 0) continue;
    n.carried |= int32_t{1} << gun.number;
    n.stock[gun.number - 1] = float(bots::rtcw_bot_rounds(ps, weapon, rules.soldier_charge_ms));
  }
  // With a tool in its hand it is as good as armed with what it takes out next.
  int job = bots::rtcw_job_of(ps.weapon);
  if (job == 0) job = 1;
  n.held = int32_t{1} << job;
  n.weapon = float(n.held);
  n.current_ammo = float(n.stock[job - 1]);
  return n;
}

}  // namespace

RtcwTold rtcw_told(const std::vector<std::string>& texts) {
  const std::string& info = texts[size_t(ge::gen3::kCsServerInfo)];
  const std::string& system = texts[size_t(ge::gen3::kCsSystemInfo)];
  const auto number = [](const std::string& from, const char* key, int32_t unsaid) {
    const std::string value = ge::gen3::info_get(from, key);
    return value.empty() ? unsaid : ge::gen3::read_int(value);
  };
  RtcwTold t;
  t.rules.game_type = number(info, "g_gametype", gc::kRtcwGameObjective);
  t.rules.soldier_charge_ms = number(info, "g_soldierChargeTime", 20000);
  t.rules.medic_charge_ms = number(info, "g_medicChargeTime", 45000);
  t.rules.engineer_charge_ms = number(info, "g_engineerChargeTime", 30000);
  t.rules.lieutenant_charge_ms = number(info, "g_LTChargeTime", 40000);
  const int32_t play = number(info, "dmflags", 0);
  t.silent = (play & server::kRtcwPlaySilent) != 0;
  t.no_clips = (play & server::kRtcwPlayNoClips) != 0;
  if (number(system, "pmove_fixed", 0) != 0)
    t.fixed_ms = std::clamp(number(system, "pmove_msec", 8), 8, 33);
  t.worn = gc::rtcw_worn(ge::gen3::info_get(system, "sv_wear"), RtcwRelease::kMulti);
  t.physics = gc::rtcw_worn_move(ge::gen3::info_get(system, "sv_physics"));
  t.body = sh::body_boxes(ge::gen3::info_get(system, "sv_body"));
  return t;
}

bool RtcwClientMirror::start(const SquadMap& sm, std::string& error) {
  if (!sm.spec.brushes || sm.spec.brushes->family != br::Family::v46) {
    error = "the map the server plays (" + sm.name +
            ") is not one of Return to Castle Wolfenstein's; next: check --basedir";
    return false;
  }
  map = sm.spec.brushes.get();
  tracer = std::make_shared<br::BrushTracer>(*map, br::TraceRules::q3);
  if (seat != nullptr) seat->level = tracer;
  solids = {};
  static_cast<ge::gen3::Collide<server::RtcwTrace>&>(solids.map) =
      server::rtcw_brush_collide(*tracer);

  std::vector<std::string>& names = s.models;
  names = {"", "maps/" + sm.name + ".bsp"};
  for (size_t part = 1; part < map->models.size(); ++part)
    names.push_back("*" + std::to_string(part));
  const size_t parts = names.size();
  thing_models.clear();
  for (const gc::RtcwSpItem& item : gc::rtcw_mp_items())
    thing_models.push_back(item.models[0].empty() ? 0 : entry(names, item.models[0]));
  body_model = entry(names, "models/players/multi/body.mds");
  rocket_model = entry(names, "models/ammo/rocket/rocket.mdc");
  grenade_model = entry(names, "models/ammo/grenade1.mdc");
  s.sounds = {""};
  s.map_name = s.world.map_name = sm.name;
  s.world.models = names;
  s.world.sounds = s.sounds;

  std::vector<sh::BrushModel> shapes(names.size() - 1);
  for (size_t n = 0; n + 1 < parts; ++n) {
    shapes[n].mins = low_of(map->models[n]);
    shapes[n].maxs = high_of(map->models[n]);
  }
  sh::ServerSettings set;
  const int32_t room = ge::gen3::read_int(ge::gen3::info_get(
      end->stream.game.strings[size_t(ge::gen3::kCsServerInfo)], "sv_maxclients"));
  set.maxclients = room > 0 ? std::min(room, int32_t(sh::kMaxClients)) : sh::kMaxClients;
  set.max_edicts = sh::kMaxEdicts;
  set.move.maxspeed = float(gc::kRtcwDefaultSpeed) * gc::kRtcwRunSpeedScale;
  sh::create_server(s.sv, set, shapes, sh::Program{});
  ground = sh::brushes_solid(*tracer, 0, {}, low_of(map->models[0]), high_of(map->models[0]));
  s.sv.brushes = &ground;
  s.sv.world_ctx = this;
  s.sv.world_trace = &shot_through;
  s.world.max_clients = set.maxclients;
  s.world.entities.assign(s.sv.edicts.size(), {});
  ctf = {};
  ahead = {};
  ahead.solids = &solids;
  ahead.tracer = tracer.get();
  ahead.items = false;
  before = -1;
  learned = false;
  return true;
}

// The brain sent to the job's place (the header's THE JOB).
static void send_to_job(const RtcwJob& job, int32_t slot, sh::Vec3f from,
                        ge::shooterbots::CtfView& view) {
  constexpr float kPost = 350;
  const bool post = job.kind == RtcwJobKind::guard || job.kind == RtcwJobKind::press;
  view.on = job.kind != RtcwJobKind::none && (!post || sh::length(job.at - from) > kPost);
  if (!view.on) return;
  view.ours = {};
  view.ours.base = view.ours.at = job.at;
  view.ours.at_known = true;
  view.theirs = view.ours;
  view.theirs.at = from;
  view.theirs.state = ge::shooterbots::CtfFlagState::carried;
  view.theirs.carrier = slot + 1;
}

void RtcwClientMirror::update() {
  ++updates;
  const auto& stream = end->stream;
  const auto& snap = stream.newest;
  sh::Server& sv = s.sv;
  const int32_t now = seat->server_time;
  sv.time = s.world.time = double(now) * 0.001;
  for (sh::Edict& x : sv.edicts) {
    x.free = true;
    x.modelindex = 0;
  }
  sv.num_edicts = sv.set.maxclients + 1;
  sv.sound_count = 0;
  if (!snap.valid && !at_rest) return;

  const int32_t me = stream.has_game ? stream.game.client : -1;
  for (int i = 0; i < sv.set.maxclients; ++i) {
    const std::string& text = stream.game.strings[size_t(kRtcwMatchPlayers) + size_t(i)];
    sh::WorldClient& c = s.world.clients[i];
    c.numbers = {};
    c.numbers.frags = float(seat->scores[size_t(i)]);
    c.active = !text.empty();
    c.spectator =
        c.active && ge::gen3::read_int(ge::gen3::info_get(text, "t")) == kRtcwSideWatching;
    sv.clients[size_t(i)].active = c.active;
    sv.clients[size_t(i)].spectator = c.spectator;
  }

  Filling fill{*this, now};
  fill.shots.assign(sv.edicts.size(), sh::WorldShot::none);
  for (int i = 0; !at_rest && i < snap.entity_count; ++i) {
    const gc::RtcwEntityState& e = stream.entity(snap, i);
    if (e.type != gc::kRtcwTypePlayer)
      fill.other(e, e.number);
    else if (e.number < sv.set.maxclients && s.world.clients[e.number].active)
      fill.player(e);
  }
  for (size_t n = kRtcwMaxClients; baselines && n < stream.game.baselines.size(); ++n)
    if (n + 1 < sv.edicts.size() && sv.edicts[n + 1].free)
      fill.other(stream.game.baselines[n], int32_t(n));

  if (snap.valid && !at_rest && me >= 0 && me < sv.set.maxclients) {
    const RtcwTold& told = seat->told;
    ahead.rules = told.rules;
    ahead.silent = told.silent;
    ahead.no_clips = told.no_clips;
    ahead.fixed_ms = told.fixed_ms;
    ahead.worn = told.worn;
    ahead.physics = told.physics;
    ahead.body = told.body;
    sh::Vec3f drawn;
    const double gone = before < 0 ? 0 : std::max(0.0, sv.time - before);
    before = sv.time;
    if (rtcw_ahead_step(ahead, *end, gone, drawn) && ahead.predicted) {
      seat->me = ahead.state;
      ++ran_ahead;
    } else {
      seat->me = snap.player;
      ge::gen3::solids_from<Ground>(stream, snap, me, solids.solids);
      for (int i = 0; i < snap.entity_count; ++i)
        if (const auto& e = stream.entity(snap, i); e.type == client::kRtcwTypeGround)
          std::erase_if(solids.solids, [&](const auto& x) { return x.number == e.number; });
    }
    const gc::RtcwPlayerState& ps = seat->me;
    const bool plays = rtcw_plays(ps);
    const bool stands = ps.ground_entity != gc::kRtcwEntityNone;
    sh::Edict& x = *fill.row(me,
                             {.model = plays ? body_model : 0,
                              .mins = kBodyLow,
                              .maxs = kBodyHigh,
                              .health = plays ? float(ps.stats[gc::kRtcwStatHealth]) : 0,
                              .flags = stands ? float(sh::kFlagOnGround) : 0.f},
                             vec(ps.origin), vec(ps.velocity));
    x.v_angle = vec(ps.view_angles);
    x.angles.y = x.v_angle.y;
    x.view_ofs = {0, 0, float(ps.view_height)};
    s.world.clients[me].active = sv.clients[size_t(me)].active = true;
    s.world.clients[me].numbers = own_numbers(ps, told.rules);
    if (!plays) s.world.clients[me].numbers.health = 0;

    if (!baselines) {
      if (!learned) rtcw_work_learn(seat->work, *map, *tracer);
      learned = true;
      rtcw_work_choose(seat->work, {.end = end, .me = &seat->me, .rules = &told.rules, .now = now});
      send_to_job(seat->work.job, me, x.origin, ctf);
    }
  }

  s.world.entity_count = sv.num_edicts;
  for (size_t n = 0; n < size_t(sv.num_edicts); ++n) {
    const sh::Edict& x = sv.edicts[n];
    sh::WorldEntity& w = s.world.entities[n];
    w = {};
    w.free = x.free;
    w.modelindex = x.modelindex;
    w.shot = fill.shots[n];
    w.health = x.health;
    w.flags = x.flags;
    w.waterlevel = x.waterlevel;
    w.origin = x.origin;
    w.velocity = x.velocity;
    w.angles = x.angles;
    w.view_angles = x.v_angle;
    w.mins = x.mins;
    w.maxs = x.maxs;
    w.absmin = x.absmin;
    w.absmax = x.absmax;
  }
}

}  // namespace shooters_edge::net
