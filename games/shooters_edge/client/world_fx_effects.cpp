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
#include <cstdlib>
#include <memory>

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

// A round given as its whole line (Effect::line) cut by the map's walls: `out` the hit on the
// first wall before its end, or the blood on the body it met; false: it struck nothing to show.
// The brushes' tracer is the limp bodies' (FxState::ragdoll_brushes), made here for the map.
bool round_cut(const FxScene& l, FxState& s, const Effect& e, Effect& out) {
  if (l.map == nullptr) return false;
  const ge::brush::Map& m = l.map->bsp.map;
  if (m.family != ge::brush::Family::v38 && m.family != ge::brush::Family::v46) return false;
  if (s.ragdoll_map != &m || s.ragdoll_brushes == nullptr) {
    s.ragdoll_brushes = std::make_shared<ge::brush::BrushTracer>(m);
    s.ragdoll_map = &m;
  }
  constexpr int32_t kSolid = 1;  // both families' solid contents
  const float from[3] = {e.end.x, e.end.y, e.end.z}, to[3] = {e.at.x, e.at.y, e.at.z};
  const float point[3] = {0, 0, 0};
  const ge::brush::Trace hit = s.ragdoll_brushes->trace(from, to, point, point, kSolid);
  out = e;
  if (hit.fraction < 1 && !hit.start_solid) {
    out.kind = EffectKind::impact;
    out.at = {hit.end[0], hit.end[1], hit.end[2]};
    return true;
  }
  return e.kind == EffectKind::blood;
}

// A beam given as its whole line (Effect::line: `at` its root, `end` as far as it reaches) cut
// at the first wall between them, as round_cut cuts a round.
Effect beam_cut(const FxScene& l, FxState& s, const Effect& e) {
  Effect out = e;
  Effect round = e;
  round.kind = EffectKind::impact;
  round.at = e.end;
  round.end = e.at;
  Effect hit;
  if (round_cut(l, s, round, hit)) out.end = hit.at;
  out.line = false;
  return out;
}

