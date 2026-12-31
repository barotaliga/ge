// The calls a hosted game library of Quake II makes, answered over the host's world
// (q2_native.hpp; each call's duties are porting/shooters-edge/q2-game-library.md § 2): settings
// and commands, the extensions, and the import table filled. The world's calls are in
// q2_native_calls_world.cpp, the move's and the wire's in q2_native_calls_wire.cpp.
//
// ge:summary The hosted game library's calls: settings, commands, extensions, the import table
// ge:keywords game-library native-calls imports cvar m18v10 extensions
// ge:skill shooter mod
// ge:test tests/shooters_edge_q2_native_test.cpp
#include "shooters_edge/games/q2/server/q2_native_calls_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_native_calls;

namespace detail::q2_native_calls {

// --- settings and commands ---

bool info_safe(const std::string& v) { return v.find_first_of("\\\";") == std::string::npos; }

native::NativeCvar* c_cvar(const char* name, const char* value, int flags) {
  NativeHost& h = *g_host;
  if (name == nullptr || value == nullptr) return nullptr;
  if ((flags & ~31) !=
      0) {  // only archive, user info, server info, no-set and latch are the game's
    h.s->console.push_back(std::string("Game attempted to set extended flags on '") + name +
                           "', masked out.");
    flags &= 31;
  }
  const bool info = (flags & (native::kCvarUserInfo | native::kCvarServerInfo)) != 0;
  if (info && (!info_safe(name) || !info_safe(value))) return nullptr;
  return &native_setting(h, name, value, flags).rec;
}

native::NativeCvar* c_cvar_set(const char* name, const char* value) {
  NativeHost& h = *g_host;
  NativeSetting& c = native_setting(h, name != nullptr ? name : "", "", 0);
  native_set(h, c, value != nullptr ? value : "", false);
  return &c.rec;
}

native::NativeCvar* c_cvar_forceset(const char* name, const char* value) {
  NativeHost& h = *g_host;
  NativeSetting& c = native_setting(h, name != nullptr ? name : "", "", 0);
  native_set(h, c, value != nullptr ? value : "", true);
  return &c.rec;
}

int c_argc() { return static_cast<int>(g_host->argv.size()); }
const char* c_argv(int n) {
  const NativeHost& h = *g_host;
  static const char kEmpty[] = "";
  return n >= 0 && size_t(n) < h.argv.size() ? h.argv[size_t(n)].c_str() : kEmpty;
}
const char* c_args() { return g_host->args.c_str(); }

void c_add_command_string(const char* text) {
  if (text != nullptr) g_host->commands.emplace_back(text);
}

void c_debug_graph(float, int) {}

// --- the extended interface ---

// A sound to one client alone, on its own entity: the place, the source, the volume, the
// attenuation and the delay are not sent (the client hears it as its own).
void x_local_sound(NativeEntityHead* target, const float*, NativeEntityHead*, int channel,
                   int index, float, float, float) {
  NativeHost& h = *g_host;
  const int slot = slot_of(h, target);
  if (slot < 0 || !h.connected[slot]) return;
  const int entchan = ((slot + 1) << 3) | (channel & 7);
  const std::vector<uint8_t> b = {kSvcSound, 8, static_cast<uint8_t>(index),
                                  static_cast<uint8_t>(entchan & 0xFF),
                                  static_cast<uint8_t>((entchan >> 8) & 0xFF)};
  put((channel & kChanReliable) != 0 ? h.s->raw.reliable[slot] : h.s->raw.datagram[slot], b);
}

const char* x_get_configstring(int index) {
  NativeHost& h = *g_host;
  if (index < 0 || index >= h.cs().end || size_t(index) >= h.s->raw.config.size()) {
    h.error_text = "PF_GetConfigstring: bad index: " + std::to_string(index);
    leave(h);
  }
  return h.s->raw.config[size_t(index)].c_str();
}

// A trace against `ent` alone: the world's model for entity 0; a brush or trigger entity's own
// model by its shape (turned with it); anything else its box, whatever its solidity. The mask goes
// to the brushes as it is; the answer always names `ent`.
NativeTrace x_clip(const float* start, const float* mins_in, const float* maxs_in, const float* end,
                   NativeEntityHead* ent, int mask) {
  NativeHost& h = *g_host;
  static const float kZero[3] = {0, 0, 0};
  const float* mins = mins_in != nullptr ? mins_in : kZero;
  const float* maxs = maxs_in != nullptr ? maxs_in : kZero;
  NativeTrace t{};
  const int n = h.number_of(ent);
  const uint32_t model =
      n > 0 && (ent->solid == native::kSolidBsp || ent->solid == native::kSolidTrigger)
          ? brush_model(h, ent)
          : 0;
  if (n <= 0) {
    t = brush_trace(h, 0, kZero, start, mins, maxs, end, mask);
  } else if (model != 0) {
    sh::Vec3f angles;
    t = turned_angles(ent, angles)
            ? turned_trace(h, model, ent->s.origin, angles, start, mins, maxs, end, mask)
            : brush_trace(h, model, ent->s.origin, start, mins, maxs, end, mask);
  } else {
    t.fraction = 1;
    std::memcpy(t.endpos, end, sizeof t.endpos);
    t.surface = &h.no_surface;
    const sh::Vec3f o = vec(ent->s.origin);
    const sh::Vec3f bl = {o.x + ent->mins[0], o.y + ent->mins[1], o.z + ent->mins[2]};
    const sh::Vec3f bh = {o.x + ent->maxs[0], o.y + ent->maxs[1], o.z + ent->maxs[2]};
    sh::Vec3f normal;
    const float f = sweep_box(vec(start), vec(end), vec(mins), vec(maxs), bl, bh, normal);
    if (f >= 0) {
      t.fraction = f;
      if (f == 0) {
        t.startsolid = 1;
        sh::Vec3f n2;
        t.allsolid = sweep_box(vec(end), vec(end), vec(mins), vec(maxs), bl, bh, n2) == 0 ? 1 : 0;
      }
      for (int k = 0; k < 3; k++) t.endpos[k] = start[k] + f * (end[k] - start[k]);
      const float nn[3] = {normal.x, normal.y, normal.z};
      fill_plane(t.plane, nn, nn[0] * t.endpos[0] + nn[1] * t.endpos[1] + nn[2] * t.endpos[2]);
      t.contents =
          (ent->svflags & native::kSvfDeadMonster) != 0 ? kContentsDeadMonster : kContentsMonster;
    }
  }
  t.ent = ent != nullptr ? ent : h.entity(0);
  return t;
}

// Whether `b` is in the visible (kind 0) or hearable (kind 1) set of `a`, the doors' areas asked
// too unless `kVisNoAreas` is added.
int x_in_vis(const float* a, const float* b, int kind) {
  NativeHost& h = *g_host;
  if (!h.map) return 1;  // a map of clip hulls: every point in every set
  const int32_t x = cluster_at(h, a), y = cluster_at(h, b);
  if (x < 0 || y < 0) return 0;
  const bool in = (kind & native::kVisPhs) != 0 ? br::cluster_hears(*h.map, x, y)
                                                : br::cluster_sees(*h.map, x, y);
  if (!in) return 0;
  return (kind & native::kVisNoAreas) != 0 || area_joined(h, a, b) ? 1 : 0;
}

const void* x_get_extension(const char* name) {
  if (name != nullptr && std::strcmp(name, native::kNativeFilesApi) == 0) return native_files_api();
  return nullptr;
}

// A block grown or shrunk, its tag kept (what it grows by is not cleared); 0 bytes frees it. A new
// block must come from `tag_malloc`, which gives it its tag.
void* x_tag_realloc(void* p, size_t size) {
  NativeHost& h = *g_host;
  if (p == nullptr) {
    if (size == 0) return nullptr;
    fail(h, "PF_TagRealloc: untagged allocation not allowed");
  }
  const auto at = h.blocks.find(p);
  if (at == h.blocks.end()) fail(h, "the game resized memory it was never given");
  if (size == 0) {
    c_tag_free(p);
    return nullptr;
  }
  const int tag = at->second;
  h.blocks.erase(at);
  void* q = std::realloc(p, size);
  if (q == nullptr) fail(h, "out of memory for the game");
  h.blocks[q] = tag;
  return q;
}

}  // namespace detail::q2_native_calls

