// The hosted game library's calls on the world (q2_native.hpp; each call's duties are
// porting/shooters-edge/q2-game-library.md § 2): prints, sounds, config strings, indices,
// linking, box queries, traces, contents and areas.
//
// ge:summary The hosted game library's world calls: prints, sounds, indices, links, traces, areas
// ge:keywords game-library native-calls trace pointcontents linkentity box-edicts configstring
// ge:keywords in-pvs
// ge:skill shooter mod
// ge:test tests/shooters_edge_q2_native_test.cpp
#include "shooters_edge/games/q2/server/q2_native_calls_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_native_calls;

namespace detail::q2_native_calls {

void c_bprintf(int level, const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  const std::string text = vformat(fmt, ap, 2048);
  va_end(ap);
  NativeHost& h = *g_host;
  std::vector<uint8_t> b;
  text_message(b, kSvcPrint, level, text);
  for (int i = 0; i < h.max_clients; i++)  // a player gets only what its msg level lets through
    if (h.begun[i] && print_reaches_slot(h, i, level)) put(h.s->raw.reliable[i], b);
  // The event goes to every player (a recording keeps it); each one's wire filters it again.
  NetEvent& ev = add_event(h, EventKind::print, begun_bits(h), true, text);
  ev.level = level;
  h.s->console.push_back(text);
}

void c_dprintf(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  g_host->s->console.push_back(vformat(fmt, ap, 1024));
  va_end(ap);
}

void c_cprintf(NativeEntityHead* ent, int level, const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  const std::string text = vformat(fmt, ap, 1024);
  va_end(ap);
  NativeHost& h = *g_host;
  if (ent == nullptr) return h.s->console.push_back(text);
  const int slot = slot_of(h, ent);
  if (slot < 0) fail(h, "the game printed to an entity that is no player");
  native_print(h, slot, level, text);
}

void c_centerprintf(NativeEntityHead* ent, const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  const std::string text = vformat(fmt, ap, 1024);
  va_end(ap);
  NativeHost& h = *g_host;
  const int slot = slot_of(h, ent);
  if (slot < 0) return;
  std::vector<uint8_t> b;
  text_message(b, kSvcCenterPrint, -1, text);
  put(h.s->raw.reliable[slot], b);
  add_event(h, EventKind::centerprint, uint32_t(1) << slot, true, text);
}

[[noreturn]] void c_error(const char* fmt, ...) {
  {
    va_list ap;
    va_start(ap, fmt);
    g_host->error_text = vformat(fmt, ap, 1024);
    va_end(ap);
  }
  leave(*g_host);
}

// --- sounds ---

void c_positioned_sound(const float* origin, NativeEntityHead* ent, int channel, int index,
                        float volume, float attenuation, float offset) {
  NativeHost& h = *g_host;
  if (ent == nullptr) return;
  const int n = h.number_of(ent);
  if (n < 0 || n >= h.limits().entities) return;
  if (index < 0 || index >= h.limits().sounds) return;
  if (volume < 0 || volume > 1) volume = 1;
  if (attenuation < 0 || attenuation > 4) attenuation = 0;
  if (offset < 0 || offset > 0.255f) offset = 0;
  float at[3] = {ent->s.origin[0], ent->s.origin[1], ent->s.origin[2]};
  if (origin != nullptr) {
    std::memcpy(at, origin, sizeof at);
  } else if (ent->solid == native::kSolidBsp) {
    for (int k = 0; k < 3; k++) at[k] += 0.5f * (ent->mins[k] + ent->maxs[k]);
  }
  // The position is left out for a client whose frame holds the entity, so its client plays the
  // sound on the entity as it moves (a rocket's fly-by); an explicit point keeps it, and so does a
  // brush model, whose sound is placed at its middle, not at its origin.
  const bool follow = origin == nullptr && (ent->svflags & native::kSvfNoClient) == 0 &&
                      ent->solid != native::kSolidBsp && ent->s.model[0] != 0;
  uint8_t flags = 8;  // the entity and its channel
  if (volume != 1.0f) flags |= 1;
  if (attenuation != 1.0f) flags |= 2;
  if (offset != 0) flags |= 16;
  if (index > 255) flags |= ge::classic::protocol::kQ2SoundIndex16;  // only extended reaches it
  std::vector<uint8_t> b = {kSvcSound, flags, static_cast<uint8_t>(index)};
  if (index > 255) b.push_back(static_cast<uint8_t>(index >> 8));
  if (flags & 1) b.push_back(static_cast<uint8_t>(volume * 255));
  if (flags & 2) b.push_back(static_cast<uint8_t>(attenuation * 64));
  if (flags & 16) b.push_back(static_cast<uint8_t>(offset * 1000));
  const int entchan = (n << 3) | (channel & 7);
  b.push_back(static_cast<uint8_t>(entchan & 0xFF));
  b.push_back(static_cast<uint8_t>((entchan >> 8) & 0xFF));
  std::vector<uint8_t> placed = b;  // the same with the place (flag 4)
  placed[1] |= 4;
  for (const float v : at) {
    if (h.ext >= 2) {  // the second level's clients read a 23-bit coordinate
      uint8_t c[3];
      ge::net::Writer w = ge::net::make_writer(c, sizeof c);
      ge::classic::protocol::write_q2_coord23(w, static_cast<int32_t>(v * 8), 0);
      placed.insert(placed.end(), c, c + w.size);
      continue;
    }
    const auto c = static_cast<uint16_t>(static_cast<int16_t>(static_cast<int32_t>(v * 8)));
    placed.push_back(static_cast<uint8_t>(c & 0xFF));
    placed.push_back(static_cast<uint8_t>(c >> 8));
  }
  const bool all = (channel & kChanNoHearing) != 0 || attenuation == 0;
  const bool reliable = (channel & kChanReliable) != 0;
  const int32_t from = all ? 0 : cluster_at(h, at);
  const int32_t seen_from = follow ? cluster_at(h, ent->s.origin) : -1;
  for (int i = 0; i < h.max_clients; i++) {
    if (!h.connected[i] || (!reliable && !h.begun[i])) continue;
    if (!all && !reaches(h, at, from, i, false)) continue;
    const bool in_frame = follow && (n == i + 1 || reaches(h, ent->s.origin, seen_from, i, true));
    put(reliable ? h.s->raw.reliable[i] : h.s->raw.datagram[i], in_frame ? b : placed);
  }
  if (index > 0 && index < 256) {  // the window's game hears it by the sound's name
    NetEvent& ev = add_event(h, EventKind::sound, begun_bits(h), (channel & kChanReliable) != 0,
                             h.s->raw.config[size_t(h.cs().sounds) + size_t(index)]);
    ev.ent = n;
    ev.level = channel & 7;
    ev.origin = vec(at);
    ev.values[0] = volume * 255;
    ev.values[1] = attenuation;
  }
}

void c_sound(NativeEntityHead* ent, int channel, int index, float volume, float attenuation,
             float offset) {
  c_positioned_sound(nullptr, ent, channel, index, volume, attenuation, offset);
}

// --- the lists ---

void c_configstring(int index, const char* text) {
  NativeHost& h = *g_host;
  const ge::classic::protocol::Q2CsLayout& at = h.cs();
  if (index < 0 || index >= at.end) return h.s->console.push_back("bad index");
  h.buf.clear();
  const std::string t = text != nullptr ? text : "";
  // The status bar may run on to the next block, a general string to the list's end.
  const size_t room = index >= 5 && index < at.air_accel ? size_t(at.air_accel - index) * 64
                      : index >= at.general              ? size_t(at.end - index) * 64
                                                         : 64;
  if (t.size() + 1 > room) return h.s->console.push_back("a configstring too long: " + t);
  h.s->raw.config[size_t(index)] = t;
}

// A name's index in a list of `count` (the layout's); 0 when the list is full. Under the extended
// limits model 255 is never handed out: it stays the players' model.
int find_index(NativeHost& h, const char* name, int base, int count, bool models = false) {
  if (name == nullptr || name[0] == 0) return 0;
  const std::string n = name;
  if (n.size() >= 64) return 0;
  std::vector<std::string>& cs = h.s->raw.config;
  for (int i = 1; i < count; i++)
    if (cs[size_t(base) + size_t(i)] == n) return i;
  for (int i = 1; i < count; i++)
    if (cs[size_t(base) + size_t(i)].empty() && !(models && h.ext > 0 && i == 255)) {
      cs[size_t(base) + size_t(i)] = n;
      return i;
    }
  h.s->console.push_back("configstrings overflowed: " + n);
  return 0;
}

int c_modelindex(const char* name) {
  NativeHost& h = *g_host;
  return find_index(h, name, h.cs().models, h.limits().models, true);
}
int c_soundindex(const char* name) {
  NativeHost& h = *g_host;
  return find_index(h, name, h.cs().sounds, h.limits().sounds);
}
int c_imageindex(const char* name) {
  NativeHost& h = *g_host;
  return find_index(h, name, h.cs().images, h.limits().images);
}

// --- links ---

void c_linkentity(NativeEntityHead* e);  // below: setting a model relinks

void c_setmodel(NativeEntityHead* e, const char* name) {
  NativeHost& h = *g_host;
  if (name == nullptr) fail(h, "setmodel with no model");
  e->s.model[0] = c_modelindex(name);
  if (name[0] != '*') return;
  const int n = std::atoi(name + 1);
  if (n < 1 || size_t(n) >= h.model_count()) {
    h.error_text = std::string("the map has no brush model ") + name;
    leave(h);
  }
  if (h.map) {
    const br::Model& m = h.map->models[size_t(n)];
    std::memcpy(e->mins, m.mins, sizeof e->mins);
    std::memcpy(e->maxs, m.maxs, sizeof e->maxs);
  } else {
    const sh::BrushModel& m = h.hulls[size_t(n)];
    const float lo[3] = {m.mins.x, m.mins.y, m.mins.z}, hi[3] = {m.maxs.x, m.maxs.y, m.maxs.z};
    std::memcpy(e->mins, lo, sizeof e->mins);
    std::memcpy(e->maxs, hi, sizeof e->maxs);
  }
  c_linkentity(e);
}

void c_linkentity(NativeEntityHead* e) {
  NativeHost& h = *g_host;
  const int n = h.number_of(e);
  if (n < 0 || size_t(n) >= h.linked.size()) return;
  h.linked[size_t(n)] = 0;
  if (n == 0 || e->inuse == 0) return;
  for (int k = 0; k < 3; k++) e->size[k] = e->maxs[k] - e->mins[k];
  if (e->solid == native::kSolidBox && (e->svflags & native::kSvfDeadMonster) == 0) {
    const int x = std::clamp(static_cast<int>(e->maxs[0] / 8), 1, 31);
    const int down = std::clamp(static_cast<int>(-e->mins[2] / 8), 1, 31);
    const int up = std::clamp(static_cast<int>((e->maxs[2] + 32) / 8), 1, 63);
    e->s.solid = (up << 10) | (down << 5) | x;
  } else {
    e->s.solid = e->solid == native::kSolidBsp ? 31 : 0;
  }
  const bool turned = e->s.angles[0] != 0 || e->s.angles[1] != 0 || e->s.angles[2] != 0;
  if (e->solid == native::kSolidBsp && turned) {
    float r = 0;
    for (int k = 0; k < 3; k++)
      r = std::max({r, e->mins[k] < 0 ? -e->mins[k] : e->mins[k],
                    e->maxs[k] < 0 ? -e->maxs[k] : e->maxs[k]});
    for (int k = 0; k < 3; k++) {
      e->absmin[k] = e->s.origin[k] - r - 1;
      e->absmax[k] = e->s.origin[k] + r + 1;
    }
  } else {
    for (int k = 0; k < 3; k++) {
      e->absmin[k] = e->s.origin[k] + e->mins[k] - 1;
      e->absmax[k] = e->s.origin[k] + e->maxs[k] + 1;
    }
  }
  e->num_clusters = 0;
  e->area_num = e->area_num2 = 0;
  if (h.map && !h.map->areas.empty()) {  // the first area its box touches, and the last other one
    uint32_t leaves[128];
    const uint32_t n_leaves =
        std::min<uint32_t>(br::box_leaves(*h.map, e->absmin, e->absmax, leaves, 128), 128);
    for (uint32_t i = 0; i < n_leaves; i++) {
      const int32_t a = h.map->leaves[leaves[i]].area;
      if (a == 0) continue;
      if (e->area_num != 0 && e->area_num != a)
        e->area_num2 = a;
      else
        e->area_num = a;
    }
  }
  if (e->linkcount == 0) std::memcpy(e->s.old_origin, e->s.origin, sizeof e->s.old_origin);
  e->linkcount++;
  if (e->solid == native::kSolidNot) return;
  h.linked[size_t(n)] = e->solid == native::kSolidTrigger ? 2 : 1;
}

void c_unlinkentity(NativeEntityHead* e) {
  NativeHost& h = *g_host;
  const int n = h.number_of(e);
  if (n >= 0 && size_t(n) < h.linked.size()) h.linked[size_t(n)] = 0;
}

bool touches(const float* lo, const float* hi, const NativeEntityHead* e) {
  for (int k = 0; k < 3; k++)
    if (e->absmin[k] > hi[k] || e->absmax[k] < lo[k]) return false;
  return true;
}

int c_box_edicts(const float* mins, const float* maxs, NativeEntityHead** list, int most,
                 int kind) {
  NativeHost& h = *g_host;
  const uint8_t want = kind == 1 ? 1 : 2;
  int count = 0;
  const int n = std::min(h.game->num_edicts, static_cast<int>(h.linked.size()));
  for (int i = 1; i < n; i++) {
    if (h.linked[size_t(i)] != want) continue;
    NativeEntityHead* e = h.entity(i);
    // Made not solid since it was linked (a flag carried off its base): out of the lists until
    // linked again, or the carrier would take it on every frame.
    if (e->solid == native::kSolidNot) continue;
    if (!touches(mins, maxs, e)) continue;
    if (count == most) {
      h.s->console.push_back("MAXCOUNT");
      return most;
    }
    list[count++] = e;
  }
  return count;
}

// --- the world ---

native::NativeSurface* surface_of(NativeHost& h, int32_t texture, int32_t flags, int32_t value) {
  if (texture < 0 || size_t(texture) >= h.surfaces.size()) return &h.no_surface;
  native::NativeSurface& s = h.surfaces[size_t(texture)];
  s.flags = flags;
  s.value = value;
  return &s;
}

void fill_plane(native::NativePlane& p, const float n[3], float d) {
  std::memcpy(p.normal, n, sizeof p.normal);
  p.dist = d;
  p.type = 3;
  for (uint8_t k = 0; k < 3; k++)
    if (n[k] == 1 || n[k] == -1) p.type = k;
  p.signbits = 0;
  for (int k = 0; k < 3; k++)
    if (n[k] < 0) p.signbits = static_cast<uint8_t>(p.signbits | (1 << k));
}

// Quake II's contents bits for a Quake contents number (sky and solid both solid, the
// currents water).
int32_t q1_contents(int c) {
  if (c == sh::kContentsEmpty) return 0;
  if (c == sh::kContentsWater || c < -6) return 32;
  if (c == sh::kContentsSlime) return 16;
  if (c == sh::kContentsLava) return 8;
  return 1;
}

// A trace through a Quake map's model `model` moved by `origin`: the box's hull by its width
// (under 3 units the point hull, up to 32 the player's, else the large one), the points moved by
// the hull's own box against the trace's. Only solid stops it: a mask without solid passes.
NativeTrace hull_trace(NativeHost& h, uint32_t model, const float* origin, const float* start,
                       const float* mins, const float* maxs, const float* end, int mask) {
  NativeTrace r{};
  r.fraction = 1;
  std::memcpy(r.endpos, end, sizeof r.endpos);
  r.surface = &h.no_surface;
  r.ent = h.entity(0);
  if (model >= h.hulls.size() || (mask & 1) == 0) return r;
  const sh::BrushModel& m = h.hulls[model];
  const float width = maxs[0] - mins[0];
  const int hull = width < 3 ? 0 : width <= 32 ? 1 : 2;
  sh::Vec3f off{origin[0], origin[1], origin[2]};
  if (hull > 0) off = off + (m.clip_mins[hull] - vec(mins));
  const sh::HullTrace t = sh::trace_hull(m.hulls[hull], vec(start) - off, vec(end) - off);
  r.allsolid = t.allsolid ? 1 : 0;
  r.startsolid = t.startsolid ? 1 : 0;
  r.fraction = t.fraction;
  if (t.fraction < 1 || t.allsolid) {
    const sh::Vec3f at = t.endpos + off;
    const float p[3] = {at.x, at.y, at.z};
    std::memcpy(r.endpos, p, sizeof r.endpos);
    const float n[3] = {t.plane.normal.x, t.plane.normal.y, t.plane.normal.z};
    fill_plane(r.plane, n, t.plane.dist + n[0] * off.x + n[1] * off.y + n[2] * off.z);
    r.contents = 1;
  }
  return r;
}

// A brush trace through model `model` moved by `origin`, as the interface's answer.
NativeTrace brush_trace(NativeHost& h, uint32_t model, const float* origin, const float* start,
                        const float* mins, const float* maxs, const float* end, int mask) {
  if (!h.tracer) return hull_trace(h, model, origin, start, mins, maxs, end, mask);
  float a[3], b[3];
  for (int k = 0; k < 3; k++) {
    a[k] = start[k] - origin[k];
    b[k] = end[k] - origin[k];
  }
  const br::Trace t = h.tracer->trace(a, b, mins, maxs, mask, model);
  NativeTrace r{};
  r.allsolid = t.all_solid ? 1 : 0;
  r.startsolid = t.start_solid ? 1 : 0;
  r.fraction = t.fraction;
  for (int k = 0; k < 3; k++) r.endpos[k] = t.end[k] + origin[k];
  const float d =
      t.plane.d + t.plane.n[0] * origin[0] + t.plane.n[1] * origin[1] + t.plane.n[2] * origin[2];
  fill_plane(r.plane, t.plane.n, d);
  r.surface = surface_of(h, t.texture, t.flags, t.value);
  r.contents = t.contents;
  r.ent = h.entity(0);
  return r;
}

// A turned brush entity's angles (pitch, yaw, roll); false when all are exactly 0.
bool turned_angles(const NativeEntityHead* e, sh::Vec3f& a) {
  a = {e->s.angles[0], e->s.angles[1], e->s.angles[2]};
  return a.x != 0 || a.y != 0 || a.z != 0;
}

using sh::to_model;  // a point from a model's origin in its turned frame (shooter/turned.hpp)

// A TRACE AGAINST A TURNED BRUSH MODEL (porting/shooters-edge/q2-game-library.md § Traces
// against turned brush models): the start and end taken from the origin and turned into the model's
// frame, the box swept there unchanged (so it turns with the model, as the game expects), the end
// rebuilt on the world's segment from the fraction. The hit's normal goes back by the exact
// inverse turn (a stock server turns it back by the negated angles, which is off when two or more
// angles are set), and the plane's distance is the world's at the end.
NativeTrace turned_trace(NativeHost& h, uint32_t model, const float* origin, sh::Vec3f angles,
                         const float* start, const float* mins, const float* maxs, const float* end,
                         int mask) {
  static const float kZero[3] = {0, 0, 0};
  const sh::Vec3f o = vec(origin);
  const sh::Vec3f a = to_model(vec(start) - o, angles), b = to_model(vec(end) - o, angles);
  const float la[3] = {a.x, a.y, a.z}, lb[3] = {b.x, b.y, b.z};
  NativeTrace r = brush_trace(h, model, kZero, la, mins, maxs, lb, mask);
  for (int k = 0; k < 3; k++) r.endpos[k] = start[k] + r.fraction * (end[k] - start[k]);
  if (r.fraction < 1 || r.startsolid != 0) {
    const sh::Vec3f n =
        sh::to_world({r.plane.normal[0], r.plane.normal[1], r.plane.normal[2]}, angles);
    const float w[3] = {n.x, n.y, n.z};
    fill_plane(r.plane, w, w[0] * r.endpos[0] + w[1] * r.endpos[1] + w[2] * r.endpos[2]);
  }
  return r;
}

uint32_t brush_model(const NativeHost& h, const NativeEntityHead* e) {
  const int m = e->s.model[0];
  if (m <= 0 || m >= h.limits().models) return 0;
  const std::string& name = h.s->raw.config[size_t(h.cs().models) + size_t(m)];
  if (name.size() < 2 || name[0] != '*') return 0;
  const int n = std::atoi(name.c_str() + 1);
  return n > 0 && size_t(n) < h.model_count() ? uint32_t(n) : 0;
}

// With the extensions: a player or a projectile the game flagged is passed through unless the
// mask asks for the player's or the projectile's contents bit.
bool clips_flagged(int32_t svflags, int mask) {
  if ((svflags & native::kSvfProjectile) != 0 && (mask & native::kContentsProjectile) == 0)
    return false;
  return (svflags & native::kSvfPlayer) == 0 || (mask & native::kContentsPlayer) != 0;
}

NativeTrace c_trace(const float* start, const float* mins_in, const float* maxs_in,
                    const float* end, NativeEntityHead* pass, int mask) {
  NativeHost& h = *g_host;
  static const float kZero[3] = {0, 0, 0};
  const float* mins = mins_in != nullptr ? mins_in : kZero;
  const float* maxs = maxs_in != nullptr ? maxs_in : kZero;
  NativeTrace best = brush_trace(h, 0, kZero, start, mins, maxs, end, mask);
  if (best.fraction == 0) return best;
  float lo[3], hi[3];
  for (int k = 0; k < 3; k++) {
    lo[k] = std::min(start[k], end[k]) + mins[k] - 1;
    hi[k] = std::max(start[k], end[k]) + maxs[k] + 1;
  }
  const int count = std::min(h.game->num_edicts, static_cast<int>(h.linked.size()));
  for (int i = 1; i < count && best.allsolid == 0; i++) {
    if (h.linked[size_t(i)] != 1) continue;
    NativeEntityHead* e = h.entity(i);
    if (e == pass || !touches(lo, hi, e)) continue;
    if (pass != nullptr && (e->owner == pass || pass->owner == e)) continue;
    const bool dead = (e->svflags & native::kSvfDeadMonster) != 0;
    if (dead && (mask & kContentsDeadMonster) == 0) continue;
    if (h.ext > 0 && !clips_flagged(e->svflags, mask)) continue;
    NativeTrace t{};
    if (e->solid == native::kSolidBsp) {
      const uint32_t model = brush_model(h, e);
      if (model == 0) continue;
      sh::Vec3f angles;
      t = turned_angles(e, angles)
              ? turned_trace(h, model, e->s.origin, angles, start, mins, maxs, end, mask)
              : brush_trace(h, model, e->s.origin, start, mins, maxs, end, mask);
    } else {
      const int32_t contents = dead ? kContentsDeadMonster : kContentsMonster;
      if ((mask & contents) == 0) continue;
      const sh::Vec3f o = vec(e->s.origin);
      const sh::Vec3f bl = {o.x + e->mins[0], o.y + e->mins[1], o.z + e->mins[2]};
      const sh::Vec3f bh = {o.x + e->maxs[0], o.y + e->maxs[1], o.z + e->maxs[2]};
      sh::Vec3f normal;
      const float f = sweep_box(vec(start), vec(end), vec(mins), vec(maxs), bl, bh, normal);
      if (f < 0) continue;
      t.fraction = f;
      if (f == 0) {
        t.startsolid = 1;
        sh::Vec3f n2;
        t.allsolid = sweep_box(vec(end), vec(end), vec(mins), vec(maxs), bl, bh, n2) == 0 ? 1 : 0;
      }
      for (int k = 0; k < 3; k++) t.endpos[k] = start[k] + f * (end[k] - start[k]);
      const float n[3] = {normal.x, normal.y, normal.z};
      fill_plane(t.plane, n, n[0] * t.endpos[0] + n[1] * t.endpos[1] + n[2] * t.endpos[2]);
      t.surface = &h.no_surface;
      t.contents = contents;
    }
    if (t.allsolid != 0 || t.startsolid != 0 || t.fraction < best.fraction) {
      t.ent = e;
      const bool was_start = best.startsolid != 0;
      best = t;
      if (was_start) best.startsolid = 1;
    }
  }
  return best;
}

int c_pointcontents(const float* p) {
  NativeHost& h = *g_host;
  // The world's contents (a model's, at `q` in its frame), in either form of map.
  auto contents = [&h](const float* q, uint32_t model) {
    if (h.tracer) return h.tracer->contents(q, model);
    return model < h.hulls.size() ? q1_contents(sh::point_contents(h.hulls[model].hulls[0], vec(q)))
                                  : 0;
  };
  int32_t c = contents(p, 0);
  const int count = std::min(h.game->num_edicts, static_cast<int>(h.linked.size()));
  for (int i = 1; i < count; i++) {
    if (h.linked[size_t(i)] != 1) continue;
    const NativeEntityHead* e = h.entity(i);
    if (!touches(p, p, e)) continue;
    if (e->solid == native::kSolidBsp) {
      const uint32_t model = brush_model(h, e);
      if (model == 0) continue;
      sh::Vec3f d{p[0] - e->s.origin[0], p[1] - e->s.origin[1], p[2] - e->s.origin[2]};
      sh::Vec3f angles;
      if (turned_angles(e, angles)) d = to_model(d, angles);  // in the turned model's frame
      const float q[3] = {d.x, d.y, d.z};
      c |= contents(q, model);
    } else {
      c |= kContentsMonster;
    }
  }
  return c;
}

// Whether areas `a` and `b` are joined through the open portals; area 0 (outside, in a solid) is
// joined to nothing, itself included.
bool areas_joined(const NativeHost& h, int32_t a, int32_t b) {
  if (!h.map || h.map->areas.empty()) return true;  // a map with no areas: one space
  if (native_no_areas(h)) return true;              // map_noareas: every area joined
  if (a == 0 || b == 0) return false;
  return br::areas_connected(h.area_groups, a, b);
}

// Whether the areas of points `a` and `b` are joined through the open portals.
bool area_joined(const NativeHost& h, const float* a, const float* b) {
  if (!h.map || h.map->areas.empty() || native_no_areas(h)) return true;
  return areas_joined(h, br::area_at(*h.map, a), br::area_at(*h.map, b));
}

int c_in_pvs(const float* a, const float* b) {
  NativeHost& h = *g_host;
  if (!h.map) return 1;  // a map of clip hulls: every point in every set
  const int32_t x = cluster_at(h, a), y = cluster_at(h, b);
  if (x < 0 || y < 0 || !br::cluster_sees(*h.map, x, y)) return 0;
  return area_joined(h, a, b) ? 1 : 0;
}

int c_in_phs(const float* a, const float* b) {
  NativeHost& h = *g_host;
  if (!h.map) return 1;  // a map of clip hulls: every point in every set
  const int32_t x = cluster_at(h, a), y = cluster_at(h, b);
  if (x < 0 || y < 0 || !br::cluster_hears(*h.map, x, y)) return 0;  // doors block hearing
  return area_joined(h, a, b) ? 1 : 0;
}

void c_set_area_portal(int portal, int open) {
  NativeHost& h = *g_host;
  if (portal < 0 || size_t(portal) >= h.portals.size()) return;
  h.portals[size_t(portal)] = open != 0 ? 1 : 0;
  if (h.map) br::flood_areas(*h.map, h.portals, &h.area_groups);  // the last set wins
}

int c_areas_connected(int a, int b) { return areas_joined(*g_host, a, b) ? 1 : 0; }

// --- the move ---

// A trace's answer as the move reads it.
ge::classic::Q2Trace move_answer(const NativeTrace& t) {
  ge::classic::Q2Trace r;
  r.all_solid = t.allsolid != 0;
  r.start_solid = t.startsolid != 0;
  r.fraction = t.fraction;
  r.end = vec(t.endpos);
  r.normal = vec(t.plane.normal);
  r.plane_dist = t.plane.dist;
  r.plane_type = t.plane.type;
  r.plane_signbits = t.plane.signbits;
  r.surface_flags = t.surface != nullptr ? t.surface->flags : 0;
  r.contents = t.contents;
  r.entity = g_host->number_of(t.ent);
  return r;
}

ge::classic::Q2Trace move_trace(void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                                sh::Vec3f end) {
  const auto* pm = static_cast<const NativeMoveBlock*>(ctx);
  const float a[3] = {start.x, start.y, start.z}, lo[3] = {mins.x, mins.y, mins.z};
  const float hi[3] = {maxs.x, maxs.y, maxs.z}, b[3] = {end.x, end.y, end.z};
  return move_answer(pm->trace(a, lo, hi, b));
}

// The newer interface's trace takes the content mask: the ladder probe's, else the player's own
// (a dead player's passes through monsters, as the original game's trace chooses for itself).
ge::classic::Q2Trace move_trace_mask(void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                                     sh::Vec3f end, int32_t mask) {
  const auto* pm = static_cast<const native::NativeMoveBlockNew*>(ctx);
  const float a[3] = {start.x, start.y, start.z}, lo[3] = {mins.x, mins.y, mins.z};
  const float hi[3] = {maxs.x, maxs.y, maxs.z}, b[3] = {end.x, end.y, end.z};
  return move_answer(pm->trace(a, lo, hi, b, mask));
}

ge::classic::Q2Trace move_trace_new(void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                                    sh::Vec3f end) {
  const auto* pm = static_cast<const native::NativeMoveBlockNew*>(ctx);
  const int32_t mask = pm->s.type >= static_cast<int32_t>(ge::classic::Q2Type::dead)
                           ? ge::shooter::kSqMaskDeadSolid
                           : ge::shooter::kSqMaskPlayerSolid;
  return move_trace_mask(ctx, start, mins, maxs, end, mask);
}

void fill_world_imports(native::NativeImports& t) {
  t.bprintf = c_bprintf;
  t.dprintf = c_dprintf;
  t.cprintf = c_cprintf;
  t.centerprintf = c_centerprintf;
  t.sound = c_sound;
  t.positioned_sound = c_positioned_sound;
  t.configstring = c_configstring;
  t.error = c_error;
  t.modelindex = c_modelindex;
  t.soundindex = c_soundindex;
  t.imageindex = c_imageindex;
  t.setmodel = c_setmodel;
  t.trace = c_trace;
  t.pointcontents = c_pointcontents;
  t.in_pvs = c_in_pvs;
  t.in_phs = c_in_phs;
  t.set_area_portal = c_set_area_portal;
  t.areas_connected = c_areas_connected;
  t.linkentity = c_linkentity;
  t.unlinkentity = c_unlinkentity;
  t.box_edicts = c_box_edicts;
}

}  // namespace detail::q2_native_calls

}  // namespace shooters_edge::server
