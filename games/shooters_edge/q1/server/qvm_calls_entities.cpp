// The compiled module's system calls on entities (qvm_server.hpp): the checks every address
// passes, entity tokens, spawn and remove, origin, size and model, the searches, static entities,
// visibility and the traces.
//
// ge:summary The compiled module's calls on entities: checks, spawn, setmodel, finds, traces
// ge:keywords qvm syscall entity-token spawn setmodel findradius checkclient traceline
// ge:skill progs shooter
// ge:test tests/shooters_edge_qvm_server_test.cpp
#include "shooters_edge/q1/server/qvm_calls_internal.hpp"

namespace shooters_edge::server {

using namespace detail::qvm_calls;

namespace detail::qvm_calls {

int32_t fail(QvmServer& s, const std::string& why) {
  pg::qvm_raise(vm_of(s), why);
  return 0;
}

std::string text(QvmServer& s, int32_t addr, const char* what) {
  return std::string(pg::qvm_string(vm_of(s), addr, what));
}

// Three floats at a pointer; zeros after a fault.
sh::Vec3f vec_at(QvmServer& s, int32_t addr, const char* what) {
  const uint8_t* p = pg::qvm_ptr(vm_of(s), addr, 12, what);
  if (p == nullptr) return {};
  float f[3];
  std::memcpy(f, p, 12);
  return {f[0], f[1], f[2]};
}

bool put(QvmServer& s, int32_t buf, int32_t size, std::string_view t, const char* what) {
  if (size < 0) {
    fail(s, std::string(what) + ": a negative buffer size");
    return false;
  }
  return pg::qvm_put_string(vm_of(s), buf, size, t, what);
}

bool has_entities(QvmServer& s, const char* what) {
  if (s.q.data.ents != 0 && s.q.sv != nullptr) return true;
  fail(s, std::string(what) + ": no entities yet (init has not returned the game data block)");
  return false;
}

bool in_use(const QvmServer& s, int e) {
  return e == 0 || (e < s.sv.num_edicts && !s.sv.edicts[static_cast<size_t>(e)].free);
}

// An entity number argument: below the limit (and in use when `used`); -1 after a fault.
int number_arg(QvmServer& s, int32_t n, const char* what, bool used) {
  if (!has_entities(s, what)) return -1;
  if (n < 0 || n >= s.q.max_edicts || (used && !in_use(s, n))) {
    fail(s, std::string(what) + ": entity " + std::to_string(n) + " is not an entity in use");
    return -1;
  }
  return n;
}

// An entity address argument (exactly a record of an entity in use); -1 after a fault.
int address(QvmServer& s, int32_t addr, const char* what) {
  if (!has_entities(s, what)) return -1;
  const int n = sim::entity_from_address(s.q, addr);
  if (n < 0) {
    fail(s, std::string(what) + ": address " + std::to_string(addr) + " is not an entity's record");
    return -1;
  }
  return n;
}

int32_t addr_of(const QvmServer& s, int e) { return sim::record_of(s.q, e); }

void push(QvmServer& s, NetEvent ev) {
  ev.time = s.sv.time;
  s.out.events.push_back(std::move(ev));
  s.out.events_total++;
}

int client_slot(const QvmServer& s, int e) {
  if (e < 1 || e > sh::kMaxClients) return -1;
  return s.clients[e - 1].active ? e - 1 : -1;
}

uint32_t everyone(const QvmServer& s) {
  uint32_t to = 0;
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.clients[i].active) to |= 1u << i;
  return to;
}

sh::Vec3f eye(const QvmServer& s, int e) {
  return sim::field_v(s.q, e, F.origin) + sim::field_v(s.q, e, F.view_ofs);
}

bool sees_point(const QvmServer& s, sh::Vec3f from, sh::Vec3f to, bool see) {
  return s.vis == nullptr || s.vis(s.vis_ctx, from, to, see);
}

// The client a spectator in `slot` tracks (its trackent, a client number), or -1.
int tracked_by(const QvmServer& s, int slot) {
  if (s.q.fields.trackent == 0) return -1;
  const int n = sim::ext_i(s.q, slot + 1, s.q.fields.trackent);
  return n >= 1 && n <= sh::kMaxClients ? n : -1;
}

uint32_t reaching(const QvmServer& s, sh::Vec3f where, bool see) {
  constexpr float kHearing = 1024;
  uint32_t to = 0;
  for (int i = 0; i < sh::kMaxClients; i++) {
    const ClientInfo& ci = s.clients[i];
    if (!ci.active) continue;
    int viewer = i + 1;
    if (ci.spectator) {
      const int t = tracked_by(s, i);
      if (t > 0) viewer = t;
    }
    const sh::Vec3f from = eye(s, viewer);
    bool reach = sees_point(s, from, where, see);
    if (!see && !reach) {
      const sh::Vec3f d = from - where;
      reach = (d.x * d.x + d.y * d.y) + d.z * d.z <= kHearing * kHearing;
    }
    if (reach) to |= 1u << i;
  }
  return to;
}

int list_index(const std::vector<std::string>& list, std::string_view name) {
  for (size_t i = 1; i < list.size(); i++)
    if (list[i] == name) return static_cast<int>(i);
  return -1;
}

Kept keep(const QvmServer& s) {
  return {sim::global_i(s.q, G.self), sim::global_i(s.q, G.other), sim::global_i(s.q, G.time)};
}
void restore(QvmServer& s, const Kept& k) {
  sim::set_global_i(s.q, G.self, k.self);
  sim::set_global_i(s.q, G.other, k.other);
  sim::set_global_i(s.q, G.time, k.time);
}

// ---- the entity text ----

int32_t entity_token(QvmServer& s, int32_t buf, int32_t size) {
  const std::string& t = s.entities;
  size_t& i = s.entity_at;
  std::string tok;
  for (;;) {
    while (i < t.size() && (t[i] == ' ' || t[i] == '\t' || t[i] == '\r' || t[i] == '\n')) i++;
    if (i + 1 < t.size() && t[i] == '/' && t[i + 1] == '/') {
      while (i < t.size() && t[i] != '\n') i++;
      continue;
    }
    break;
  }
  if (i >= t.size()) {
    put(s, buf, size, "", "entity_token");
    return 0;
  }
  if (t[i] == '"') {
    i++;
    while (i < t.size() && t[i] != '"') {
      if (tok.size() < 1023) tok += t[i];
      i++;
    }
    if (i < t.size()) i++;
  } else {
    while (i < t.size() && t[i] != ' ' && t[i] != '\t' && t[i] != '\r' && t[i] != '\n') {
      if (tok.size() < 1023) tok += t[i];
      i++;
    }
  }
  put(s, buf, size, tok, "entity_token");
  return 1;
}

// ---- entities ----

int32_t spawn(QvmServer& s) {
  if (!has_entities(s, "spawn")) return 0;
  const Kept k = keep(s);
  const int e = sim::qvm_spawn_entity(s.q);
  restore(s, k);
  if (e < 0) return fail(s, "spawn: no free entity (the pool is full)");
  s.extras[static_cast<size_t>(e)] = pg::EntityExtras{};
  return e;
}

void remove(QvmServer& s, int32_t n) {
  const int e = number_arg(s, n, "remove", false);
  if (e < 0) return;
  if (e == 0) {
    fail(s, "remove: the world cannot be removed");
    return;
  }
  if (!in_use(s, e)) return;
  sim::qvm_free_entity(s.q, e);
  s.extras[static_cast<size_t>(e)] = pg::EntityExtras{};
}

void setorigin(QvmServer& s, int e, sh::Vec3f o) {
  sim::qvm_flush_entity(s.q, e);
  sh::set_origin(s.sv, e, o);
  sim::qvm_refresh_entity(s.q, e);
}

void setsize(QvmServer& s, int e, sh::Vec3f mins, sh::Vec3f maxs) {
  sim::qvm_flush_entity(s.q, e);
  sh::set_size(s.sv, e, mins, maxs);
  sim::qvm_refresh_entity(s.q, e);
}

void setmodel(QvmServer& s, int e, int32_t name_at) {
  const std::string m = text(s, name_at, "setmodel");
  if (!vm_of(s).fault.empty()) return;
  const int index = m.empty() ? 0 : list_index(s.models, m);
  if (index < 0) {
    fail(s, "setmodel: no precache: " + m);
    return;
  }
  const int32_t slot = sim::text_slot(s.q, e, F.model);
  if (slot >= 0) pg::qvm_set_word(vm_of(s), slot, name_at);
  sim::set_field_f(s.q, e, F.modelindex, static_cast<float>(index));
  if (!m.empty() && m[0] == '*' && index < static_cast<int>(s.sv.models.size())) {
    sim::qvm_flush_entity(s.q, e);
    sh::set_brush_model(s.sv, e, index);
    sim::qvm_refresh_entity(s.q, e);
  }
}

int32_t nextent(QvmServer& s, int32_t n) {
  if (!has_entities(s, "nextent")) return 0;
  for (int e = (n < 0 ? 0 : n) + 1; e < s.sv.num_edicts && e < s.q.max_edicts; e++)
    if (in_use(s, e)) return e;
  return 0;
}

int32_t nextclient(QvmServer& s, int32_t addr) {
  const int start = address(s, addr, "nextclient");
  if (start < 0) return 0;
  for (int e = start + 1; e <= sh::kMaxClients; e++)
    if (client_slot(s, e) >= 0 && in_use(s, e)) return addr_of(s, e);
  return 0;
}

int32_t find(QvmServer& s, int32_t start_at, int32_t fofs, int32_t want_at) {
  const int start = address(s, start_at, "find");
  if (start < 0) return 0;
  if (want_at == 0) return fail(s, "find: a null string to look for");
  if (fofs < 0 || fofs + 4 > s.q.data.entity_size)
    return fail(s, "find: the field offset " + std::to_string(fofs) + " is outside the record");
  const std::string want = text(s, want_at, "find");
  for (int e = start + 1; e < s.sv.num_edicts && e < s.q.max_edicts; e++) {
    if (!in_use(s, e)) continue;
    const int32_t at = pg::qvm_word(vm_of(s), sim::record_of(s.q, e) + fofs);
    if (at <= 0) continue;
    const std::string_view have = pg::qvm_string(vm_of(s), at, "find");
    if (!vm_of(s).fault.empty()) return 0;
    if (have == want) return addr_of(s, e);
  }
  return 0;
}

int32_t findradius(QvmServer& s, int32_t start_at, int32_t org_at, float rad) {
  const int start = address(s, start_at, "findradius");
  if (start < 0) return 0;
  const sh::Vec3f org = vec_at(s, org_at, "findradius");
  if (!vm_of(s).fault.empty()) return 0;
  for (int e = start + 1; e < s.sv.num_edicts && e < s.q.max_edicts; e++) {
    if (!in_use(s, e) || e == 0) continue;
    if (static_cast<int>(sim::field_f(s.q, e, F.solid)) == sh::kSolidNot) continue;
    const sh::Vec3f c = sim::field_v(s.q, e, F.origin) +
                        (sim::field_v(s.q, e, F.mins) + sim::field_v(s.q, e, F.maxs)) * 0.5f;
    const sh::Vec3f d = org - c;
    const float len2 = (d.x * d.x + d.y * d.y) + d.z * d.z;
    const auto len = static_cast<float>(std::sqrt(static_cast<double>(len2)));
    if (len > rad) continue;
    return addr_of(s, e);
  }
  return 0;
}

int32_t checkclient(QvmServer& s) {
  if (!has_entities(s, "checkclient")) return 0;
  constexpr int kFlagNoTarget = 128;
  const int self = sim::global_entity(s.q, G.self);
  auto alive = [&](int c) {
    return in_use(s, c) && client_slot(s, c) >= 0 && sim::field_f(s.q, c, F.health) > 0 &&
           (static_cast<int>(sim::field_f(s.q, c, F.flags)) & kFlagNoTarget) == 0;
  };
  if (s.check_time < 0 || s.sv.time - s.check_time >= 0.1) {
    s.check_time = s.sv.time;
    int c = s.check_client;
    for (int i = 0; i < sh::kMaxClients; i++) {
      c = c % sh::kMaxClients + 1;
      if (!alive(c)) continue;
      s.check_client = c;
      break;
    }
  }
  const int c = s.check_client;
  if (c <= 0 || !alive(c)) return 0;
  return sees_point(s, eye(s, c), eye(s, self), true) ? c : 0;
}

void makestatic(QvmServer& s, int e) {
  if (e == 0) {
    fail(s, "makestatic: the world cannot be made static");
    return;
  }
  const std::string model(sim::entity_text(s.q, e, F.model));
  const int index = model.empty() ? -1 : list_index(s.models, model);
  if (index > 0 && static_cast<int>(s.statics.size()) < kMaxStatics) {
    StaticEntity st;
    st.modelindex = index;
    st.frame = sim::field_f(s.q, e, F.frame);
    st.colormap = sim::field_f(s.q, e, F.colormap);
    st.skin = sim::field_f(s.q, e, F.skin);
    st.origin = sim::field_v(s.q, e, F.origin);
    st.angles = sim::field_v(s.q, e, F.angles);
    st.extras = s.extras[static_cast<size_t>(e)];
    s.statics.push_back(st);
    NetEvent ev;
    ev.kind = EventKind::static_entity;
    ev.to = everyone(s);
    ev.reliable = true;
    ev.ent = index;
    ev.origin = st.origin;
    ev.text = model;
    push(s, std::move(ev));
  }
  remove(s, e);
}

void setspawnparms(QvmServer& s, int e) {
  const int slot = client_slot(s, e);
  if (slot < 0) {
    fail(s, "setspawnparms: not a client (entities 1..32 in use)");
    return;
  }
  for (int i = 0; i < 16; i++) sim::set_global_f(s.q, G.parm1 + i, s.clients[slot].spawn_parms[i]);
}

void makevectors(QvmServer& s, int32_t at) {
  const sh::Vec3f angles = vec_at(s, at, "makevectors");
  if (!vm_of(s).fault.empty() || s.q.data.globals == 0) return;
  const sh::ViewAxes ax = sh::angle_vectors(angles);
  sim::set_global_v(s.q, G.v_forward, ax.forward);
  sim::set_global_v(s.q, G.v_right, ax.right);
  sim::set_global_v(s.q, G.v_up, ax.up);
}

int32_t visibleto(QvmServer& s, int viewer, int first, int32_t len, int32_t buf) {
  if (len < 0) return fail(s, "visibleto: a negative length");
  uint8_t* out = pg::qvm_ptr(vm_of(s), buf, static_cast<uint32_t>(len), "visibleto");
  if (out == nullptr) return 0;
  std::memset(out, 0, static_cast<size_t>(len));
  const sh::Vec3f from = eye(s, viewer);
  const int stop = std::min(first + len, std::min(s.sv.num_edicts, s.q.max_edicts));
  for (int e = first < 0 ? 0 : first; e < stop; e++) {
    if (!in_use(s, e)) continue;
    const sh::Edict& ed = s.sv.edicts[static_cast<size_t>(e)];
    if (e != 0 && ed.area_node < 0) continue;
    if (e >= 1 && e <= sh::kMaxClients && client_slot(s, e) < 0) continue;
    const sh::Vec3f c = (ed.absmin + ed.absmax) * 0.5f;
    if (sees_point(s, from, c, true)) out[e - first] = 1;
  }
  return 0;
}

// ---- movement and traces ----

// The client a trace shoots for (bi_world.cpp's lag_shooter): sv_antilag 1 only a trace marked
// 64, 2 every traceline.
int lag_shooter(QvmServer& s, int pass, int32_t kind, bool line) {
  if (s.lag_rewind == nullptr || pass <= 0) return 0;
  if (!((kind & 64) != 0 && s.lag_level >= 1) && !(line && s.lag_level >= 2)) return 0;
  const int slot = client_slot(s, pass);
  if (slot >= 0) return s.clients[slot].bot ? 0 : pass;
  const int owner = s.sv.edicts[static_cast<size_t>(pass)].owner;
  return owner > 0 && client_slot(s, owner) >= 0 && !s.clients[owner - 1].bot ? owner : 0;
}

int trace_kind(int32_t nomonsters) {
  nomonsters &= ~64;  // the lag mark (lag_shooter)
  return nomonsters == 1   ? sh::kTraceNoMonsters
         : nomonsters == 2 ? sh::kTraceMissile
                           : sh::kTraceNormal;
}

void write_trace(QvmServer& s, const sh::HullTrace& tr) {
  sim::QvmProgram& q = s.q;
  sim::set_global_f(q, G.trace_allsolid, tr.allsolid ? 1.0f : 0.0f);
  sim::set_global_f(q, G.trace_startsolid, tr.startsolid ? 1.0f : 0.0f);
  sim::set_global_f(q, G.trace_fraction, tr.fraction);
  sim::set_global_f(q, G.trace_inwater, tr.inwater ? 1.0f : 0.0f);
  sim::set_global_f(q, G.trace_inopen, tr.inopen ? 1.0f : 0.0f);
  sim::set_global_v(q, G.trace_endpos, tr.endpos);
  sim::set_global_v(q, G.trace_plane_normal, tr.plane.normal);
  sim::set_global_f(q, G.trace_plane_dist, tr.plane.dist);
  sim::set_global_i(q, G.trace_ent, sim::entity_value(q, tr.ent < 0 ? 0 : tr.ent));
}

void trace(QvmServer& s, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f end,
           int32_t nomonsters, int32_t pass_n, bool lag) {
  const int pass = number_arg(s, pass_n, "traceline");
  if (pass < 0) return;
  sim::qvm_flush(s.q);
  const int shooter = lag_shooter(s, pass, nomonsters, lag);
  if (shooter) s.lag_rewind(s.lag_ctx, shooter, true);
  if (lag && mins == sh::Vec3f{} && maxs == sh::Vec3f{})
    help_traced_shot(s, pass, start, end);  // a granted player's shot (shot_help.hpp)
  const sh::HullTrace tr =
      sh::trace_move(s.sv, start, mins, maxs, end, trace_kind(nomonsters), pass);
  if (shooter) s.lag_rewind(s.lag_ctx, shooter, false);
  write_trace(s, tr);
}

}  // namespace detail::qvm_calls

}  // namespace shooters_edge::server
