// The compiled module's system calls that move and speak (qvm_server.hpp): walking and dropping
// to the floor, precaches, sounds and light styles, prints, message writes and multicasts, the
// console's lines and commands, map extensions and user info.
//
// ge:summary The compiled module's calls: moves, precaches, prints, writes, commands, extensions
// ge:keywords qvm syscall walkmove droptofloor precache bprint sprint multicast readcmd infokey
// ge:skill quakec shooter
// ge:test tests/shooters_edge_qvm_server_test.cpp
#include "shooters_edge/games/q1/server/qvm_calls_internal.hpp"

namespace shooters_edge::server {

using namespace detail::qvm_calls;

namespace detail::qvm_calls {

int32_t walkmove(QvmServer& s, int e, float yaw, float dist) {
  constexpr double kRadians = 3.14159265358979323846 * 2 / 360;
  sim::qvm_flush(s.q);
  const sh::Edict& ed = s.sv.edicts[static_cast<size_t>(e)];
  if ((ed.flags & (sh::kFlagOnGround | sh::kFlagFly | sh::kFlagSwim)) == 0) return 0;
  const double r = static_cast<double>(yaw) * kRadians;
  const sh::Vec3f move{static_cast<float>(libm::cos(r) * dist),
                       static_cast<float>(libm::sin(r) * dist), 0};
  const Kept k = keep(s);
  const int enemy = sim::entity_from_value(s.q, sim::field_i(s.q, e, F.enemy));
  const bool ok = step_move(s.sv, e, move, enemy < 0 ? 0 : enemy, true);
  sim::qvm_refresh(s.q);
  restore(s, k);
  return ok ? 1 : 0;
}

// MOVETOGOAL on `self`: the one chase (builtins.hpp's move_to_goal) over the module's record.
int32_t movetogoal(QvmServer& s, float dist) {
  const int self = sim::global_entity(s.q, G.self);
  if (self <= 0) return 0;
  const int goal = sim::entity_from_value(s.q, sim::field_i(s.q, self, F.goalentity));
  sim::qvm_flush(s.q);
  const ChaseFields f{
      &s.q,
      [](void* c, int e) {
        return sim::field_f(*static_cast<sim::QvmProgram*>(c), e, F.ideal_yaw);
      },
      [](void* c, int e, float yaw) {
        sim::set_field_f(*static_cast<sim::QvmProgram*>(c), e, F.ideal_yaw, yaw);
      },
      [](void* c, int e) {
        return sim::field_f(*static_cast<sim::QvmProgram*>(c), e, F.yaw_speed);
      },
      [](void* c, int e) {
        auto& q = *static_cast<sim::QvmProgram*>(c);
        const int n = sim::entity_from_value(q, sim::field_i(q, e, F.enemy));
        return n < 0 ? 0 : n;
      },
  };
  const Kept k = keep(s);
  move_to_goal(s.sv, s.rng, f, self, goal < 0 ? 0 : goal, dist);
  sim::qvm_refresh(s.q);
  restore(s, k);
  return 0;
}

int32_t droptofloor(QvmServer& s, int e) {
  sim::qvm_flush(s.q);
  sh::Edict& ed = s.sv.edicts[static_cast<size_t>(e)];
  sh::Vec3f end = ed.origin;
  end.z = end.z - 256;
  const sh::HullTrace tr =
      sh::trace_move(s.sv, ed.origin, ed.mins, ed.maxs, end, sh::kTraceNormal, e);
  if (tr.fraction == 1 || tr.allsolid) return 0;
  ed.origin = tr.endpos;
  sh::link_edict(s.sv, e, false);
  ed.flags |= sh::kFlagOnGround;
  ed.groundentity = tr.ent < 0 ? 0 : tr.ent;
  sim::qvm_refresh(s.q);
  return 1;
}

// ---- sound and precache ----

bool good_name(std::string_view n) { return !n.empty() && static_cast<unsigned char>(n[0]) > ' '; }

void precache(QvmServer& s, int32_t at, std::vector<std::string>& list, int cap, const char* what) {
  const std::string name = text(s, at, what);
  if (!vm_of(s).fault.empty()) return;
  if (!s.loading) {
    fail(s, std::string(what) + ": only while the map loads");
    return;
  }
  if (!good_name(name)) {
    fail(s, std::string(what) + ": Bad string");
    return;
  }
  if (list_index(list, name) > 0) return;
  if (static_cast<int>(list.size()) >= cap) {
    fail(s, std::string(what) + ": the list is full (" + std::to_string(cap) + ")");
    return;
  }
  list.push_back(name);
}

int32_t precache_vwep(QvmServer& s, int32_t at) {
  const std::string name = text(s, at, "precache_vwep_model");
  if (!vm_of(s).fault.empty()) return 0;
  if (!s.loading) return fail(s, "precache_vwep_model: only while the map loads");
  if (!good_name(name) || name.find_first_of("\"; \n\t") != std::string::npos)
    return fail(s, "precache_vwep_model: bad name (empty, or a quote, ';', space or newline)");
  if (static_cast<int>(s.vwep.size()) >= kMaxVwep)
    return fail(s, "precache_vwep_model: the list is full (32)");
  s.vwep.push_back(name);
  return static_cast<int32_t>(s.vwep.size() - 1);
}

void sound(QvmServer& s, int e, int32_t channel, int32_t sample_at, float volume,
           float attenuation) {
  const std::string sample = text(s, sample_at, "sound");
  if (!vm_of(s).fault.empty()) return;
  const auto vol255 = static_cast<int32_t>(static_cast<double>(volume) * 255);
  if (vol255 < 0 || vol255 > 255) {
    fail(s, "sound: volume out of 0..1");
    return;
  }
  if (!(attenuation >= 0 && attenuation <= 4)) {
    fail(s, "sound: attenuation out of 0..4");
    return;
  }
  if (channel < 0 || channel > 15) {
    fail(s, "sound: channel out of 0..15");
    return;
  }
  const int index = list_index(s.sounds, sample);
  if (index < 0) {
    qvm_print(s, "no precache: " + sample);
    return;
  }
  sh::Vec3f at = sim::field_v(s.q, e, F.origin);
  const int solid = static_cast<int>(sim::field_f(s.q, e, F.solid));
  const int modelindex = static_cast<int>(sim::field_f(s.q, e, F.modelindex));
  if (solid == sh::kSolidBsp || (solid == sh::kSolidTrigger && modelindex == 0))
    at = at + (sim::field_v(s.q, e, F.mins) + sim::field_v(s.q, e, F.maxs)) * 0.5f;
  const bool all = (channel & 8) != 0 || !s.cvars.find("sv_phs")->on();
  NetEvent ev;
  ev.kind = EventKind::sound;
  ev.reliable = (channel & 8) != 0;
  ev.to = all ? everyone(s) : reaching(s, at, false);
  ev.ent = e;
  ev.level = channel & 7;
  ev.origin = at;
  ev.values[0] = static_cast<float>(vol255);
  ev.values[1] = attenuation;
  ev.text = sample;
  push(s, std::move(ev));
  sh::start_sound(s.sv, e, channel & 7, s.sounds[static_cast<size_t>(index)].c_str(), volume,
                  attenuation);
}

void ambientsound(QvmServer& s, sh::Vec3f pos, int32_t sample_at, float vol, float att) {
  const std::string sample = text(s, sample_at, "ambientsound");
  if (!vm_of(s).fault.empty()) return;
  if (list_index(s.sounds, sample) < 0) {
    qvm_print(s, "no precache: " + sample);
    return;
  }
  NetEvent ev;
  ev.kind = EventKind::ambient;
  ev.to = everyone(s);
  ev.reliable = true;
  ev.origin = pos;
  ev.values[0] = static_cast<float>(static_cast<int32_t>(static_cast<double>(vol) * 255));
  ev.values[1] = static_cast<float>(static_cast<int32_t>(static_cast<double>(att) * 64));
  ev.text = sample;
  push(s, std::move(ev));
}

void lightstyle(QvmServer& s, int32_t style, int32_t at) {
  const std::string value = text(s, at, "lightstyle");
  if (!vm_of(s).fault.empty()) return;
  if (style < 0 || style >= kLightStyles) {
    fail(s, "lightstyle: style out of 0..63");
    return;
  }
  s.lightstyles[style] = value;
  if (s.loading) return;  // the signon carries the styles a loading map sets
  NetEvent ev;
  ev.kind = EventKind::lightstyle;
  ev.to = everyone(s);
  ev.reliable = true;
  ev.level = style;
  ev.text = value;
  push(s, std::move(ev));
}

// ---- prints ----

void bprint(QvmServer& s, int32_t level, int32_t at, int32_t flags) {
  const std::string t = text(s, at, "bprint");
  if (!vm_of(s).fault.empty()) return;
  if ((flags & 8) == 0 && !t.empty()) qvm_print(s, t);
  if ((flags & 2) != 0) return;  // not to clients
  NetEvent ev;
  ev.kind = EventKind::print;
  ev.to = everyone(s);
  ev.reliable = true;
  ev.level = level;
  ev.text = t;
  push(s, std::move(ev));
}

void sprint(QvmServer& s, int32_t n, int32_t level, int32_t at) {
  const std::string t = text(s, at, "sprint");
  if (!vm_of(s).fault.empty()) return;
  if (client_slot(s, n) < 0) {
    qvm_print(s, "tried to sprint to a non-client");
    return;
  }
  NetEvent ev;
  ev.kind = EventKind::print;
  ev.to = 1u << (n - 1);
  ev.reliable = true;
  ev.ent = n;
  ev.level = level;
  ev.text = t;
  push(s, std::move(ev));
}

void centerprint(QvmServer& s, int32_t n, int32_t at) {
  const std::string t = text(s, at, "centerprint");
  if (!vm_of(s).fault.empty()) return;
  if (client_slot(s, n) < 0) {
    qvm_print(s, "tried to centerprint to a non-client");
    return;
  }
  NetEvent ev;
  ev.kind = EventKind::centerprint;
  ev.to = 1u << (n - 1);
  ev.reliable = true;
  ev.ent = n;
  ev.text = t;
  push(s, std::move(ev));
}

void stuffcmd(QvmServer& s, int32_t n, int32_t at, int32_t flags) {
  const std::string t = text(s, at, "stuffcmd");
  if (!vm_of(s).fault.empty() || (flags & 2) != 0) return;  // flag 2: the demo's alone
  const int slot = client_slot(s, n);
  if (slot < 0) {
    fail(s, "stuffcmd: entity " + std::to_string(n) + " is not a client");
    return;
  }
  ClientInfo& c = s.clients[slot];
  if (t == "disconnect\n") {
    c.drop = true;
    NetEvent ev;
    ev.kind = EventKind::drop;
    ev.to = 1u << slot;
    ev.ent = n;
    push(s, std::move(ev));
    return;
  }
  if (c.stuff.size() + t.size() > static_cast<size_t>(kStuffBytes) * 4) {
    qvm_print(s, "stuffcmd: the client's pending command text overflowed; dropped");
    c.stuff.clear();
    return;
  }
  c.stuff += t;
  const size_t nl = c.stuff.rfind('\n');
  if (nl == std::string::npos) return;
  NetEvent ev;
  ev.kind = EventKind::stuffcmd;
  ev.to = 1u << slot;
  ev.reliable = true;
  ev.ent = n;
  ev.text = c.stuff.substr(0, nl + 1);
  c.stuff.erase(0, nl + 1);
  push(s, std::move(ev));
}

void logfrag(QvmServer& s, int32_t killer_n, int32_t killed_n) {
  const int killer = client_slot(s, killer_n), killed = client_slot(s, killed_n);
  if (killer < 0 || killed < 0) return;
  s.frag_log.push_back("\\" + info_value(s.clients[killer].userinfo, "name") + "\\" +
                       info_value(s.clients[killed].userinfo, "name") + "\\\n");
}

// ---- messages ----

void put_le(std::vector<uint8_t>& b, uint32_t v, int bytes) {
  for (int i = 0; i < bytes; i++) b.push_back(static_cast<uint8_t>((v >> (8 * i)) & 0xff));
}

std::vector<uint8_t>* dest_buffer(QvmServer& s, int32_t dest) {
  switch (dest) {
    case 0:
      return &s.out.unreliable;
    case 1: {
      const int e = sim::global_entity(s.q, G.msg_entity);
      if (client_slot(s, e) < 0) {
        fail(s, "write to one client: msg_entity is not a client (1..32)");
        return nullptr;
      }
      return &s.out.one[e - 1];
    }
    case 2:
      return &s.out.all;
    case 3:
      if (!s.loading) {
        fail(s, "write to the signon (destination 3) only while the map loads");
        return nullptr;
      }
      return &s.out.init;
    case 4:
      return &s.out.multicast;
    default:
      fail(s, "write: bad destination " + std::to_string(dest) + " (0..4)");
      return nullptr;
  }
}

void write(QvmServer& s, int number, const int32_t* a) {
  if (!has_entities(s, "write")) return;
  std::vector<uint8_t>* b = dest_buffer(s, a[1]);
  if (b == nullptr) return;
  const auto v = static_cast<uint32_t>(a[2]);
  switch (number) {
    case 37:
    case 38:
      put_le(*b, v, 1);
      break;
    case 39:
    case 44:
      put_le(*b, v, 2);
      break;
    case 40:
      put_le(*b, v, 4);
      break;
    case 41:
      encode(*b, WriteKind::angle, fa(a, 2), "");
      break;
    case 42:
      encode(*b, WriteKind::coord, fa(a, 2), "");
      break;
    case 43: {
      const std::string t = text(s, a[2], "writestring");
      if (vm_of(s).fault.empty()) encode(*b, WriteKind::string, 0, t.c_str());
      break;
    }
    default:
      break;
  }
}

void multicast(QvmServer& s, sh::Vec3f at, int32_t to) {
  if (to < 0 || to > 5) {
    fail(s, "multicast: bad destination (0..5)");
    return;
  }
  NetEvent ev;
  ev.kind = EventKind::multicast;
  ev.reliable = to >= 3;
  const int kind = to % 3;
  ev.to = kind == 0 ? everyone(s) : reaching(s, at, kind == 2);
  ev.level = to;
  ev.origin = at;
  ev.bytes = s.out.multicast;
  s.out.multicast.clear();
  push(s, std::move(ev));
}

// ---- cvars and the console ----

void cvar_set(QvmServer& s, const std::string& name, const std::string& value) {
  if (s.cvars.find(name) == nullptr) {
    if (s.cvars.find("developer")->on()) qvm_print(s, "cvar_set: variable " + name + " not found");
    return;
  }
  s.cvars.set(name, value, ge::console::Source::code);
  apply_settings(s, s.tracer.get());
}

std::string float_text(float v) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.8g", static_cast<double>(v));
  return buf;
}

// Runs console lines with the module's view of the world kept consistent around them.
void run_lines(QvmServer& s) {
  sim::qvm_flush(s.q);
  const Kept k = keep(s);
  qvm_run_buffer(s);
  if (s.q.data.ents != 0) restore(s, k);
  sim::qvm_refresh(s.q);
}

int32_t readcmd(QvmServer& s, int32_t line_at, int32_t buf, int32_t size) {
  const std::string line = text(s, line_at, "readcmd");
  if (!vm_of(s).fault.empty()) return 0;
  run_lines(s);
  const bool was = s.capturing;
  const std::string outer = s.capture;
  s.capturing = true;
  s.capture.clear();
  s.command_buffer += line;
  if (s.command_buffer.empty() || s.command_buffer.back() != '\n') s.command_buffer += '\n';
  run_lines(s);
  const std::string got = s.capture;
  s.capturing = was;
  s.capture = outer;
  put(s, buf, size, got, "readcmd");
  return 0;
}

void redirectcmd(QvmServer& s, int32_t client_at, int32_t line_at) {
  const int e = address(s, client_at, "redirectcmd");
  if (e < 0) return;
  const int slot = client_slot(s, e);
  if (slot < 0) {
    fail(s, "redirectcmd: not a client");
    return;
  }
  const std::string line = text(s, line_at, "redirectcmd");
  if (!vm_of(s).fault.empty()) return;
  if (s.capturing) {
    s.command_buffer += line + "\n";
    run_lines(s);
    return;
  }
  s.capturing = true;
  s.capture.clear();
  s.command_buffer += line + "\n";
  run_lines(s);
  s.capturing = false;
  for (size_t at = 0, pieces = 0; at < s.capture.size() && pieces < 128;
       at += kCaptureBytes, pieces++) {
    NetEvent ev;
    ev.kind = EventKind::print;
    ev.to = 1u << slot;
    ev.reliable = true;
    ev.level = kPrintHigh;
    ev.text = s.capture.substr(at, kCaptureBytes);
    push(s, std::move(ev));
  }
  s.capture.clear();
}

int32_t map_extension(QvmServer& s, int32_t name_at, int32_t num) {
  if (name_at == 0) return num < 94 ? -2 : -1;
  const std::string name = text(s, name_at, "map_extension");
  if (!vm_of(s).fault.empty()) return 0;
  if (num < 256 || num - 256 >= 256) return -2;
  int id = 0;
  if (name == "MapExtFieldPtr") id = kBindMapExt;
  if (name == "SetExtFieldPtr") id = kBindSetExt;
  if (name == "GetExtFieldPtr") id = kBindGetExt;
  if (id == 0) return -1;
  s.bound[num - 256] = id;
  return num;
}

int32_t ext_token(QvmServer& s, int32_t name_at) {
  const std::string name = text(s, name_at, "MapExtFieldPtr");
  if (name == "alpha") return 0x4500 | kExtAlpha;
  if (name == "colormod") return 0x4500 | kExtColormod;
  return 0;
}

int32_t ext_copy(QvmServer& s, bool set, int32_t ent_at, int32_t token, int32_t mem, int32_t size) {
  const char* what = set ? "SetExtFieldPtr" : "GetExtFieldPtr";
  const int e = address(s, ent_at, what);
  if (e < 0) return 0;
  const int id = (token & ~0xff) == 0x4500 ? token & 0xff : 0;
  const bool ok =
      (id == kExtAlpha && size == 4) || (id == kExtColormod && (size == 4 || size == 12));
  if (!ok) {
    qvm_print(s, std::string(what) + ": Corrupt field reference or size out of bounds");
    return 0;
  }
  uint8_t* p = pg::qvm_ptr(vm_of(s), mem, static_cast<uint32_t>(size), what);
  if (p == nullptr) return 0;
  pg::EntityExtras& x = s.extras[static_cast<size_t>(e)];
  float v[3] = {0, 0, 0};
  if (id == kExtAlpha) {
    if (set) {
      std::memcpy(v, p, 4);
      x.has_alpha = v[0] != 0;
      x.alpha = v[0];
    } else {
      v[0] = x.has_alpha ? x.alpha : 0.0f;
      std::memcpy(p, v, 4);
    }
  } else {
    if (set) {
      std::memcpy(v, p, static_cast<size_t>(size));
      x.has_colormod = true;
      for (int i = 0; i < size / 4; i++) x.colormod[i] = v[i];
    } else {
      for (int i = 0; i < 3; i++) v[i] = x.has_colormod ? x.colormod[i] : 0.0f;
      std::memcpy(p, v, static_cast<size_t>(size));
    }
  }
  return 1;
}

// ---- info strings ----

std::string infokey(QvmServer& s, int32_t n, const std::string& key) {
  if (n == 0) {
    if (!key.empty() && key[0] == '\\') {
      static constexpr const char* kKnown[] = {
          "date_str", "ip",     "realip",  "download", "ping",      "*userid", "login",
          "*VIP",     "*state", "netname", "mapname",  "modelname", "version", "servername"};
      const std::string k = key.substr(1);
      for (const char* x : kKnown)
        if (k == x) return "yes";
      return "no";
    }
    if (key == "date_str") return date_text(s.opt.clock(s.opt.clock_ctx, s.sv.time));
    if (key == "mapname") return s.map_name;
    if (key == "modelname") return "maps/" + s.map_name + ".bsp";
    if (key == "version") return s.opt.version;
    if (key == "servername") {
      const ge::console::Cvar* h = s.cvars.find("hostname");
      return h != nullptr ? h->value : "";
    }
    std::string v = info_value(s.serverinfo, key);
    if (v.empty()) v = info_value(s.localinfo, key);
    return v;
  }
  const int slot = client_slot(s, n);
  if (n < 1 || n > sh::kMaxClients) return {};
  if (key == "*state") return slot < 0 ? "free" : "spawned";
  if (slot < 0) return {};
  const ClientInfo& c = s.clients[slot];
  if (key == "ip" || key == "realip") {
    const size_t colon = c.address.rfind(':');
    return colon == std::string::npos ? c.address : c.address.substr(0, colon);
  }
  if (key == "download") return "-1";
  if (key == "ping") return std::to_string(c.ping_ms);
  if (key == "*userid") return std::to_string(c.userid);
  if (key == "login") return "";
  if (key == "*VIP") return "0";
  if (key == "netname") return info_value(c.userinfo, "name");
  return info_value(c.userinfo, key);
}

void setuserinfo(QvmServer& s, int32_t n, int32_t key_at, int32_t value_at, int32_t flags) {
  const std::string key = text(s, key_at, "setuserinfo");
  const std::string value = text(s, value_at, "setuserinfo");
  if (!vm_of(s).fault.empty()) return;
  if (key.find("&c") != std::string::npos || key.find("&r") != std::string::npos ||
      value.find("&c") != std::string::npos || value.find("&r") != std::string::npos)
    return;
  const int slot = client_slot(s, n);
  if (slot < 0) {
    qvm_print(s, "setuserinfo: not a client");
    return;
  }
  (void)flags;  // a star key is kept like any other
  sim::qvm_flush(s.q);
  const Kept k = keep(s);
  qvm_set_user_info(s, slot, key.substr(0, 64), value.substr(0, 64));
  restore(s, k);
  sim::qvm_refresh(s.q);
}

}  // namespace detail::qvm_calls

}  // namespace shooters_edge::server