void native_move_ranges(const NativeHost& h, ge::classic::Q2Move& m) {
  const bool wide = h.ext == 2;
  m.coord_bits = wide ? 23 : 16;
  m.time_shift = wide ? 0 : 3;
}

int32_t native_features(NativeHost& h) {
  const NativeSetting* c = h.find_setting("g_features");
  return c != nullptr ? static_cast<int32_t>(std::atoi(c->value.c_str())) : 0;
}

void native_fill_imports_ex(native::NativeImportsEx& t) {
  t.apiversion = native::kNativeVersionEx;
  t.structsize = sizeof(native::NativeImportsEx);
  t.local_sound = x_local_sound;
  t.get_configstring = x_get_configstring;
  t.clip = x_clip;
  t.in_vis = x_in_vis;
  t.get_extension = x_get_extension;
  t.tag_realloc = x_tag_realloc;
}

NativeSetting* NativeHost::find_setting(const std::string& name) {
  for (NativeSetting& c : settings)
    if (c.name == name) return &c;
  return nullptr;
}

bool native_no_areas(const NativeHost& h) {
  const NativeSetting* c = const_cast<NativeHost&>(h).find_setting("map_noareas");
  return c != nullptr && c->rec.value != 0;
}

NativeSetting& native_setting(NativeHost& h, const std::string& name, const std::string& value,
                              int flags) {
  if (NativeSetting* c = h.find_setting(name)) {
    c->rec.flags |= flags;
    return *c;
  }
  NativeSetting& c = h.settings.emplace_back();
  c.name = name;
  c.value = value;
  c.fallback = value;
  c.rec.name = c.name.data();
  c.rec.string = c.value.data();
  c.rec.default_string = c.fallback.data();
  c.rec.flags = flags;
  c.rec.modified = 1;
  c.rec.value = static_cast<float>(std::atof(c.value.c_str()));
  return c;
}

