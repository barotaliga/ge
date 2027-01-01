// The world's effects that fade (world_fx.hpp): the monsters' flashes, the blasts and puffs and
// their lights, the beams and the bolt's chain, the marks' glow, sparks and sprites, the powers'
// glows, the screen and the dead bodies' world.
//
// ge:summary The world's effects that fade: flashes, blast lights, beams, mark glows, sprites,
// ge:summary power glows
// ge:keywords world-fx lights monster-flash blast-light beams bolt-chain mark-glow sprites
// ge:keywords power-glow ragdoll-world
// ge:skill render shooter
#include "bsp/srgb.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "bsp/light_probe.hpp"
#include "bsp/map.hpp"
#include "bsp/trace.hpp"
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
#include "shooters_edge/classic/power_looks.hpp"
#include "shooters_edge/client/effects/world_fx_internal.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/face_hit.hpp"

namespace shooters_edge::client {

namespace fx = shooters_edge::effects;

using namespace detail::world_fx;

namespace {

// An explosion's light as far as the game says it reaches.
fx::Light reach_light(const LightsSay& say, fx::Light light) {
  if (say.blast_reach != 1) light.radius *= say.blast_reach;
  return light;
}

// The classic explosion sprite's frames and their rate.
constexpr int kSpriteFrames = 6;

constexpr double kSpriteFps = 10;

// The placed effects' entity numbers (below every static's): the sprites', then the bolts'.
constexpr int kSpriteEntities = -(1 << 20), kBoltEntities = -(1 << 21);

constexpr int kPlaceEntities = -(1 << 22);  // loc_draw's markers

// `loc_draw`'s heads (place_names.hpp's `place_markers`), the nearest under a white light of
// 200 units.
void place_markers(const FxScene& l, const FxState& s, double t, FxFrame& out) {
  if (s.places == nullptr) return;
  thread_local std::vector<PlaceMarker> marks;
  if (!place_markers(*s.places, t, marks)) return;
  int n = 0;
  for (const PlaceMarker& k : marks) {
    for (const EffectModel head : {EffectModel::place_q1, EffectModel::place_q2}) {
      Placed m;
      m.entity = kPlaceEntities - n++;
      m.modelindex = l.effect_models + static_cast<int>(head);
      m.origin = k.at;
      out.models.push_back(m);
    }
    if (!k.nearest) continue;
    fx::Light light;
    put(engine_point(k.light), light.pos);
    light.radius = 200 * ge::bsp::kUnitM;
    light.colour[0] = light.colour[1] = light.colour[2] = 1;
    out.lights.push_back(light);
  }
}

// A held beam's burn: a piece of its line, or its melt pressed again in its own slot.
void beam_mark(FxState& s, HeldBeam& b, const ge::render::BeamBurn& burn) {
  ge::detail::DecalAt d;
  d.at = {burn.at[0], burn.at[1], burn.at[2]};
  d.normal = {burn.normal[0], burn.normal[1], burn.normal[2]};
  d.size_m = burn.size_m;
  d.spin_rad = burn.spin_rad;
  d.now_s = burn.born_s;
  d.variant = burn.variant;
  if (burn.melt == 0) {
    d.kind = ge::detail::DecalKind::burn_line;
    d.length_m = burn.length_m;
    d.along = {burn.along[0], burn.along[1], burn.along[2]};
    press(s, d);
    return;
  }
  d.kind = ge::detail::DecalKind::melt;
  if (burn.melt == b.melt) {
    d.slot = b.melt_slot;
    d.serial = b.melt_serial;
  }
  b.melt = burn.melt;
  b.melt_slot = press(s, d);
  b.melt_serial = b.melt_slot >= 0 ? s.marks.decals[static_cast<size_t>(b.melt_slot)].serial : 0;
}

// The marks as the beams' pass's burns, each in the light it was pressed in.
void burns_of(const FxState& s, double t, std::vector<ge::render::BurnVertex>& out) {
  out.clear();
  if (s.receivers) ge::render::mark_burns(s.marks, t, s.mark_light, out);
}

// `b` traced again from this frame's eye along its aim (`own_beam`), its sparks thrown at the new
// end when the server's message owed them.
void turn_own(const FxScene& l, FxState& s, HeldBeam& b, FxFrame& out) {
  const ge::camera::Vec3 f = ge::camera::look_forward(l.pose.yaw, l.pose.pitch);
  const sh::Vec3f view = {static_cast<float>(f.x), static_cast<float>(f.z),
                          static_cast<float>(f.y)};
  sh::Vec3f from, to, n;
  if (!own_beam(l.map, map_point(l.pose.eye), view, b.server_from, b.server_to, s.on.fake_shaft,
                l.bodies, l.own, from, to, n))
    return;
  cross_edge(l, b, from, {to.x - from.x, to.y - from.y, to.z - from.z});
  b.map_to = to;
  put(engine_point(from), b.shot.from);
  put(engine_point(to), b.shot.to);
  engine_dir(n, b.shot.normal);
  if (!b.sparks_due) return;
  b.sparks_due = false;
  if (s.on.beams) fx::bolt_hit(b.shot.to, b.shot.normal, s.seed++, &out.births);
}

}  // namespace

// The lights and what fades: the monsters' flashes, the blasts and puffs, the beams and the
// bolt's chain, the marks' glow, the sparks and sprites, the powers' glows, the screen, the
// dead bodies' world.
void step_fx_lights(const FxScene& l, FxState& s, double t, double dt, FxFrame& out) {
  const FxModule& own = *l.arms_fx;
  LightsSay say;
  own.lights_say(s, say);
  // The monsters' flashes: a light each look draws, the fire the modern look's.
  // The shot leaves from the shooter's eye; the flash sits at its gun's tip as this frame holds
  // the model (the vertex furthest along the aim), or at the eye when it has no model drawn.
  std::erase_if(s.monster_flashes, [&](FxState::MonsterFlash& f) {
    double at[3] = {f.at[0], f.at[1], f.at[2]}, dir[3] = {f.dir[0], f.dir[1], f.dir[2]};
    if (s.models != nullptr)
      for (const Placed& m : out.models)
        if (m.entity == f.entity) {  // along the way the model faces, as a gun is held
          const double yaw = m.angles.y * ge::core::kPi / 180;
          double ahead[3], tip[3];
          engine_dir({float(std::cos(yaw)), float(std::sin(yaw)), 0}, ahead);
          // A little up as well, so a foot striding out is never taken for the gun.
          const double reach[3] = {ahead[0], ahead[1] + 0.4, ahead[2]};
          if (held_tip(*s.models, m, t, reach, tip))
            for (int k = 0; k < 3; ++k) {
              at[k] = tip[k];
              dir[k] = ahead[k];
            }
          break;
        }
    if (s.on.monsters && !f.sparked) fx::flash_sparks(f.kind, at, dir, f.seed, &out.births);
    f.sparked = true;
    fx::Light light;
    // The game may stretch the light's fade, and may drop a machine gun's or a chain gun's.
    const bool lit = fx::flash_light(f.kind, at, own.muzzle_age(s, t - f.t), &light) &&
                     !(f.kind == fx::Flash::gun && !say.gun_light);
    if (lit) out.lights.push_back(light);
    ge::render::MuzzleFire fire;
    if (s.on.monsters && say.muzzle_fire && t - f.t < fx::kMonsterMuzzleS &&
        fx::flash_fire(f.kind, at, dir, f.seed, f.t, &fire))
      out.flames.push_back(fire);
    return !lit && t - f.t >= fx::kMonsterMuzzleS * 1.5;  // its fire's time over too
  });
  // The enhanced blasts and puffs while they are seen, their main balls' light while it lasts. The
  // player's setting is told to those in the air too, so a change shows on smoke already hanging.
  for (ge::render::Blast& b : s.blasts) b.smoke_speed = s.on.smoke_speed;
  std::erase_if(s.blasts, [&](const ge::render::Blast& b) {
    return t - b.born_s > ge::render::blast_life(b) || t < b.born_s - 1;
  });
  const size_t puffs_from = out.puffs.size();
  out.puffs.insert(out.puffs.end(), s.blasts.begin(), s.blasts.end());
  // Stepped by the game: each drawn at its age as the game's clock shows it.
  const bool stepped = say.stepped;
  for (size_t i = puffs_from; stepped && i < out.puffs.size(); ++i)
    out.puffs[i].born_s = t - own.blast_age(s, t - out.puffs[i].born_s);
  std::erase_if(s.mains, [&](const ge::render::Blast& b) {
    fx::Light light;
    const double at = stepped ? b.born_s + own.blast_age(s, t - b.born_s) : t;
    if (!fx::blast_light(b, at, &light)) return t - b.born_s > 0.1;
    out.lights.push_back(reach_light(say, light));
    return false;
  });
  std::erase_if(s.wet_flashes, [&](const WetFlash& f) {
    const double age = t - f.born;
    if (age < 0 || age >= kWetFlashS) return true;
    fx::Light light = f.light;
    for (double& c : light.colour) c *= 1 - age / kWetFlashS;
    out.lights.push_back(reach_light(say, light));
    return false;
  });
  // The beams: let go once the program stops sending one, gone once faded; their lights.
  for (HeldBeam& b : s.beams)
    if (b.shot.end_s < 0 && t - b.seen > kBeamHoldS) b.shot.end_s = b.seen + kBeamHoldS;
  std::erase_if(s.beams, [&](const HeldBeam& b) {
    const double release = b.q2_trail    ? b.trail_fade_s
                           : !s.on.beams ? 0
                                         : fx::bolt_look().release_s;
    return b.shot.end_s >= 0 && t > b.shot.end_s + release;
  });
  // The own beam turned to the aim, traced again from this frame's eye (cl_fakeshaft).
  for (HeldBeam& b : s.beams)
    if (b.shot.end_s < 0 && turned_own(l, s, b)) turn_own(l, s, b, out);
  if (!l.beams.empty()) {
    laser_beams(l.beams, s.seed++, second_shades(s), t, out.beams);  // seed: lasers only
    for (HeldBeam& b : out.beams)  // a monster's out of the barrel its charge sat in
      if (b.laser) leave_barrel(s, b.shot.from, t, b.shot.from);
  }
  ge::core::Rng roll = ge::core::make_rng(s.seed++);  // the classic bolt's segments' roll
  int segment = kBoltEntities;
  for (HeldBeam& b : s.beams) {
    if (b.q2_trail) {  // the game's own trail beam: drawn in either look
      out.beams.push_back(b);
      continue;
    }
    if (s.on.beams) {
      // Its burns where it lands: the line it traces, a few pieces to fill a fast sweep, and the
      // melt where it stays.
      // An edge crossed first: the line laid up to it on the face it left, then started just past
      // it on the next.
      ge::render::BeamBurn burn;
      for (int k = 0; s.on.decals && k < b.edges; ++k) {
        ge::render::BeamShot edge = b.shot;
        for (int c = 0; c < 3; ++c) edge.to[c] = b.edge_at[k][c], edge.normal[c] = b.edge_n[k][c];
        for (int i = 0;
             i < 6 && ge::render::beam_burns(fx::bolt_look(), edge, t, b.trail, burn, k == 0); ++i)
          beam_mark(s, b, burn);
      }
      b.edges = 0;
      for (int i = 0; s.on.decals && i < 6 &&
                      ge::render::beam_burns(fx::bolt_look(), b.shot, t, b.trail, burn);
           ++i)
        beam_mark(s, b, burn);
      if (b.shot.end_s < 0) land_bolt(l, s, b, t, out);
      out.beams.push_back(b);
      fx::Light ll[ge::render::kBeamLights];
      const int n = fx::bolt_lights(b.shot, t, ll);
      out.lights.insert(out.lights.end(), ll, ll + n);
      continue;
    }
    // The classic bolt: its model every 30 units from the root while short of the end, each
    // turned to a fresh roll every frame (the bolt's crackle).
    Chain c;
    c.pitch_up = s.models == nullptr || s.models->alias_pitch_up;
    c.modelindex = b.listed >= 0 ? b.listed : l.effect_models + static_cast<int>(b.model);
    // The player's own starts at his origin under the drawn eye, so the first link is hidden by the
    // gun and the bolt comes out at its tip; or from the gun's muzzle (own_shots.hpp).
    if (l.own > 0 && b.entity == l.own && !b.grapple)
      b.map_from =
          own_held_root(s.own_shots, map_point(l.pose.eye) - sh::Vec3f{0, 0, l.me.view_ofs.z});
    place_chain(b.map_from, b.map_to, c, roll, segment, out.models);
  }
  burns_of(s, t, out.burns);
  // The marks still glowing light the room round them (render/marks.hpp's mark_glows).
  if (s.on.decals && s.receivers) {
    ge::render::MarkGlow glows[kMarkGlowLights];
    const int n = ge::render::mark_glows(s.marks, t, glows, kMarkGlowLights);
    for (int i = 0; i < n; ++i) {
      fx::Light g;
      for (int k = 0; k < 3; ++k) {
        g.pos[k] = glows[i].at[k];
        g.colour[k] = kMarkGlowGain * glows[i].rgb[k];
      }
      g.radius = glows[i].reach_m;
      out.lights.push_back(g);
    }
  }
  // The hot marks burn a little and then smoke as they cool (render/mark_fire.hpp).
  out.fires.clear();
  if (s.on.decals && s.receivers) {
    ge::render::mark_flames(ge::render::mark_fire_look(), s.marks, t, out.fires);
    ge::render::mark_fire_births(s.mark_fire, ge::render::mark_fire_look(), s.marks, t, dt,
                                 out.births);
  }
  heal_wounds(l, s);
  if (s.on.decals) draw_wounds(s, out.models, l.pose.eye, t, dt, out.births);
  body_blood(l, s, t, dt, out);
  step_gib_blood(s, t, out);
  hold_stuck_pieces(s, t, out);
  if (!s.on.decals && !s.on.blood) s.wounds.clear();
  std::erase_if(s.sparked, [&](const Blast& b) { return t - b.t >= fx::kSparkLightS; });
  for (const Blast& b : s.sparked) {
    double p[3];
    put(b.at, p);
    fx::Light light;
    if (fx::spark_light(p, t - b.t, &light)) out.lights.push_back(light);
  }
  std::erase_if(s.lit, [&](const Blast& b) {
    return t - b.t > std::max(fx::kExplosionLight, kSpriteFrames / kSpriteFps);
  });
  scripted_lights(s, t, out);
  out.effect_models = l.effect_models;
  int sprite = 0;
  for (const Blast& b : s.lit) {
    double p[3];
    put(b.at, p);
    fx::Light light;
    if (fx::explosion_light(p, own.blast_age(s, t - b.t), &light))
      out.lights.push_back(reach_light(say, light));
    // The pack's explosion sprite, its frames at ten a second.
    const int frame = static_cast<int>((t - b.t) * kSpriteFps);
    if (frame >= kSpriteFrames || b.no_sprite) continue;
    Placed spr;
    spr.entity = kSpriteEntities - sprite++;
    spr.modelindex = l.effect_models + static_cast<int>(EffectModel::explosion);
    spr.frame = frame;
    spr.origin = b.map_at;
    out.models.push_back(spr);
  }
  const int me_entity = l.own > 0 ? l.me.entity : 0;
  l.arms_fx->draw_model_fx(s, l.effect_models, l.me, me_entity, t, out);
  s.hooks.assign(l.hooks.begin(), l.hooks.end());
  if (l.hook_model > 0)
    for (const Placed& p : l.models)
      if (p.modelindex == l.hook_model) s.hooks.push_back({0, p.origin});
  s.hook_me = me_entity;
  s.hook_me_at = l.me.origin;
  draw_hook_cables(s, effect_model(l.effect_models, EffectModel::hook_segment), l.me.origin,
                   me_entity, t, out);
  step_cases(l, s, t, out);  // the guns' spent cases (r_shells)
  {
    GE_ZONE("fallen.blood");
    step_corpses(l, s, t, out);  // the dead torn apart (v_ragdoll)
  }
  l.game_fx->place_bubbles(s, l.effect_models, t, out);

  // The powers held: a glow round each holder (blue the quad's, red the shield's), the local
  // player's own among them.
  const PlayerState& p = l.me;
  const auto glow = [&](int effects, const sh::Vec3f& at) {
    if (!(effects & kGlow)) return;
    fx::Light light;
    put(engine_point(at), light.pos);
    light.radius = 6;
    light.wide_m = 2.5;  // the whole body glows: a wall beside it is lit, not burned out
    const bool blue = (effects & kGlowBlue) != 0, red = (effects & kGlowRed) != 0;
    light.colour[0] = red ? 1.6 : blue ? 0.35 : 1.0;
    light.colour[1] = red && blue ? 0.5 : blue || red ? 0.35 : 0.9;
    light.colour[2] = blue ? 1.6 : red ? 0.35 : 0.7;
    light.group = fx::kLightPower;
    out.lights.push_back(light);
  };
  // r_powerups lights the room from each carrier's own power instead (world_draw_powers.cpp).
  if (!s.on.powerups)
    for (const Placed& m : out.models) glow(m.effects, m.origin);
  place_markers(l, s, t, out);
  const int mine = l.own > 0 ? l.me_effects : 0;
  if (l.own > 0) glow(mine, p.origin);

  step_screen(l, s, dt, out);
  if (out.screen.power) out.own_powers |= ge::classic::kWornDamage;
  if (out.screen.shield) out.own_powers |= ge::classic::kWornPact;
  // The dead bodies' world: the blows still pushing, and the map's point hull (Quake's family) or
  // its brushes (Quake II's).
  std::erase_if(s.blows, [t](const BodyBlow& b) { return b.t > t || t - b.t > kBlowKeepS; });
  // A rail's round strikes along its line, through and through.
  std::erase_if(s.slugs, [t](const SlugLine& g) { return g.t > t || t - g.t > 2 * kSlugSameS; });
  if (!s.slugs.empty()) mark_slug_blows(s.blows, s.slugs);
  out.blows = s.blows;
  out.hull = nullptr;
  out.brushes = nullptr;
  if (l.map != nullptr) {
    const ge::bsp::Family family = l.map->bsp.map.family;
    if (family == ge::bsp::Family::v29 || family == ge::bsp::Family::bsp2) {
      if (!l.map->bsp.world.models.empty() && l.map->bsp.world.models[0].hulls[0].nodes != nullptr)
        out.hull = &l.map->bsp.world.models[0].hulls[0];
    } else if (family == ge::bsp::Family::v38) {
      if (s.limb_map != &l.map->bsp.map || s.limb_brushes == nullptr) {
        s.limb_brushes = std::make_shared<ge::bsp::BrushTracer>(l.map->bsp.map);
        s.limb_map = &l.map->bsp.map;
      }
      out.brushes = s.limb_brushes.get();
    }
  }
}

// The engine's bubbles' own entity numbers (below every other effect's), and as many alive at
// once as the classic's particles could hold of them.
constexpr int kBubbleEntities = -(1 << 24);
constexpr size_t kOwnBubbles = 1024;

void keep_bubble(FxState& s, const fx::RisingBubble& b, double t) {
  if (s.own_bubbles.size() >= kOwnBubbles) return;
  s.own_bubbles.push_back({b, t, s.bubble_ids++});
}

void place_own_bubbles(FxState& s, int effect_models, double t, FxFrame& out) {
  std::erase_if(s.own_bubbles,
                [&](const FxState::OwnBubble& b) { return t - b.born >= b.b.life || t < b.born; });
  for (const FxState::OwnBubble& b : s.own_bubbles) {
    double at[3];
    fx::rising_bubble_at(b.b, t - b.born, at);
    Placed d;
    d.entity = kBubbleEntities - static_cast<int>(b.id % (1u << 20));
    d.modelindex = effect_models + static_cast<int>(EffectModel::bubble);
    d.origin = {static_cast<float>(at[0]), static_cast<float>(at[1]), static_cast<float>(at[2])};
    out.models.push_back(d);
  }
}

std::span<const effects::Light> drawn_lights(std::span<const effects::Light> lights, bool modern,
                                             bool coloured, std::vector<effects::Light>& keep,
                                             bool reach) {
  const auto boost = [&](const effects::Light& l) {
    return !modern                               ? 1.0
           : l.group == effects::kLightMuzzle    ? effects::kMuzzleBoost
           : l.group == effects::kLightExplosion ? effects::kExplosionBoost
           : l.group == effects::kLightRocket || l.group == effects::kLightShot
               ? effects::kFlightBoost
               : 1.0;
  };
  const auto changes = [&](const effects::Light& l) { return !coloured || boost(l) != 1; };
  if (std::none_of(lights.begin(), lights.end(), changes)) return lights;
  keep.assign(lights.begin(), lights.end());
  for (effects::Light& l : keep) {
    l.boost *= boost(l);
    if (modern && reach && l.group == effects::kLightShot) l.radius *= effects::kShotReach;
    if (modern && !reach && (l.group == effects::kLightShot || l.group == effects::kLightRocket))
      l.radius = std::min(l.radius, effects::kGameShotReachM);
    if (modern && !reach && l.group == effects::kLightExplosion)
      l.radius = std::min(l.radius, effects::kGameBlastReachM);
    if (!coloured) {
      const double y = std::max({l.colour[0], l.colour[1], l.colour[2]});
      l.colour[0] = l.colour[1] = l.colour[2] = y;
    }
  }
  return keep;
}

bool takes_light(const effects::Light& l) { return l.colour[0] + l.colour[1] + l.colour[2] < 0; }

std::span<const effects::Light> part_dark(std::span<const effects::Light> lights, double strength,
                                          std::vector<effects::Light>& left,
                                          std::vector<ge::bsp::app::DarkLight>& dark) {
  if (std::none_of(lights.begin(), lights.end(), takes_light)) return lights;
  left.clear();
  for (const effects::Light& l : lights) {
    if (!takes_light(l)) {
      left.push_back(l);
      continue;
    }
    if (strength <= 0) continue;  // the moment's lights are off
    ge::bsp::app::DarkLight d;
    std::copy_n(l.pos, 3, d.pos);
    d.radius = l.radius;
    for (int k = 0; k < 3; ++k) d.takes[k] = -l.colour[k] * l.boost * effects::kDarkHold;
    dark.push_back(d);
  }
  return left;
}

void bolden_lights(std::span<effects::Light> lights, double bold) {
  const double share = std::clamp(bold, 0.0, 1.0);
  if (share <= 0) return;
  const auto whole = [](const effects::Light& l) {
    switch (l.group) {
      case effects::kLightRocket:
      case effects::kLightShot:
        return effects::kBoldFlight;
      case effects::kLightExplosion:
        return effects::kBoldBlast;
      case effects::kLightMuzzle:
        return effects::kBoldMuzzle;
      case effects::kLightPower:
        return effects::kBoldPower;
      default:
        return l.of_wall ? effects::kBoldThings : effects::kBoldOther;
    }
  };
  for (effects::Light& l : lights) {
    if (l.aimed || l.accent || takes_light(l)) continue;
    l.boost *= 1 + share * (whole(l) - 1);
    l.wide_m = std::max(l.wide_m, share * effects::kBoldNearM);
  }
}

}  // namespace shooters_edge::client
