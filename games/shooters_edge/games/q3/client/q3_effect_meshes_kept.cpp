// Quake III Arena's effects as the classic picture's meshes, the read and the kept effects
// (q3_effect_meshes.hpp): the models read, and the frame's muzzles, bubbles, sparks, rings,
// trails and thrown bits kept until they fade or fall, and the modern look's blood of a body burst
// apart (below).
//
// ge:summary Quake III's effects: the models read, and the kept effects (trails, bubbles, thrown
// ge:summary bits)
// ge:keywords q3 effects kept-effects trails bubbles thrown-bits gib-blood r_blood_gibs
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_effect_meshes_test.cpp
#include "shooters_edge/games/q3/client/q3_effect_meshes_internal.hpp"

#include "bsp/cells.hpp"
#include "bsp/map.hpp"
#include "shooters_edge/app/gib_blood.hpp"
#include "shooters_edge/client/sound/drawn_sounds.hpp"

namespace shooters_edge::client {

using namespace detail::q3_effect_meshes;

std::unique_ptr<ge::bsp::Map> q3_effect_solids(const ge::bsp::Map& map) {
  if (!map.brushes.empty() || !map.patch_solids.empty()) return nullptr;
  auto solids = std::make_unique<ge::bsp::Map>();
  solids->family = map.family;
  solids->planes = map.planes;
  solids->nodes = map.nodes;
  solids->leaves = map.leaves;
  solids->models = map.models;
  solids->entities = map.entities;
  ge::bsp::cells_as_brushes(*solids);
  return solids;
}

void Q3EffectMeshes::read(const ThingsRead& r) {
  if (r.map != nullptr) solids_ = q3_effect_solids(*r.map);
  has_bullet_ = q3_read_thing(r, "models/weaphits/bullet.md3", bullet_);
  has_ring_ = q3_read_thing(r, "models/weaphits/ring02.md3", ring_);
  has_teleport_ = q3_read_thing(r, "models/misc/telep.md3", teleport_);
  has_crackle_ = q3_read_thing(r, "models/weaphits/crackle.md3", crackle_);
  materials_.bullet = q3_material_of(r, "bulletExplosion");
  materials_.grenade = q3_material_of(r, "grenadeExplosion");
  materials_.rocket = q3_material_of(r, "rocketExplosion");
  const auto pace_of = [&r](std::string_view name) {
    const ge::bsp::Material* m = r.book != nullptr ? r.book->find(name) : nullptr;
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
  static const ge::bsp::MaterialBook kBeamBook = ge::bsp::read_materials(std::array{
      ge::bsp::ScriptFile{"scripts/beam.shader",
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

void Q3EffectMeshes::forget() {
  kept_.clear();
  gibs_.clear();
  told_.clear();
  gib_flights_.clear();
  gib_dropping_.clear();
  shells_.clear();
  shelled_ms_.clear();
  hasted_ms_.clear();
  trail_ms_.clear();
  plums_.clear();
}

void Q3EffectMeshes::begin(const Q3Scene& scene) {
  now_ms_ = scene.time_ms;
  muzzles_.clear();
  standing_.clear();
  torn_.clear();
  bled_.clear();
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

bool Q3EffectMeshes::muzzle_of(int32_t client, float at[3]) const {
  const auto told = muzzles_.find(client);
  if (told == muzzles_.end()) return false;
  std::copy(told->second.begin(), told->second.end(), at);
  return true;
}

void Q3EffectMeshes::bubbles(const Vec3f& from, const Vec3f& to, float spacing) {
  // Under r_bubbles the shared loop's (q3_scene_fx sends each stretch).
  if (on_.no_trails || shared_.bubbles || materials_.bubble < 0) return;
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
  if (on_.old_plasma || on_.no_trails || shared_.trails || materials_.rings < 0) return;
  for (const Q3SceneShot& shot : scene.shots) {
    if (shot.weapon != gc::kQ3PlasmaGun || shot.resting || q3_worn_fx(scene.wear, shot.weapon))
      continue;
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
  if (on_.old_rail || shared_.beams || materials_.rings < 0) return;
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
    const ge::bsp::Trace t = world_->trace(b, a, point, point, gc::kQ3Water);
    bubbles(from, {t.end[0], t.end[1], t.end[2]}, kShotBubbles);
  } else if (wet_to) {  // into it: from where it enters
    const ge::bsp::Trace t = world_->trace(a, b, point, point, gc::kQ3Water);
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
    if (trail == nullptr || q3_worn_fx(scene.wear, shot.weapon) ||
        (shared_.trails && (q3_shared_shot(shot.weapon) || q3_shared_trail(shot.weapon))))
      continue;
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
    const bool worn = q3_worn_fx(scene.wear, e.weapon);  // drawn as its own game's elsewhere
    if (e.kind == Q3EffectKind::rail && !worn) rail_rings(e);
    if (!worn && e.kind == Q3EffectKind::burst && e.weapon == gc::kQ3RocketLauncher &&
        !on_.old_rocket && !shared_.explosions && materials_.film[0] >= 0) {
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
      if (!on_.blood || gibs_hidden_) continue;
      // The oldest body's pieces make way.
      if (gibs_.size() + kQ3GibPieces > kGibRoom) {
        gibs_.erase(gibs_.begin(), gibs_.begin() + std::ptrdiff_t(kQ3GibPieces));
      }
      const bool torn = std::any_of(torn_.begin(), torn_.end(), [&e](const Vec3f& at) {
        return ge::shooter::length(at - e.at) < 1;
      });
      // Torn (v_ragdoll): its pieces are its own figure's, drawn by the things' drawer.
      if (!torn) {
        for (Q3Gib gib : q3_gibs_thrown(e.at, now_ms_, chance(e.at, now_ms_))) {
          gib.burst = e.at;
          gib.serial = ++gib_serial_;
          gibs_.push_back(gib);
          if (!on_.gibs) break;  // the skull or the brain alone
        }
      }
      if (gib_blood_ > 0) gib_blood(e.at);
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
    // The shared spent cases throw them in their place (r_shells); another game's worn weapon
    // throws none, as in its own game.
    const bool none = shared_.shells || q3_worn_fx(scene.wear, fig.weapon);
    for (uint32_t n = 0; n < (none ? 0 : thrown.count); ++n) {
      if (shells_.size() >= kShellRoom) shells_.erase(shells_.begin());
      shells_.push_back(thrown.shells[n]);
    }
    // The shotgun's smoke hangs ahead of its muzzle, in air alone.
    if (fig.weapon != gc::kQ3Shotgun || materials_.muzzle_smoke < 0 ||
        q3_worn_fx(scene.wear, fig.weapon))
      continue;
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
    smoke.life_ms = modern_ ? kMuzzleBreathMs : kMuzzleSmokeMs;
    smoke.full = modern_ ? kMuzzleBreath : kMuzzleSmoke;
    smoke.muzzle = true;
    keep(smoke);
  }
  if (shelled_ms_.size() > 256) shelled_ms_.clear();
}

void Q3EffectMeshes::keep_drip(const Vec3f& at, int32_t born_ms, int32_t life_ms) {
  Kept blood;
  blood.shown.kind = Q3EffectKind::blood;
  blood.shown.at = at;
  blood.born_ms = born_ms;
  blood.life_ms = life_ms;
  blood.drip = true;
  if (modern_ && world_ != nullptr) {
    // As far down as a drip sinks and its picture grows.
    const float reach = kDripSinks + q3_drip_look(1).radius;
    const float from[3] = {at.x, at.y, at.z}, to[3] = {at.x, at.y, at.z - reach};
    const float point[3] = {0, 0, 0};
    const ge::bsp::Trace down = world_->trace(from, to, point, point, gc::kQ3Solid);
    if (!down.start_solid && down.fraction < 1) blood.floor = at.z - reach * down.fraction;
  }
  keep(blood);
}

// A piece in flight brought to `to_ms`: a drip for each step of the clock it flew clear, a stain
// where it first struck. `sticks`: to a wall or a ceiling too (the modern look).
void Q3EffectMeshes::bring(const ge::bsp::Map& map, Q3Gib& gib, int32_t to_ms, bool sticks) {
  const int32_t was_ms = gib.seen_ms;
  const ge::shooter::Vec3f was_v = q3_gib_speed(gib, to_ms);
  const Q3GibStep step = q3_gib_step(gib, world_.get(), to_ms);
  if (step.lost) {
    gib.ends_ms = to_ms;
    return;
  }
  // Every other piece makes one of three wet sounds as it first strikes, never again.
  if (step.first && now_ms_ - to_ms < kSplatLateMs) {
    constexpr const char* kSplats[3] = {"player/gibimp1.wav", "player/gibimp2.wav",
                                        "player/gibimp3.wav"};
    const uint32_t roll = chance(step.at, to_ms + 1);
    if ((roll & 1u) != 0) {
      DemoSound splat;
      splat.name = kSplats[std::min((roll >> 1) & 3u, 2u)];
      splat.origin = step.at;
      drawn_sounds().once(splat);
    }
  }
  if (step.first && on_.marks) {
    const uint32_t roll = chance(step.at, to_ms);
    marks_.stain(map, step.at, step.facing, float(16u + (roll & 31u)), float((roll >> 8) % 360u),
                 to_ms);
  }
  // The modern look's blood (r_blood_gibs): every later strike leaves a smaller spot too.
  if (!step.first && step.struck && on_.marks && gib_blood_ > 0) {
    const uint32_t roll = chance(step.at, to_ms + 3);
    marks_.stain(map, step.at, step.facing, float(6u + (roll & 7u)), float((roll >> 8) % 360u),
                 to_ms);
  }
  if (sticks && step.struck && on_.marks && gib_blood_ > 0) stick(gib, step, was_v);
  if (!step.flew) return;
  const Q3GibDrips drips = q3_gib_drips(was_ms, to_ms);
  for (int32_t t = drips.first; t <= drips.to_ms; t += kQ3GibDripMs) {
    keep_drip(q3_gib_on_leg(gib, t), t, kDripMs);
  }
}

void Q3EffectMeshes::told(const Q3SceneFigure& figure) {
  torn_.push_back(figure.origin);  // the burst's own pieces are not thrown as well
  if (figure.death.body || !on_.blood || gibs_hidden_) return;
  const int32_t since = int32_t(std::lround(figure.death.since_s * 1000));
  auto it = std::ranges::find(told_, figure.entity, &ToldGibs::entity);
  if (it == told_.end())
    it = told_.insert(told_.end(), ToldGibs{.entity = figure.entity, .gibs = {}});
  it->here = true;
  const int32_t born = now_ms_ - since;
  if (it->seed == figure.death.seed && std::abs(it->born_ms - born) <= 1 && it->seen_ms <= now_ms_)
    return;
  *it = {.entity = figure.entity,
         .born_ms = born,
         .seen_ms = born,
         .seed = figure.death.seed,
         .here = true,
         .gibs = {}};
  for (Q3Gib gib : q3_gibs_thrown(figure.origin, born, figure.death.seed)) {
    gib.speed = gib.speed + figure.death.velocity;
    gib.burst = figure.origin;
    gib.serial = ++gib_serial_;
    it->gibs.push_back(gib);
    if (!on_.gibs) break;  // the skull or the brain alone
  }
}

// A film's pieces: stepped on their own clock, and shown between two of its steps.
void Q3EffectMeshes::fall_told(const ge::bsp::Map& map) {
  std::erase_if(told_, [](const ToldGibs& t) { return !t.here; });
  for (ToldGibs& t : told_) {
    t.here = false;
    while (t.seen_ms + kToldStepMs <= now_ms_) {
      t.seen_ms += kToldStepMs;
      for (Q3Gib& gib : t.gibs) bring(map, gib, t.seen_ms, false);
      std::erase_if(t.gibs, [&](const Q3Gib& gib) { return t.seen_ms >= gib.ends_ms; });
    }
    for (Q3Gib gib : t.gibs) {
      if (gibs_.size() >= kGibRoom) break;
      gib.told = true;
      if (!gib.resting) gib.seen = q3_gib_on_leg(gib, now_ms_);
      gibs_.push_back(gib);
    }
  }
}

// Every piece in flight brought to this frame.
void Q3EffectMeshes::fall(const ge::bsp::Map& map) {
  std::erase_if(gibs_, [](const Q3Gib& gib) { return gib.told; });
  for (Q3Gib& gib : gibs_) {
    if (gib.seen_ms >= now_ms_) continue;
    if (gib.held)
      hold(map, gib);
    else
      bring(map, gib, now_ms_, true);
  }
  fall_told(map);
  std::erase_if(gibs_, [&](const Q3Gib& gib) { return now_ms_ >= gib.ends_ms; });
  if (on_.blood && !gibs_hidden_)  // cl_gibfilter: a piece not drawn lays no trail
    for (const Vec3f& at : bled_) keep_drip(at, now_ms_, kDripMs);
  gib_blood_fall(map);
  for (Q3Gib& shell : shells_) {
    if (shell.seen_ms >= now_ms_) continue;
    if (q3_gib_step(shell, world_.get(), now_ms_).lost) shell.ends_ms = now_ms_;
  }
  std::erase_if(shells_, [&](const Q3Gib& shell) { return now_ms_ >= shell.ends_ms; });
}

void Q3EffectMeshes::touches(std::vector<FigureBox>& out) const {
  constexpr int kGibEntity = -2000000;  // no entity's number, a piece each under it
  constexpr double kGibM = 0.12;
  for (const Q3Gib& gib : gibs_) {
    const ge::shooter::Vec3f p = q3_gib_shown(gib, now_ms_);
    const float map[3] = {p.x, p.y, p.z};
    double at[3];
    ge::bsp::to_engine(map, at);
    out.push_back(
        small_figure(kGibEntity - gib.serial % 1000000, at, kGibM, ge::water::Matter::flesh));
  }
}

// THE BLOOD OF A BODY BURST APART IN QUAKE III ARENA'S MODERN LOOK (r_blood_gibs under r_blood;
// q3_effect_meshes.hpp's `gib_blood` and `gib_blood_fall`): the same blood every classic game's
// burst throws (app/gib_blood.hpp), drawn in this game's own pictures.
//
// - **Thrown** with the pieces (the burst's own message): the blobs flown through the map's brushes
//   from the body's middle, kGibMidUp over where it burst.
// - **In flight** each blob is a speck of the game's blood every kSpeckMs, where its flight has it
//   (at most kSpeckBlobs blobs of a burst, so the specks leave room for the rest of the fight).
// - **Where it lands** it leaves the game's stain, as wide as the blob's stain (app's
//   `gib_splat`), a stretched one as wide as its length and width together.
// - **A ceiling's** stain lets its drops fall one by one (`gib_drip_s`): each a speck falling
//   under gravity, staining the floor where it lands.
//

namespace {

namespace fx = shooters_edge::effects;

constexpr float kGibMidUp = 8;    // the body's middle over where its burst is said to be, units
constexpr int32_t kSpeckMs = 60;  // a blob in flight shows a speck this often
constexpr int32_t kSpeckLifeMs = 300;
constexpr size_t kSpeckBlobs = 48;  // at most this many blobs of a burst show specks
constexpr float kStainMost = 48;    // the game's stain at most this wide a side's half, units
constexpr float kDropFall = 800;    // a ceiling's drop falls at this, units/s^2

constexpr double kUnitM = ge::bsp::kUnitM;
constexpr float kHeldOffUnits = 2.5f;  // a stuck piece's middle off its face
constexpr float kSmearUnits = 1.6f;    // its slide's smear, a stain a stretch this long

Vec3f map_of(const double e[3]) {
  return {float(e[0] / ge::bsp::kUnitM), float(e[2] / ge::bsp::kUnitM),
          float(e[1] / ge::bsp::kUnitM)};
}
void engine_of(const Vec3f& p, double e[3]) {
  const float f[3] = {p.x, p.y, p.z};
  ge::bsp::to_engine(f, e);
}

// The map's brushes a blob flies through.
bool trace_brushes(void* ctx, const double a[3], const double b[3], fx::GibStrike* out) {
  auto* world = static_cast<ge::bsp::BrushTracer*>(ctx);
  const Vec3f from = map_of(a), to = map_of(b);
  const float f[3] = {from.x, from.y, from.z}, t[3] = {to.x, to.y, to.z}, point[3] = {0, 0, 0};
  const ge::bsp::Trace way = world->trace(f, t, point, point, gc::kQ3Solid);
  if (way.fraction >= 1 || way.start_solid) return false;
  out->frac = way.fraction;
  engine_of({way.end[0], way.end[1], way.end[2]}, out->at);
  engine_of({way.plane.n[0], way.plane.n[1], way.plane.n[2]}, out->normal);
  for (double& c : out->normal) c /= ge::bsp::kUnitM;  // a way, not a place: unscaled
  return true;
}

}  // namespace

void Q3EffectMeshes::gib_blood(const Vec3f& at) {
  if (!world_) return;
  fx::GibBurst b;
  engine_of({at.x, at.y, at.z + kGibMidUp}, b.at);
  b.amount = gib_blood_;
  std::vector<fx::GibDrop> drops;
  const uint32_t seed = chance(at, now_ms_ + 7);
  fx::gib_drops(b, seed, fx::GibWorld{world_.get(), &trace_brushes}, drops);
  const size_t stride = (drops.size() + kSpeckBlobs - 1) / kSpeckBlobs;
  uint32_t k = 0;
  for (const fx::GibDrop& d : drops) {
    gib_flights_.push_back({d, now_ms_, now_ms_, seed + k, k % stride == 0});
    k++;
  }
}

void Q3EffectMeshes::gib_blood_fall(const ge::bsp::Map& map) {
  const auto speck = [&](const Vec3f& p, int32_t born) { keep_drip(p, born, kSpeckLifeMs); };
  const auto stain = [&](const Vec3f& p, const Vec3f& facing, float half, uint32_t roll) {
    if (on_.marks) marks_.stain(map, p, facing, half, float(roll % 360u), now_ms_);
  };
  std::erase_if(gib_flights_, [&](GibFlight& g) {
    const fx::GibDrop& d = g.drop;
    const int32_t land_ms = g.from_ms + int32_t(d.land_s * 1000);
    const int32_t until = d.lands ? std::min(now_ms_, land_ms) : now_ms_;
    for (int32_t t = g.seen_ms + kSpeckMs; g.specks && t <= until; t += kSpeckMs) {
      double p[3];
      fx::gib_drop_at(d, double(t - g.from_ms) / 1000, p);
      speck(map_of(p), t);
      g.seen_ms = t;
    }
    if (!d.lands) return now_ms_ - g.from_ms > int32_t(fx::kFlyS * 1000);
    if (now_ms_ < land_ms) return false;
    const fx::GibSplat k = fx::gib_splat(d);
    const float half =
        std::min(float(std::sqrt(k.width_m * k.length_m) * 0.5 / ge::bsp::kUnitM), kStainMost);
    const Vec3f facing = {float(d.normal[0]), float(d.normal[2]), float(d.normal[1])};
    stain(map_of(d.at), facing, std::max(half, 3.0f), g.seed);
    for (int i = 0; i < k.drips; ++i) {
      const Vec3f under = map_of(d.at) - Vec3f{0, 0, 1};
      GibDropping drop;
      drop.at = under;
      drop.from_ms = land_ms + int32_t(fx::gib_drip_s(i, g.seed) * 1000);
      gib_dropping_.push_back(drop);
    }
    return true;
  });
  // A ceiling's drops: each falls once it is due, a speck every kSpeckMs, a stain where it lands.
  std::erase_if(gib_dropping_, [&](GibDropping& g) {
    if (now_ms_ < g.from_ms || !world_) return false;
    if (g.floor_z == kUnknownFloor) {  // the floor under it, found once
      const float f[3] = {g.at.x, g.at.y, g.at.z}, t[3] = {g.at.x, g.at.y, g.at.z - 2048},
                  point[3] = {0, 0, 0};
      const ge::bsp::Trace floor = world_->trace(f, t, point, point, gc::kQ3Solid);
      if (floor.fraction >= 1) return true;  // over a pit: lost
      g.floor_z = floor.end[2];
      g.floor_up = {floor.plane.n[0], floor.plane.n[1], floor.plane.n[2]};
    }
    const auto height = [&](int32_t t) {
      const float s = float(t - g.from_ms) / 1000;
      return g.at.z - 0.5f * kDropFall * s * s;
    };
    for (int32_t t = std::max(g.seen_ms, g.from_ms) + kSpeckMs;
         t <= now_ms_ && height(t) > g.floor_z; t += kSpeckMs) {
      speck({g.at.x, g.at.y, height(t)}, t);
      g.seen_ms = t;
    }
    if (height(now_ms_) > g.floor_z) return false;
    stain({g.at.x, g.at.y, g.floor_z}, g.floor_up, 4, uint32_t(g.from_ms));
    return true;
  });
}

// A small piece struck hard on a wall or the ceiling: it sticks there (app/gib_blood.hpp).
void Q3EffectMeshes::stick(Q3Gib& gib, const Q3GibStep& step, const Vec3f& was_v) {
  using P = Q3GibPart;
  const bool small = gib.part == P::brain || gib.part == P::fist || gib.part == P::foot ||
                     gib.part == P::intestine || gib.part == P::forearm;
  if (!small) return;
  const double v[3] = {was_v.x * kUnitM, was_v.z * kUnitM, was_v.y * kUnitM};
  const double n[3] = {step.facing.x, step.facing.z, step.facing.y};
  const effects::GibStick k = effects::gib_stick(0.1, v, n, chance(step.at, now_ms_ + 5));
  if (!k.sticks) return;
  double down[3];
  effects::gib_down_face(n, down);
  gib.held = true;
  gib.stick = k;
  gib.held_ms = now_ms_;
  gib.facing = step.facing;
  gib.stuck = step.at + step.facing * kHeldOffUnits;
  gib.down = {float(down[0]), float(down[2]), float(down[1])};
  gib.smeared = 0;
  gib.seen = gib.stuck;
  gib.seen_ms = now_ms_;
  gib.resting = false;
}

// A stuck piece brought to this frame: still, sliding down and smearing, or let go to fall on.
void Q3EffectMeshes::hold(const ge::bsp::Map& map, Q3Gib& gib) {
  const effects::GibStuck st =
      effects::gib_stuck_at(gib.stick, double(now_ms_ - gib.held_ms) / 1000.0);
  const auto down_units = float(st.down_m / kUnitM);
  while (gib.smeared + kSmearUnits <= down_units) {
    gib.smeared += kSmearUnits;
    const Vec3f at =
        gib.stuck + gib.down * (gib.smeared - 0.5f * kSmearUnits) - gib.facing * kHeldOffUnits;
    marks_.stain(map, at, gib.facing, 3.0f + float(chance(at, now_ms_) & 1u), 0, now_ms_);
  }
  gib.seen = gib.stuck + gib.down * down_units;
  gib.seen_ms = now_ms_;
  if (!st.gone) return;
  // Let go: a new leg of its fall from where it is, still.
  gib.held = false;
  gib.from = gib.seen;
  gib.speed = {};
  gib.since_ms = now_ms_;
}

}  // namespace shooters_edge::client
