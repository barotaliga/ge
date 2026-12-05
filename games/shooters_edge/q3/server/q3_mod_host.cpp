// A mod's own game module as the match's rules (q3_mod_host.hpp): the module's memory, its calls
// answered by subject, and the mirror of its world into the rules' record.
//
// ge:summary A mod's own Quake III Arena game module run as the rules: its calls and the mirror
// ge:keywords q3 q3-mod-host qagame system-call mirror module-files module-settings trace-record
// ge:skill progs shooter
// ge:test tests/shooters_edge_q3_mod_host_test.cpp

#include "shooters_edge/q3/server/q3_mod_host.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <utility>
#include <vector>

#include "console/cvar.hpp"
#include "core/libm/libm.hpp"
#include "progs/qvm.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"
#include "shooters_edge/q3/server/q3_text.hpp"

namespace shooters_edge::server {

namespace con = ge::console;
namespace gp = ge::progs;

static_assert(sizeof(gc::Q3EntityState) == 208, "an entity's wire state is the module's record");
static_assert(sizeof(gc::Q3PlayerState) == 468, "a player state is the module's record");

namespace {

// WHERE THE MODULE KEEPS THINGS: an entity is its wire state, then the server's part (opening
// with a wire state of its own the server never reads), then the client's address, whether it is
// in use and the address of its class's name. A client opens with its player state.
struct EntityLayout {
  static constexpr int32_t kLinked = 416, kLinkCount = 420, kFlags = 424, kOneClient = 428,
                           kBrush = 432, kMins = 436, kMaxs = 448, kContents = 460, kAbsMin = 464,
                           kAbsMax = 476, kOrigin = 488, kAngles = 500, kOwner = 512, kInUse = 520,
                           kClass = 524, kRead = 528;
};
// A trace as the module reads it: all solid, start solid, the fraction, the end, the plane (its
// normal, distance, kind and sign bits), the surface's flags, the contents, the entity hit.
struct TraceLayout {
  static constexpr int32_t kAllSolid = 0, kStartSolid = 4, kFraction = 8, kEnd = 12, kNormal = 24,
                           kSurface = 44, kContents = 48, kEntity = 52, kSize = 56;
};
// A client in the module's memory: its player state, then whether the slot is taken (at
// kPersAt) and, kNameAt past that, the name it goes by.
constexpr int32_t kPersAt = 468, kNameAt = 44, kNameSize = 36;

// The module's entry commands, in its own order.
enum Entry : uint8_t {
  kStart,
  kEnd,
  kConnect,
  kBegin,
  kUserInfo,
  kLeave,
  kTyped,
  kThink,
  kFrame,
  kConsole,
};

}  // namespace

struct Q3ModVm : Q3ModuleCore {
  Q3Game* g = nullptr;
  // Where its entities and clients are, as it told the server.
  int32_t ents_at = 0, ent_count = 0, ent_size = 0, clients_at = 0, client_size = 0;
  std::array<std::string, gc::kQ3MaxEntities> classes;  // the class names `Q3Ent` points into
};

namespace {

using q3vm::close_file;
using q3vm::hand_text;
using q3vm::list_files;
using q3vm::next_token;
using q3vm::open_file;
using q3vm::put;
using q3vm::put_vec;
using q3vm::read_file;
using q3vm::refresh_setting;
using q3vm::register_setting;
using q3vm::seek_file;
using q3vm::take;
using q3vm::tell_date;
using q3vm::text_at;
using q3vm::vec_at;
using q3vm::write_file;

// THE MIRROR: the module's entities and clients as the rules' record has them.

int32_t number_of(const Q3ModVm& m, int32_t addr) {
  return m.ent_size > 0 ? (addr - m.ents_at) / m.ent_size : 0;
}

void read_entity(Q3ModVm& m, int32_t n) {
  const uint8_t* p =
      gp::qvm_ptr(m.vm, m.ents_at + n * m.ent_size, EntityLayout::kRead, "an entity");
  if (p == nullptr) return;
  Q3Ent& e = m.g->ents[n];
  std::memcpy(&e.s, p, sizeof e.s);
  Q3Shared& r = e.r;
  r.linked = take<int32_t>(p + EntityLayout::kLinked) != 0;
  r.link_count = take<int32_t>(p + EntityLayout::kLinkCount);
  r.sv_flags = take<int32_t>(p + EntityLayout::kFlags);
  r.single_client = take<int32_t>(p + EntityLayout::kOneClient);
  r.brush_model = take<int32_t>(p + EntityLayout::kBrush) != 0;
  const auto vec = [&](int32_t at) {
    return sh::Vec3f{take<float>(p + at), take<float>(p + at + 4), take<float>(p + at + 8)};
  };
  r.mins = vec(EntityLayout::kMins);
  r.maxs = vec(EntityLayout::kMaxs);
  r.contents = take<int32_t>(p + EntityLayout::kContents);
  r.absmin = vec(EntityLayout::kAbsMin);
  r.absmax = vec(EntityLayout::kAbsMax);
  r.origin = vec(EntityLayout::kOrigin);
  r.angles = vec(EntityLayout::kAngles);
  r.owner = take<int32_t>(p + EntityLayout::kOwner);
  e.in_use = take<int32_t>(p + EntityLayout::kInUse) != 0;
  const int32_t name = take<int32_t>(p + EntityLayout::kClass);
  std::string& kept = m.classes[static_cast<size_t>(n)];
  kept = name != 0 ? text_at(m.vm, name) : std::string();
  e.class_name = kept;
}

// The server's part written back: a link sets the box in the world and the count.
void write_entity(Q3ModVm& m, int32_t n) {
  uint8_t* p = gp::qvm_ptr(m.vm, m.ents_at + n * m.ent_size, EntityLayout::kRead, "an entity");
  if (p == nullptr) return;
  const Q3Shared& r = m.g->ents[n].r;
  put<int32_t>(p + EntityLayout::kLinked, r.linked ? 1 : 0);
  put<int32_t>(p + EntityLayout::kLinkCount, r.link_count);
  put<int32_t>(p + EntityLayout::kBrush, r.brush_model ? 1 : 0);
  put_vec(p + EntityLayout::kMins, r.mins);
  put_vec(p + EntityLayout::kMaxs, r.maxs);
  put<int32_t>(p + EntityLayout::kContents, r.contents);
  put_vec(p + EntityLayout::kAbsMin, r.absmin);
  put_vec(p + EntityLayout::kAbsMax, r.absmax);
  std::memcpy(p, &m.g->ents[n].s, sizeof(gc::Q3EntityState));
}

// The entities kept in the space, as the module has them now: it moves them without a word.
void read_linked(Q3ModVm& m) {
  for (int32_t n = 0; n < m.ent_count; ++n)
    if (m.g->space.sector_of[n] >= 0) read_entity(m, n);
}

void read_all(Q3ModVm& m) {
  Q3Game& g = *m.g;
  if (m.ents_at == 0) return;
  for (int32_t n = 0; n < m.ent_count; ++n) {
    read_entity(m, n);
    g.ents[n].is_client = n < g.set.max_clients;
  }
  g.level.entity_count = m.ent_count;
  g.level.max_clients = g.set.max_clients;
  for (int32_t n = 0; n < g.set.max_clients && m.client_size > 0; ++n) {
    const uint8_t* p =
        gp::qvm_ptr(m.vm, m.clients_at + n * m.client_size, sizeof(gc::Q3PlayerState), "a client");
    if (p != nullptr) std::memcpy(&g.clients[n].ps, p, sizeof(gc::Q3PlayerState));
    // After the player state: whether the slot is taken, then the name the player goes by.
    const uint8_t* pers = gp::qvm_ptr(m.vm, m.clients_at + n * m.client_size + kPersAt,
                                      kNameAt + kNameSize, "a client");
    if (pers == nullptr) continue;
    Q3Persist& kept = g.clients[n].pers;
    kept.connected = static_cast<Q3Connected>(std::clamp(take<int32_t>(pers), 0, 2));
    const char* name = reinterpret_cast<const char*>(pers + kNameAt);
    kept.name.assign(name, strnlen(name, kNameSize));
  }
}

// A call into the module, and the mirror after it; a fault stops the match with its words.
int32_t enter(Q3ModVm& m, Entry entry, int32_t a0 = 0, int32_t a1 = 0, int32_t a2 = 0) {
  Q3Game& g = *m.g;
  if (!m.vm.fault.empty() || !g.fault.empty()) return 0;
  const int32_t result = gp::qvm_call(m.vm, entry, a0, a1, a2);
  if (!m.vm.fault.empty()) g.fault = "the mod's rules stopped: " + m.vm.fault;
  read_all(m);
  return result;
}

// THE WORLD.

int32_t trace_into(Q3ModVm& m, const int32_t* a) {
  Q3Game& g = *m.g;
  read_linked(m);
  gp::Qvm& vm = m.vm;
  const gc::Q3Trace t = q3_trace(g.space, g.ents, vec_at(vm, a[2]), vec_at(vm, a[3]),
                                 vec_at(vm, a[4]), vec_at(vm, a[5]), a[6], a[7]);
  uint8_t* out = gp::qvm_ptr(vm, a[1], TraceLayout::kSize, "a trace");
  if (out == nullptr) return 0;
  std::memset(out, 0, TraceLayout::kSize);
  put<int32_t>(out + TraceLayout::kAllSolid, t.all_solid ? 1 : 0);
  put<int32_t>(out + TraceLayout::kStartSolid, t.start_solid ? 1 : 0);
  put<float>(out + TraceLayout::kFraction, t.fraction);
  put_vec(out + TraceLayout::kEnd, t.end);
  put_vec(out + TraceLayout::kNormal, t.normal);
  put<int32_t>(out + TraceLayout::kSurface, t.surface_flags);
  put<int32_t>(out + TraceLayout::kContents, t.contents);
  put<int32_t>(out + TraceLayout::kEntity, t.entity);
  return 0;
}

int32_t link_entity(Q3ModVm& m, int32_t addr, bool in) {
  const int32_t n = number_of(m, addr);
  if (n < 0 || n >= gc::kQ3MaxEntities) return 0;
  read_entity(m, n);
  if (in)
    q3_link(m.g->space, m.g->ents[n]);
  else
    q3_unlink(m.g->space, m.g->ents[n]);
  write_entity(m, n);
  return 0;
}

int32_t brush_model(Q3ModVm& m, int32_t addr, std::string_view name) {
  const int32_t n = number_of(m, addr);
  if (n < 0 || n >= gc::kQ3MaxEntities || name.size() < 2 || name.front() != '*') {
    gp::qvm_raise(m.vm, "the mod's rules gave an entity a model that is not one of the map's");
    return 0;
  }
  read_entity(m, n);
  Q3Ent& e = m.g->ents[n];
  e.s.model = std::atoi(std::string(name.substr(1)).c_str());
  q3_set_brush_model(m.g->space, e, e.s.model);
  write_entity(m, n);
  return 0;
}

int32_t entities_in_box(Q3ModVm& m, const int32_t* a) {
  read_linked(m);
  const int32_t cap = std::clamp(a[4], 0, gc::kQ3MaxEntities);
  std::vector<int32_t> list(static_cast<size_t>(cap));
  const int count = q3_entities_in_box(m.g->space, m.g->ents, vec_at(m.vm, a[1]),
                                       vec_at(m.vm, a[2]), list.data(), cap);
  if (uint8_t* p = gp::qvm_ptr(m.vm, a[3], static_cast<uint32_t>(count) * 4, "an entity list"))
    std::memcpy(p, list.data(), static_cast<size_t>(count) * 4);
  return count;
}

int32_t touches(Q3ModVm& m, const int32_t* a) {
  const int32_t n = number_of(m, a[3]);
  if (n < 0 || n >= gc::kQ3MaxEntities) return 0;
  read_entity(m, n);
  return q3_contact(m.g->space, vec_at(m.vm, a[1]), vec_at(m.vm, a[2]), m.g->ents[n]) ? 1 : 0;
}

// THE SHARED HELPERS every module kind may ask for.

int32_t multiply_frames(Q3ModVm& m, const int32_t* a) {
  float x[3][3], y[3][3], out[3][3];
  const uint8_t* px = gp::qvm_ptr(m.vm, a[1], sizeof x, "a matrix");
  const uint8_t* py = gp::qvm_ptr(m.vm, a[2], sizeof y, "a matrix");
  uint8_t* po = gp::qvm_ptr(m.vm, a[3], sizeof out, "a matrix");
  if (px == nullptr || py == nullptr || po == nullptr) return 0;
  std::memcpy(x, px, sizeof x);
  std::memcpy(y, py, sizeof y);
  for (int row = 0; row < 3; ++row)
    for (int col = 0; col < 3; ++col)
      out[row][col] = x[row][0] * y[0][col] + x[row][1] * y[1][col] + x[row][2] * y[2][col];
  std::memcpy(po, out, sizeof out);
  return 0;
}

int32_t view_axes(Q3ModVm& m, const int32_t* a) {
  const sh::Vec3f angles = vec_at(m.vm, a[1]);
  const float in[3] = {angles.x, angles.y, angles.z};
  const sh::ViewAxes axes = gc::q3_view_axes(in);
  const sh::Vec3f out[3] = {axes.forward, axes.right, axes.up};
  for (int i = 0; i < 3; ++i)
    if (a[2 + i] != 0)
      if (uint8_t* p = gp::qvm_ptr(m.vm, a[2 + i], 12, "an axis")) put_vec(p, out[i]);
  return 0;
}

// A unit vector square to `v`: the axis `v` leans on least, less its share along `v`.
int32_t square_to(Q3ModVm& m, const int32_t* a) {
  const sh::Vec3f v = vec_at(m.vm, a[2]);
  const float parts[3] = {std::fabs(v.x), std::fabs(v.y), std::fabs(v.z)};
  const int least = parts[0] <= parts[1] && parts[0] <= parts[2] ? 0 : parts[1] <= parts[2] ? 1 : 2;
  sh::Vec3f axis{};
  (least == 0 ? axis.x : least == 1 ? axis.y : axis.z) = 1;
  const float len2 = v.x * v.x + v.y * v.y + v.z * v.z;
  const float along = len2 > 0 ? (axis.x * v.x + axis.y * v.y + axis.z * v.z) / len2 : 0;
  sh::Vec3f out{axis.x - along * v.x, axis.y - along * v.y, axis.z - along * v.z};
  const float len = std::sqrt(out.x * out.x + out.y * out.y + out.z * out.z);
  if (len > 0) out = {out.x / len, out.y / len, out.z / len};
  if (uint8_t* p = gp::qvm_ptr(m.vm, a[1], 12, "a vector")) put_vec(p, out);
  return 0;
}

// The module's lines for the server's console, a line each.
void queue_console(Q3ModVm& m, std::string_view text) {
  size_t from = 0;
  while (from < text.size()) {
    size_t to = text.find('\n', from);
    if (to == std::string_view::npos) to = text.size();
    if (to > from) m.g->console.emplace_back(text.substr(from, to - from));
    from = to + 1;
  }
}

void set_text(Q3Game& g, int32_t index, std::string text) {
  if (index < 0 || index >= kQ3CsCount) return;
  g.config[index] = std::move(text);
  g.config_changed.push_back(index);
}

// THE CALLS, by subject: each answers one call from its arguments (`a[0]` the call's number) and
// gives the module its result. A number no row names stops the match.
using Answer = int32_t (*)(Q3ModVm& m, const int32_t* a);

std::string text_of(Q3ModVm& m, const int32_t* a, int i) { return text_at(m.vm, a[i]); }
int32_t slot_of(int32_t n) { return n >= 0 && n < gc::kQ3MaxClients ? n : 0; }
int32_t nothing(Q3ModVm&, const int32_t*) { return 0; }

// Memory, texts and arithmetic every module kind shares (from call 100).
constexpr int32_t kSharedFirst = 100;
// A shared answer as a row of this host's table.
template <int32_t (*F)(Q3ModuleCore&, const int32_t*)>
int32_t core_row(Q3ModVm& m, const int32_t* a) {
  return F(m, a);
}
const std::array<Answer, 12> kShared = {
    &core_row<q3vm::fill_bytes>,
    &core_row<q3vm::copy_bytes>,
    &core_row<q3vm::copy_text>,
    &core_row<q3vm::sine>,
    &core_row<q3vm::cosine>,
    &core_row<q3vm::arc_tangent2>,
    &core_row<q3vm::square_root>,
    &multiply_frames,
    &view_axes,
    &square_to,
    &core_row<q3vm::round_down>,
    &core_row<q3vm::round_up>,
};

// The server's own calls (0 to 45), each subject's rows together.
constexpr int32_t kOwnCount = 46;
std::array<Answer, kOwnCount> own_calls() {
  std::array<Answer, kOwnCount> t{};
  // The console and the settings.
  t[0] = [](Q3ModVm& m, const int32_t* a) {
    m.g->printed += text_of(m, a, 1);
    return 0;
  };
  t[1] = [](Q3ModVm& m, const int32_t* a) {
    gp::qvm_raise(m.vm, "the mod's rules gave up: " + text_of(m, a, 1));
    return 0;
  };
  t[2] = [](Q3ModVm& m, const int32_t*) { return m.g->level.time; };
  t[3] = [](Q3ModVm& m, const int32_t* a) {
    return register_setting(m, a[1], text_of(m, a, 2), text_of(m, a, 3));
  };
  t[4] = [](Q3ModVm& m, const int32_t* a) { return refresh_setting(m, a[1]); };
  t[5] = [](Q3ModVm& m, const int32_t* a) {
    q3vm::set_setting(m, text_of(m, a, 1), text_of(m, a, 2));
    return 0;
  };
  t[6] = [](Q3ModVm& m, const int32_t* a) {
    return std::atoi(q3vm::setting_value(m, text_of(m, a, 1)).c_str());
  };
  t[7] = [](Q3ModVm& m, const int32_t* a) {
    return hand_text(m, a[2], a[3], q3vm::setting_value(m, text_of(m, a, 1)));
  };
  t[8] = [](Q3ModVm& m, const int32_t*) { return static_cast<int32_t>(m.words.size()); };
  t[9] = [](Q3ModVm& m, const int32_t* a) {
    const bool held = a[1] >= 0 && a[1] < static_cast<int32_t>(m.words.size());
    return hand_text(m, a[2], a[3], held ? m.words[static_cast<size_t>(a[1])] : std::string());
  };
  t[14] = [](Q3ModVm& m, const int32_t* a) {
    queue_console(m, text_of(m, a, 2));
    return 0;
  };
  // Files: read through the host, written under its folder, a folder listed by the host.
  t[10] = [](Q3ModVm& m, const int32_t* a) { return open_file(m, text_of(m, a, 1), a[2], a[3]); };
  t[11] = [](Q3ModVm& m, const int32_t* a) { return read_file(m, a[1], a[2], a[3]); };
  t[12] = [](Q3ModVm& m, const int32_t* a) { return write_file(m, a[1], a[2], a[3]); };
  t[13] = [](Q3ModVm& m, const int32_t* a) {
    close_file(m, a[1]);
    return 0;
  };
  t[38] = [](Q3ModVm& m, const int32_t* a) {
    return list_files(m, text_of(m, a, 1), text_of(m, a, 2), a[3], a[4]);
  };
  t[45] = [](Q3ModVm& m, const int32_t* a) { return seek_file(m, a[1], a[2], a[3]); };
  // Where the module keeps its world, its clients, their texts and commands.
  t[15] = [](Q3ModVm& m, const int32_t* a) {
    m.ents_at = a[1];
    m.ent_count = std::clamp(a[2], 0, gc::kQ3MaxEntities);
    m.ent_size = a[3];
    m.clients_at = a[4];
    m.client_size = a[5];
    return 0;
  };
  t[16] = [](Q3ModVm& m, const int32_t* a) {
    m.g->drops.push_back({slot_of(a[1]), text_of(m, a, 2)});
    return 0;
  };
  t[17] = [](Q3ModVm& m, const int32_t* a) {
    m.g->out.push_back({a[1], text_of(m, a, 2)});
    return 0;
  };
  t[18] = [](Q3ModVm& m, const int32_t* a) {
    set_text(*m.g, a[1], text_of(m, a, 2));
    return 0;
  };
  t[19] = [](Q3ModVm& m, const int32_t* a) {
    const bool held = a[1] >= 0 && a[1] < kQ3CsCount;
    return hand_text(m, a[2], a[3], held ? m.g->config[a[1]] : std::string());
  };
  t[20] = [](Q3ModVm& m, const int32_t* a) {
    return hand_text(m, a[2], a[3], m.g->user_info[slot_of(a[1])]);
  };
  t[21] = [](Q3ModVm& m, const int32_t* a) {
    m.g->user_info[slot_of(a[1])] = text_of(m, a, 2);
    return 0;
  };
  t[22] = [](Q3ModVm& m, const int32_t* a) {
    return hand_text(m, a[1], a[2], m.g->set.server_info);
  };
  t[34] = [](Q3ModVm&, const int32_t*) { return -1; };  // no slot for a bot: none play
  t[35] = &nothing;
  t[36] = [](Q3ModVm& m, const int32_t* a) {
    if (uint8_t* p = gp::qvm_ptr(m.vm, a[2], sizeof(gc::Q3Command), "a command"))
      std::memcpy(p, &m.g->last_cmd[slot_of(a[1])], sizeof(gc::Q3Command));
    return 0;
  };
  t[37] = [](Q3ModVm& m, const int32_t* a) {
    std::string token;
    const bool more = next_token(m, token);
    hand_text(m, a[1], a[2], token);
    return more ? 1 : 0;
  };
  t[39] = t[40] = &nothing;  // debug drawings: a server draws none
  t[41] = [](Q3ModVm& m, const int32_t* a) { return tell_date(m, a[1]); };
  // The world.
  t[23] = [](Q3ModVm& m, const int32_t* a) { return brush_model(m, a[1], text_of(m, a, 2)); };
  t[24] = t[43] = &trace_into;
  t[25] = [](Q3ModVm& m, const int32_t* a) {
    read_linked(m);
    return q3_point_contents(m.g->space, m.g->ents, vec_at(m.vm, a[1]), a[2]);
  };
  t[26] = t[27] = [](Q3ModVm& m, const int32_t* a) {
    return q3_sees(m.g->space, vec_at(m.vm, a[1]), vec_at(m.vm, a[2])) ? 1 : 0;
  };
  t[28] = [](Q3ModVm& m, const int32_t* a) {
    m.g->portals.push_back({number_of(m, a[1]), a[2] != 0});
    return 0;
  };
  t[29] = [](Q3ModVm&, const int32_t*) { return 1; };
  t[30] = [](Q3ModVm& m, const int32_t* a) { return link_entity(m, a[1], true); };
  t[31] = [](Q3ModVm& m, const int32_t* a) { return link_entity(m, a[1], false); };
  t[32] = &entities_in_box;
  t[33] = t[44] = &touches;
  t[42] = [](Q3ModVm& m, const int32_t* a) {
    if (uint8_t* p = gp::qvm_ptr(m.vm, a[1], 12, "a vector")) {
      const sh::Vec3f v = vec_at(m.vm, a[1]);
      put_vec(p, {gc::q3_snap(v.x), gc::q3_snap(v.y), gc::q3_snap(v.z)});
    }
    return 0;
  };
  return t;
}
const std::array<Answer, kOwnCount> kOwn = own_calls();

// The bots' library's calls: answered, with nothing behind them.
constexpr int32_t kBotsFirst = 200, kBotsEnd = 600;

int32_t answer(void* user, gp::Qvm& vm, const int32_t* a) {
  Q3ModVm& m = *static_cast<Q3ModVm*>(user);
  const int32_t n = a[0];
  Answer row = nullptr;
  if (n >= 0 && n < kOwnCount) row = kOwn[static_cast<size_t>(n)];
  if (n >= kSharedFirst && n < kSharedFirst + static_cast<int32_t>(kShared.size()))
    row = kShared[static_cast<size_t>(n - kSharedFirst)];
  if (n >= kBotsFirst && n < kBotsEnd) row = &nothing;
  if (row != nullptr) return row(m, a);
  gp::qvm_raise(vm, "the mod's rules asked for something this server does not have (call " +
                        std::to_string(n) + ")");
  return 0;
}

void hand_words(Q3ModVm& m, std::span<const std::string_view> words) {
  m.words.assign(words.begin(), words.end());
}

}  // namespace

bool q3_mod_take(Q3Game& g, std::span<const uint8_t> file, Q3ModHost host, std::string& error) {
  if (host.cvars == nullptr) {
    error = "a mod's rules need the server's settings";
    return false;
  }
  auto m = std::make_shared<Q3ModVm>();
  if (!gp::load_qvm(file, m->vm, error)) return false;
  m->image.assign(file.begin(), file.end());
  m->host = std::move(host);
  m->g = &g;
  m->vm.syscall = &answer;
  m->vm.user = m.get();
  // The bots' library is not here: a module starts none (the game's own rules seat ours).
  m->host.cvars->set("bot_enable", "0", con::Source::code, true);
  g.module = std::move(m);
  return true;
}

void q3_mod_start(Q3Game& g, std::string_view entities, const Q3Collide& map, int32_t time,
                  uint32_t seed, bool restart) {
  Q3ModVm& m = *g.module;
  std::string error;
  m.vm = gp::Qvm{};
  if (!gp::load_qvm(m.image, m.vm, error)) {
    g.fault = "the mod's rules could not be loaded again: " + error;
    return;
  }
  m.vm.syscall = &answer;
  m.vm.user = &m;
  m.ents_at = m.ent_count = m.ent_size = m.clients_at = m.client_size = 0;
  m.settings.clear();
  m.files.clear();
  m.entities = std::string(entities);
  m.entity_at = 0;
  g.fault.clear();
  for (Q3Ent& e : g.ents) e = Q3Ent{};
  g.level.time = time;
  q3_space_clear(g.space, map);
  enter(m, kStart, time, static_cast<int32_t>(seed), restart ? 1 : 0);
}

void q3_mod_end(Q3Game& g, bool restart) { enter(*g.module, kEnd, restart ? 1 : 0); }

std::string q3_mod_connect(Q3Game& g, int32_t n, bool first_time, bool is_bot) {
  Q3ModVm& m = *g.module;
  const int32_t refusal = enter(m, kConnect, n, first_time ? 1 : 0, is_bot ? 1 : 0);
  if (refusal == 0) return {};
  std::string why = text_at(m.vm, refusal);
  return why.empty() ? "Refused by the mod's rules." : why;
}

void q3_mod_begin(Q3Game& g, int32_t n) { enter(*g.module, kBegin, n); }
void q3_mod_user_info(Q3Game& g, int32_t n) { enter(*g.module, kUserInfo, n); }
void q3_mod_disconnect(Q3Game& g, int32_t n) { enter(*g.module, kLeave, n); }

void q3_mod_think(Q3Game& g, int32_t n, const gc::Q3Command& cmd) {
  g.last_cmd[n] = cmd;
  enter(*g.module, kThink, n);
}

void q3_mod_typed(Q3Game& g, int32_t n, std::span<const std::string_view> words) {
  hand_words(*g.module, words);
  enter(*g.module, kTyped, n);
}

bool q3_mod_console(Q3Game& g, std::span<const std::string_view> words) {
  hand_words(*g.module, words);
  return enter(*g.module, kConsole) != 0;
}

void q3_mod_frame(Q3Game& g, int32_t time) {
  g.level.previous_time = std::exchange(g.level.time, time);
  ++g.level.frame;
  enter(*g.module, kFrame, time);
}

}  // namespace shooters_edge::server
