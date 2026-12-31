// THE RULES' RECORDER (porting/parity/q3-game/README.md): runs the reference's own game module,
// compiled by the reference's module compiler (build.sh), on our module VM beside our rules in
// C++, over the recorded matches of games/shooters_edge/games/q3/server/q3_scenarios, and compares
// the two after EVERY step a server takes: each entity's wire state and server part, each player's
// state, the numbered texts, what clients and the console were sent, who was dropped, the doors'
// portals, the log. It then writes tests/golden/shooters_edge_q3_game.txt from our rules' run.
//
// The module asks this host for everything a server gives a game module. The world's half
// (links, traces, contents, boxes) answers from OUR entity space (q3_space.hpp) over mirrors of
// the module's entities, through the same collision our rules run on, so the comparison holds
// the RULES; settings are a table of texts as a server's console keeps them.
//
//   q3_game_recorder <qagame.qvm> <golden.txt> [--check] [--only=NAME] [--trace]
//
// --check writes nothing; --only plays one scenario; --trace prints every step.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "gen3/text.hpp"
#include "quakec/qvm.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/games/q3/net/q3_delta.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"

namespace {

namespace gc = ge::classic;
namespace gp = ge::quakec;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

// The module's entity, by offset: the wire state, then the server's part (which opens with a
// second, unused wire state), the client pointer, in use, the class name's address.
constexpr int kEntShared = 416, kEntInUse = 520, kEntClass = 524;
// The server's part as the module lays it out.
struct SharedWire {
  int32_t linked, link_count, sv_flags, single_client, brush_model;
  float mins[3], maxs[3];
  int32_t contents;
  float absmin[3], absmax[3], origin[3], angles[3];
  int32_t owner;
};
static_assert(sizeof(SharedWire) == 100);
// The module's trace record, by offset.
constexpr int kTrAllSolid = 0, kTrStartSolid = 4, kTrFraction = 8, kTrEnd = 12, kTrNormal = 24,
              kTrSurface = 44, kTrContents = 48, kTrEntity = 52, kTrSize = 56;
// The module's entry commands.
enum {
  kInit,
  kShutdown,
  kConnect,
  kBegin,
  kUserInfo,
  kDisconnect,
  kTyped,
  kThink,
  kFrame,
  kConsole
};

struct Cvar {
  std::string name, value;
  int32_t changes = 1;
};

struct Host {
  gp::Qvm vm;
  std::vector<uint8_t> image;
  sv::Q3Collide map;
  bool show_calls = false;
  size_t console_at_step = 0;  // the console lines there were when the step began
  int32_t ents_addr = 0, ent_count = 0, ent_size = 0, clients_addr = 0, client_size = 0;
  sv::Q3Space space;
  std::unique_ptr<sv::Q3Ent[]> mirror = std::make_unique<sv::Q3Ent[]>(gc::kQ3MaxEntities);
  std::vector<Cvar> cvars;
  std::string config[sv::kQ3CsCount];
  std::string user_info[gc::kQ3MaxClients];
  gc::Q3Command last_cmd[gc::kQ3MaxClients] = {};
  std::vector<sv::Q3ClientText> out, drops;
  std::vector<std::string> console;
  std::vector<sv::Q3Game::PortalChange> portals;
  std::string log, printed;
  std::vector<std::string> args;
  std::string entity_text;
  size_t entity_at = 0;
  bool entity_done = false;
  std::string refusal;

