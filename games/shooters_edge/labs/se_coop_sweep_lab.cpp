// LAB `se-coop-sweep`: does co-op hold together on every map of the campaign? Two players in a
// coop game of the pack's own program (`--game`, with `--progs=pack`; our campaign otherwise) on
// each map in turn, put through what a co-op evening does to a map, with no bot finding its way:
//  1. both join a new game on the map and stand 2 s: both alive, nothing faulted;
//  2. the second player dies to the world's blow (the program's own damage) and presses attack
//     until the player stands again;
//  3. that player leaves and joins again;
//  4. each key (item_key*) taken by the first player, then by the second where it lay (a key
//     the map removes when its twin is taken, or one it shows only when a trigger brings it, is
//     left out);
//  5. on the last map, its last foe struck down as the telefrag does (a pack's own too: Armagon,
//     the time machine): the ending for both;
//  6. the first is put inside the map's exit (each trigger_changelevel in turn, the first that
//     changes the map) and both press attack through the intermission: the next map is the exit's,
//     both players are on it, alive, with the weapons they carried.
// The table, a map a row: each step's outcome, the next map, the program's faults and the last
// one's text. `--seconds=<n>` times the server's frame on each map instead. Without `--game` (the
// smoke run) the coop hall with its exit, twice over.
//
// ge:summary Lab: co-op on every campaign map: joins, a death, a leave and rejoin, the exit
// ge:keywords lab se-coop-sweep coop sweep every-map join leave rejoin kill respawn exit
// ge:keywords changelevel intermission carried-parms real-maps keys finale
// ge:skill shooter labs
// ge:test tests/shooters_edge_campaign_coop_test.cpp
// Its fixtures are Quake's (its rules, maps or recordings): a build without Quake has no such lab
// (SE_GAMES).
#if SE_BUILT_Q1
#include <algorithm>
#include <chrono>
#include <memory>
#include <span>
#include <sstream>
#include <string>
#include <vector>

#include "bot/q1/runs/q1_coop_run.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "pack_mod.hpp"
#include "quakec/file.hpp"
#include "quakec/vm.hpp"
#include "shooters_edge/enhance/source.hpp"
#include "shooters_edge/games/q1/server/campaign.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/bsp_map.hpp"
#include "shooters_edge/sim/qc_program.hpp"
#include "vfs/pak.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace pg = ge::quakec;
namespace fb = shooters_edge::bots;
namespace ce = ge::enhance;

constexpr int kMsec = 14;  // a command on the 1/72 s host
constexpr int kSecond = 72;

const char* const kEveryMap =
    "start,e1m1,e1m2,e1m3,e1m4,e1m5,e1m6,e1m7,e1m8,e2m1,e2m2,e2m3,e2m4,e2m5,e2m6,e2m7,e3m1,e3m2,"
    "e3m3,e3m4,e3m5,e3m6,e3m7,e4m1,e4m2,e4m3,e4m4,e4m5,e4m6,e4m7,e4m8,end";
// A mission pack's campaign (`--mod`): its start map, its episodes in order with their secret
// levels, and its end.
const char* const kScourgeMaps =
    "start,hip1m1,hip1m2,hip1m3,hip1m4,hip1m5,hip2m1,hip2m2,hip2m3,hip2m4,hip2m5,hip2m6,hip3m1,"
    "hip3m2,hip3m3,hip3m4,hipdm1,hipend";
const char* const kDissolutionMaps =
    "start,r1m1,r1m2,r1m3,r1m4,r1m5,r1m6,r1m7,r2m1,r2m2,r2m3,r2m4,r2m5,r2m6,r2m7,r2m8";

struct PackMaps {
  std::vector<uint8_t> content;
  ge::vfs::Pak pak;
  std::unique_ptr<sv::BspMap> bsp;
  pg::Progs progs;
};

bool pack_map(void* ctx, const std::string& name, sv::MapSpec& out, std::string& error) {
  auto& m = *static_cast<PackMaps*>(ctx);
  const ge::vfs::PakEntry* e = ge::vfs::pak_find(m.pak, ("maps/" + name + ".bsp").c_str());
  if (e == nullptr) {
    error = "no maps/" + name + ".bsp in the packs";
    return false;
  }
  m.bsp = std::make_unique<sv::BspMap>();
  return sv::read_bsp_map(ge::vfs::pak_file(m.content, *e), name, m.bsp.get(), &out, error);
}