// A trail given as its whole line (Effect::line: `end` where it left, `at` as far as it goes in
// the open), cut at the first wall between them and then to its stretch under water: `out` that
// stretch (from `end` to `at` still); false: none of it is under water, or the map has no brushes
// to tell (round_cut's tracer).
bool wet_cut(const FxScene& l, FxState& s, const Effect& e, Effect& out) {
  if (l.map == nullptr) return false;
  Effect walled;
  Effect round = e;
  round.kind = EffectKind::impact;
  if (!round_cut(l, s, round, walled)) walled.at = e.at;  // no wall: as far as it goes
  if (s.ragdoll_brushes == nullptr || s.ragdoll_map != &l.map->bsp.map) return false;
  constexpr int32_t kWater = 32;  // both families' water contents
  ge::brush::BrushTracer& b = *s.ragdoll_brushes;
  const float from[3] = {e.end.x, e.end.y, e.end.z};
  const float to[3] = {walled.at.x, walled.at.y, walled.at.z};
  const float point[3] = {0, 0, 0};
  const bool wet_from = (b.contents(from) & kWater) != 0, wet_to = (b.contents(to) & kWater) != 0;
  out = e;
  out.line = false;
  out.at = walled.at;
  if (wet_from && wet_to) return true;
  if (wet_from) {  // out of the water: up to where it leaves it
    const ge::brush::Trace t = b.trace(to, from, point, point, kWater);
    out.at = {t.end[0], t.end[1], t.end[2]};
    return true;
  }
  if (wet_to) {  // into it: from where it enters
    const ge::brush::Trace t = b.trace(from, to, point, point, kWater);
    out.end = {t.end[0], t.end[1], t.end[2]};
    return true;
  }
  return false;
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
    // A game whose own drawer hits its walls in the classic look (FxModule::shots_enhanced_only).
    if (l.game_fx->shots_enhanced_only && !s.on.hits &&
        (sent->kind == EffectKind::impact || sent->kind == EffectKind::spike))
      continue;
    if (l.game_fx->shots_enhanced_only && !s.on.blood && sent->kind == EffectKind::blood) continue;
    if (l.game_fx->shots_enhanced_only && sent->flash >= 0) continue;  // its cases alone
    // A round sent as its line: where it struck (round_cut), or nothing. A trail sent as one (the
    // bubbles a shot leaves under water) is no round: its own branch cuts it (wet_cut).
    Effect cut;
    if (sent->line && sent->kind == EffectKind::beam) {
      cut = beam_cut(l, s, *sent);
      sent = &cut;
    } else if (sent->line && sent->kind != EffectKind::named_trail) {
      if (!round_cut(l, s, *sent, cut)) continue;
      sent = &cut;
    }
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
    // The same for a game module's own branches (FxModule::effect).
    const FxHit here{l,
                     e,
                     p,
                     eye_map,
                     map,
                     [](void* c, const sh::Vec3f& from, double normal[3], double dir[3]) {
                       return (*static_cast<const decltype(face)*>(c))(from, normal, dir);
                     },
                     const_cast<void*>(static_cast<const void*>(&face)),
                     &on_face};
    const FxModule& own = *l.arms_fx;
    switch (e.kind) {
      case EffectKind::impact:
      case EffectKind::spike: {
        if (monster_spit_hit(l, s, e, p, t, out)) break;
        // A round of the viewer's through a liquid's surface on its way: its splash.
        if (map != nullptr && sent != &struck && own_aim_at(l, eye_map, e.at))
          shot_into_liquid(s, *map, eye_map, e.at, out);
        if (!std::getenv("GE_OLD_HITS")) {  // TEMP
          double normal[3], dir[3];
          if (s.on.hits) {
            // the game's own hit, in its own colour (a shield's sparks), else ours
            face(e.line ? e.end : eye_map, normal, dir);
            if (l.game_fx->pack_hit(s, e.code, p, normal, t, out)) break;
          }
          strike_effect(l, s, e, eye_map, t, out);
          if (!s.on.hits && !own.effect(FxStage::puff, here, s, t, out)) {  // the game's own puff
            // 20 specks a pellet, 10 a nail, 20 a big nail.
            const int specks = e.kind == EffectKind::spike ? 10 * e.count : 20 * e.count;
            if (!throw_scripted(s, e.kind == EffectKind::spike ? "spike" : "gunshot", p,
                                toward(p, eye).data(), e.count, -1e9, t, out))
              fx::impact(p, specks, s.seed++, s.palette, &out.births);
          }
          break;
        }
        double normal[3], dir[3];
        ge::detail::SurfaceClass sc = ge::detail::SurfaceClass::unknown;
        // Seen along the round's own line where it came as one, else from the eye.
        if (s.on.hits || s.on.decals) sc = face(e.line ? e.end : eye_map, normal, dir);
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
        if (s.on.hits) {
          // the game's own hit, in its own colour, else ours
          if (l.game_fx->pack_hit(s, e.code, p, normal, t, out)) break;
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
        } else if (!own.effect(FxStage::puff, here, s, t, out)) {  // else the game's own puff
          // 20 specks a pellet, 10 a nail, 20 a big nail.
          const int specks = e.kind == EffectKind::spike ? 10 * e.count : 20 * e.count;
          if (!throw_scripted(s, e.kind == EffectKind::spike ? "spike" : "gunshot", p,
                              toward(p, eye).data(), e.count, -1e9, t, out))
            fx::impact(p, specks, s.seed++, s.palette, &out.births);
        }
        break;
      }
      case EffectKind::blood: {
        note_blow(l, s, e, p, eye_map, t);                   // what pushes a limp body (v_ragdoll)
        if (own_shot_blood(l, eye_map, e.at)) ++s.own_hits;  // cr_hitsound's count
        const bool arc = e.code == 13 && !l.campaign;        // a match's beam's blood
        // A program's own burst (a campaign's `particle`): its count of drops thrown along its
        // way at 15 times it, units a second; a match's blood: 20 hanging drops a count.
        const bool burst = e.code == -1;
        const ge::camera::Vec3 way = engine_point(e.way * 15);
        const double v[3] = {way.x, way.y, way.z};
        if (own.effect(FxStage::blood_skip, here, s, t, out))
          break;  // the game's switch leaves it out
        if (s.on.blood) {
          bleed_fx(l, s, e, p, eye_map, l.map ? floor_under(*l.map, e.at, eye_map) : -1e9, t, out);
        } else if (own.effect(FxStage::blood_puff, here, s, t, out)) {
          // the game's own puff of blood off the hit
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
        // The game's own by its code (a laser, a heat beam under r_beams).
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
      case EffectKind::explosion:  // a game's own (Quake's mission packs' coloured one); the rest
        own.effect(FxStage::blast, here, s, t, out);  // above
        break;
      case EffectKind::burst: {  // a program's burst of a colour's shades
        const ge::camera::Vec3 way = engine_point(e.way * 15);
        const double v[3] = {way.x, way.y, way.z};
        if (!throw_scripted(s, "particle", p, toward(p, eye).data(), e.count, -1e9, t, out))
          fx::burst(p, e.count, e.colour, v, s.seed++, s.palette, &out.births);
        break;
      }
      case EffectKind::named: {  // a mod's own effect: the files' of its name, or nothing
        // The game's arrivals (effects.hpp): a player's own warp is the dust's when it is on,
        // so his teleport's or entry's burst is not thrown over it.
        if (e.name.starts_with("sq_")) {
          l.arms_fx->named_fx(s, e, p, s.on.warps && near_warp(s.warps, e.at, t), t, out);
          break;
        }
        if (s.on.hits && l.game_fx->named_pack_hit(s, e, p, t, out))
          break;                                            // the game's own hit, in its own colour
        if (l.game_fx->pack_point(s, e, p, t, out)) break;  // the game's own points
        if (own.effect(FxStage::named, here, s, t, out)) break;  // the game's own names
        double way[3] = {kUpWay[0], kUpWay[1], kUpWay[2]};
        if (e.way.x != 0 || e.way.y != 0 || e.way.z != 0) engine_dir(e.way, way);
        const double floor_y = l.map ? floor_under(*l.map, e.at, eye_map) : -1e9;
        throw_scripted(s, e.name, p, way, e.count, floor_y, t, out);
        break;
      }
      case EffectKind::named_trail: {  // a mod's own trail over its stretch
        Effect wet;
        if (e.line && !wet_cut(l, s, e, wet)) break;  // a line's under water, or nothing
        const Effect& trail = e.line ? wet : e;
        double from[3], to[3];
        put(engine_point(trail.at), from);
        put(engine_point(trail.end), to);
        // The game's own trails along their lines (bubbles, force walls).
        if (l.game_fx->named_trail(l, s, trail, from, to, t, out)) break;
        // Another game's own line by its name's module (a remixed weapon's: `q3_railtrail`).
        if (const FxModule& by = fx_named_by(e.name);
            &by != l.game_fx && by.named_trail(l, s, trail, from, to, t, out))
          break;
        if (l.game_fx->named_beam(s, e, s.on.beams, t)) break;  // a hot strip under r_beams
        // The game's own lines held by their sources (bolts, heat beams).
        if (l.game_fx->held_line(s, e, t)) break;
        // The game's own cables in the classic look (a segment model along them).
        if (!s.on.monsters && l.game_fx->cable(s, e, t)) break;
        if (own.effect(FxStage::trail, here, s, t, out)) break;  // the game's own lines
        trail_scripted(s, e.name, from, to, out);
        break;
      }
    }
  }
}

}  // namespace shooters_edge::client