  Cvar& cvar(std::string_view name, std::string_view fallback = {}) {
    for (Cvar& c : cvars)
      if (ge::gen3::same_text(c.name, name)) return c;
    cvars.push_back({std::string(name), std::string(fallback)});
    return cvars.back();
  }
  void set(std::string_view name, std::string_view value) {
    Cvar& c = cvar(name, value);
    if (c.value == value) return;
    c.value = std::string(value);
    ++c.changes;
  }
  uint8_t* ent(int32_t n, uint32_t size = 528) {
    return gp::qvm_ptr(vm, ents_addr + n * ent_size, size, "an entity");
  }
  int32_t ent_number(int32_t addr) const { return ent_size ? (addr - ents_addr) / ent_size : 0; }
  // The module's entity into its mirror, and the mirror's wire state and server part back.
  void pull(int32_t n) {
    const uint8_t* p = ent(n);
    if (!p) return;
    sv::Q3Ent& e = mirror[n];
    std::memcpy(&e.s, p, sizeof e.s);
    SharedWire w;
    std::memcpy(&w, p + kEntShared, sizeof w);
    e.r.linked = w.linked != 0;
    e.r.link_count = w.link_count;
    e.r.sv_flags = w.sv_flags;
    e.r.single_client = w.single_client;
    e.r.brush_model = w.brush_model != 0;
    e.r.mins = {w.mins[0], w.mins[1], w.mins[2]};
    e.r.maxs = {w.maxs[0], w.maxs[1], w.maxs[2]};
    e.r.contents = w.contents;
    e.r.absmin = {w.absmin[0], w.absmin[1], w.absmin[2]};
    e.r.absmax = {w.absmax[0], w.absmax[1], w.absmax[2]};
    e.r.origin = {w.origin[0], w.origin[1], w.origin[2]};
    e.r.angles = {w.angles[0], w.angles[1], w.angles[2]};
    e.r.owner = w.owner;
  }
  static SharedWire wire(const sv::Q3Shared& r) {
    return {r.linked,
            r.link_count,
            r.sv_flags,
            r.single_client,
            r.brush_model,
            {r.mins.x, r.mins.y, r.mins.z},
            {r.maxs.x, r.maxs.y, r.maxs.z},
            r.contents,
            {r.absmin.x, r.absmin.y, r.absmin.z},
            {r.absmax.x, r.absmax.y, r.absmax.z},
            {r.origin.x, r.origin.y, r.origin.z},
            {r.angles.x, r.angles.y, r.angles.z},
            r.owner};
  }
  void push(int32_t n) {
    uint8_t* p = ent(n);
    if (!p) return;
    const sv::Q3Ent& e = mirror[n];
    std::memcpy(p, &e.s, sizeof e.s);
    const SharedWire w = wire(e.r);
    std::memcpy(p + kEntShared, &w, sizeof w);
  }
  // Every linked entity as the module has it now: it moves and changes them without a word.
  void pull_linked() {
    for (int32_t n = 0; n < ent_count; ++n)
      if (space.sector_of[n] >= 0) pull(n);
  }
};

sh::Vec3f read_vec(gp::Qvm& vm, int32_t addr) {
  float v[3] = {};
  if (addr == 0) return {};
  if (const uint8_t* p = gp::qvm_ptr(vm, addr, 12, "a vector")) std::memcpy(v, p, 12);
  return {v[0], v[1], v[2]};
}

void write_vec(gp::Qvm& vm, int32_t addr, sh::Vec3f v) {
  const float f[3] = {v.x, v.y, v.z};
  if (uint8_t* p = gp::qvm_ptr(vm, addr, 12, "a vector")) std::memcpy(p, f, 12);
}

// A setting's text as the module's record of it.
void write_cvar(Host& h, int32_t addr, int32_t handle) {
  const Cvar& c = h.cvars[static_cast<size_t>(handle)];
  uint8_t* p = gp::qvm_ptr(h.vm, addr, 16 + 256, "a setting's record");
  if (!p) return;
  const float value = static_cast<float>(std::atof(c.value.c_str()));
  const int32_t whole = std::atoi(c.value.c_str());
  std::memcpy(p, &handle, 4);
  std::memcpy(p + 4, &c.changes, 4);
  std::memcpy(p + 8, &value, 4);
  std::memcpy(p + 12, &whole, 4);
  std::memset(p + 16, 0, 256);
  std::memcpy(p + 16, c.value.data(), std::min<size_t>(c.value.size(), 255));
}

// The next token of the map's entity text, as a server hands them out: blanks and comments
// skipped, a quoted run one token.
bool entity_token(Host& h, std::string& token) {
  token.clear();
  const std::string& t = h.entity_text;
  size_t& at = h.entity_at;
  if (h.entity_done) return false;
  for (;;) {
    while (at < t.size() && static_cast<unsigned char>(t[at]) <= ' ') ++at;
    if (at >= t.size()) {
      h.entity_done = true;
      return false;
    }
    if (t.compare(at, 2, "//") == 0) {
      while (at < t.size() && t[at] != '\n') ++at;
    } else if (t.compare(at, 2, "/*") == 0) {
      const size_t close = t.find("*/", at);
      at = close == t.npos ? t.size() : close + 2;
    } else {
      break;
    }
  }
  if (t[at] == '"') {
    const size_t close = std::min(t.find('"', at + 1), t.size());
    token = t.substr(at + 1, close - at - 1);
    at = std::min(close + 1, t.size());
    return true;
  }
  const size_t from = at;
  while (at < t.size() && static_cast<unsigned char>(t[at]) > ' ') ++at;
  token = t.substr(from, at - from);
  return true;
}

int32_t syscall(void* user, gp::Qvm& vm, const int32_t* a) {
  auto& h = *static_cast<Host*>(user);
  const auto f = [](int32_t bits) { return gp::qvm_float(bits); };
  const auto text = [&](int32_t addr) { return std::string(gp::qvm_string(vm, addr, "a text")); };
  if (h.show_calls && a[0] < 100) {
    std::printf("    call %d:", a[0]);
    for (int i = 1; i < 8; ++i) std::printf(" %d", a[i]);
    if (a[0] == 24 || a[0] == 43) {
      const sh::Vec3f from = read_vec(vm, a[2]), to = read_vec(vm, a[5]);
      std::printf(" from %g %g %g to %g %g %g", static_cast<double>(from.x),
                  static_cast<double>(from.y), static_cast<double>(from.z),
                  static_cast<double>(to.x), static_cast<double>(to.y), static_cast<double>(to.z));
    }
    std::printf("\n");
  }
  switch (a[0]) {
    case 0:
      h.printed += text(a[1]);
      return 0;
    case 1:
      gp::qvm_raise(vm, "the module called its error: " + text(a[1]));
      return 0;
    case 2:  // the wall clock
      return 0;
    case 3: {  // register a setting (record, name, default, flags)
      const Cvar& c = h.cvar(text(a[2]), text(a[3]));
      if (a[1]) write_cvar(h, a[1], static_cast<int32_t>(&c - h.cvars.data()));
      return 0;
    }
    case 4: {  // bring a setting's record up to date
      const uint8_t* p = gp::qvm_ptr(vm, a[1], 8, "a setting's record");
      if (!p) return 0;
      int32_t handle, changes;
      std::memcpy(&handle, p, 4);
      std::memcpy(&changes, p + 4, 4);
      if (handle < 0 || static_cast<size_t>(handle) >= h.cvars.size()) return 0;
      if (h.cvars[static_cast<size_t>(handle)].changes != changes) write_cvar(h, a[1], handle);
      return 0;
    }
    case 5:
      h.set(text(a[1]), text(a[2]));
      return 0;
    case 6:
      return std::atoi(h.cvar(text(a[1])).value.c_str());
    case 7:
      gp::qvm_put_string(vm, a[2], a[3], h.cvar(text(a[1])).value, "a setting's text");
      return 0;
    case 8:
      return static_cast<int32_t>(h.args.size());
    case 9:
      gp::qvm_put_string(vm, a[2], a[3],
                         static_cast<size_t>(a[1]) < h.args.size()
                             ? h.args[static_cast<size_t>(a[1])]
                             : std::string(),
                         "an argument");
      return 0;
    case 10:  // open a file (path, handle, mode): only the log is ever there
      if (a[3] == 0) {
        if (a[2]) gp::qvm_set_word(vm, a[2], 0);
        return -1;
      }
      if (a[2]) gp::qvm_set_word(vm, a[2], 1);
      return 0;
    case 11:
      return 0;
    case 12:  // write (buffer, length, handle)
      if (const uint8_t* p = gp::qvm_ptr(vm, a[1], static_cast<uint32_t>(a[2]), "a log line"))
        h.log.append(reinterpret_cast<const char*>(p), static_cast<size_t>(a[2]));
      return 0;
    case 13:
      return 0;
    case 14: {  // a line for the server's console
      std::string line = text(a[2]);
      while (!line.empty() && line.back() == '\n') line.pop_back();
      // A setting's name alone has the console show it: our rules print the list themselves.
      if (line == "g_banIPs") return 0;
      // A duel's end can ask for its restart twice in one step; our rules ask once.
      if (line == "map_restart 0" && h.console.size() > h.console_at_step &&
          h.console.back() == line)
        return 0;
      h.console.push_back(std::move(line));
      return 0;
    }
    case 15:
      h.ents_addr = a[1];
      h.ent_count = a[2];
      h.ent_size = a[3];
      h.clients_addr = a[4];
      h.client_size = a[5];
      return 0;
    case 16:  // drop a client: his connection the server's to close, the match told at once
      h.drops.push_back({a[1], text(a[2])});
      gp::qvm_call(vm, kDisconnect, a[1]);
      return 0;
    case 17:
      h.out.push_back({a[1], text(a[2])});
      return 0;
    case 18:
      if (a[1] >= 0 && a[1] < sv::kQ3CsCount) h.config[a[1]] = text(a[2]);
      return 0;
    case 19:
      gp::qvm_put_string(vm, a[2], a[3], a[1] >= 0 && a[1] < sv::kQ3CsCount ? h.config[a[1]] : "",
                         "a numbered text");
      return 0;
    case 20:
      gp::qvm_put_string(vm, a[2], a[3], h.user_info[a[1] & 63], "a client's info");
      return 0;
    case 21:
      h.user_info[a[1] & 63] = text(a[2]);
      return 0;
    case 22:
      gp::qvm_put_string(vm, a[1], a[2], h.cvar("the_server_info").value, "the server's info");
      return 0;
    case 23: {  // an inline model's box and contents for an entity (entity, "*7")
      const int32_t n = h.ent_number(a[1]);
      h.pull(n);
      const std::string name = text(a[2]);
      h.mirror[n].s.model = std::atoi(name.c_str() + 1);
      sv::q3_set_brush_model(h.space, h.mirror[n], h.mirror[n].s.model);
      h.push(n);
      return 0;
    }
    case 24:
    case 43: {  // trace (results, start, mins, maxs, end, pass, mask)
      h.pull_linked();
      const gc::Q3Trace t =
          sv::q3_trace(h.space, h.mirror.get(), read_vec(vm, a[2]), read_vec(vm, a[3]),
                       read_vec(vm, a[4]), read_vec(vm, a[5]), a[6], a[7]);
      uint8_t* out = gp::qvm_ptr(vm, a[1], kTrSize, "a trace");
      if (!out) return 0;
      std::memset(out, 0, kTrSize);
      const int32_t all = t.all_solid, start = t.start_solid;
      const float end[3] = {t.end.x, t.end.y, t.end.z};
      const float normal[3] = {t.normal.x, t.normal.y, t.normal.z};
      std::memcpy(out + kTrAllSolid, &all, 4);
      std::memcpy(out + kTrStartSolid, &start, 4);
      std::memcpy(out + kTrFraction, &t.fraction, 4);
      std::memcpy(out + kTrEnd, end, 12);
      std::memcpy(out + kTrNormal, normal, 12);
      std::memcpy(out + kTrSurface, &t.surface_flags, 4);
      std::memcpy(out + kTrContents, &t.contents, 4);
      std::memcpy(out + kTrEntity, &t.entity, 4);
      return 0;
    }
    case 25:
      h.pull_linked();
      return sv::q3_point_contents(h.space, h.mirror.get(), read_vec(vm, a[1]), a[2]);
    case 26:
    case 27:
    case 29:  // sight and areas: the hall is one room
      return 1;
    case 28:
      h.portals.push_back({h.ent_number(a[1]), a[2] != 0});
      return 0;
    case 30: {
      const int32_t n = h.ent_number(a[1]);
      h.pull(n);
      sv::q3_link(h.space, h.mirror[n]);
      h.push(n);
      return 0;
    }
    case 31: {
      const int32_t n = h.ent_number(a[1]);
      h.pull(n);
      sv::q3_unlink(h.space, h.mirror[n]);
      h.push(n);
      return 0;
    }
    case 32: {  // the entities in a box (mins, maxs, list, room)
      h.pull_linked();
      std::vector<int32_t> list(static_cast<size_t>(std::max(a[4], 0)));
      const int count = sv::q3_entities_in_box(h.space, h.mirror.get(), read_vec(vm, a[1]),
                                               read_vec(vm, a[2]), list.data(), a[4]);
      if (uint8_t* p = gp::qvm_ptr(vm, a[3], static_cast<uint32_t>(count) * 4, "an entity list"))
        std::memcpy(p, list.data(), static_cast<size_t>(count) * 4);
      return count;
    }
    case 33:
    case 44: {
      const int32_t n = h.ent_number(a[3]);
      h.pull(n);
      return sv::q3_contact(h.space, read_vec(vm, a[1]), read_vec(vm, a[2]), h.mirror[n]);
    }
    case 36:
      if (uint8_t* p = gp::qvm_ptr(vm, a[2], sizeof(gc::Q3Command), "a command"))
        std::memcpy(p, &h.last_cmd[a[1] & 63], sizeof(gc::Q3Command));
      return 0;
    case 37: {
      std::string token;
      const bool more = entity_token(h, token);
      gp::qvm_put_string(vm, a[1], a[2], token, "an entity token");
      return more;
    }
    case 38:  // a list of files: none
    case 39:
    case 40:
    case 41:
    case 45:
      return 0;
    case 42: {
      const sh::Vec3f v = read_vec(vm, a[1]);
      write_vec(vm, a[1], {gc::q3_snap(v.x), gc::q3_snap(v.y), gc::q3_snap(v.z)});
      return 0;
    }
    case 100:
      if (uint8_t* p = gp::qvm_ptr(vm, a[1], static_cast<uint32_t>(a[3]), "memset"))
        std::memset(p, a[2], static_cast<size_t>(a[3]));
      return a[1];
    case 101: {
      uint8_t* d = gp::qvm_ptr(vm, a[1], static_cast<uint32_t>(a[3]), "memcpy to");
      const uint8_t* s = gp::qvm_ptr(vm, a[2], static_cast<uint32_t>(a[3]), "memcpy from");
      if (d && s) std::memmove(d, s, static_cast<size_t>(a[3]));
      return a[1];
    }
    case 102: {
      char* d =
          reinterpret_cast<char*>(gp::qvm_ptr(vm, a[1], static_cast<uint32_t>(a[3]), "strncpy to"));
      const std::string s = text(a[2]);
      if (d) std::strncpy(d, s.c_str(), static_cast<size_t>(a[3]));
      return a[1];
    }
    case 103:
      return gp::qvm_bits(static_cast<float>(ge::core::libm::sin(static_cast<double>(f(a[1])))));
    case 104:
      return gp::qvm_bits(static_cast<float>(ge::core::libm::cos(static_cast<double>(f(a[1])))));
    case 105:
      return gp::qvm_bits(static_cast<float>(
          ge::core::libm::atan2(static_cast<double>(f(a[1])), static_cast<double>(f(a[2])))));
    case 106:
      return gp::qvm_bits(static_cast<float>(std::sqrt(static_cast<double>(f(a[1])))));
    case 110:
      return gp::qvm_bits(std::floor(f(a[1])));
    case 111:
      return gp::qvm_bits(std::ceil(f(a[1])));
    case 304:  // is the bots' map of areas loaded: no bots play here
      return 0;
    default:
      gp::qvm_raise(vm, "the module made system call " + std::to_string(a[0]) +
                            ", which the recorder does not answer");
      return 0;
  }
}

std::string number(float v) {
  char buf[48];
  if (v == static_cast<float>(static_cast<int32_t>(v)))
    std::snprintf(buf, sizeof buf, "%d", static_cast<int32_t>(v));
  else
    std::snprintf(buf, sizeof buf, "%g", static_cast<double>(v));
  return buf;
}

// The settings as a server's console would hold them before the first start.
void seed_settings(Host& h, const sv::Q3Settings& s) {
  const auto n = [](int32_t v) { return std::to_string(v); };
  h.set("g_gametype", n(s.game_type));
  h.set("sv_maxclients", n(s.max_clients));
  h.set("g_maxGameClients", n(s.max_game_clients));
  h.set("dmflags", n(s.dm_flags));
  h.set("fraglimit", n(s.frag_limit));
  h.set("timelimit", n(s.time_limit));
  h.set("capturelimit", n(s.capture_limit));
  h.set("g_friendlyFire", n(s.friendly_fire));
  h.set("g_teamAutoJoin", n(s.team_auto_join));
  h.set("g_teamForceBalance", n(s.team_force_balance));
  h.set("g_warmup", n(s.warmup));
  h.set("g_doWarmup", n(s.do_warmup));
  h.set("dedicated", n(s.dedicated));
  h.set("g_speed", number(s.speed));
  h.set("g_gravity", number(s.gravity));
  h.set("g_knockback", number(s.knockback));
  h.set("g_quadfactor", number(s.quad_factor));
  h.set("g_weaponrespawn", n(s.weapon_respawn));
  h.set("g_weaponTeamRespawn", n(s.weapon_team_respawn));
  h.set("g_forcerespawn", n(s.force_respawn));
  h.set("g_inactivity", n(s.inactivity));
  h.set("g_synchronousClients", n(s.synchronous_clients));
  h.set("g_smoothClients", n(s.smooth_clients));
  h.set("pmove_fixed", n(s.pmove_fixed));
  h.set("pmove_msec", n(s.pmove_msec));
  h.set("g_allowVote", n(s.allow_vote));
  h.set("sv_cheats", n(s.cheats));
  h.set("com_blood", n(s.blood));
  h.set("g_restarted", n(s.restarted));
  h.set("g_password", s.password);
  h.set("g_motd", s.motd);
  h.set("mapname", s.map_name);
  h.set("nextmap", s.next_map);
  h.set("g_banIPs", s.ban_ips);
  h.set("g_filterBan", n(s.filter_ban));
  h.set("the_server_info", s.server_info);
  h.set("bot_enable", "0");
  for (const std::string& item : s.disabled_items) h.set("disable_" + item, "1");
}

// One of the server's steps done to the module.
void apply(Host& h, const sv::Q3HostAction& a, std::span<const uint8_t> file) {
  using A = sv::Q3HostAction;
  const auto words = [&h](std::string_view line) {
    h.args.clear();
    for (const std::string_view w : ge::gen3::split_words(line)) h.args.emplace_back(w);
  };
  switch (a.kind) {
    case A::start: {
      std::string error;
      gp::reset_qvm(file, h.vm, error);
      if (!a.flag)
        for (std::string& text : h.config) text.clear();
      sv::q3_space_clear(h.space, h.map);
      for (int n = 0; n < gc::kQ3MaxEntities; ++n) h.mirror[n] = {};
      h.entity_at = 0;
      h.entity_done = false;
      gp::qvm_call(h.vm, kInit, a.time, static_cast<int32_t>(a.seed), a.flag);
      break;
    }
    case A::end:
      gp::qvm_call(h.vm, kShutdown, a.flag);
      break;
    case A::connect: {
      h.user_info[a.client] = a.text;
      const int32_t said = gp::qvm_call(h.vm, kConnect, a.client, a.flag, 0);
      h.refusal = said ? std::string(gp::qvm_string(h.vm, said, "a refusal")) : std::string();
      break;
    }
    case A::begin:
      gp::qvm_call(h.vm, kBegin, a.client);
      break;
    case A::user_info:
      h.user_info[a.client] = a.text;
      gp::qvm_call(h.vm, kUserInfo, a.client);
      break;
    case A::command:
      h.last_cmd[a.client] = a.cmd;
      gp::qvm_call(h.vm, kThink, a.client);
      break;
    case A::typed:
      words(a.text);
      gp::qvm_call(h.vm, kTyped, a.client);
      break;
    case A::console:
      words(a.text);
      gp::qvm_call(h.vm, kConsole);
      break;
    case A::frame:
      gp::qvm_call(h.vm, kFrame, a.time);
      break;
    case A::disconnect:
      gp::qvm_call(h.vm, kDisconnect, a.client);
      break;
  }
}

const char* kind_name(sv::Q3HostAction::Kind k) {
  constexpr const char* kNames[] = {"start",   "end",   "connect", "begin", "user_info",
                                    "command", "typed", "console", "frame", "disconnect"};
  return kNames[k];
}

const char* field_name(std::span<const shooters_edge::net::Q3Field> fields, size_t word) {
  for (const auto& f : fields)
    if (f.word == word) return f.name;
  return "?";
}

// The first thing the two sides differ in, "" when they are the same.
// How many of the rules' own values were held to the module's, and how many of those were set.
unsigned long long g_kept_compared = 0, g_kept_set = 0;

std::string difference(Host& h, sv::Q3ScenarioRun& run) {
  const sv::Q3Game& g = run.game();
  char buf[512];
  std::string found;  // every entity and player word that differs, a line each (the first few)
  int lines = 0;
  const auto note = [&](const std::string& line) {
    if (++lines <= 16) found += (found.empty() ? "" : "\n  ") + line;
  };
  if (!h.vm.fault.empty()) return "the module faulted: " + h.vm.fault;
  if (h.refusal != run.refusal())
    return "a connect was answered '" + h.refusal + "', ours '" + run.refusal() + "'";
  if (h.ent_count != g.level.entity_count) {
    std::snprintf(buf, sizeof buf, "entity slots used: reference %d, ours %d", h.ent_count,
                  g.level.entity_count);
    return buf;
  }
  for (int32_t n = 0; n < h.ent_count; ++n) {
    const uint8_t* p = h.ent(n);
    if (!p) return "an entity outside the module's memory";
    int32_t in_use, class_addr;
    std::memcpy(&in_use, p + kEntInUse, 4);
    std::memcpy(&class_addr, p + kEntClass, 4);
    const sv::Q3Ent& e = g.ents[n];
    const std::string their_class(gp::qvm_string(h.vm, class_addr, "a class name"));
    const std::string who = "entity " + std::to_string(n) + " (reference '" + their_class +
                            "', ours '" + std::string(e.class_name) + "')";
    if ((in_use != 0) != e.in_use)
      return who + " in use: reference " + std::to_string(in_use) + ", ours " +
             std::to_string(e.in_use);
    if (!in_use) continue;
    int32_t theirs[52], ours[52];
    std::memcpy(theirs, p, sizeof theirs);
    std::memcpy(ours, &e.s, sizeof ours);
    for (size_t w = 0; w < 52; ++w) {
      if (theirs[w] == ours[w]) continue;
      std::snprintf(buf, sizeof buf,
                    " state word %zu (%s): reference %08x (%d, %g), ours %08x (%d, %g)", w,
                    w ? field_name(shooters_edge::net::q3_entity_fields(), w) : "number",
                    static_cast<unsigned>(theirs[w]), theirs[w],
                    static_cast<double>(gp::qvm_float(theirs[w])), static_cast<unsigned>(ours[w]),
                    ours[w], static_cast<double>(gp::qvm_float(ours[w])));
      note(who + buf);
    }
    SharedWire tw;
    std::memcpy(&tw, p + kEntShared, sizeof tw);
    const SharedWire ow = Host::wire(e.r);
    constexpr const char* kShared[25] = {
        "linked",   "link count", "sv flags", "single client", "brush model",
        "mins.x",   "mins.y",     "mins.z",   "maxs.x",        "maxs.y",
        "maxs.z",   "contents",   "absmin.x", "absmin.y",      "absmin.z",
        "absmax.x", "absmax.y",   "absmax.z", "origin.x",      "origin.y",
        "origin.z", "angles.x",   "angles.y", "angles.z",      "owner"};
    int32_t a[25], b[25];
    std::memcpy(a, &tw, sizeof a);
    std::memcpy(b, &ow, sizeof b);
    for (size_t w = 0; w < 25; ++w) {
      if (a[w] == b[w]) continue;
      std::snprintf(buf, sizeof buf, " server part %s: reference %08x (%d, %g), ours %08x (%d, %g)",
                    kShared[w], static_cast<unsigned>(a[w]), a[w],
                    static_cast<double>(gp::qvm_float(a[w])), static_cast<unsigned>(b[w]), b[w],
                    static_cast<double>(gp::qvm_float(b[w])));
      note(who + buf);
    }
    // What the rules keep of it for themselves, by its place in the module's entity.
    struct Kept {
      int at;
      const char* name;
      int32_t ours;
    };
    const auto bits = [](float f) { return gp::qvm_bits(f); };
    const Kept kept[] = {
        {528, "spawn flags", e.spawn_flags},
        {532, "never free", e.never_free},
        {536, "flags", e.flags},
        {552, "event time", e.event_time},
        {556, "free after event", e.free_after_event},
        {560, "unlink after event", e.unlink_after_event},
        {564, "physics object", e.physics_object},
        {568, "physics bounce", bits(e.physics_bounce)},
        {572, "clip mask", e.clip_mask},
        {576, "mover state", static_cast<int32_t>(e.mover_at)},
        {580, "sound at first", e.sound_first},
        {584, "sound to second", e.sound_to_second},
        {588, "sound to first", e.sound_to_first},
        {592, "sound at second", e.sound_second},
        {596, "sound loop", e.sound_loop},
        {612, "pos1.x", bits(e.pos1.x)},
        {616, "pos1.y", bits(e.pos1.y)},
        {620, "pos1.z", bits(e.pos1.z)},
        {624, "pos2.x", bits(e.pos2.x)},
        {628, "pos2.y", bits(e.pos2.y)},
        {632, "pos2.z", bits(e.pos2.z)},
        {640, "timestamp", e.timestamp},
        {644, "angle", bits(e.angle)},
        {672, "speed", bits(e.speed)},
        {676, "move dir.x", bits(e.move_dir.x)},
        {680, "move dir.y", bits(e.move_dir.y)},
        {684, "move dir.z", bits(e.move_dir.z)},
        {688, "next think", e.next_think},
        {720, "pain debounce time", e.pain_debounce_time},
        {724, "fly sound debounce time", e.fly_sound_debounce_time},
        {728, "last move time", e.last_move_time},
        {732, "health", e.health},
        {736, "take damage", e.take_damage},
        {740, "damage", e.damage},
        {744, "splash damage", e.splash_damage},
        {748, "splash radius", e.splash_radius},
        {752, "means", e.means},
        {756, "splash means", e.splash_means},
        {760, "count", e.count},
        {784, "water type", e.water_type},
        {788, "water level", e.water_level},
        {792, "noise", e.noise},
        {796, "wait", bits(e.wait)},
        {800, "random", bits(e.random)},
    };
    // The entities it names, the module's by address: none is -1 with us.
    const Kept named[] = {
        {600, "parent", e.parent},
        {604, "next train", e.next_train},
        {608, "prev train", e.prev_train},
        {668, "target entity", e.target_ent},
        {764, "chain", e.chain},
        {768, "enemy", e.enemy},
        {772, "activator", e.activator},
        {776, "team chain", e.team_chain},
        {780, "team master", e.team_master},
    };
    if (!std::getenv("Q3_SHOWN_ONLY"))
      for (const Kept& k : named) {
        int32_t addr;
        std::memcpy(&addr, p + k.at, 4);
        const int32_t theirs_slot = addr ? (addr - h.ents_addr) / h.ent_size : -1;
        ++g_kept_compared;
        g_kept_set += addr != 0;
        if (theirs_slot == k.ours) continue;
        std::snprintf(buf, sizeof buf, " kept %s: reference entity %d, ours %d", k.name,
                      theirs_slot, k.ours);
        note(who + buf);
      }
    if (!std::getenv("Q3_SHOWN_ONLY"))
      for (const Kept& k : kept) {
        int32_t theirs_kept;
        std::memcpy(&theirs_kept, p + k.at, 4);
        ++g_kept_compared;
        g_kept_set += theirs_kept != 0;
        if (theirs_kept == k.ours) continue;
        std::snprintf(buf, sizeof buf, " kept %s: reference %08x (%d, %g), ours %08x (%d, %g)",
                      k.name, static_cast<unsigned>(theirs_kept), theirs_kept,
                      static_cast<double>(gp::qvm_float(theirs_kept)),
                      static_cast<unsigned>(k.ours), k.ours,
                      static_cast<double>(gp::qvm_float(k.ours)));
        note(who + buf);
      }
  }
  for (int32_t n = 0; n < g.level.max_clients; ++n) {
    const uint8_t* p = gp::qvm_ptr(h.vm, h.clients_addr + n * h.client_size,
                                   sizeof(gc::Q3PlayerState), "a player");
    if (!p) return "a player outside the module's memory";
    int32_t theirs[117], ours[117];
    std::memcpy(theirs, p, sizeof theirs);
    std::memcpy(ours, &g.clients[n].ps, sizeof ours);
    for (size_t w = 0; w < 117; ++w) {
      if (theirs[w] == ours[w]) continue;
      std::snprintf(
          buf, sizeof buf,
          "player %d state word %zu (%s): reference %08x (%d, %.9g), ours %08x (%d, %.9g)", n, w,
          field_name(shooters_edge::net::q3_player_fields(), w), static_cast<unsigned>(theirs[w]),
          theirs[w], static_cast<double>(gp::qvm_float(theirs[w])), static_cast<unsigned>(ours[w]),
          ours[w], static_cast<double>(gp::qvm_float(ours[w])));
      note(buf);
    }
    if (g.clients[n].pers.connected != sv::Q3Connected::no && !std::getenv("Q3_SHOWN_ONLY")) {
      // What the rules keep of a player for themselves, counted back from his record's end.
      const sv::Q3Client& c = g.clients[n];
      const std::pair<int, std::pair<const char*, int32_t>> kept[] = {
          {8, {"time residual", c.time_residual}},
          {12, {"switch team time", c.switch_team_time}},
          {20, {"fire held", c.fire_held}},
          {24, {"last kill time", c.last_kill_time}},
          {28, {"air out time", c.air_out_time}},
          {32, {"reward time", c.reward_time}},
          {36, {"inactivity warning", c.inactivity_warning}},
          {40, {"inactivity time", c.inactivity_time}},
          {44, {"respawn time", c.respawn_time}},
          {48, {"last hurt means", c.last_hurt_means}},
          {52, {"last hurt client", c.last_hurt_client}},
          {56, {"last killed client", c.last_killed_client}},
          {60, {"accuracy hits", c.accuracy_hits}},
          {64, {"accuracy shots", c.accuracy_shots}},
          {68, {"accurate count", c.accurate_count}},
          {72, {"damage from world", c.damage_from_world}},
          {88, {"damage knockback", c.damage_knockback}},
          {92, {"damage blood", c.damage_blood}},
          {96, {"damage armor", c.damage_armor}},
          {112, {"latched buttons", c.latched_buttons}},
          {116, {"old buttons", c.old_buttons}},
          {120, {"buttons", c.buttons}},
          {124, {"last command time", c.last_cmd_time}},
          {128, {"noclip", c.noclip}},
          {132, {"ready to exit", c.ready_to_exit}},
      };
      const uint8_t* record = gp::qvm_ptr(h.vm, h.clients_addr + n * h.client_size,
                                          static_cast<uint32_t>(h.client_size), "a player");
      for (const auto& [back, what] : kept) {
        int32_t theirs_kept;
        std::memcpy(&theirs_kept, record + h.client_size - back, 4);
        ++g_kept_compared;
        g_kept_set += theirs_kept != 0;
        if (theirs_kept == what.second) continue;
        std::snprintf(buf, sizeof buf, "player %d kept %s: reference %d, ours %d", n, what.first,
                      theirs_kept, what.second);
        note(buf);
      }
    }
    if (g.clients[n].pers.connected != sv::Q3Connected::no && h.user_info[n] != g.user_info[n])
      return "client " + std::to_string(n) + "'s info: reference '" + h.user_info[n] + "', ours '" +
             g.user_info[n] + "'";
  }
  if (!found.empty()) return found;
  for (int i = 0; i < sv::kQ3CsCount; ++i)
    if (h.config[i] != g.config[i])
      return "numbered text " + std::to_string(i) + ": reference '" + h.config[i] + "', ours '" +
             g.config[i] + "'";
  const auto texts = [](const char* what, const std::vector<sv::Q3ClientText>& a,
                        const std::vector<sv::Q3ClientText>& b) -> std::string {
    for (size_t i = 0; i < a.size() || i < b.size(); ++i) {
      const std::string theirs =
          i < a.size() ? std::to_string(a[i].client) + " '" + a[i].text + "'" : "nothing";
      const std::string ours =
          i < b.size() ? std::to_string(b[i].client) + " '" + b[i].text + "'" : "nothing";
      if (theirs != ours)
        return std::string(what) + " " + std::to_string(i) + ": reference " + theirs + ", ours " +
               ours;
    }
    return {};
  };
  if (std::string d = texts("command sent", h.out, g.out); !d.empty()) return d;
  if (std::string d = texts("drop", h.drops, g.drops); !d.empty()) return d;
  for (size_t i = 0; i < h.console.size() || i < g.console.size(); ++i) {
    const std::string theirs = i < h.console.size() ? h.console[i] : "nothing";
    const std::string ours = i < g.console.size() ? g.console[i] : "nothing";
    if (theirs != ours)
      return "console line " + std::to_string(i) + ": reference '" + theirs + "', ours '" + ours +
             "'";
  }
  for (size_t i = 0; i < h.portals.size() || i < g.portals.size(); ++i) {
    const bool there = i < h.portals.size(), here = i < g.portals.size();
    if (there && here && h.portals[i].entity == g.portals[i].entity &&
        h.portals[i].open == g.portals[i].open)
      continue;
    return "portal change " + std::to_string(i) + " differs";
  }
  if (h.log != g.log) {
    size_t at = 0;
    while (at < h.log.size() && at < g.log.size() && h.log[at] == g.log[at]) ++at;
    const size_t line = h.log.rfind('\n', at) + 1;
    return "the log from byte " + std::to_string(line) + ": reference '" +
           h.log.substr(line, h.log.find('\n', at) - line) + "', ours '" +
           g.log.substr(line, g.log.find('\n', at) - line) + "'";
  }
  if (h.cvar("g_banIPs").value != g.set.ban_ips)
    return "the address filters: reference '" + h.cvar("g_banIPs").value + "', ours '" +
           g.set.ban_ips + "'";
  // The map's gravity is the server's setting at once; our rules take it at the next frame, as
  // the module itself comes to know of it.
  const float our_gravity = g.level.world_gravity.empty()
                                ? g.set.gravity
                                : static_cast<float>(std::atof(g.level.world_gravity.c_str()));
  if (static_cast<float>(std::atof(h.cvar("g_gravity").value.c_str())) != our_gravity)
    return "gravity: reference " + h.cvar("g_gravity").value + ", ours " + number(our_gravity);
  return {};
}

// What each side put by of its players for the next start.
std::string sessions_differ(Host& h, const sv::Q3Game& g) {
  if (std::atoi(h.cvar("session").value.c_str()) != g.session_game_type)
    return "the sessions' game type: reference " + h.cvar("session").value + ", ours " +
           std::to_string(g.session_game_type);
  for (int32_t n = 0; n < g.level.max_clients; ++n) {
    if (g.clients[n].pers.connected != sv::Q3Connected::yes) continue;
    const sv::Q3Session& s = g.session_store[n];
    char ours[128];
    std::snprintf(ours, sizeof ours, "%i %i %i %i %i %i %i", s.team, s.spectator_time,
                  static_cast<int>(s.spectator), s.spectator_client, s.wins, s.losses,
                  static_cast<int>(s.team_leader));
    const std::string& theirs = h.cvar("session" + std::to_string(n)).value;
    if (theirs != ours)
      return "client " + std::to_string(n) + "'s session: reference '" + theirs + "', ours '" +
             ours + "'";
  }
  return {};
}

std::vector<uint8_t> read_file(const char* path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::fprintf(stderr,
                 "usage: q3_game_recorder <qagame.qvm> <golden.txt> [--check] "
                 "[--only=NAME] [--trace]\n");
    return 2;
  }
  bool check = false, trace = false;
  std::string only;
  for (int i = 3; i < argc; ++i) {
    if (std::strcmp(argv[i], "--check") == 0) check = true;
    if (std::strcmp(argv[i], "--trace") == 0) trace = true;
    if (std::strncmp(argv[i], "--only=", 7) == 0) only = argv[i] + 7;
  }
  const std::vector<uint8_t> file = read_file(argv[1]);
  std::string error;
  auto hall = sv::q3_scenario_hall(&error);
  if (!hall) {
    std::fprintf(stderr, "recorder: the hall could not be built: %s\n", error.c_str());
    return 2;
  }
  const sv::Q3Collide map = sv::q3_brush_collide(*hall->tracer);