struct Sweep {
  sv::Campaign c;
  uint32_t seq[2] = {};
  std::vector<sh::Packet> packets;

  sv::QcServer* qs() { return c.server ? sv::qc_of(c.server) : nullptr; }
  bool active(int slot) { return c.server && c.server->clients[slot].active; }
  float field(int e, int f) {
    sv::QcServer* s = qs();
    return s == nullptr ? 0 : pg::as_float(*pg::entity_field(s->q.vm, e, f));
  }
  float health(int slot) { return field(slot + 1, qs()->q.layout->f.health); }
  float items(int slot) { return field(slot + 1, qs()->q.layout->f.items); }

  // `frames` frames, each active player sending a still command (attack on odd frames when
  // `attack`); false when a change failed.
  bool run(int frames, bool attack, std::string& error) {
    for (int f = 0; f < frames; f++) {
      packets.clear();
      for (int k = 0; k < 2; k++) {
        if (!active(k)) continue;
        sh::Packet p;
        p.client = k;
        p.sequence = ++seq[k];
        for (sh::MoveCmd& m : p.cmds) m.msec = kMsec;
        if (attack && (f & 1) != 0) p.cmds[2].buttons = sh::kButtonAttack;
        packets.push_back(p);
      }
      if (!sv::campaign_frame(c, packets.data(), static_cast<int>(packets.size()), error))
        return false;
    }
    return true;
  }
};

struct Row {
  std::string map, start = "-", death = "-", rejoin = "-", keys = "-", finale = "-", exit = "-",
                   next = "-", carried = "-";
  int64_t faults = 0;
  std::string fault;
};

std::string class_of(sv::QcServer& s, int e) {
  const char* cls = pg::vm_string(
      s.q.vm, static_cast<int32_t>(*pg::entity_field(s.q.vm, e, s.q.layout->f.classname)));
  return cls == nullptr ? "" : cls;
}

// Every live entity whose class starts with `prefix`, by number.
std::vector<int> of_class(sv::QcServer& s, const std::string& prefix) {
  std::vector<int> out;
  for (int e = 1; e < s.sv.num_edicts; e++)
    if (!s.sv.edicts[static_cast<size_t>(e)].free && class_of(s, e).rfind(prefix, 0) == 0)
      out.push_back(e);
  return out;
}

// Player entity `player` put at `at` and linked, its triggers touched there.
void put(sv::QcServer& s, int player, sh::Vec3f at) {
  s.sv.edicts[static_cast<size_t>(player)].origin = at;
  sh::link_edict(s.sv, player, true);
}

// The map's exits: each trigger_changelevel, its box middle and the map it names.
struct Way {
  int entity = 0;
  sh::Vec3f at;
  std::string next;
};
std::vector<Way> exits(sv::QcServer& s) {
  std::vector<Way> out;
  const pg::Def* map_field = pg::find_field(*s.q.vm.progs, "map");
  for (int e = 1; e < s.sv.num_edicts; e++) {
    const sh::Edict& ed = s.sv.edicts[static_cast<size_t>(e)];
    if (ed.free || class_of(s, e) != "trigger_changelevel") continue;
    std::string next;
    if (map_field != nullptr) {
      const char* m = pg::vm_string(
          s.q.vm, static_cast<int32_t>(*pg::entity_field(s.q.vm, e, map_field->offset)));
      next = m == nullptr ? "" : m;
    }
    out.push_back({e, (ed.absmin + ed.absmax) * 0.5f, next});
  }
  return out;
}

// The program's own damage (T_Damage) on `victim` from the world, `amount` of it.
void hurt(sv::QcServer& s, int victim, float amount) {
  // The pack's program names its blow T_Damage; our campaign's rules name it damage.
  int fn = pg::find_function(*s.q.vm.progs, "T_Damage");
  if (fn <= 0) fn = pg::find_function(*s.q.vm.progs, "damage");
  if (fn <= 0) return;
  shooters_edge::sim::enter_qc(s.q, s.sv);
  pg::Vm& vm = s.q.vm;
  pg::set_global_int(vm, pg::parm(0), pg::entity_value(vm, victim));
  pg::set_global_int(vm, pg::parm(1), pg::entity_value(vm, 0));
  pg::set_global_int(vm, pg::parm(2), pg::entity_value(vm, 0));
  pg::set_global_float(vm, pg::parm(3), amount);
  pg::set_global_int(vm, pg::vm_layout(vm).g.self, pg::entity_value(vm, 0));
  pg::set_global_int(vm, pg::vm_layout(vm).g.other, pg::entity_value(vm, 0));
  pg::call_function(vm, fn);
  pg::clear_fault(vm);
  shooters_edge::sim::leave_qc(s.q);
}

