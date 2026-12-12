// The server's effects drawn (world_fx.hpp): a shot's or a spike's hit and its holes, blood, a
// teleport's flare, lava, a beam's end, and the named temporary entities of each game.
//
// ge:summary The world's effects of the server's events: hits, holes, blood, beams, named entities
// ge:keywords world-fx effects gunshot spike bullet-holes blood teleport lava beam te_railtrail
// ge:keywords temp-entities
// ge:skill render shooter
#include "brush/srgb.hpp"
#include "shooters_edge/client/world_fx.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "brush/light_probe.hpp"
#include "brush/map.hpp"
#include "brush/trace.hpp"
#include "camera/pose.hpp"
#include "core/math.hpp"
#include "core/prng.hpp"
#include "detail/receivers.hpp"
#include "detail/surfaces.hpp"
#include "detail/vec.hpp"
#include "prof/zones.hpp"
#include "shooter/hull.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/app/monster_fx.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/classic/enhance/replace.hpp"
#include "shooters_edge/classic/enhance/weapons.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/face_hit.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/world_fx_internal.hpp"

namespace shooters_edge::client {

namespace fx = shooters_edge::effects;

using namespace detail::world_fx;

namespace {

// Quake II's rail trail as `cl_railtrail_type` asks (1 the core, 2 the core and its spiral),
// from `from` to `to` (engine metres), fading over `cl_railtrail_time`.
void q2_rail_trail(FxState& s, int entity, const double from[3], const double to[3], double t) {
  const ge::classic::Q2FxSwitches& q = s.on.q2;
  HeldBeam b;
  b.entity = entity;
  b.q2_trail = true;
  b.shot.born_s = t;
  b.shot.end_s = t;  // let go at once: the whole of its life its fade
  b.shot.seed = s.seed++;
  for (int k = 0; k < 3; ++k) b.shot.from[k] = from[k], b.shot.to[k] = to[k];
  b.seen = t;
  b.trail_fade_s = static_cast<float>(q.rail_time);
  b.trail_m = static_cast<float>(q.core_width * ge::brush::kUnitM);
  ge::classic::q2_colour(q.core_colour, b.trail_rgb);  // an unknown name keeps red
  s.beams.push_back(b);
  if (q.rail_type < 2) return;
  b.trail_radius_m = static_cast<float>(q.spiral_radius * ge::brush::kUnitM);
  b.trail_rgb[0] = 0, b.trail_rgb[1] = 0, b.trail_rgb[2] = 1;
  ge::classic::q2_colour(q.spiral_colour, b.trail_rgb);  // an unknown name keeps blue
  if (b.trail_radius_m > 0) s.beams.push_back(b);
}

// The unit way from `p` toward the eye (engine metres): a scripted hit's `along`.
std::array<double, 3> toward(const double p[3], const ge::camera::Vec3& eye) {
  const double d[3] = {eye.x - p[0], eye.y - p[1], eye.z - p[2]};
  const double len = ge::core::hypot3(d[0], d[1], d[2]);
  if (len < 1e-9) return {0, 1, 0};
  return {d[0] / len, d[1] / len, d[2] / len};
}

// Whether a player's warp began near `at` (map units) a moment ago: the program's fog for it.
bool near_warp(const WarpWatch& w, const sh::Vec3f& at, double t) {
  for (const Warp& v : w.live) {
    const float dx = v.at.x - at.x, dy = v.at.y - at.y, dz = v.at.z - at.z;
    if (t - v.t0 < 0.25 && dx * dx + dy * dy + dz * dz < 96.0f * 96.0f) return true;
  }
  return false;
}

// The mean colour of texture `index` (linear), off the pack's palette; kept a map. All below 0
// without the texture's pixels or a palette.
void wall_colour(FxState& s, const ge::brush::Map& m, uint32_t index, float out[3]) {
  out[0] = out[1] = out[2] = -1;
  if (const auto c = s.wall_colours.find(index); c != s.wall_colours.end()) {
    for (int k = 0; k < 3; ++k) out[k] = c->second[k];
    return;
  }
  std::array<float, 3> mean = {-1, -1, -1};
  if (index < m.textures.size() && !m.textures[index].indexed.empty() && s.palette.size() >= 768) {
    double sum[3] = {0, 0, 0};
    const std::vector<uint8_t>& px = m.textures[index].indexed;
    for (const uint8_t i : px)
      for (int k = 0; k < 3; ++k) {
        sum[k] += ge::brush::srgb_decode(s.palette[size_t(i) * 3 + size_t(k)]);
      }
    for (int k = 0; k < 3; ++k) mean[k] = static_cast<float>(sum[k] / double(px.size()));
  }
  s.wall_colours[index] = mean;
  for (int k = 0; k < 3; ++k) out[k] = mean[k];
}

// THE COLOUR WHERE A ROUND WENT IN: the texture's own texels round the point `st` (Vertex::st's
// kind) the hole is pressed at, kHolePatch across and wrapping as the texture tiles, their mean in
// linear light through the palette; the whole texture's mean (`wall_colour`) where the map holds no
// pixels for it or its coordinates are not texels. So what a hit tears off a brick is the brick's,
// off the mortar the mortar's.
constexpr int kHolePatch = 4;  // texels: about a hole's width on a classic wall

void hole_colour(FxState& s, const ge::brush::Map& m, uint32_t index, const float st[2],
                 float out[3]) {
  const ge::brush::Texture* tex = index < m.textures.size() ? &m.textures[index] : nullptr;
  if (tex == nullptr || !m.st_texels || tex->width == 0 || tex->height == 0 ||
      tex->indexed.size() < size_t(tex->width) * tex->height || s.palette.size() < 768) {
    wall_colour(s, m, index, out);
    return;
  }
  const int w = static_cast<int>(tex->width), h = static_cast<int>(tex->height);
  const int x0 = static_cast<int>(std::floor(st[0])) - kHolePatch / 2;
  const int y0 = static_cast<int>(std::floor(st[1])) - kHolePatch / 2;
  double sum[3] = {0, 0, 0};
  for (int dy = 0; dy < kHolePatch; ++dy)
    for (int dx = 0; dx < kHolePatch; ++dx) {
      const int x = ((x0 + dx) % w + w) % w, y = ((y0 + dy) % h + h) % h;
      const uint8_t i = tex->indexed[size_t(y) * size_t(w) + size_t(x)];
      for (int k = 0; k < 3; ++k) {
        sum[k] += ge::brush::srgb_decode(s.palette[size_t(i) * 3 + size_t(k)]);
      }
    }
  for (int k = 0; k < 3; ++k) out[k] = static_cast<float>(sum[k] / (kHolePatch * kHolePatch));
}

// A square mark pressed onto the receivers (nothing without them).
void mark(FxState& s, ge::detail::DecalKind kind, const double at[3], const double n[3],
          double size_m, double spin, uint32_t variant, double t) {
  ge::detail::DecalAt d;
  d.at = {at[0], at[1], at[2]};
  d.normal = {n[0], n[1], n[2]};
  d.size_m = size_m;
  d.spin_rad = spin;
  d.now_s = t;
  d.variant = variant;
  d.kind = kind;
  press(s, d);
}

// Where a flier's spit or a knight's fire bolt landed (the temporary entity's codes 7 and 8):
// the classic specks of its colour, or under r_missiles its splash off the face it flew into.
bool monster_spit_hit(const FxScene& l, FxState& s, const Effect& e, const double p[3], double t,
                      FxFrame& out) {
  if (e.code != 7 && e.code != 8) return false;
  const fx::MonsterShot kind = e.code == 7 ? fx::MonsterShot::acid : fx::MonsterShot::flame;
  if (!s.on.monsters) {
    fx::classic_spit_hit(kind, p, s.seed++, s.palette, &out.births);
    return true;
  }
  // The way it flew: the nearest shot of its kind gone this frame (else straight down).
  double dir[3] = {0, -1, 0};
  double best = 1e9;
  for (const FxState::MonsterFlight& f : s.monster_gone) {
    if (f.kind != kind) continue;
    const double d = ge::core::hypot3(f.at.x - p[0], f.at.y - p[1], f.at.z - p[2]);
    if (d >= best) continue;
    best = d;
    for (int c = 0; c < 3; ++c) dir[c] = f.dir[c];
  }
  double normal[3], off = 0;
  const bool face = l.map && surface_near(*l.map, e.at, normal, &off);
  const double floor_y = l.map ? floor_under(*l.map, e.at, e.at) : -1e9;
  fx::monster_splash(kind, p, face ? normal : nullptr, dir, floor_y, s.seed++, t, &s.blasts,
                     &out.births);
  FxState::MonsterSplash sp;
  for (int c = 0; c < 3; ++c) sp.at[c] = p[c];
  sp.t = t;
  sp.kind = kind;
  s.monster_splashes.push_back(sp);
  return true;
}

}  // namespace

// The missiles' flights kept for the next frame, then a campaign's other effects: a shot's or a
// spike's hit, blood, a teleport's flare, lava, a beam's end, the named temporary entities.
void step_fx_effects(const FxScene& l, FxState& s, double t, FxFrame& out) {
  s.flights_was.swap(s.flights);         // the frame before's, for the blood a nail drew
  std::swap(s.flights, s.flights_next);  // the missiles flying now, for the next frame's blasts
  s.flights_next.clear();
  // A campaign's other effects (its temporary entities and particle bursts; its explosions are
  // drawn above): a shot's or a spike's hit throws sparks back toward the eye, blood falls, a
  // teleport flares, lava splashes, a beam lights and sparks where it ends.
  if (l.effects.size() < s.effects_seen) s.effects_seen = 0;  // a new map
  const ge::camera::Vec3 eye = l.pose.eye;
  const PlayerState& me = l.me;
  const sh::Vec3f eye_map = {me.origin.x + me.view_ofs.x, me.origin.y + me.view_ofs.y,
                             me.origin.z + me.view_ofs.z};
  const ge::brush::Map* map = l.map ? &l.map->bsp.map : nullptr;
  for (; s.effects_seen < l.effects.size(); s.effects_seen++) {
    const Effect* sent = &l.effects[s.effects_seen];
    // The viewer's round through a dead body stops there, and the body bleeds (corpse_struck).
    Effect struck;
    if (corpse_struck(l, s, eye_map, *sent, t, struck)) sent = &struck;
    const Effect& e = *sent;
    const ge::camera::Vec3 at = engine_point(e.kind == EffectKind::beam ? e.end : e.at);
    double p[3], to_eye[3] = {eye.x - at.x, eye.y - at.y, eye.z - at.z};
    put(at, p);
    const double n = ge::core::hypot3(to_eye[0], to_eye[1], to_eye[2]);
    for (double& c : to_eye) c = n > 0 ? c / n : 0;
    if (n == 0) to_eye[1] = 1;
    // The face it landed on, seen along the line from the eye (a beam's from its root).
    bool on_face = false;                // `face` found the map's triangle
    uint32_t face_texture = 0;           // and its texture
    float face_light[3] = {-1, -1, -1};  // and its baked light there
    float face_st[2] = {0, 0};           // and where on its texture
    const auto face = [&](const sh::Vec3f& from, double normal[3], double dir[3]) {
      sh::Vec3f fn{};
      ge::detail::SurfaceClass sc = ge::detail::SurfaceClass::unknown;
      const sh::Vec3f hit = e.kind == EffectKind::beam ? e.end : e.at;
      engine_dir({hit.x - from.x, hit.y - from.y, hit.z - from.z}, dir);
      on_face =
          map != nullptr && face_hit(*map, from, hit, &face_texture, &fn, &sc, face_light, face_st);
      if (on_face) {
        engine_dir(fn, normal);
      } else {
        for (int k = 0; k < 3; ++k) normal[k] = -dir[k];
      }
      return sc;
    };
    switch (e.kind) {
      case EffectKind::impact:
      case EffectKind::spike: {
        if (monster_spit_hit(l, s, e, p, t, out)) break;
        // A round of the viewer's through a liquid's surface on its way: its splash.
        if (map != nullptr && sent != &struck && own_aim_at(l, eye_map, e.at))
          shot_into_liquid(s, *map, eye_map, e.at, out);
        double normal[3], dir[3];
        ge::detail::SurfaceClass sc = ge::detail::SurfaceClass::unknown;
        if (s.on.hits || s.on.decals) sc = face(eye_map, normal, dir);
        const bool nail = e.kind == EffectKind::spike;
        // The hole it leaves in a solid face (none in the sky or a liquid).
        if (s.on.decals && on_face && sc != ge::detail::SurfaceClass::sky &&
            sc != ge::detail::SurfaceClass::liquid) {
          // One hole a pellet where it hit; a message that stands for several pellets (a classic
          // program's one gunshot a shot) has them spread round its point as the shot's cone
          // spreads them at that range.
          const int holes = nail ? 1 : std::clamp(e.count, 1, 16);
          const double range =
              ge::core::hypot3(eye.x - p[0], eye.y - p[1], eye.z - p[2]) * kPelletSpread;
          double ta[3], tb[3];
          tangents(normal, ta, tb);
          for (int i = 0; i < holes; ++i) {
            const uint32_t h = s.seed++ * 2654435761u;
            const double u = holes > 1 ? ((h & 0xff) / 127.5 - 1) * range : 0;
            const double w = holes > 1 ? (((h >> 16) & 0xff) / 127.5 - 1) * range : 0;
            const double q[3] = {p[0] + ta[0] * u + tb[0] * w, p[1] + ta[1] * u + tb[1] * w,
                                 p[2] + ta[2] * u + tb[2] * w};
            mark(s, ge::detail::DecalKind::bullet_hole, q, normal, nail ? kNailHoleM : kHoleM,
                 (h >> 8) % 628 / 100.0, h >> 24, t);
          }
        }
        if (s.on.hits && l.game_fx->pack_hit(s, e.code, p, normal, t, out)) {
          // a mission pack's hit in its own colour (q2_world_fx.cpp)
        } else if (s.on.hits) {
          // A gunshot's count is its pellets (a match's); each its own hit.
          fx::WallHit w;
          for (int k = 0; k < 3; ++k) {
            w.at[k] = p[k];
            w.normal[k] = normal[k];
            w.dir[k] = dir[k];
          }
          w.surface = ge::detail::surface_name(sc);
          w.nail = nail;
          if (on_face && map != nullptr) hole_colour(s, *map, face_texture, face_st, w.colour);
          // The light on the face where it hit (its own lightmap there).
          for (int k = 0; k < 3; ++k) w.light[k] = face_light[k] >= 0 ? 2 * face_light[k] : -1;
          if (l.map)  // the face's normal in map units (engine x, y up, z: map x, z, y)
            w.floor_y = wall_floor_under(
                *l.map, e.at, {float(normal[0]), float(normal[2]), float(normal[1])}, eye_map);
          const int hits = nail ? 1 : std::clamp(e.count, 1, 4);
          for (int i = 0; i < hits; ++i) fx::hit(w, s.seed++, &out.births);
          // A nail off metal strikes sparks, and their flick lights the face round it.
          if (nail && sc == ge::detail::SurfaceClass::metal) {
            const double off[3] = {p[0] + normal[0] * 0.1, p[1] + normal[1] * 0.1,
                                   p[2] + normal[2] * 0.1};
            s.sparked.push_back({{off[0], off[1], off[2]}, t, e.at});
          }
        } else if (e.q2_specks > 0) {  // Quake II's puff off the face (q2_temp_fx.hpp)
          const double off_face[3] = {e.way.x, e.way.y, e.way.z};
          fx::q2_specks(p, off_face, e.q2_specks, e.colour, 32, true, s.seed++, s.palette,
                        &out.births);
          if (l.q2_arms) module_fx().model_fx(s, e.code, e.at, e.way, t);  // its smoke and flash
        } else {
          // 20 specks a pellet, 10 a nail, 20 a big nail.
          const int specks = e.kind == EffectKind::spike ? 10 * e.count : 20 * e.count;
          if (!throw_scripted(s, e.kind == EffectKind::spike ? "spike" : "gunshot", p,
                              toward(p, eye).data(), e.count, -1e9, t, out))
            fx::impact(p, specks, s.seed++, s.palette, &out.births);
        }
        break;
      }
      case EffectKind::blood: {
        note_blow(l, s, e, p, eye_map, t);             // what pushes a limp body (v_ragdoll)
        const bool arc = e.code == 13 && !l.campaign;  // a match's beam's blood
        // A program's own burst (a campaign's `particle`): its count of drops thrown along its
        // way at 15 times it, units a second; a match's blood: 20 hanging drops a count.
        const bool burst = e.code == -1;
        const ge::camera::Vec3 way = engine_point(e.way * 15);
        const double v[3] = {way.x, way.y, way.z};
        // Quake II's cl_disable_particles 16 (the gekk's green blood is not its to leave out).
        if ((s.on.q2.no_particles & 16) != 0 && e.code != 26) break;
        if (s.on.blood) {
          bleed_fx(l, s, e, p, eye_map, l.map ? floor_under(*l.map, e.at, eye_map) : -1e9, t, out);
        } else if (e.q2_specks > 0) {  // Quake II's puff of blood off the hit (q2_temp_fx.hpp)
          // The gekk's green blood: one colour, close to the face, as a laser's sparks are laid.
          const double off_face[3] = {e.way.x, e.way.y, e.way.z};
          const bool green = e.code == 26;
          fx::q2_specks(p, off_face, e.q2_specks, e.colour, green ? 8 : 32, !green, s.seed++,
                        s.palette, &out.births);
        } else if (!throw_scripted(s, "blood", p, toward(p, eye).data(), arc ? 1 : e.count, -1e9, t,
                                   out)) {
          fx::blood(p,
                    arc     ? 50
                    : burst ? e.count
                            : 20 * e.count,
                    arc, s.seed++, s.palette, &out.births, burst ? v : nullptr);
        }
        // Under r_blood the blow's own wound (bleed_fx, along the striker's line).
        if (s.on.decals && !arc && !s.on.blood)
          wound(s, out.models, e.at, p, eye, std::clamp(e.count, 1, 8), t);
        break;
      }
      case EffectKind::teleport:
        // A player's own warp is the dust's when it is on: its fog is not thrown over it.
        if ((!s.on.warps || !near_warp(s.warps, e.at, t)) &&
            !throw_scripted(s, "teleport", p, kUpWay, 1, -1e9, t, out))
          fx::teleport_splash(p, s.seed++, s.palette, &out.births);
        break;
      case EffectKind::lava:
        if (!throw_scripted(s, "lava", p, kUpWay, 1, -1e9, t, out))
          fx::lava_splash(p, s.seed++, s.palette, &out.births);
        break;
      case EffectKind::beam: {
        // The game's own by its code (Quake II's: the BFG's laser, a heat beam under r_beams).
        if (l.game_fx->beam(s, e, s.on.beams, t)) break;
        double normal[3], dir[3];
        face(e.at, normal, dir);
        const ge::camera::Vec3 root = engine_point(e.at);
        auto held = std::find_if(s.beams.begin(), s.beams.end(), [&](const HeldBeam& b) {
          return b.entity == e.entity && b.shot.end_s < 0;
        });
        if (held == s.beams.end()) {
          HeldBeam b;
          b.entity = e.entity;
          // The classic bolt it is drawn as: the arc gun's, the big monster's, the boss's.
          b.model = e.code == 5   ? EffectModel::bolt
                    : e.code == 9 ? EffectModel::bolt3
                                  : EffectModel::bolt2;
          // The grappling beam (13) is its game's own model, in the model list when it has one.
          if (e.code == 13) b.listed = l.beam_model;
          b.shot.born_s = t;
          b.shot.seed = s.seed++;
          s.beams.push_back(b);
          held = s.beams.end() - 1;
        }
        put(root, held->shot.from);
        put(at, held->shot.to);
        for (int k = 0; k < 3; ++k) held->shot.normal[k] = normal[k];
        held->seen = t;
        // The classic roots the player's own bolt at his origin, under the gun.
        held->map_from = e.entity == me.entity ? me.origin : e.at;
        held->map_to = e.end;
        held->server_from = e.at;
        held->server_to = e.end;
        held->grapple = e.code == 13;
        // The own beam turned to the aim (cl_fakeshaft) sparks where it is drawn, below.
        if (turned_own(l, s, *held)) {
          held->sparks_due = true;
        } else {
          cross_edge(l, *held, e.at, {e.end.x - e.at.x, e.end.y - e.at.y, e.end.z - e.at.z});
          if (s.on.beams) fx::bolt_hit(p, normal, s.seed++, &out.births);
        }
        break;
      }
      case EffectKind::explosion:  // the mission packs' blast in its colours (12); the rest above
        if (e.code == 12) {
          if (!throw_scripted(s, "explosion2", p, kUpWay, 1, -1e9, t, out))
            fx::explosion2(p, e.colour, e.count, s.seed++, s.palette, &out.births);
          s.lit.push_back({at, t, e.at, true});  // its light, no sprite
        }
        break;
      case EffectKind::burst: {  // a program's burst of a colour's shades
        const ge::camera::Vec3 way = engine_point(e.way * 15);
        const double v[3] = {way.x, way.y, way.z};
        if (!throw_scripted(s, "particle", p, toward(p, eye).data(), e.count, -1e9, t, out))
          fx::burst(p, e.count, e.colour, v, s.seed++, s.palette, &out.births);
        break;
      }
      case EffectKind::named: {  // a mod's own effect: the files' of its name, or nothing
        // Quake II's arrivals (effects.hpp): a player's own warp is the dust's when it is on,
        // so his teleport's or entry's burst is not thrown over it.
        if (e.name.starts_with("sq_")) {
          module_fx().named_fx(s, e, p, s.on.warps && near_warp(s.warps, e.at, t), t, out);
          break;
        }
        if (s.on.hits && l.game_fx->named_pack_hit(s, e, p, t, out))
          break;  // a mission pack's hit in its own colour (q2_world_fx.cpp)
        if (l.game_fx->pack_point(s, e, p, t, out)) break;  // Ground Zero's (q2_world_fx.cpp)
        if (e.name == "te_blaster" && l.q2_arms &&
            !s.on.hits) {  // the classic: its specks, its flare
          const double off_face[3] = {e.way.x, e.way.y, e.way.z};
          fx::q2_blaster_specks(p, off_face, s.seed++, s.palette, &out.births);
          module_fx().model_fx(s, 2, e.at, e.way, t);
          break;
        }
        if (e.name == "te_blaster" || e.name == "te_blaster2") {
          // Quake II's bolt landing: yellow sparks; Ground Zero's green bolt's are green.
          fx::blaster_hit(p, s.seed++, &out.births, e.name == "te_blaster2");
          // On a wall: a small glowing mark, the bolt's heat left in it.
          double normal[3], dir[3];
          const ge::detail::SurfaceClass sc = face(eye_map, normal, dir);
          if (on_face && sc != ge::detail::SurfaceClass::sky &&
              sc != ge::detail::SurfaceClass::liquid)
            glow_mark(s, p, normal, fx::kBoltMark, t);
          break;
        }
        if (e.name == "te_bfg_bigexplosion") {  // the BFG's burst (its blast is an explosion's)
          if (s.on.explosions) fx::bfg_burst(p, s.seed++, &out.births);
          // On a wall (the face seen from the eye at the burst): a large glowing mark, slow to
          // cool.
          double normal[3], dir[3];
          face(eye_map, normal, dir);
          if (on_face) glow_mark(s, p, normal, fx::kEnergyBallMark, t);
          break;
        }
        double way[3] = {kUpWay[0], kUpWay[1], kUpWay[2]};
        if (e.way.x != 0 || e.way.y != 0 || e.way.z != 0) engine_dir(e.way, way);
        const double floor_y = l.map ? floor_under(*l.map, e.at, eye_map) : -1e9;
        throw_scripted(s, e.name, p, way, e.count, floor_y, t, out);
        break;
      }
      case EffectKind::named_trail: {  // a mod's own trail over its stretch
        double from[3], to[3];
        put(engine_point(e.at), from);
        put(engine_point(e.end), to);
        // Quake II's bubbles and force walls along their lines (q2/client/q2_world_fx.cpp).
        if (module_fx().named_trail(s, e, from, to, t, out)) break;
        if (l.game_fx->named_beam(s, e, s.on.beams, t)) break;  // a hot strip under r_beams
        // Ground Zero's tesla bolts and heat beams, held by their sources (q2_world_fx.cpp).
        if (l.game_fx->held_line(s, e, t)) break;
        // Quake II's cables in the classic look: a segment model every 30 units (q2_model_fx.hpp).
        if (!s.on.monsters && l.game_fx->cable(s, e, t)) break;
        // Quake II's monsters' cables (a parasite's tongue, a medic's line) and shots leaving.
        if (const fx::Cable c = fx::cable_of(e.name); c != fx::Cable::none) {
          if (s.on.monsters) {
            fx::monster_cable(c, from, to, s.seed++, t, &out.births);
            fx::Light light;
            if (fx::cable_light(c, to, t, &light)) out.lights.push_back(light);
          } else {
            fx::classic_cable(c, from, to, s.seed++, &out.births);
          }
          break;
        }
        if (const fx::Flash f = fx::flash_of(e.name); f != fx::Flash::none) {
          FxState::MonsterFlash m;
          const double d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
          const double len = ge::core::hypot3(d[0], d[1], d[2]);
          for (int k = 0; k < 3; ++k) {
            m.at[k] = from[k];
            m.dir[k] = len > 1e-6 ? d[k] / len : 0;
          }
          m.t = t;
          m.entity = e.entity;
          m.seed = s.seed++;
          m.kind = f;
          m.sparked = false;
          s.monster_flashes.push_back(m);
          break;
        }
        if (e.name == "te_railtrail") {  // Quake II's rail: a beam, a line circling it (r_beams)
          if (s.on.q2.rail_type > 0) {   // cl_railtrail_type: its own core, and spiral at 2
            q2_rail_trail(s, e.entity, from, to, t);
          } else if (s.on.beams) {
            HeldBeam b;
            b.entity = e.entity;
            b.rail = true;
            b.shot.born_s = t;
            b.shot.end_s = t + 0.05;
            b.shot.seed = s.seed++;
            for (int k = 0; k < 3; ++k) {
              b.shot.from[k] = from[k];
              b.shot.to[k] = to[k];
            }
            double normal[3], dir[3];
            face(e.end, normal, dir);
            for (int k = 0; k < 3; ++k) b.shot.normal[k] = normal[k];
            b.seen = t;
            s.beams.push_back(b);
            b.coil = true;  // and the line circling it
            s.beams.push_back(b);
            fx::ion_trail(from, to, s.seed++, &out.births);  // its vapour
          } else {
            fx::rail_spiral(from, to, s.seed++, &out.births);  // the classic coil of specks
          }
          // Where it struck a wall (the line run on a little past its end): a small glowing mark.
          const float dx = e.end.x - e.at.x, dy = e.end.y - e.at.y, dz = e.end.z - e.at.z;
          const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
          sh::Vec3f fn{};
          ge::detail::SurfaceClass sc = ge::detail::SurfaceClass::unknown;
          if (map != nullptr && len > 1 &&
              face_hit(*map, e.at,
                       {e.end.x + dx / len * 8, e.end.y + dy / len * 8, e.end.z + dz / len * 8},
                       &face_texture, &fn, &sc, face_light, face_st)) {
            double normal[3];
            engine_dir(fn, normal);
            glow_mark(s, to, normal, fx::kSlugMark, t);
          }
          break;
        }
        trail_scripted(s, e.name, from, to, out);
        break;
      }
    }
  }
}

}  // namespace shooters_edge::client
