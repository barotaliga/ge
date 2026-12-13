// Quake III Arena's effects as the classic picture's meshes, the read and the kept effects
// (q3_effect_meshes.hpp): the models read, and the frame's muzzles, bubbles, sparks, rings,
// trails and thrown bits kept until they fade or fall.
//
// ge:summary Quake III's effects: the models read, and the kept effects (trails, bubbles, thrown
// ge:summary bits)
// ge:keywords q3 effects kept-effects trails bubbles thrown-bits
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_effect_meshes_test.cpp
#include "shooters_edge/q3/client/q3_effect_meshes_internal.hpp"

namespace shooters_edge::client {

using namespace detail::q3_effect_meshes;

void Q3EffectMeshes::read(const ThingsRead& r) {
  has_bullet_ = q3_read_thing(r, "models/weaphits/bullet.md3", bullet_);
  has_ring_ = q3_read_thing(r, "models/weaphits/ring02.md3", ring_);
  has_teleport_ = q3_read_thing(r, "models/misc/telep.md3", teleport_);
  has_crackle_ = q3_read_thing(r, "models/weaphits/crackle.md3", crackle_);
  materials_.bullet = q3_material_of(r, "bulletExplosion");
  materials_.grenade = q3_material_of(r, "grenadeExplosion");
  materials_.rocket = q3_material_of(r, "rocketExplosion");
  const auto pace_of = [&r](std::string_view name) {
    const ge::brush::Material* m = r.book != nullptr ? r.book->find(name) : nullptr;
    return m != nullptr && m->pace > 0 ? m->pace : 1.0f;
  };
  materials_.rocket_pace = pace_of("rocketExplosion");
  materials_.grenade_pace = pace_of("grenadeExplosion");
  materials_.bfg = q3_material_of(r, "bfgExplosion");
  materials_.plasma = q3_material_of(r, "plasmaExplosion");
  materials_.rail = q3_material_of(r, "railExplosion");
  materials_.blood = q3_material_of(r, "bloodExplosion");
  materials_.core = q3_material_of(r, "railCore");
  materials_.tracer = q3_material_of(r, "gfx/misc/tracer");
  // The bolt's later material where the files hold it, the first release's where they do not.
  const bool later = r.book->find("lightningBoltNew") != nullptr;
  materials_.bolt = q3_material_of(r, later ? "lightningBoltNew" : "lightningBolt");
  materials_.teleport = q3_material_of(r, "teleportEffect");
  materials_.smoke = q3_material_of(r, "smokePuff");
  materials_.bubble = q3_material_of(r, "waterBubble");
  materials_.rings = q3_material_of(r, "railDisc");
  for (size_t n = 0; n < materials_.film.size(); ++n)
    materials_.film[n] = q3_material_of(r, "explode1" + std::to_string(n + 1));
  materials_.muzzle_smoke = q3_material_of(r, "shotgunSmokePuff");
  materials_.haste = q3_material_of(r, "hastePuff");
  materials_.nail = q3_material_of(r, "nailtrail");
  materials_.drip = q3_material_of(r, "bloodTrail");
  // A laser's beam: the renderer's own white, added in its vertex colour, no script of the game's.
  static const ge::brush::MaterialBook kBeamBook = ge::brush::read_materials(std::array{
      ge::brush::ScriptFile{"scripts/beam.shader",
                            "*beam\n{\n\tcull none\n\t{\n\t\tmap *white\n\t\tblendfunc add\n"
                            "\t\trgbgen vertex\n\t}\n}\n"}});
  materials_.beam = int32_t(ba::add_entity_material(*r.scene, kBeamBook, *r.pictures, "*beam"));
  for (uint8_t n = 0; n < kQ3PlumPictures; ++n) {
    materials_.digits[n] = q3_material_of(r, q3_plum_picture(n));
  }
  for (uint32_t part = 0; part < kQ3GibParts; ++part) {
    has_gib_[part] = q3_read_thing(r, q3_gib_model(Q3GibPart(part)), gib_models_[part]);
    if (has_gib_[part]) gib_size_ = gib_size_.larger(q3_size_of(gib_models_[part].model));
  }
  for (const Q3Thing* thing : {&bullet_, &ring_, &teleport_, &crackle_}) {
    model_size_ = model_size_.larger(q3_size_of(thing->model));
  }
  // Each effect is a model or a picture, in each of two views; a line four strips and a crackle.
  const Q3ThingSize picture{1, 4, 6}, bolt{1, 16, 24};
  room_ = model_size_.larger(picture).times(2 * kEffectRoom);
  room_ += picture.times(2 * kKeptRoom);
  room_ += bolt.times(2 * kLineRoom);
  room_ += model_size_.times(2 * kLineRoom);
  room_ += gib_size_.times(2 * (kGibRoom + kShellRoom));
  room_ += picture.times(2 * kQ3PlumMost * kPlumRoom);
  marks_.read(r);
  room_ += marks_.room();
}

float Q3EffectMeshes::pace(const Q3SceneEffect& e) const {
  if (e.kind != Q3EffectKind::burst || !e.ball) return 1;
  return e.weapon == gc::kQ3RocketLauncher ? materials_.rocket_pace
         : grenade_like(e.weapon)          ? materials_.grenade_pace
                                           : 1.0f;
}

void Q3EffectMeshes::begin(const Q3Scene& scene) {
  now_ms_ = scene.time_ms;
  muzzles_.clear();
  standing_.clear();
}

void Q3EffectMeshes::stands(const Vec3f& origin, float yaw) { standing_.push_back({origin, yaw}); }

void Q3EffectMeshes::hurries(int32_t entity, const Vec3f& origin) {
  int32_t& due = hasted_ms_.try_emplace(entity, now_ms_).first->second;
  if (due - now_ms_ > kHasteStepMs) due = now_ms_;  // the clock ran back
  if (due > now_ms_) return;
  due = std::max(due + kHasteStepMs, now_ms_);
  Kept puff;
  puff.shown.kind = Q3EffectKind::burst;
  puff.shown.at = {origin.x, origin.y, origin.z - kHasteDrop};
  puff.born_ms = now_ms_;
  puff.life_ms = kHastePuffMs;
  puff.full = kHastePuff;
  puff.haste = true;
  keep(puff);
  if (hasted_ms_.size() > 256) hasted_ms_.clear();
}

void Q3EffectMeshes::muzzle(int32_t client, const std::array<float, 3>& at) {
  muzzles_[client] = at;
}

void Q3EffectMeshes::bubbles(const Vec3f& from, const Vec3f& to, float spacing) {
  if (on_.no_trails || materials_.bubble < 0) return;
  for (const Q3Mote& b : q3_bubbles_along(from, to, spacing, chance(to, now_ms_))) {
    Kept kept;
    kept.mote = true;
    kept.mote_material = materials_.bubble;
    kept.mote_radius = kBubbleRadius;
    kept.shown.at = b.at;
    kept.drift = b.drift;
    kept.born_ms = now_ms_;
    kept.life_ms = b.life_ms;
    keep(kept);
  }
}

// A spark off each plasma ball in flight, every frame.
void Q3EffectMeshes::plasma_sparks(const Q3Scene& scene) {
  if (on_.old_plasma || on_.no_trails || materials_.rings < 0) return;
  for (const Q3SceneShot& shot : scene.shots) {
    if (shot.weapon != gc::kQ3PlasmaGun || shot.resting) continue;
    const float here[3] = {shot.origin.x, shot.origin.y, shot.origin.z};
    const bool wet = world_ != nullptr && (world_->contents(here) & gc::kQ3Water) != 0;
    const Q3Mote spark =
        q3_plasma_spark(shot.origin, shot.angles, chance(shot.origin, now_ms_ + shot.entity), wet);
    Kept kept;
    kept.mote = true, kept.mote_falls = true;
    kept.mote_material = materials_.rings;
    kept.mote_radius = kSparkRadius, kept.mote_alpha = kSparkAlpha;
    kept.mote_rgb = kSparkRgb;
    kept.shown.at = spark.at;
    kept.drift = spark.drift;
    kept.born_ms = now_ms_;
    kept.life_ms = spark.life_ms;
    keep(kept);
  }
}

// The rings wound round a rail, in its shooter's second colour.
void Q3EffectMeshes::rail_rings(const Q3SceneEffect& rail) {
  if (on_.old_rail || materials_.rings < 0) return;
  for (const Q3Mote& r : q3_rail_rings(rail.at, rail.to)) {
    Kept kept;
    kept.mote = true;
    kept.mote_material = materials_.rings;
    kept.mote_radius = kRingRadius;
    for (size_t k = 0; k < 3; ++k) kept.mote_rgb[k] = byte_of(rail.colour2[k]);
    kept.shown.at = r.at;
    kept.drift = r.drift;
    kept.born_ms = now_ms_;
    kept.life_ms = r.life_ms;
    keep(kept);
  }
}

// A shot's way from `from` to `to`: bubbles along the stretch of it under water.
void Q3EffectMeshes::wet_bubbles(const Vec3f& from, const Vec3f& to) {
  if (world_ == nullptr) return;
  const float a[3] = {from.x, from.y, from.z}, b[3] = {to.x, to.y, to.z};
  const float point[3] = {0, 0, 0};
  const bool wet_from = (world_->contents(a) & gc::kQ3Water) != 0;
  const bool wet_to = (world_->contents(b) & gc::kQ3Water) != 0;
  if (wet_from && wet_to) {
    bubbles(from, to, kShotBubbles);
  } else if (wet_from) {  // out of the water: up to where it leaves it
    const ge::brush::Trace t = world_->trace(b, a, point, point, gc::kQ3Water);
    bubbles(from, {t.end[0], t.end[1], t.end[2]}, kShotBubbles);
  } else if (wet_to) {  // into it: from where it enters
    const ge::brush::Trace t = world_->trace(a, b, point, point, gc::kQ3Water);
    bubbles({t.end[0], t.end[1], t.end[2]}, to, kShotBubbles);
  }
}

void Q3EffectMeshes::keep(const Kept& kept) {
  // The oldest makes way.
  if (kept_.size() >= kKeptRoom) kept_.erase(kept_.begin());
  kept_.push_back(kept);
}

// A puff for every step of the clock since each missile's last, where the missile was then.
void Q3EffectMeshes::trails(const Q3Scene& scene) {
  for (const Q3SceneShot& shot : scene.shots) {
    if (on_.no_trails) break;
    const Trail* trail = nullptr;
    for (const Trail& t : kTrails) {
      if (t.weapon == shot.weapon) trail = &t;
    }
    if (trail == nullptr || (shared_.trails && q3_shared_shot(shot.weapon))) continue;
    const auto seen = trail_ms_.find(shot.entity);
    // New to the frame (or the clock ran back): its smoke starts here.
    const int32_t last =
        seen != trail_ms_.end() && seen->second <= scene.time_ms ? seen->second : scene.time_ms;
    trail_ms_[shot.entity] = scene.time_ms;
    if (shot.resting) continue;
    const float here[3] = {shot.origin.x, shot.origin.y, shot.origin.z};
    if (world_ != nullptr && (world_->contents(here) & gc::kQ3MaskWater) != 0) {
      // Under water it leaves bubbles in place of smoke, where it was in water all the way.
      const Vec3f was =
          ge::shooter::mad(shot.origin, float(last - scene.time_ms) * 0.001f, shot.velocity);
      const float there[3] = {was.x, was.y, was.z};
      if ((world_->contents(here) & world_->contents(there) & gc::kQ3Water) != 0)
        bubbles(was, shot.origin, kMissileBubbles);
      continue;
    }
    for (int32_t t = kPuffStepMs * ((last + kPuffStepMs) / kPuffStepMs); t <= scene.time_ms;
         t += kPuffStepMs) {
      Kept puff;
      puff.shown.kind = Q3EffectKind::burst;
      puff.shown.weapon = shot.weapon;
      puff.shown.at =
          ge::shooter::mad(shot.origin, float(t - scene.time_ms) * 0.001f, shot.velocity);
      puff.born_ms = t;
      puff.life_ms = trail->life_ms;
      puff.full = trail->full;
      puff.nail = trail->nail && materials_.nail >= 0;
      keep(puff);
    }
  }
  if (trail_ms_.size() > 256) {
    std::erase_if(trail_ms_, [&](const auto& kept) {
      return scene.time_ms - kept.second > 10000 || kept.second > scene.time_ms;
    });
  }
}

// Which of the scene's effects begin with this frame: the fresh ones that the frame before did
// not list as fresh.
void Q3EffectMeshes::begins(const Q3Scene& scene) {
  starts_.assign(scene.effects.size(), 0);
  listed_.clear();
  for (size_t i = 0; i < scene.effects.size(); ++i) {
    const Q3SceneEffect& e = scene.effects[i];
    if (!e.fresh) continue;
    const Begun one{e.kind, e.owner, e.born_ms, e.at};
    starts_[i] = std::ranges::find(begun_, one) == begun_.end() ? 1 : 0;
    listed_.push_back(one);
  }
  begun_.swap(listed_);
}

// What begins this frame and this drawer keeps on its own from here: the pieces of a body
// burst apart, a score.
void Q3EffectMeshes::thrown(const Q3Scene& scene) {
  for (size_t i = 0; i < scene.effects.size(); ++i) {
    const Q3SceneEffect& e = scene.effects[i];
    if (starts_[i] == 0) continue;
    if (e.from_muzzle) wet_bubbles(e.to, e.at);
    if (e.kind == Q3EffectKind::rail) rail_rings(e);
    if (e.kind == Q3EffectKind::burst && e.weapon == gc::kQ3RocketLauncher && !on_.old_rocket &&
        !shared_.explosions && materials_.film[0] >= 0) {
      Kept film;
      film.film = true;
      film.film_roll = float(int32_t(chance(e.at, now_ms_) % 359u) - 179);
      film.shown.at = ge::shooter::mad(e.at, kFilmOff, e.facing);
      film.drift = e.facing * kFilmDrift;
      film.born_ms = now_ms_;
      film.life_ms = kFilmMs;
      keep(film);
    }
    if (e.kind == Q3EffectKind::gibs) {
      if (!on_.blood) continue;
      // The oldest body's pieces make way.
      if (gibs_.size() + kQ3GibPieces > kGibRoom) {
        gibs_.erase(gibs_.begin(), gibs_.begin() + std::ptrdiff_t(kQ3GibPieces));
      }
      for (const Q3Gib& gib : q3_gibs_thrown(e.at, now_ms_, chance(e.at, now_ms_))) {
        gibs_.push_back(gib);
        if (!on_.gibs) break;  // the skull or the brain alone
      }
    } else if (e.kind == Q3EffectKind::pad_puff) {
      Kept puff;
      puff.shown = e;
      puff.born_ms = now_ms_;
      puff.life_ms = kPadPuffMs;
      puff.full = kPadPuff;
      puff.still = true;
      keep(puff);
    } else if (e.kind == Q3EffectKind::plum) {
      if (plums_.size() >= kPlumRoom) plums_.erase(plums_.begin());
      Plum plum{e.number, now_ms_, e.at};
      if (std::fabs(e.at.z - plum_height_) <= kPlumApart) plum.from.z -= kPlumApart;
      plum_height_ = e.at.z;
      plums_.push_back(plum);
    }
  }
  // A shell or two from the breech of each shot new to this scene, once a shot: every scene
  // glided between the same two snapshots lists it as new, so the shot is known by its stamp (by
  // the drawn moment where it has none).
  for (const Q3SceneFigure& fig : scene.figures) {
    if (fig.fired_ms != 0) continue;
    const int32_t shot = fig.shot_stamp != 0 ? fig.shot_stamp : now_ms_;
    if (const auto had = shelled_ms_.find(fig.entity);
        had != shelled_ms_.end() && had->second == shot)
      continue;
    shelled_ms_[fig.entity] = shot;
    const Vec3f view{fig.pose.view[0], fig.pose.view[1], fig.pose.view[2]};
    const float breech[3] = {fig.origin.x, fig.origin.y, fig.origin.z + 24};
    const bool wet =
        world_ != nullptr && (uint32_t(world_->contents(breech)) & uint32_t(gc::kQ3Water)) != 0;
    const Vec3f carry{fig.pose.velocity[0], fig.pose.velocity[1], fig.pose.velocity[2]};
    const Q3Shells thrown = q3_shells_thrown(fig.weapon, fig.origin, view, now_ms_, on_.shells_ms,
                                             wet, chance(fig.origin, now_ms_), carry);
    for (uint32_t n = 0; n < thrown.count; ++n) {
      if (shells_.size() >= kShellRoom) shells_.erase(shells_.begin());
      shells_.push_back(thrown.shells[n]);
    }
    // The shotgun's smoke hangs ahead of its muzzle, in air alone.
    if (fig.weapon != gc::kQ3Shotgun || materials_.muzzle_smoke < 0) continue;
    const Vec3f ahead = ge::shooter::angle_vectors(view).forward;
    const auto told = muzzles_.find(fig.client);
    const Vec3f from =
        told != muzzles_.end()
            ? Vec3f{told->second[0], told->second[1], told->second[2]}
            : ge::shooter::mad(fig.origin + Vec3f{0, 0, kEyeHigh}, kMuzzleAhead, ahead);
    const float start[3] = {from.x, from.y, from.z};
    if (world_ != nullptr && (uint32_t(world_->contents(start)) & uint32_t(gc::kQ3Water)) != 0)
      continue;
    Kept smoke;
    smoke.shown.kind = Q3EffectKind::burst;
    smoke.shown.weapon = fig.weapon;
    smoke.shown.at = ge::shooter::mad(from, kMuzzleSmokeAhead, ahead);
    smoke.born_ms = now_ms_;
    smoke.life_ms = kMuzzleSmokeMs;
    smoke.full = kMuzzleSmoke;
    smoke.muzzle = true;
    keep(smoke);
  }
  if (shelled_ms_.size() > 256) shelled_ms_.clear();
}

// Every piece in flight brought to this frame: a drip for each step of the clock it flew
// clear, a stain where it first struck.
void Q3EffectMeshes::fall(const ge::brush::Map& map) {
  for (Q3Gib& gib : gibs_) {
    const int32_t was_ms = gib.seen_ms;
    if (was_ms >= now_ms_) continue;
    const Q3GibStep step = q3_gib_step(gib, world_.get(), now_ms_);
    if (step.lost) {
      gib.ends_ms = now_ms_;
      continue;
    }
    // Every other piece makes one of three wet sounds as it first strikes, never again.
    if (step.first) {
      constexpr const char* kSplats[3] = {"player/gibimp1.wav", "player/gibimp2.wav",
                                          "player/gibimp3.wav"};
      const uint32_t roll = chance(step.at, now_ms_ + 1);
      if ((roll & 1u) != 0) q3_effect_sound({kSplats[std::min((roll >> 1) & 3u, 2u)], step.at});
    }
    if (step.first && on_.marks) {
      const uint32_t roll = chance(step.at, now_ms_);
      marks_.stain(map, step.at, step.facing, float(16u + (roll & 31u)), float((roll >> 8) % 360u),
                   now_ms_);
    }
    if (!step.flew) continue;
    const Q3GibDrips drips = q3_gib_drips(was_ms, now_ms_);
    for (int32_t t = drips.first; t <= drips.to_ms; t += kQ3GibDripMs) {
      Kept blood;
      blood.shown.kind = Q3EffectKind::blood;
      blood.shown.at = q3_gib_on_leg(gib, t);
      blood.born_ms = t;
      blood.life_ms = kDripMs;
      blood.drip = true;
      keep(blood);
    }
  }
  std::erase_if(gibs_, [&](const Q3Gib& gib) { return now_ms_ >= gib.ends_ms; });
  for (Q3Gib& shell : shells_) {
    if (shell.seen_ms >= now_ms_) continue;
    if (q3_gib_step(shell, world_.get(), now_ms_).lost) shell.ends_ms = now_ms_;
  }
  std::erase_if(shells_, [&](const Q3Gib& shell) { return now_ms_ >= shell.ends_ms; });
}

}  // namespace shooters_edge::client