// The entity's own `use` (or `touch`) with the first player as `other` and activator, as a trigger
// aimed at it calls it: a foe the map hides until its moment (Scourge of Armagon's last boss) is
// brought in this way, and an exit no spot reaches is touched.
void call_field(sv::QcServer& s, int target, const char* field) {
  const pg::Progs& progs = *s.q.vm.progs;
  const pg::Def* use_f = pg::find_field(progs, field);
  const pg::Def* activator = pg::find_global(progs, "activator");
  if (use_f == nullptr) return;
  pg::Vm& vm = s.q.vm;
  const int32_t fn = static_cast<int32_t>(*pg::entity_field(vm, target, use_f->offset));
  if (fn <= 0) return;
  shooters_edge::sim::enter_qc(s.q, s.sv);
  pg::set_global_int(vm, pg::vm_layout(vm).g.self, pg::entity_value(vm, target));
  pg::set_global_int(vm, pg::vm_layout(vm).g.other, pg::entity_value(vm, 1));
  if (activator != nullptr) pg::set_global_int(vm, activator->offset, pg::entity_value(vm, 1));
  pg::call_function(vm, fn);
  pg::clear_fault(vm);
  shooters_edge::sim::leave_qc(s.q);
}
void use(sv::QcServer& s, int target) { call_field(s, target, "use"); }

// A field's raw word on an entity (a function's or a string's number), 0 when the program has none.
int32_t word(sv::QcServer& s, int e, const char* field) {
  const pg::Def* d = pg::find_field(*s.q.vm.progs, field);
  return d == nullptr ? 0 : static_cast<int32_t>(*pg::entity_field(s.q.vm, e, d->offset));
}
std::string text(sv::QcServer& s, int e, const char* field) {
  const char* t = pg::vm_string(s.q.vm, word(s, e, field));
  return t == nullptr ? "" : t;
}

// The head of the chain of targets that ends at `e`: whoever targets `e`'s name, whoever targets
// that one's, up to an entity no one targets (a trigger the player sets off), at most 8 steps up.
int chain_head(sv::QcServer& s, int e) {
  for (int step = 0; step < 8; step++) {
    const std::string name = text(s, e, "targetname");
    if (name.empty()) return e;
    int up = -1;
    for (int k = 1; k < s.sv.num_edicts && up < 0; k++)
      if (!s.sv.edicts[static_cast<size_t>(k)].free && k != e && text(s, k, "target") == name)
        up = k;
    if (up < 0) return e;
    e = up;
  }
  return e;
}

