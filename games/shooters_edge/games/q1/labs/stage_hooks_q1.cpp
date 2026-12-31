// QUAKE'S ROW FOR THE STAGING LAB (labs/stage_hooks.hpp): its rules are a program's (our own as
// native functions, or a mod's bytecode), so a thing is used by calling its `use` and broken by
// calling its `th_die`, as another entity of the program would; a burning body is the flames every
// game shares, told for one body. With no paks the built-in arena is played: its door is used.
//
// ge:summary Quake's hooks for se-stage: place, burn, use and break through the program's fields
// ge:keywords lab se-stage stage-hooks q1 quake qc-program use th_die ge_burning setpos arena
// ge:skill labs shooter
#include <algorithm>
#include <cstring>

#include "quakec/file.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/games/q1/net/q1_join.hpp"
#include "shooters_edge/games/q1/net/qw_game_internal.hpp"
#include "shooters_edge/games/q1/server/builtins.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/labs/stage_hooks.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/sim/qc_program.hpp"

namespace {

namespace pg = ge::quakec;
namespace sh = ge::shooter;
namespace sl = shooters_edge::labs;
namespace sv = shooters_edge::server;

constexpr int kFlagMonster = 32;

// Null when the rules are a mod's compiled module, which has no fields to reach.
sv::QcServer* rules_of(void* state) {
  return sv::qc_of(static_cast<shooters_edge::net::detail::qw_game::Game*>(state)->rules);
}

std::vector<std::string> arm(int key) {
  std::vector<std::string> lines = {"give s 100", "give n 200", "give r 100", "give c 100"};
  if (key >= 2 && key <= 8) lines.push_back("give " + std::to_string(key));
  return lines;
}

void place(void* state, int slot, sh::Vec3f origin, float yaw, float pitch) {
  sv::QcServer* s = rules_of(state);
  if (s == nullptr) return;
  sh::Edict& e = s->sv.edicts[size_t(slot) + 1];
  e.origin = origin;
  e.velocity = {};
  e.angles = {pitch, yaw, 0};
  e.v_angle = e.angles;
  e.fixangle = true;
  sh::link_edict(s->sv, slot + 1, false);
}

void burn(void* state, int slot) {
  sv::QcServer* s = rules_of(state);
  if (s == nullptr) return;
  const sh::Edict& e = s->sv.edicts[size_t(slot) + 1];
  sv::NetEvent flames;
  flames.kind = sv::EventKind::point_effect;
  flames.to = sv::all_clients(*s);
  flames.time = s->sv.time;
  flames.origin = e.origin + (e.mins + e.maxs) * 0.5f;
  flames.values[3] = 1;
  flames.text = "ge_burning";
  s->out.events.push_back(std::move(flames));
  s->out.events_total++;
}

int32_t field_i(const sv::QcServer& s, int e, int field) {
  return static_cast<int32_t>(*pg::entity_field(s.q.vm, e, field));
}

// `fn` run as entity `self`, `slot`'s player the one who set it going.
void run_as(sv::QcServer& s, int self, int slot, int32_t fn) {
  const int old_self = s.sv.g.self, old_other = s.sv.g.other;
  s.sv.g.self = self;
  s.sv.g.other = slot + 1;
  s.sv.g.time = static_cast<float>(s.sv.time);
  shooters_edge::sim::enter_qc(s.q, s.sv);
  if (const pg::Def* by = pg::find_global(*s.progs, "activator"); by != nullptr)
    pg::set_global_int(s.q.vm, by->offset, pg::entity_value(s.q.vm, slot + 1));
  shooters_edge::sim::run_qc(s.q, fn);
  shooters_edge::sim::leave_qc(s.q);
  s.sv.g.self = old_self;
  s.sv.g.other = old_other;
}

void near(void* state, int slot, sh::Vec3f at, float radius, bool breaks,
          std::vector<sl::StageTouched>& out) {
  sv::QcServer* s = rules_of(state);
  if (s == nullptr) return;
  const pg::LayoutFields& f = s->q.layout->f;
  const pg::Def* die = pg::find_field(*s->progs, "th_die");
  const int count = s->sv.num_edicts;  // what a broken thing throws is not broken in turn
  for (int e = sh::kMaxClients + 1; e < count; ++e) {
    sh::Edict& thing = s->sv.edicts[size_t(e)];
    if (thing.free || (thing.flags & kFlagMonster) != 0) continue;
    // A door's other leaves are moved by the first of them, their owner.
    if (!breaks && thing.owner != 0 && thing.owner != e) continue;
    if (!sl::stage_within(at, radius, thing.origin + thing.mins, thing.origin + thing.maxs))
      continue;
    const char* name = pg::vm_string(s->q.vm, field_i(*s, e, f.classname));
    const std::string what = name != nullptr ? name : "";
    if (what.starts_with("monster_")) continue;
    int32_t fn = 0;
    if (!breaks) {
      fn = field_i(*s, e, f.use);
    } else if (die != nullptr && *pg::entity_field(s->q.vm, e, f.takedamage) != 0) {
      fn = field_i(*s, e, die->offset);
    }
    if (fn <= 0) continue;
    const sh::Vec3f middle = thing.origin + (thing.mins + thing.maxs) * 0.5f;
    if (breaks) {
      thing.health = 0;
      *pg::entity_field(s->q.vm, e, f.health) = pg::as_word(0.0f);
      *pg::entity_field(s->q.vm, e, f.enemy) =
          static_cast<uint32_t>(pg::entity_value(s->q.vm, slot + 1));
    }
    run_as(*s, e, slot, fn);
    out.push_back({what, middle});
  }
}

// A recording is written for any program of the game's, so our own effects are left out of it
// unless it is read at once; the lab's is read by the lab alone.
void keep_all(shooters_edge::net::Remote& camera) {
  shooters_edge::net::q1_join(camera).level.live = true;
}

const bool kAdded = sl::add_stage_game({
    .id = "q1",
    .eye = 22,
    .arm = &arm,
    .place = &place,
    .burn = &burn,
    .near = &near,
    .keep_all = &keep_all,
    .fixture = [](const std::filesystem::path&, std::string&) { return std::string("arena"); },
    .stand = {0, -384, 24},
    .fixture_breaks = false,
});

}  // namespace
