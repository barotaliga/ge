// The deathmatch of fighters (fight_run.hpp): the mod server over the arena with the baseline mod,
// the nav graph off its world and movers, and a fighter in each client slot.
//
// voice: agent (a lab's harness: its errors land in the lab's report; docs/architecture.md § Player
// text).
//
// ge:summary The deathmatch of fighters: run_fight on the baseline mod over the arena
// ge:keywords run_fight fight-run deathmatch fighters packets digest deaths
// ge:skill shooter bots
// ge:test tests/shooters_edge_fight_test.cpp
#include "bot/q1/runs/q1_fight_run.hpp"
#include "shooters_edge/games/q1/bots/q1_arsenal.hpp"

#include <cstring>

#include "bot/runs/pilot_run.hpp"
#include "shooterbots/nav.hpp"
#include "shooters_edge/games/q1/server/commands.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/server/baseline_mod.hpp"

namespace sb = ge::shooterbots;

namespace shooters_edge::bots {

namespace {

constexpr double kHz = 1000.0 / kPilotMsec;
constexpr float kPlatRise = 96, kPlatSpeed = 64;  // the arena's plat in the baseline mod's text

uint64_t fold(uint64_t h, uint32_t w) { return (h ^ w) * 1099511628211ull; }

uint64_t fold_f(uint64_t h, float f) {
  uint32_t b;
  std::memcpy(&b, &f, 4);
  return fold(h, b);
}

uint64_t frame_digest(const server::QcServer& s, int players) {
  uint64_t h = 1469598103934665603ull;
  uint64_t t;
  std::memcpy(&t, &s.sv.time, 8);
  h = fold(h, static_cast<uint32_t>(t));
  h = fold(h, static_cast<uint32_t>(t >> 32));
  for (int e = 1; e <= players; e++) {
    const server::WorldEntity& d = s.world.entities[static_cast<size_t>(e)];
    h = fold_f(fold_f(fold_f(h, d.origin.x), d.origin.y), d.origin.z);
    h = fold_f(fold_f(h, d.view_angles.x), d.view_angles.y);
    h = fold_f(h, d.health);
  }
  return h;
}

// The entity on inline model `name` ("*1"), or -1.
int entity_on(const server::QcServer& s, const char* name) {
  for (int e = 1; e < s.sv.num_edicts; e++) {
    const server::WorldEntity& d = s.world.entities[static_cast<size_t>(e)];
    if (d.free || d.modelindex <= 0 || d.modelindex >= static_cast<int>(s.models.size())) continue;
    if (s.models[static_cast<size_t>(d.modelindex)] == name) return e;
  }
  return -1;
}

}  // namespace

FightReport run_fight(const FightOptions& opt) {
  FightReport r;
  const int n = static_cast<int>(opt.skills.size());
  if (n < 1 || n > sh::kMaxClients) {
    r.error = "run_fight: 1..32 fighters; next: pass fewer skills";
    return r;
  }
  ge::quakec::Progs progs;
  if (!server::baseline_mod(progs, r.error)) return r;
  server::QcServerOptions so;
  so.seed = opt.seed;
  so.loop.max_edicts = 1024;
  std::unique_ptr<server::QcServer> sp = server::make_qc_server(progs, so, r.error);
  if (!sp) return r;
  server::QcServer& s = *sp;
  server::server_command(s, "deathmatch 1");
  server::MapSpec map;
  map.name = "arena";
  map.models = server::arena_models(true);
  map.entities = server::kBaselineArenaEntities;
  if (!server::load_map(s, map, r.error)) {
    r.error += "; next: run tests/shooters_edge_baseline_mod_test.cpp";
    return r;
  }

  // The nav graph off the world, the door and the plat its movers.
  sh::MoveWorld world;
  sb::map_world(map.models[0], world);
  const int door = entity_on(s, "*1"), plat = entity_on(s, "*2");
  if (door < 0 || plat < 0) {
    r.error = "run_fight: the arena's door or plat is missing; next: read kBaselineArenaEntities";
    return r;
  }
  sb::NavMover movers[2];
  movers[0].ent = door;
  movers[0].absmin = s.world.entities[static_cast<size_t>(door)].absmin;
  movers[0].absmax = s.world.entities[static_cast<size_t>(door)].absmax;
  movers[1].ent = plat;
  movers[1].absmin = s.world.entities[static_cast<size_t>(plat)].absmin;
  movers[1].absmax = s.world.entities[static_cast<size_t>(plat)].absmax;
  movers[1].model = &map.models[2];
  movers[1].travel = {0, 0, kPlatRise};
  movers[1].ride_s = 1 + kPlatRise / kPlatSpeed;
  sb::NavGraph graph;
  sb::build_nav(world, movers, sh::MoveSettings{}, sb::NavSettings{}, graph);
  r.lo = graph.lo;
  r.hi = graph.hi;

  std::vector<Fighter> fighters(static_cast<size_t>(n));
  r.players.resize(static_cast<size_t>(n));
  for (int k = 0; k < n; k++) {
    FightPlayer& p = r.players[static_cast<size_t>(k)];
    p.name = "bot" + std::to_string(k + 1);
    p.skill = opt.skills[static_cast<size_t>(k)];
    if (static_cast<size_t>(k) < opt.tempers.size()) p.temper = opt.tempers[static_cast<size_t>(k)];
    p.traits = sb::traits_of(p.skill, p.temper);
    if (static_cast<size_t>(k) < opt.traits.size() &&
        !sb::apply_traits(opt.traits[static_cast<size_t>(k)], p.traits, r.error)) {
      r.error = p.name + ": " + r.error;
      return r;
    }
    server::connect(s, k, p.name, false, true);
  }
  for (int k = 0; k < n; k++) {
    Fighter& f = fighters[static_cast<size_t>(k)];
    f.features = sb::features_of(opt.skills[static_cast<size_t>(k)]);
    if (!sb::apply_features(opt.features, f.features, r.error)) return r;
    fighter_init(f, graph, s, k, server::kBaselineArenaEntities, opt.skills[static_cast<size_t>(k)],
                 r.players[static_cast<size_t>(k)].traits, kHz,
                 opt.seed + 31u * static_cast<uint32_t>(k), first_arsenal());
    f.bot.yaw = s.world.entities[static_cast<size_t>(k) + 1].view_angles.y;
    f.bot.pilot.world = &world;  // the hop looks ahead through the map
    if (k == 0) f.bot.pilot.why = opt.why;
  }

  struct Recent {
    sh::MoveCmd cmds[3];
    uint32_t sequence = 0;
  };
  std::vector<Recent> recent(static_cast<size_t>(n));
  std::vector<sh::Packet> packets(static_cast<size_t>(n));
  std::vector<bool> alive(static_cast<size_t>(n), true);
  std::vector<int> item_model(fighters[0].items.size(), 0);
  for (int frame = 0; frame < opt.frames; frame++) {
    for (int k = 0; k < n; k++) {
      Recent& rc = recent[static_cast<size_t>(k)];
      rc.cmds[0] = rc.cmds[1];
      rc.cmds[1] = rc.cmds[2];
      rc.cmds[2] = fighter_command(fighters[static_cast<size_t>(k)], s, k, kPilotMsec);
      if (opt.watch) opt.watch(frame, k, fighters[static_cast<size_t>(k)], s, rc.cmds[2]);
      sh::Packet& p = packets[static_cast<size_t>(k)];
      p.client = k;
      p.sequence = ++rc.sequence;
      for (int i = 0; i < 3; i++) p.cmds[i] = rc.cmds[i];
    }
    s.sv.sound_count = 0;
    server::qc_frame(s, packets.data(), n);
    server::clear_frame(s.out);
    r.frames = frame + 1;
    for (int k = 0; k < n; k++) {
      const server::WorldEntity& d = s.world.entities[static_cast<size_t>(k) + 1];
      FightPlayer& p = r.players[static_cast<size_t>(k)];
      p.path.push_back(d.origin);
      const bool live = d.health > 0;
      p.mode.push_back(live ? static_cast<uint8_t>(fighters[static_cast<size_t>(k)].mode) : 255);
      p.frags_at.push_back(s.world.clients[static_cast<size_t>(k)].numbers.frags);
      if (alive[static_cast<size_t>(k)] && !live) r.deaths.push_back({frame, k, d.origin});
      alive[static_cast<size_t>(k)] = live;
    }
    for (size_t i = 0; i < item_model.size(); i++) {  // the server's pickups
      const ItemSpot& it = fighters[0].items[i];
      if (it.ent < 0) continue;
      const int model = s.world.entities[static_cast<size_t>(it.ent)].modelindex;
      if (item_model[i] > 0 && model <= 0) {
        int best = -1;
        float best_d = 96 * 96;
        constexpr float kTakeUp = 80;  // a taker's origin at most this far over or under it
        for (int k = 0; k < n; k++) {
          const sh::Vec3f d = s.world.entities[static_cast<size_t>(k) + 1].origin - it.at;
          // (One on the floor above or below it took nothing.)
          if (d.z > kTakeUp || d.z < -kTakeUp) continue;
          if (d.x * d.x + d.y * d.y < best_d) {
            best_d = d.x * d.x + d.y * d.y;
            best = k;
          }
        }
        // (One who died on the frame he took it never saw it on his status bar.)
        if (best >= 0 && s.world.entities[static_cast<size_t>(best) + 1].health > 0)
          r.players[static_cast<size_t>(best)].took++;
      }
      item_model[i] = model;
    }
    r.digests.push_back(frame_digest(s, n));
    if (s.map_stopped) {
      r.error = "the mod stopped the map: " + s.stop_reason +
                "; next: read the console's last lines and the fault's QC stack";
      break;
    }
  }

  for (int k = 0; k < n; k++) {
    FightPlayer& p = r.players[static_cast<size_t>(k)];
    p.frags = p.frags_at.empty() ? 0 : p.frags_at.back();
    p.stats = fighters[static_cast<size_t>(k)].stats;
  }
  for (const FightDeath& d : r.deaths) r.players[static_cast<size_t>(d.victim)].deaths++;
  r.frag_log = s.frag_log;
  r.faults = s.q.faults;
  r.final_digest = r.digests.empty() ? 0 : r.digests.back();
  if (!fighters.empty())
    for (const ItemSpot& it : fighters[0].items) r.items.push_back({it.name, it.at});
  r.ok = r.error.empty();
  return r;
}

}  // namespace shooters_edge::bots