Row sweep_map(const pg::Progs& progs, const sv::CampaignOptions& co, const std::string& map) {
  Row r;
  r.map = map;
  Sweep w;
  std::string error;
  if (!sv::campaign_new_game(w.c, progs, co, map, error)) {
    r.start = "no map: " + error;
    return r;
  }
  sv::campaign_join(w.c, 0, "one");
  sv::campaign_join(w.c, 1, "two");
  const auto done = [&](Row& row) {
    if (sv::QcServer* s = w.qs()) {
      row.faults = s->q.faults;
      row.fault = s->q.last_fault;
    }
    return row;
  };
  if (!w.run(2 * kSecond, false, error)) {
    r.start = "changed: " + error;
    return done(r);
  }
  r.start =
      w.active(0) && w.active(1) && w.health(0) > 0 && w.health(1) > 0 ? "ok" : "a player down";
  if (w.c.history.size() > 1) {  // the map moved on by itself (a cutscene, the end)
    r.start = "moved on to " + w.c.history.back();
    return done(r);
  }

  // A death (the world's blow, as a fall or a crusher deals it) and the respawn.
  // A program without the damage call (our own campaign) dies by the kill command instead.
  const bool damage = w.qs() != nullptr && pg::find_function(*w.qs()->q.vm.progs, "T_Damage") > 0;
  if (damage)
    hurt(*w.qs(), 2, 1000);
  else if (w.c.server)
    w.c.server.client_command(1, "kill");
  w.run(kSecond, false, error);
  if (!damage && w.health(1) > 0) {
    r.death = "up in 0.0 s";
  } else if (w.health(1) > 0) {
    r.death = "did not die";
  } else {
    int f = 0;
    for (; f < 5 * kSecond && w.health(1) <= 0; f += 6) w.run(6, true, error);
    r.death =
        w.health(1) > 0 ? "up in " + ge::core::num::to_fixed(f / 72.0, 1) + " s" : "not up in 5 s";
  }

  // A leave and a rejoin.
  w.c.players[1].active = false;
  if (w.c.server && w.c.server->clients[1].active) w.c.server.drop(1);
  w.run(kSecond, false, error);
  sv::campaign_join(w.c, 1, "two");
  w.run(kSecond, false, error);
  r.rejoin = w.active(1) && w.health(1) > 0 ? "ok" : "not back";

  // The keys: each one taken by the first player, then by the second where it lay (a coop game
  // leaves a key for everyone), the first moved to the second's place first. A key the map takes
  // away when its twin is picked up is not counted.
  if (sv::QcServer* s = w.qs()) {
    const std::vector<int> keys = of_class(*s, "item_key");
    int both = 0, lying = 0, hidden = 0;
    for (const int k : keys) {
      sv::QcServer* q = w.qs();
      if (q == nullptr) break;
      const sh::Edict& ed = q->sv.edicts[static_cast<size_t>(k)];
      if (ed.free) continue;            // taken away by the map when its twin was picked up
      if (ed.solid == sh::kSolidNot) {  // hidden until the map shows it (a key a trigger brings)
        hidden++;
        continue;
      }
      lying++;
      const sh::Vec3f at = ed.origin + (ed.mins + ed.maxs) * 0.5f;
      const float had[2] = {w.items(0), w.items(1)};
      put(*q, 1, at);
      w.run(kSecond / 2, false, error);
      q = w.qs();
      if (q == nullptr) break;
      put(*q, 1, q->sv.edicts[2].origin);  // out of the way: two players never share a spot
      put(*q, 2, at);
      w.run(kSecond / 2, false, error);
      if (w.items(0) != had[0] && w.items(1) != had[1]) both++;
    }
    if (!keys.empty())
      r.keys = std::to_string(both) + " of " + std::to_string(lying) + " by both" +
               (hidden > 0 ? ", " + std::to_string(hidden) + " not shown yet" : "");
  }

  // The finale: the campaign's last foe struck down as the telefrag does (Quake's monster_oldone,
  // Scourge of Armagon's monster_armagon, Dissolution of Eternity's time machine, which ends the
  // game once broken), then the ending's intermission for both.
  int last_foe = -1;
  if (sv::QcServer* s = w.qs())
    for (const char* foe : {"monster_oldone", "monster_armagon", "item_time_machine"})
      if (const std::vector<int> of = of_class(*s, foe); last_foe < 0 && !of.empty())
        last_foe = of.front();
  if (sv::QcServer* s = w.qs(); s != nullptr && last_foe > 0) {
    const pg::Def* inter = pg::find_global(*s->q.vm.progs, "intermission_running");
    int f = 0;
    // A foe the map brings in at its moment: the map's own way to it is followed up from the
    // foe (whoever targets it, whoever targets that) to the trigger at its head, which the player
    // sets off, so the scene the map plays round the foe (lights, doors, the floor it fights on,
    // the scene after its death) plays too; a hidden foe no trigger heads is used directly.
    const int head = chain_head(*s, last_foe);
    const bool hidden = s->sv.edicts[static_cast<size_t>(last_foe)].solid == sh::kSolidNot;
    if (head != last_foe && word(*s, head, "touch") > 0) {
      call_field(*s, head, "touch");
    } else if (hidden) {
      use(*s, last_foe);
    }
    if (head != last_foe || hidden) {
      for (int k = 0; k < 30 * kSecond && s != nullptr &&
                      s->sv.edicts[static_cast<size_t>(last_foe)].solid == sh::kSolidNot;
           k += 6, f += 6) {
        w.run(6, false, error);
        s = w.qs();
      }
      // Given time to rise; a foe already standing waits for its chain's relays (Scourge of
      // Armagon's wakes 14 s after the arena's trigger).
      const int rise = hidden ? 3 * kSecond : 16 * kSecond;
      w.run(rise, false, error);
      f += rise;
      s = w.qs();
      if (s != nullptr)  // the foe that rose may be a new entity in the stand-in's place
        if (const std::vector<int> of = of_class(*s, class_of(*s, last_foe)); !of.empty())
          last_foe = of.back();
    }
    const std::string foe_class = s != nullptr ? class_of(*s, last_foe) : "";
    if (s != nullptr) hurt(*s, last_foe, 50000);
    const auto running = [&] {
      sv::QcServer* q = w.qs();
      return q != nullptr && inter != nullptr && pg::global_float(q->q.vm, inter->offset) != 0;
    };
    // The ending may play a scene first (Scourge of Armagon's: waits, a walk, its end text).
    for (; f < 420 * kSecond && !running(); f += 6) w.run(6, false, error);
    if (running()) w.run(20 * kSecond, false, error);  // the ending's scenes play out
    std::string foe_left = "gone";
    if (sv::QcServer* q = w.qs(); q != nullptr && !q->sv.edicts[static_cast<size_t>(last_foe)].free)
      foe_left =
          class_of(*q, last_foe) + " " +
          std::to_string(static_cast<int>(w.field(last_foe, q->q.layout->f.health))) + " solid " +
          std::to_string(static_cast<int>(q->sv.edicts[static_cast<size_t>(last_foe)].solid)) +
          " frame " + std::to_string(static_cast<int>(w.field(last_foe, q->q.layout->f.frame)));
    if (sv::QcServer* q = w.qs())  // a stand-in walking the ending's scene, and where it stopped
      for (int e : of_class(*q, "monster_decoy")) {
        const sh::Vec3f o = q->sv.edicts[static_cast<size_t>(e)].origin;
        foe_left += ", a decoy at " + std::to_string(static_cast<int>(o.x)) + " " +
                    std::to_string(static_cast<int>(o.y)) + " " +
                    std::to_string(static_cast<int>(o.z));
      }
    r.finale = running() && w.active(0) && w.active(1)
                   ? "the end in " + ge::core::num::to_fixed(f / 72.0, 1) + " s"
                   : "no ending (" + foe_class + " struck, then " + foe_left + ")";
    if (running()) return done(r);
  }

  // The exit.
  sv::QcServer* s = w.qs();
  if (s == nullptr) return done(r);
  const auto ways = exits(*s);
  if (ways.empty()) {
    r.exit = "no exit trigger";
    return done(r);
  }
  // The keys stay on the map they open: a level change takes them from everyone.
  constexpr int kKeys = 131072 | 262144;
  const auto kept = [&](int slot) { return static_cast<int>(w.items(slot)) & ~kKeys; };
  const int carried = kept(0);
  const size_t before = w.c.history.size();
  // Each way out is stood in first; one the player cannot stand in (under a floor that drops,
  // in a pit that kills) is touched by script, which proves where it leads but not the way there.
  std::vector<std::pair<int, int>> tries;  // (way, touched by script)
  tries.reserve(ways.size() * 2);
  for (int k = 0; k < static_cast<int>(ways.size()); k++) tries.push_back({k, 0});
  for (int k = 0; k < static_cast<int>(ways.size()); k++) tries.push_back({k, 1});
  for (const auto& [k, by_script] : tries) {
    const sh::Vec3f at = ways[static_cast<size_t>(k)].at;
    if (sv::QcServer* q = w.qs()) {
      if (by_script != 0) {
        call_field(*q, ways[static_cast<size_t>(k)].entity, "touch");
      } else {
        sh::Edict& p = q->sv.edicts[1];
        p.origin = at;
        sh::link_edict(q->sv, 1, true);
      }
    }
    int f = 0;
    for (; f < 20 * kSecond && w.c.history.size() == before; f += 6) {
      if (!w.run(6, f > 3 * kSecond, error)) {
        r.exit = "the next map failed: " + error;
        return r;
      }
    }
    if (w.c.history.size() != before) {
      r.exit = (by_script != 0 ? "touched by script, out in " : "out in ") +
               ge::core::num::to_fixed(f / 72.0, 1) + " s";
      break;
    }
    r.exit = "never left";
    if (sv::QcServer* q = w.qs()) {  // where the way out put the player, and where he ended
      const sh::Vec3f o = q->sv.edicts[1].origin;
      const auto xyz = [](sh::Vec3f v) {
        return std::to_string(static_cast<int>(v.x)) + " " + std::to_string(static_cast<int>(v.y)) +
               " " + std::to_string(static_cast<int>(v.z));
      };
      r.exit += ": put at " + xyz(at) + ", stood at " + xyz(o);
    }
  }
  if (w.c.history.size() == before) return done(r);
  r.next = w.c.history.back();
  w.run(kSecond, false, error);
  const bool both = w.active(0) && w.active(1) && w.health(0) > 0 && w.health(1) > 0;
  r.carried = !both                ? "a player missing"
              : kept(0) == carried ? "both, kept"
                                   : "both, items changed";
  return done(r);
}

