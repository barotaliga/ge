// The hits a player dealt, noted and told (hits_dealt.hpp).
//
// ge:summary T_Damage's calls watched, what each took counted, and the count sent to its player
// ge:keywords hits-dealt t_damage watch hit-marker tell_hits
// ge:skill shooter quakec
// ge:test tests/shooters_edge_hits_dealt_test.cpp
#include "shooters_edge/games/q1/server/hits_dealt.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "quakec/vm.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"

namespace shooters_edge::server {

namespace {

namespace sh = ge::shooter;

constexpr int kMonsterFlag = 32;

QcServer& server_of(pg::Vm& vm) { return *static_cast<QcServer*>(sim::qc_of(vm).owner); }

float value(const pg::Vm& vm, int e, int field) {
  return field < 0 ? 0 : pg::as_float(*pg::entity_field(vm, e, field));
}

// What stands between `e` and death: his health and his armour.
float standing(const QcServer& s, int e) {
  return value(s.q.vm, e, s.q.layout->f.health) + value(s.q.vm, e, s.world_fields.armorvalue);
}

// The player's slot of entity `e`, or -1.
int slot_of(const QcServer& s, int e) {
  return e >= 1 && e <= sh::kMaxClients && s.clients[e - 1].active ? e - 1 : -1;
}

bool counts(const QcServer& s, int target, int attacker) {
  const int by = slot_of(s, attacker), to = slot_of(s, target);
  if (by < 0 || target == attacker) return false;
  if (to < 0)
    return (static_cast<int>(value(s.q.vm, target, s.q.layout->f.flags)) & kMonsterFlag) != 0;
  if (s.cvars.find("coop")->on()) return false;
  if (!s.cvars.find("teamplay")->on()) return true;
  const std::string team = info_value(s.clients[by].userinfo, "team");
  return team.empty() || team != info_value(s.clients[to].userinfo, "team");
}

void blow_begins(pg::Vm& vm) {
  QcServer& s = server_of(vm);
  HitsDealt& h = s.hits;
  while (h.count > 0 && h.under_way[static_cast<size_t>(h.count) - 1].depth >= vm.depth) h.count--;
  if (h.count == HitsDealt::kNested) return;
  const auto entity = [&](int i) {
    return pg::entity_number(vm,
                             static_cast<int32_t>(vm.globals[static_cast<size_t>(pg::parm(i))]));
  };
  const int target = entity(0), attacker = entity(2);
  if (target < 0 || attacker < 0) return;
  h.under_way[static_cast<size_t>(h.count)] = {vm.depth, target, attacker, standing(s, target)};
  h.count++;
}

void blow_ends(pg::Vm& vm) {
  QcServer& s = server_of(vm);
  HitsDealt& h = s.hits;
  if (h.count == 0 || h.under_way[static_cast<size_t>(h.count) - 1].depth != vm.depth) return;
  h.count--;
  const HitsDealt::Blow b = h.under_way[static_cast<size_t>(h.count)];
  const float took = b.had - standing(s, b.target);
  if (took > 0 && counts(s, b.target, b.attacker))
    h.dealt[static_cast<size_t>(b.attacker) - 1] += took;
}

}  // namespace

void watch_hits(QcServer& s) {
  s.hits = HitsDealt{};
  if (s.world_fields.hit_dealt >= 0) return;
  const pg::Progs& progs = *s.progs;
  const int fn = pg::find_function(progs, "T_Damage");
  if (fn < 0) return;
  const pg::Function& f = progs.functions[static_cast<size_t>(fn)];
  constexpr int kParms = 4;
  if (f.first_statement <= 0 || f.num_parms != kParms) return;
  for (int i = 0; i < kParms; i++)
    if (f.parm_size[i] != 1) return;
  s.q.vm.watch = {fn, &blow_begins, &blow_ends};
}

void tell_hits(QcServer& s) {
  const int field = s.world_fields.hit_dealt;
  for (int i = 0; i < sh::kMaxClients; i++) {
    float points = std::exchange(s.hits.dealt[static_cast<size_t>(i)], 0.0f);
    if (!s.clients[i].active) continue;
    if (field >= 0) {
      points = value(s.q.vm, i + 1, field);
      if (points > 0) *pg::entity_field(s.q.vm, i + 1, field) = pg::as_word(0);
    }
    if (points <= 0) continue;
    NetEvent ev;
    ev.kind = EventKind::point_effect;
    ev.to = 1u << i;
    ev.time = s.sv.time;
    ev.ent = i + 1;
    ev.values[0] = std::min(32767.0f, points);
    ev.text = kHitDealt;
    s.out.events.push_back(std::move(ev));
    s.out.events_total++;
  }
}

}  // namespace shooters_edge::server