  int failed = 0;
  unsigned long long instructions = 0, steps = 0;
  for (const sv::Q3Scenario& scenario : sv::q3_scenarios()) {
    if (!only.empty() && only != scenario.name) continue;
    auto host = std::make_unique<Host>();
    Host& h = *host;
    if (file.empty() || !gp::load_qvm(file, h.vm, error)) {
      std::fprintf(
          stderr, "recorder: %s could not be loaded: %s\n  next: porting/parity/q3-game/build.sh\n",
          argv[1], error.empty() ? "no such file" : error.c_str());
      return 2;
    }
    h.vm.syscall = syscall;
    h.vm.user = &h;
    h.map = map;
    h.entity_text = std::string(sv::q3_scenario_entities());
    seed_settings(h, scenario.set);

    sv::Q3ScenarioRun run(scenario, map);
    sv::Q3HostAction done;
    std::string differs;
    unsigned long long step = 0;
    int frames = 0;
    while (differs.empty() && run.next(done)) {
      ++step;
      if (done.kind == sv::Q3HostAction::frame) ++frames;
      if (trace)
        std::printf("%s %llu: %s client %d time %d '%s'\n", scenario.name, step,
                    kind_name(done.kind), done.client, done.time, done.text.c_str());
      if (const char* at = std::getenv("Q3_CALLS"))
        h.show_calls = step == std::strtoull(at, nullptr, 10);
      h.console_at_step = h.console.size();
      float before[3] = {};
      if (const char* watch = std::getenv("Q3_WATCH"))
        std::memcpy(before, run.game().clients[std::atoi(watch)].ps.velocity, 12);
      apply(h, done, file);
      differs = difference(h, run);
      if (const char* peek = std::getenv("Q3_PEEK_PLAYER")) {  // "from-step:client:word"
        unsigned long long from = 0;
        int client = 0, word = 0;
        if (std::sscanf(peek, "%llu:%d:%d", &from, &client, &word) == 3 && step >= from) {
          int32_t theirs = 0, ours = 0;
          if (const uint8_t* p = gp::qvm_ptr(h.vm, h.clients_addr + client * h.client_size,
                                             sizeof(gc::Q3PlayerState), "a player"))
            std::memcpy(&theirs, p + word * 4, 4);
          std::memcpy(&ours,
                      reinterpret_cast<const uint8_t*>(&run.game().clients[client].ps) + word * 4,
                      4);
          std::printf("  peek %llu %s %d: player %d word %d reference %d ours %d\n", step,
                      kind_name(done.kind), done.client, client, word, theirs, ours);
        }
      }
      if (const char* peek = std::getenv("Q3_PEEK")) {  // "from-step:entity:word"
        unsigned long long from = 0;
        int entity = 0, word = 0;
        if (std::sscanf(peek, "%llu:%d:%d", &from, &entity, &word) == 3 && step >= from) {
          int32_t theirs = 0, ours = 0;
          if (const uint8_t* p = h.ent(entity)) std::memcpy(&theirs, p + word * 4, 4);
          std::memcpy(&ours,
                      reinterpret_cast<const uint8_t*>(&run.game().ents[entity].s) + word * 4, 4);
          std::printf("  peek %llu %s: entity %d word %d reference %08x ours %08x\n", step,
                      kind_name(done.kind), entity, word, static_cast<unsigned>(theirs),
                      static_cast<unsigned>(ours));
        }
      }
      if (differs.empty() && done.kind == sv::Q3HostAction::end)
        differs = sessions_differ(h, run.game());
      if (!differs.empty())
        std::printf("differs: %s at step %llu (frame %d, level time %d): %s client %d '%s'\n  %s\n",
                    scenario.name, step, frames, run.game().level.time, kind_name(done.kind),
                    done.client, done.text.c_str(), differs.c_str());
      if (!differs.empty() && std::getenv("Q3_LOG")) {
        const std::string& log = run.game().log;
        std::printf("  our log's end:\n%s\n  the reference's:\n%s\n",
                    log.substr(log.size() > 700 ? log.size() - 700 : 0).c_str(),
                    h.log.substr(h.log.size() > 700 ? h.log.size() - 700 : 0).c_str());
      }
      if (!differs.empty() && std::getenv("Q3_LOG")) {
        const auto tail = [](const char* whose, const std::vector<sv::Q3ClientText>& out) {
          std::printf("  %s last commands sent:\n", whose);
          for (size_t i = out.size() > 6 ? out.size() - 6 : 0; i < out.size(); ++i)
            std::printf("    %zu: %d '%s'\n", i, out[i].client, out[i].text.c_str());
        };
        tail("our", run.game().out);
        tail("the reference's", h.out);
      }
      if (!differs.empty() && std::getenv("Q3_WATCH"))
        std::printf("  the watched player's velocity before: %.9g %.9g %.9g\n",
                    static_cast<double>(before[0]), static_cast<double>(before[1]),
                    static_cast<double>(before[2]));
      if (!differs.empty() && done.kind == sv::Q3HostAction::command)
        std::printf("  the command: time %d angles %d %d %d buttons %x weapon %d move %d %d %d\n",
                    done.cmd.server_time, done.cmd.angles[0], done.cmd.angles[1],
                    done.cmd.angles[2], static_cast<unsigned>(done.cmd.buttons), done.cmd.weapon,
                    done.cmd.forward_move, done.cmd.right_move, done.cmd.up_move);
    }
    if (!run.game().fault.empty()) {
      differs = "our rules stopped: " + run.game().fault;
      std::printf("differs: %s: %s\n", scenario.name, differs.c_str());
    }
    std::printf("recorder: %s: %llu steps, %d frames, %zu commands sent, %zu log bytes: %s\n",
                scenario.name, step, frames, run.game().out.size(), run.game().log.size(),
                differs.empty() ? "the same" : "DIFFERS");
    failed += !differs.empty();
    instructions += h.vm.instructions;
    steps += step;
  }
  std::printf(
      "recorder: %llu steps, %d scenarios differ (%llu module instructions; %llu of the "
      "rules' own values compared, %llu of them set)\n",
      steps, failed, instructions, g_kept_compared, g_kept_set);
  if (!check && !failed && only.empty()) {
    const std::vector<std::string> lines = sv::q3_game_recording(map);
    std::ofstream out(argv[2]);
    out << "# Quake III Arena's rules over their recorded matches (games/q3/server/q3_scenarios):\n"
           "# scenario, frame, the hash of every step's outcome so far, the level's clock, the\n"
           "# entity slots used, the players playing, the commands sent to clients, the log's "
           "size.\n";
    for (const std::string& l : lines) out << l << '\n';
    std::printf("recorder: wrote %s\n", argv[2]);
  }
  return failed ? 1 : 0;
}