// THE FRAME'S COST (`--seconds`): one player alone on the map, not to be hurt, firing where he
// stands so that whoever hears him wakes; every host frame of the program timed.
struct Cost {
  std::string error;
  double mean_us = 0, p99_us = 0, worst_us = 0;
  int entities = 0;
};
Cost frame_cost(const pg::Progs& progs, sv::CampaignOptions co, const std::string& map,
                int frames) {
  Cost c;
  co.settings.push_back("coop 0");
  Sweep w;
  if (!sv::campaign_new_game(w.c, progs, co, map, c.error)) return c;
  sv::campaign_join(w.c, 0, "one");
  if (!w.run(kSecond, false, c.error)) return c;
  if (w.c.server) w.c.server.client_command(0, "god");
  std::vector<double> us;
  us.reserve(static_cast<size_t>(frames));
  for (int f = 0; f < frames; f++) {
    const auto from = std::chrono::steady_clock::now();
    if (!w.run(1, true, c.error)) return c;
    const std::chrono::duration<double, std::micro> took = std::chrono::steady_clock::now() - from;
    us.push_back(took.count());
    c.mean_us += took.count() / frames;
  }
  std::sort(us.begin(), us.end());
  if (!us.empty()) {
    c.p99_us = us[us.size() * 99 / 100];
    c.worst_us = us.back();
  }
  if (sv::QcServer* s = w.qs())
    for (const sh::Edict& e : s->sv.edicts) c.entities += e.free ? 0 : 1;
  return c;
}