void native_trace_as_worn(NativeHost& h) {
  if (h.tracer != nullptr)
    h.tracer->set_rules(
        ge::classic::q2_collision_of(h.worn_feel != nullptr ? *h.worn_feel : ge::classic::Q2Feel{})
            .trace_rules);
}

void native_set(NativeHost& h, NativeSetting& c, const std::string& value, bool force) {
  const bool info = (c.rec.flags & (native::kCvarUserInfo | native::kCvarServerInfo)) != 0;
  if (info && !info_safe(value)) return;
  if (!force && (c.rec.flags & native::kCvarNoSet) != 0) {
    h.s->console.push_back(c.name + " is write protected");
    return;
  }
  if (!force && c.name == kUnsafeSavesSetting) {  // the start's value holds
    h.s->console.push_back(c.name + " may be set from command line only.");
    return;
  }
  if (!force && (c.rec.flags & native::kCvarLatch) != 0 && h.game != nullptr) {
    if (value == c.value || (c.has_latched && value == c.latched)) return;
    c.latched = value;
    c.has_latched = true;
    c.rec.latched_string = c.latched.data();
    h.s->console.push_back(c.name + " will be changed for the next game");
    return;
  }
  c.has_latched = false;
  c.rec.latched_string = nullptr;
  if (c.name == "sv_physics") {
    h.worn_feel = shooters_edge::profiles::q2_feel_as(value);
    native_trace_as_worn(h);
  }
  if (value == c.value) return;
  c.value = value;
  c.rec.string = c.value.data();
  c.rec.value = static_cast<float>(std::atof(c.value.c_str()));
  c.rec.modified = 1;
}

void native_print(NativeHost& h, int slot, int level, const std::string& text) {
  if (slot >= 0 && !print_reaches_slot(h, slot, level)) return;
  std::vector<uint8_t> b;
  text_message(b, kSvcPrint, level, text);
  put(h.s->raw.reliable[slot], b);
  if (slot >= 0 && slot < 32)
    add_event(h, EventKind::print, uint32_t(1) << slot, true, text).level = level;
}

void native_split(NativeHost& h, const std::string& line) {
  h.argv.clear();
  size_t i = 0;
  bool first = true;
  h.args.clear();
  while (i < line.size()) {
    while (i < line.size() && line[i] <= ' ' && line[i] != '\n') i++;
    if (i >= line.size() || line[i] == '\n') break;
    if (line.compare(i, 2, "//") == 0) break;
    if (!first && h.args.empty()) {
      h.args = line.substr(i);
      while (!h.args.empty() && h.args.back() <= ' ') h.args.pop_back();
    }
    std::string word;
    if (line[i] == '"') {
      i++;
      while (i < line.size() && line[i] != '"') word += line[i++];
      if (i < line.size()) i++;
    } else {
      while (i < line.size() && line[i] > ' ') word += line[i++];
    }
    if (h.argv.size() < 80) h.argv.push_back(word.substr(0, 1023));
    first = false;
  }
}

void native_make_current(NativeHost* h) { g_host = h; }
NativeHost* native_current() { return g_host; }

void native_fill_imports(native::NativeImports& t) {
  t.cvar = c_cvar;
  t.cvar_set = c_cvar_set;
  t.cvar_forceset = c_cvar_forceset;
  t.argc = c_argc;
  t.argv = c_argv;
  t.args = c_args;
  t.add_command_string = c_add_command_string;
  t.debug_graph = c_debug_graph;
  fill_world_imports(t);
  fill_wire_imports(t);
}

}  // namespace shooters_edge::server
