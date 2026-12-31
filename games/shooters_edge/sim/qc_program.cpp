// The QC adapter (qc_program.hpp).
//
// ge:summary The QC adapter: the mirror, nested calls, the hooks, the seam's builtins
// ge:keywords qc progs adapter mirror sync hooks spawn remove setorigin nested-call
// ge:skill quakec shooter
// ge:test tests/shooters_edge_qc_program_test.cpp
#include "shooters_edge/sim/qc_program.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>

#include "core/output.hpp"
#include "quakec/file.hpp"
#include "quakec/layout.hpp"

namespace shooters_edge::sim {

namespace pg = ge::quakec;

namespace {

uint32_t* field(QcProgram& q, int e, int f) { return pg::entity_field(q.vm, e, f); }
// The record itself, for the mirror: not marked touched (the mirror's own copy is no change).
uint32_t* record(QcProgram& q, int e) {
  return q.vm.entities.data() + static_cast<size_t>(e) * static_cast<size_t>(q.vm.entityfields);
}

void put_f(QcProgram& q, int e, int f, float v) { *field(q, e, f) = pg::as_word(v); }
void put_v(QcProgram& q, int e, int f, sh::Vec3f v) {
  uint32_t* w = field(q, e, f);
  w[0] = pg::as_word(v.x);
  w[1] = pg::as_word(v.y);
  w[2] = pg::as_word(v.z);
}
// The loop keeps these as ints; QC as floats.
int float_int(float v) { return v != v ? 0 : static_cast<int>(v); }
float int_float(int v) { return static_cast<float>(v); }

// The mirror runs over every entity at each call in and out, so it reads the layout's offsets once
// and each entity's record from one base: a write through a word may alias the layout's ints, so
// read through `q` each field's offset was loaded again (docs/perf.md § The QC mirror).
struct Words {
  uint32_t* w;
  void f(int at, float v) const { w[at] = pg::as_word(v); }
  void i(int at, int32_t v) const { w[at] = static_cast<uint32_t>(v); }
  void v(int at, sh::Vec3f x) const {
    w[at] = pg::as_word(x.x);
    w[at + 1] = pg::as_word(x.y);
    w[at + 2] = pg::as_word(x.z);
  }
  float gf(int at) const { return pg::as_float(w[at]); }
  int32_t gi(int at) const { return static_cast<int32_t>(w[at]); }
  sh::Vec3f gv(int at) const {
    return {pg::as_float(w[at]), pg::as_float(w[at + 1]), pg::as_float(w[at + 2])};
  }
};

// The offsets and the entity step, read once for a whole pass of the mirror.
struct Plan {
  pg::LayoutFields fl;
  OptionalFields of;
  int32_t step = 0, count = 0;
};
Plan plan_of(const QcProgram& q) {
  return {q.layout->f, q.fields, q.vm.entity_bytes, q.vm.num_entities};
}

// An entity value's number as `pg::entity_number` answers, the world (0) for one in no use.
int ref_number(int32_t value, int32_t step, int32_t count) {
  if (step <= 0 || value < 0 || value % step != 0) return 0;
  const int32_t n = value / step;
  return n < count ? n : 0;
}

void mirror_in(QcProgram& q, const Plan& p, int e) {
  const sh::Edict& d = std::as_const(q.sv->edicts)[static_cast<size_t>(e)];
  const pg::LayoutFields& fl = p.fl;
  const OptionalFields& of = p.of;
  const int32_t step = p.step;
  const Words r{record(q, e)};
  r.f(fl.modelindex, int_float(d.modelindex));
  r.v(fl.absmin, d.absmin);
  r.v(fl.absmax, d.absmax);
  r.f(fl.ltime, d.ltime);
  r.f(fl.movetype, int_float(d.movetype));
  r.f(fl.solid, int_float(d.solid));
  r.v(fl.origin, d.origin);
  r.v(fl.velocity, d.velocity);
  r.v(fl.angles, d.angles);
  r.v(fl.avelocity, d.avelocity);
  r.v(fl.mins, d.mins);
  r.v(fl.maxs, d.maxs);
  r.v(fl.size, d.size);
  r.i(fl.touch, d.touch);
  r.i(fl.think, d.think);
  r.i(fl.blocked, d.blocked);
  r.f(fl.nextthink, d.nextthink);
  r.i(fl.groundentity, d.groundentity * step);
  r.f(fl.health, d.health);
  r.f(fl.button0, d.button0);
  r.f(fl.button1, d.button1);
  r.f(fl.button2, d.button2);
  r.f(fl.impulse, d.impulse);
  r.f(fl.fixangle, d.fixangle ? 1.0f : 0.0f);
  r.v(fl.v_angle, d.v_angle);
  if (fl.punchangle >= 0) r.v(fl.punchangle, d.punchangle);
  r.f(fl.flags, int_float(d.flags));
  r.f(fl.teleport_time, d.teleport_time);
  r.f(fl.waterlevel, int_float(d.waterlevel));
  r.f(fl.watertype, int_float(d.watertype));
  r.i(fl.owner, d.owner * step);
  if (of.gravity >= 0) r.f(of.gravity, d.gravity);
  if (of.maxspeed >= 0) r.f(of.maxspeed, d.maxspeed);
  if (of.movement >= 0) r.v(of.movement, d.movement);
}

// The loop's own (absmin, absmax: link_edict's) are not read back.
void mirror_out(QcProgram& q, const Plan& p, int e) {
  // The mirror's own copy: no mark (whether the two agree after it, the caller works out).
  sh::Edict& d = q.sv->edicts.bookkeeping()[e];
  const pg::LayoutFields& fl = p.fl;
  const OptionalFields& of = p.of;
  const int32_t step = p.step, count = p.count;
  const Words r{record(q, e)};
  d.modelindex = float_int(r.gf(fl.modelindex));
  d.ltime = r.gf(fl.ltime);
  d.movetype = float_int(r.gf(fl.movetype));
  d.solid = float_int(r.gf(fl.solid));
  d.origin = r.gv(fl.origin);
  d.velocity = r.gv(fl.velocity);
  d.angles = r.gv(fl.angles);
  d.avelocity = r.gv(fl.avelocity);
  d.mins = r.gv(fl.mins);
  d.maxs = r.gv(fl.maxs);
  d.size = r.gv(fl.size);
  d.touch = r.gi(fl.touch);
  d.think = r.gi(fl.think);
  d.blocked = r.gi(fl.blocked);
  d.nextthink = r.gf(fl.nextthink);
  d.groundentity = ref_number(r.gi(fl.groundentity), step, count);
  d.health = r.gf(fl.health);
  d.button0 = r.gf(fl.button0);
  d.button1 = r.gf(fl.button1);
  d.button2 = r.gf(fl.button2);
  d.impulse = r.gf(fl.impulse);
  d.fixangle = r.gf(fl.fixangle) != 0;
  d.v_angle = r.gv(fl.v_angle);
  if (fl.punchangle >= 0) d.punchangle = r.gv(fl.punchangle);
  d.view_ofs = r.gv(fl.view_ofs);  // the program's: read, never written
  d.flags = float_int(r.gf(fl.flags));
  d.teleport_time = r.gf(fl.teleport_time);
  d.waterlevel = float_int(r.gf(fl.waterlevel));
  d.watertype = float_int(r.gf(fl.watertype));
  d.owner = ref_number(r.gi(fl.owner), step, count);
  if (of.gravity >= 0) d.gravity = r.gf(of.gravity);
  if (of.maxspeed >= 0) d.maxspeed = r.gf(of.maxspeed);
}

// The progs' free rule on the VM's record: these cleared, nextthink -1, the rest kept (a
// single-player program's freed entity keeps its classname and health too, until reused).
void free_rule(QcProgram& q, int e) {
  for (int f : {q.layout->f.model, q.layout->f.takedamage, q.layout->f.modelindex,
                q.layout->f.colormap, q.layout->f.skin, q.layout->f.frame, q.layout->f.solid}) {
    *field(q, e, f) = 0;
  }
  if (!q.layout->single_player) {
    *field(q, e, q.layout->f.health) = 0;
    *field(q, e, q.layout->f.classname) = 0;
  }
  put_v(q, e, q.layout->f.origin, {});
  put_v(q, e, q.layout->f.angles, {});
  put_f(q, e, q.layout->f.nextthink, -1);
}

// THE MIRROR KEPT: a copy writes only what the other side lacks. By entity, `mirrored` holds the
// loop's values as they were copied in, and `agree` says the record and the loop's entity were
// last left equal both ways: copied in, run, copied out with the program writing nothing and the
// loop's values still those copied in. While the loop's values stay those and the record stays
// untouched (`Vm::touched`: every write through a field pointer, STOREP, a clear), copying in
// and out writes what is there already, so both are passed over. Any other case copies, exactly
// as the full mirror (`full_mirror`) does, and the next pass learns the pair afresh.
// WHAT IS NOT EVEN COMPARED: an entity nobody has held writable since it was last found equal (the
// pool's marks, shooter/edict_pool.hpp), its record untouched, is as it was. A pass tests that for
// eight entities at once, so a call that touched two entities of six hundred looks at two; a debug
// build compares the passed over too and stops at one that did change (`check_passed`).
// The loop's entity from its first field on: every value the mirror carries lies in it (the pool's
// bookkeeping before it does not), so one compare of these bytes says whether any changed.
constexpr size_t kKeptFrom = offsetof(sh::Edict, origin);
using Packed = MirrorBytes;
static_assert(sizeof(Packed) == sizeof(sh::Edict) - kKeptFrom, "the kept bytes reach the end");
void pack(const sh::Edict& d, Packed& p) {
  std::memcpy(p.data(), reinterpret_cast<const unsigned char*>(&d) + kKeptFrom, p.size());
}
bool same(const sh::Edict& d, const Packed& p) {
  return std::memcmp(reinterpret_cast<const unsigned char*>(&d) + kKeptFrom, p.data(), p.size()) ==
         0;
}

uint64_t eight(const uint8_t* p) {
  uint64_t w = 0;
  std::memcpy(&w, p, sizeof w);
  return w;
}

#ifndef NDEBUG
// An entity passed over must be what the mirror last saw: one that is not was written through a
// reference kept past `EdictPool::shut`.
void check_passed(const QcProgram& q, size_t from, size_t to) {
  const ge::shooter::EdictPool& pool = q.sv->edicts;
  for (size_t k = from; k < to; k++) {
    if (q.live[k] == 0 ? pool[k].free : !pool[k].free && same(pool[k], q.mirrored[k])) continue;
    ge::core::output::error(
        "qc_program: entity " + std::to_string(k) +
        " changed without a mark; next: find the Edict reference held across EdictPool::shut "
        "(the physics frame's loop) and take it again after");
    std::abort();
  }
}
#endif

// The first entity from `k` on that a pass must look at, before `count`.
size_t next_unsettled(const QcProgram& q, size_t k, size_t count) {
  if (q.full_mirror) return k;
  const uint8_t* marks = q.sv->edicts.marks();
  const uint8_t* touched = q.vm.touched.data();
  const uint8_t* agree = q.agree.data();
  const size_t from = k;
  constexpr uint64_t kAll = 0x0101010101010101ull;
  while (k + 8 <= count && (eight(marks + k) | eight(touched + k) | (eight(agree + k) ^ kAll)) == 0)
    k += 8;
  while (k < count && marks[k] == 0 && touched[k] == 0 && agree[k] != 0) k++;
#ifndef NDEBUG
  check_passed(q, from, k);
#endif
  (void)from;
  return k;
}

// Every entity in use into the VM: one the loop allocated since is cleared first, one it freed
// gets the free rule; one whose record and values still agree is passed over (above).
void sync_entities_in(QcProgram& q) {
  sh::Server& sv = *q.sv;
  if (!sv.edicts.watch(&q) || q.watched != &sv.edicts)
    std::fill(q.agree.begin(), q.agree.end(), uint8_t{0});
  q.watched = &sv.edicts;
  const sh::Server& at = sv;
  // Fewer entities in use change how an entity reference past them reads back: learn afresh.
  if (sv.num_edicts < q.mirror_count) std::fill(q.agree.begin(), q.agree.end(), uint8_t{0});
  q.mirror_count = sv.num_edicts;
  q.vm.num_entities = sv.num_edicts;
  const Plan plan = plan_of(q);
  const size_t count = static_cast<size_t>(sv.num_edicts);
  for (size_t k = next_unsettled(q, 0, count); k < count; k = next_unsettled(q, k + 1, count)) {
    const int e = static_cast<int>(k);
    const bool used = !at.edicts[k].free || e == 0;
    uint8_t& was = q.live[k];
    const bool same_life = (was != 0) == used;
    if (used && was == 0) pg::clear_entity(q.vm, e);
    if (!used && was != 0) free_rule(q, e);
    was = used ? 1 : 0;
    if (!used) {  // free on both sides: nothing to carry until it is handed out or cleared again
      q.agree[k] = 1;
      q.vm.touched[k] = 0;
      sv.edicts.settle(k);
      continue;
    }
    if (!q.full_mirror && same_life && q.agree[k] != 0 && q.vm.touched[k] == 0 &&
        same(at.edicts[k], q.mirrored[k])) {
      sv.edicts.settle(k);
      continue;
    }
    mirror_in(q, plan, e);
    pack(at.edicts[k], q.mirrored[k]);
    q.agree[k] = 0;
    q.vm.touched[k] = 0;
  }
}

void sync_in(QcProgram& q) {
  sh::Server& sv = *q.sv;
  sync_entities_in(q);
  pg::set_global_int(q.vm, q.layout->g.self, pg::entity_value(q.vm, sv.g.self));
  pg::set_global_int(q.vm, q.layout->g.other, pg::entity_value(q.vm, sv.g.other));
  pg::set_global_int(q.vm, q.layout->g.world, 0);
  pg::set_global_float(q.vm, q.layout->g.time, sv.g.time);
  pg::set_global_float(q.vm, q.layout->g.frametime, sv.g.frametime);
  if (q.layout->g.newmis >= 0) {  // the single-player form has none
    pg::set_global_int(q.vm, q.layout->g.newmis, pg::entity_value(q.vm, sv.g.newmis));
  }
  pg::set_global_float(q.vm, q.layout->g.force_retouch, sv.g.force_retouch);
}

int global_entity(QcProgram& q, int ofs) {
  const int n = pg::entity_number(q.vm, pg::global_int(q.vm, ofs));
  return n < 0 ? 0 : n;
}

void sync_out(QcProgram& q) {
  sh::Server& sv = *q.sv;
  const Plan plan = plan_of(q);
  const sh::Server& at = sv;
  const size_t count = static_cast<size_t>(sv.num_edicts);
  for (size_t k = next_unsettled(q, 1, count); k < count; k = next_unsettled(q, k + 1, count)) {
    if (q.live[k] == 0 || at.edicts[k].free) continue;
    const bool clean = q.vm.touched[k] == 0;
    if (!q.full_mirror && clean && q.agree[k] != 0 && same(at.edicts[k], q.mirrored[k])) {
      sv.edicts.settle(k);
      continue;
    }
    mirror_out(q, plan, static_cast<int>(k));
    // Copied in, untouched since, and the loop's values as copied in after this copy out: the
    // record and the entity now agree both ways.
    q.agree[k] = clean && same(at.edicts[k], q.mirrored[k]) ? 1 : 0;
    if (q.agree[k] != 0) sv.edicts.settle(k);
  }
  sv.g.self = global_entity(q, q.layout->g.self);
  sv.g.other = global_entity(q, q.layout->g.other);
  sv.g.newmis = q.layout->g.newmis >= 0 ? global_entity(q, q.layout->g.newmis) : 0;
  sv.g.force_retouch = pg::global_float(q.vm, q.layout->g.force_retouch);
}

void call(void* ctx, sh::Server& sv, sh::Func fn) {
  auto& q = *static_cast<QcProgram*>(ctx);
  if (q.before_call != nullptr) {
    sh::Server* const was = q.sv;
    q.sv = &sv;  // the hook reads the server it is called under
    q.before_call(q, fn);
    q.sv = was;
  }
  enter_qc(q, sv);
  run_qc(q, fn);
  leave_qc(q);
  if (q.after_call != nullptr) q.after_call(q, fn);
}

QcProgram& of(pg::Vm& vm) { return qc_of(vm); }

}  // namespace

void enter_qc(QcProgram& q, sh::Server& sv) {
  if (q.nesting < kMaxQcNesting) q.outer[q.nesting] = q.sv;
  q.nesting++;
  q.sv = &sv;
  q.calls++;
  q.vm.rng = &q.rng;
  sync_in(q);
}

bool run_qc(QcProgram& q, int32_t fn) {
  if (pg::call_function(q.vm, fn)) return true;
  q.faults++;
  q.last_fault = pg::fault_text(q.vm);
  pg::clear_fault(q.vm);
  return false;
}

void leave_qc(QcProgram& q) {
  sync_out(q);
  q.nesting--;
  q.sv = q.nesting < kMaxQcNesting ? q.outer[q.nesting] : nullptr;
}

void flush_to_world(QcProgram& q) { sync_out(q); }

void refresh_from_world(QcProgram& q) { sync_entities_in(q); }

int entity_parm(pg::Vm& vm, int i, const char* builtin) {
  const int n = pg::entity_number(vm, pg::global_int(vm, pg::parm(i)));
  if (n < 0) {
    const std::string m = std::string(builtin) + ": not an entity in use";
    pg::vm_error(vm, m.c_str());
  }
  return n;
}

int qc_spawn_entity(QcProgram& q) {
  const int e = sh::spawn_edict(*q.sv);
  if (e < 0) return -1;
  q.vm.num_entities = q.sv->num_edicts;
  pg::clear_entity(q.vm, e);
  q.live[static_cast<size_t>(e)] = 1;
  mirror_in(q, plan_of(q), e);
  return e;
}

void qc_free_entity(QcProgram& q, int e) {
  sh::free_edict(*q.sv, e);
  free_rule(q, e);
  q.live[static_cast<size_t>(e)] = 0;
}

void qc_spawn(pg::Vm& vm) {
  const int e = qc_spawn_entity(of(vm));
  if (e < 0) {
    pg::vm_error(vm, "spawn: no free entity (the pool is full)");
    return;
  }
  pg::set_global_int(vm, pg::kGlobalReturn, pg::entity_value(vm, e));
}

void qc_remove(pg::Vm& vm) {
  const int e = entity_parm(vm, 0, "remove");
  if (e < 0) return;
  if (e == 0) {
    pg::vm_error(vm, "remove: the world cannot be removed");
    return;
  }
  qc_free_entity(of(vm), e);
}

void qc_setorigin(pg::Vm& vm) {
  QcProgram& q = of(vm);
  const int e = entity_parm(vm, 0, "setorigin");
  if (e < 0) return;
  const uint32_t* w = &vm.globals[static_cast<size_t>(pg::parm(1))];
  const sh::Vec3f o{pg::as_float(w[0]), pg::as_float(w[1]), pg::as_float(w[2])};
  if (e != 0 && q.live[static_cast<size_t>(e)] != 0) mirror_out(q, plan_of(q), e);
  sh::set_origin(*q.sv, e, o);
  put_v(q, e, q.layout->f.origin, o);
  put_v(q, e, q.layout->f.absmin, q.sv->edicts[static_cast<size_t>(e)].absmin);
  put_v(q, e, q.layout->f.absmax, q.sv->edicts[static_cast<size_t>(e)].absmax);
}

namespace {

sh::Func hook_global(const pg::Progs& p, int ofs) {
  return static_cast<sh::Func>(p.globals[static_cast<size_t>(ofs)]);
}

sh::Func optional_hook(const pg::Progs& p, const char* name) {
  const int fn = pg::find_function(p, name);
  return fn < 0 ? sh::kNoFunc : fn;
}

int optional_field(const pg::Progs& p, const char* name) {
  const pg::Def* d = pg::find_field(p, name);
  return d == nullptr ? -1 : static_cast<int>(d->offset);
}

}  // namespace

bool create_qc_program(QcProgram& q, const pg::Progs& progs, int max_edicts, std::string& error) {
  if (max_edicts < 1 || max_edicts > pg::kMaxEntitiesDefault) {
    error = "qc program: a pool of " + std::to_string(max_edicts) + " entities is past the VM's " +
            std::to_string(pg::kMaxEntitiesDefault) + "; lower ServerSettings::max_edicts";
    return false;
  }
  pg::VmLimits limits;
  limits.max_entities = max_edicts;
  limits.max_builtins = kQcBuiltins;
  pg::create_vm(q.vm, progs, limits);
  q.vm.user = &q;
  q.layout = progs.layout != nullptr ? progs.layout : &pg::kMultiplayerLayout;
  q.live.assign(static_cast<size_t>(max_edicts), 0);
  q.mirrored.assign(static_cast<size_t>(max_edicts), {});
  q.agree.assign(static_cast<size_t>(max_edicts), 0);
  q.mirror_count = 0;
  OptionalFields& f = q.fields;
  f.items2 = optional_field(progs, "items2");
  f.maxspeed = optional_field(progs, "maxspeed");
  f.gravity = optional_field(progs, "gravity");
  f.movement = optional_field(progs, "movement");
  f.vw_index = optional_field(progs, "vw_index");
  f.hideentity = optional_field(progs, "hideentity");
  f.trackent = optional_field(progs, "trackent");
  f.visclients = optional_field(progs, "visclients");
  f.hideplayers = optional_field(progs, "hideplayers");
  f.teleported = optional_field(progs, "teleported");
  static constexpr const char* kStock[7] = {"ammo_shells1", "ammo_nails1",     "ammo_rockets1",
                                            "ammo_cells1",  "ammo_lava_nails", "ammo_multi_rockets",
                                            "ammo_plasma"};
  for (int k = 0; k < 7; k++) f.stock[k] = optional_field(progs, kStock[k]);
  sh::Program& h = q.hooks;
  h = {};
  h.start_frame = hook_global(progs, q.layout->g.start_frame);
  h.player_pre_think = hook_global(progs, q.layout->g.player_pre_think);
  h.player_post_think = hook_global(progs, q.layout->g.player_post_think);
  h.client_kill = hook_global(progs, q.layout->g.client_kill);
  h.client_connect = hook_global(progs, q.layout->g.client_connect);
  h.put_client_in_server = hook_global(progs, q.layout->g.put_client_in_server);
  h.client_disconnect = hook_global(progs, q.layout->g.client_disconnect);
  h.set_new_parms = hook_global(progs, q.layout->g.set_new_parms);
  h.set_change_parms = hook_global(progs, q.layout->g.set_change_parms);
  h.spectator_connect = optional_hook(progs, "SpectatorConnect");
  h.spectator_think = optional_hook(progs, "SpectatorThink");
  h.spectator_disconnect = optional_hook(progs, "SpectatorDisconnect");
  q.calls = 0;
  q.faults = 0;
  q.last_fault.clear();
  return true;
}

sh::Program qc_program(QcProgram& q) {
  sh::Program p = q.hooks;
  p.ctx = &q;
  p.call = &call;
  return p;
}

}  // namespace shooters_edge::sim