// "n of m by both" with n == m.
bool keys_all(const std::string& keys) {
  const size_t of = keys.find(" of ");
  return of != std::string::npos &&
         keys.substr(0, of) == keys.substr(of + 4, keys.find(" by") - of - 4);
}

void run(gl::Lab& lab) {
  PackMaps packs;
  sv::CampaignOptions co;
  co.server.seed = static_cast<uint32_t>(lab.arg_num("seed"));
  co.server.loop.max_edicts = 1024;
  co.settings = {"deathmatch 0", "coop 1", "skill " + lab.arg("skill")};
  pg::Progs own;
  const pg::Progs* progs = &own;
  std::vector<std::string> maps;
  const std::string& game = lab.arg("game");
  std::string error;
  if (game.empty()) {
    co.load = &fb::coop_hall_exit_map;
    maps = {"hall", "hall"};
  } else {
    ce::Source src;
    if (!ce::open_source(game, &src, &error)) {
      lab.fail("se-coop-sweep: " + error, "next: pass --game=<a release zip, a pack or a folder>");
      return;
    }
    packs.content = src.content();
    const std::string& mod = lab.arg("mod");
    if (!mod.empty() && !shooters_edge::labs::lay_mod(game, mod, packs.content, error)) {
      lab.fail("se-coop-sweep: the mission pack: " + error,
               "next: pass --game=<the game's folder> with <folder>/" + mod + "/pak0.pak beside");
      return;
    }
    if (!ge::vfs::read_pak(packs.content, &packs.pak, &error)) {
      lab.fail("se-coop-sweep: the pack does not read: " + error, "next: check the --game path");
      return;
    }
    co.load = &pack_map;
    co.load_ctx = &packs;
    co.registered = ge::vfs::pak_find(packs.pak, "gfx/pop.lmp") != nullptr;
    co.wide_models = true;
    const char* every = mod == "hipnotic" ? kScourgeMaps
                        : mod == "rogue"  ? kDissolutionMaps
                                          : kEveryMap;
    std::stringstream in(lab.arg("maps").empty() ? every : lab.arg("maps"));
    for (std::string m; std::getline(in, m, ',');)
      if (ge::vfs::pak_find(packs.pak, ("maps/" + m + ".bsp").c_str()) != nullptr)
        maps.push_back(m);
    if (lab.arg("progs") == "pack" || !mod.empty()) {
      const ge::vfs::PakEntry* e = ge::vfs::pak_find(packs.pak, "progs.dat");
      const std::span<const uint8_t> bytes =
          e != nullptr ? ge::vfs::pak_file(packs.content, *e) : std::span<const uint8_t>{};
      if (e == nullptr ||
          !pg::load_progs(bytes.data(), bytes.size(), packs.progs, error, pg::every_form())) {
        lab.fail("se-coop-sweep: the pack's program does not load: " + error,
                 "next: pass the game's own folder, or drop --progs");
        return;
      }
      progs = &packs.progs;
    }
  }
  if (progs == &own && !sv::campaign_mod(own, error)) {
    lab.fail("se-coop-sweep: the campaign: " + error,
             "next: run tests/shooters_edge_campaign_mod_test");
    return;
  }

  if (const int seconds = static_cast<int>(lab.arg_num("seconds")); seconds > 0) {
    gl::LabTable cost{"the server's frame by map, one player firing (measured)",
                      {"map", "entities", "mean us", "p99 us", "worst us"},
                      {}};
    double sum = 0;
    for (const std::string& m : maps) {
      const Cost c = frame_cost(*progs, co, m, seconds * kSecond);
      const auto us = [](double v) { return ge::core::num::to_fixed(v, 0); };
      if (!c.error.empty()) lab.note(m + ": " + c.error);
      cost.rows.push_back(
          {m, std::to_string(c.entities), us(c.mean_us), us(c.p99_us), us(c.worst_us)});
      sum += c.mean_us;
    }
    lab.table(cost, gl::Det::measured);
    lab.metric("frame_us_mean", maps.empty() ? 0 : sum / static_cast<double>(maps.size()), "us",
               gl::Det::measured);
    return;
  }

  gl::LabTable t{"each map in co-op",
                 {"map", "both in", "a death", "leave, rejoin", "keys", "the finale", "the exit",
                  "next", "on the next map", "faults", "last fault"},
                 {}};
  int ok = 0, faults = 0;
  for (const std::string& m : maps) {
    const Row r = sweep_map(*progs, co, m);
    const bool good = r.start == "ok" && r.death.rfind("up in", 0) == 0 && r.rejoin == "ok" &&
                      (r.keys == "-" || keys_all(r.keys)) &&
                      (r.finale == "-" || r.finale.rfind("the end", 0) == 0) &&
                      (r.exit.rfind("out in", 0) == 0 || r.exit == "no exit trigger" ||
                       r.finale.rfind("the end", 0) == 0) &&
                      (r.next == "-" || r.carried.rfind("both", 0) == 0) && r.faults == 0;
    ok += good ? 1 : 0;
    faults += static_cast<int>(r.faults);
    std::string fault = r.fault.substr(0, r.fault.find('\n'));
    t.rows.push_back({r.map, r.start, r.death, r.rejoin, r.keys, r.finale, r.exit, r.next,
                      r.carried, std::to_string(r.faults), fault});
  }
  lab.table(t);
  lab.metric("maps", static_cast<double>(maps.size()), "count");
  lab.metric("maps.ok", ok, "count");
  lab.metric("faults", faults, "count");
}

const gl::LabSpec kSpec{
    "se-coop-sweep",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "games/shooters_edge/games/q1/server/campaign.hpp in coop: joins, a death, a leave and the "
    "exit on "
    "every map",
    "shooter",
    "Does co-op hold together on every map: both players in, a death and the respawn, a leave and "
    "a rejoin, the exit taken by both to the next map?",
    {
        {"game", "", "the player's own release zip, pack or folder (none: the coop hall twice)"},
        {"maps", "",
         "with --game: the maps, a comma list (none: every campaign map the packs hold)"},
        {"progs", "", "pack: the pack's own program (progs.dat) instead of our campaign"},
        {"mod", "",
         "a mission pack's folder (hipnotic, rogue) laid over --game: its own program and its "
         "campaign's maps"},
        {"skill", "1", "the campaign's skill (0..3)"},
        {"seed", "1", "the campaign's seed"},
        {"seconds", "0",
         "time the server's frame instead: this many seconds on each map, one player firing where "
         "he stands (needs --game)"},
    },
    "",
    run,
};

GE_LAB(kSpec);

}  // namespace

#endif  // SE_BUILT_Q1
