// Quake III Arena's effects as the classic picture's meshes (q3_effect_meshes.hpp): one frame's
// drawing, each effect, puff, drip and line added to the meshes.
//
// ge:summary Quake III's effects drawn: a frame's bursts, bolts and smoke as meshes
// ge:keywords q3 effects q3-effect-meshes burst rail-core lightning-bolt smoke-puff
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_effect_meshes_test.cpp
#include "shooters_edge/games/q3/client/q3_effect_meshes.hpp"

#include "shooters_edge/games/q3/client/q3_effect_meshes_internal.hpp"

namespace shooters_edge::client {

using namespace detail::q3_effect_meshes;

// One frame's drawing: where the meshes go and by which eyes.
struct Q3EffectMeshes::Draw {
  const ThingsFrame& f;
  const Q3Scene& scene;
  const ca::Q3FrameEyes& eyes;
  ca::Q3MeshList& list;
  const ba::MeshRoom& most;
  int32_t viewer = -1;  // the player whose eyes the frame is seen through; -1: nobody's

  // The materials' clock (seconds) at game time `born_ms`: the frame's materials run on the
  // frame's own clock, which need not be the game's (a game joined draws on the window's), so a
  // moment is placed back from the frame's clock by its age. An animated picture then starts on
  // its first frame when the effect does.
  float clock_at(int32_t born_ms) const {
    const float age_s = float(scene.time_ms - born_ms) * 0.001f;
    return f.eye != nullptr ? f.eye->seconds - age_s : float(born_ms) * 0.001f;
  }
  bool fits(const Q3ThingSize& more) const {
    const ba::MeshRoom now = list.room();
    return now.meshes + more.meshes <= most.meshes &&
           now.vertices + more.vertices <= most.vertices &&
           now.indices + more.indices <= most.indices;
  }
  // `shape` once for each of the frame's views, each by its own eye.
  template <typename Shape>
  void by_each_eye(const Shape& shape) const {
    shape(eyes.eye, uint8_t(eyes.through != nullptr ? 1 : 0));
    if (eyes.through != nullptr) shape(*eyes.through, uint8_t(2));
  }
  // `beyond`: in the view through a mirror or a portal alone, as the viewer's own figure is.
  void picture(const Vec3f& at, float radius, float degrees, const ba::PlacedMesh& mesh,
               bool beyond = false, float tall = 1) const {
    if (int32_t(mesh.material) < 0 || !fits({2, 8, 12})) return;
    by_each_eye([&](const ba::SceneEye& eye, uint8_t shown) {
      if (beyond && shown != 2) return;
      ba::PlacedMesh seen = mesh;
      seen.shown = shown;
      add_q3_picture(list, eye, at, radius, degrees, seen, tall);
    });
  }
  // `count` strips about the line `from` to `to`, an eighth of a turn apart, as one mesh a view.
  // `dim`: the first corner of each strip is drawn at this share of the mesh's colour.
  void strips(const Vec3f& from, const Vec3f& to, float half, uint32_t count, float dim,
              const ba::PlacedMesh& mesh) const {
    if (int32_t(mesh.material) < 0 || !fits({2, 8 * count, 12 * count})) return;
    by_each_eye([&](const ba::SceneEye& eye, uint8_t shown) {
      Vec3f side = q3_strip_side(from, to, {eye.at[0], eye.at[1], eye.at[2]});
      if (side == Vec3f{}) return;
      ba::PlacedMesh seen = mesh;
      seen.shown = shown;
      const ca::Q3MeshList::Open open = list.add(seen, 4 * count, 6 * count);
      for (uint32_t n = 0; n < count; ++n) {
        const std::array<Q3StripCorner, 4> corners = q3_strip(from, to, side, half);
        for (uint32_t corner = 0; corner < 4; ++corner) {
          ba::SceneVertex& v = open.vertices[4 * n + corner];
          const Q3StripCorner& at = corners[corner];
          v.pos[0] = at.at.x, v.pos[1] = at.at.y, v.pos[2] = at.at.z;
          v.st[0] = at.s, v.st[1] = at.t;
          v.lm[0] = v.lm[1] = 0;
          for (int k = 0; k < 3; ++k) {
            v.nrm[k] = -eye.ahead[k];
            v.rgba[k] = corner == 0 ? uint8_t(float(mesh.colour[k]) * dim) : mesh.colour[k];
          }
          v.rgba[3] = mesh.colour[3];
        }
        const uint32_t order[6] = {0, 1, 2, 2, 1, 3};
        for (uint32_t i = 0; i < 6; ++i) open.indices[6 * n + i] = 4 * n + order[i];
        side = q3_side_turned(side, from, to, 45);
      }
    });
  }
  // A tube of `sides` faces `radius` round the line `from` to `to`, as one mesh a view: the same
  // from every eye.
  void tube(const Vec3f& from, const Vec3f& to, float radius, uint32_t sides,
            const ba::PlacedMesh& mesh) const {
    if (int32_t(mesh.material) < 0 || !fits({2, 8 * sides, 12 * sides})) return;
    Vec3f along = to - from;
    if (ge::shooter::normalize(along) == 0) return;
    // Square to the line, off the axis it leans on least.
    const float x = std::fabs(along.x), y = std::fabs(along.y), z = std::fabs(along.z);
    const Vec3f least = x <= y && x <= z ? Vec3f{1, 0, 0}
                        : y <= z         ? Vec3f{0, 1, 0}
                                         : Vec3f{0, 0, 1};
    Vec3f first = ge::shooter::cross(along, least);
    ge::shooter::normalize(first);
    first = first * radius;
    by_each_eye([&](const ba::SceneEye& eye, uint8_t shown) {
      ba::PlacedMesh seen = mesh;
      seen.shown = shown;
      const ca::Q3MeshList::Open open = list.add(seen, 4 * sides, 6 * sides);
      Vec3f side = first;
      for (uint32_t n = 0; n < sides; ++n) {
        const Vec3f next = q3_side_turned(side, from, to, 360.0f / float(sides));
        const Vec3f corners[4] = {from + side, to + side, from + next, to + next};
        for (uint32_t corner = 0; corner < 4; ++corner) {
          ba::SceneVertex& v = open.vertices[4 * n + corner];
          v.pos[0] = corners[corner].x, v.pos[1] = corners[corner].y, v.pos[2] = corners[corner].z;
          v.st[0] = v.st[1] = 0;
          v.lm[0] = v.lm[1] = 0;
          for (int k = 0; k < 3; ++k) v.nrm[k] = -eye.ahead[k];
          for (size_t k = 0; k < 4; ++k) v.rgba[k] = mesh.colour[k];
        }
        const uint32_t order[6] = {0, 1, 2, 2, 1, 3};
        for (uint32_t i = 0; i < 6; ++i) open.indices[6 * n + i] = 4 * n + order[i];
        side = next;
      }
    });
  }
  // A score's digits, laid out for each view's own eye.
  void plum(int32_t score, const Vec3f& from, float age,
            const std::array<int32_t, kQ3PlumPictures>& materials) const {
    by_each_eye([&](const ba::SceneEye& eye, uint8_t shown) {
      const Q3Plum laid = q3_plum(score, from, age, {eye.at[0], eye.at[1], eye.at[2]});
      for (uint32_t n = 0; n < laid.count; ++n) {
        const int32_t material = materials[laid.digits[n].picture];
        if (material < 0 || !fits({1, 4, 6})) continue;
        ba::PlacedMesh mesh;
        mesh.material = uint32_t(material);
        mesh.shown = shown;
        std::copy(laid.rgba.begin(), laid.rgba.end(), mesh.colour);
        add_q3_picture(list, eye, laid.digits[n].at, kQ3PlumDigitHalf, 0, mesh);
      }
    });
  }
  // `lit`: where its light is taken (null: where it is).
  void model(const Q3Thing& thing, int32_t material, const Vec3f& at, const float axis[3][3],
             const uint8_t colour[4], float clock_from, const Vec3f* lit = nullptr) const {
    if (!fits(q3_size_of(thing.model).times(2))) return;
    ca::Q3ModelOnFrame on;
    on.model = &thing.model;
    on.look = &thing.look;
    on.material = material;
    on.place.origin = {at.x, at.y, at.z};
    for (size_t a = 0; a < 3; ++a) {
      for (size_t k = 0; k < 3; ++k) on.place.axis[a][k] = axis[a][k];
    }
    on.lit_at = on.place.origin;
    if (lit != nullptr) on.lit_at = {lit->x, lit->y, lit->z};
    std::copy(colour, colour + 4, on.colour);
    on.clock_from = clock_from;
    ca::add_q3_model_by_eye(list, f.map->light_grid, *f.look, on, eyes);
  }
};

void Q3EffectMeshes::effect(Draw& d, const Q3SceneEffect& e, int32_t born_ms) {
  // Blood switched off, or drawn by the shared effects (r_blood).
  if (e.kind == Q3EffectKind::blood && (!on_.blood || shared_.blood || q3_worn_fx(d.scene.wear)))
    return;
  // Another game's weapon worn: its hits, blasts and lines are the shared effects', as its own.
  const bool worn = q3_worn_fx(d.scene.wear, e.weapon);
  if (worn && (e.kind == Q3EffectKind::burst || e.kind == Q3EffectKind::rail ||
               e.kind == Q3EffectKind::tracer))
    return;
  const float left = std::clamp(1.0f - e.age, 0.0f, 1.0f);
  const uint32_t roll = chance(e.at, e.weapon + 16 * int32_t(e.kind));
  const float turn = float(roll % 360u);
  ba::PlacedMesh mesh;
  for (uint8_t& c : mesh.colour) c = 0;
  switch (e.kind) {
    case Q3EffectKind::burst: {
      // Its material's clock starts a moment before it, by chance.
      const float clock = d.clock_at(born_ms - int32_t(roll >> 16 & 63u));
      if (e.ball) {
        if (shared_.explosions && q3_shared_blast(e.weapon)) return;  // the shared ball
        mesh.material = uint32_t(e.weapon == gc::kQ3RocketLauncher ? materials_.rocket
                                 : grenade_like(e.weapon)          ? materials_.grenade
                                                                   : materials_.bfg);
        const float age = e.age * pace(e);
        if (age >= 1) return;  // its last frame played
        const Q3PictureLook look = q3_ball_look(age);
        mesh.colour[0] = mesh.colour[1] = mesh.colour[2] = 255;
        mesh.colour[3] = look.alpha;
        mesh.clock_from = clock;
        d.picture(ge::shooter::mad(e.at, kBallOff, e.facing), look.radius, turn, mesh);
        return;
      }
      const bool bullet = e.weapon == gc::kQ3Machinegun || e.weapon == gc::kQ3Shotgun;
      if (shared_.hits && q3_shared_hit(e.weapon)) return;  // the shared hit's sparks and dust
      const bool ring = e.weapon == gc::kQ3Railgun || e.weapon == gc::kQ3PlasmaGun;
      if (shared_.hits && ring) return;  // the shared strike's flash and glow
      if (!(bullet ? has_bullet_ : ring && has_ring_)) return;
      const int32_t material = bullet                       ? materials_.bullet
                               : e.weapon == gc::kQ3Railgun ? materials_.rail
                                                            : materials_.plasma;
      const float facing[3] = {e.facing.x, e.facing.y, e.facing.z};
      float axis[3][3];
      q3_shot_axes(facing, turn, axis);
      d.model(bullet ? bullet_ : ring_, material, e.at, axis, mesh.colour, clock);
      return;
    }
    case Q3EffectKind::blood:
      mesh.material = uint32_t(materials_.blood);
      // Its pictures run on the game's clock, not from its birth: every spray on the screen
      // shows the same picture at once, a ring early in each second and a full splash late.
      mesh.clock_from = d.clock_at(0);
      // The viewer's own would cover the eye it is struck from.
      d.picture(e.at, kBloodRadius, turn, mesh, e.owner >= 0 && e.owner == d.viewer);
      return;
    case Q3EffectKind::rail: {
      mesh.material = uint32_t(materials_.core);
      for (size_t k = 0; k < 3; ++k) mesh.colour[k] = byte_of(e.colour[k] * 0.75f * left);
      mesh.colour[3] = byte_of(left);
      mesh.clock_from = d.clock_at(born_ms);
      // From where it ended back to the muzzle; the far end's first corner is drawn dim.
      // With its rings it lies only a little below the muzzle's end.
      const Vec3f far = {e.to.x, e.to.y, e.to.z - (on_.old_rail ? kRailDropFar : 0)};
      const Vec3f near = {e.at.x, e.at.y,
                          e.at.z - (on_.old_rail ? kRailDropNear : kRailDropNear - kRailDropFar)};
      if (on_.rail_core <= 0 || shared_.beams) return;  // else the shared line
      d.strips(far, near, float(on_.rail_core), 1, 0.25f, mesh);
      return;
    }
    case Q3EffectKind::tracer: {
      // Seen only while the snapshot that brought it is drawn (it lives no longer).
      mesh.material = uint32_t(materials_.tracer);
      mesh.colour[0] = mesh.colour[1] = mesh.colour[2] = mesh.colour[3] = 255;
      d.strips(e.at, e.to, e.width, 1, 1.0f, mesh);
      return;
    }
    case Q3EffectKind::flash: {
      // The shared warp's dust in its place, where it is somebody's: a film's own has only a place.
      if (!has_teleport_ || (shared_.warps && e.owner >= 0)) return;
      const uint8_t fading[4] = {byte_of(left), byte_of(left), byte_of(left), byte_of(left)};
      const float upright[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
      d.model(teleport_, materials_.teleport, {e.at.x, e.at.y, e.at.z - kFlashDrop}, upright,
              fading, d.clock_at(born_ms));
      return;
    }
    default:
      return;
  }
}

void Q3EffectMeshes::puff(Draw& d, const Kept& kept) {
  const float age = float(now_ms_ - kept.born_ms) / float(std::max(1, kept.life_ms));
  const float left = std::clamp(1.0f - age, 0.0f, 1.0f);
  const Q3PictureLook look = kept.haste    ? Q3PictureLook{kept.full * (2.0f - left), byte_of(left)}
                             : kept.still  ? Q3PictureLook{kept.full, byte_of(left * kSmokeSolid)}
                             : kept.muzzle ? q3_muzzle_smoke_look(age, modern_)
                                           : q3_puff_look(age, kept.full);
  const Vec3f at =
      kept.muzzle ? q3_muzzle_smoke_at(kept.shown.at, now_ms_ - kept.born_ms) : kept.shown.at;
  // An eye inside the smoke does not see it.
  const Vec3f off = at - Vec3f{d.eyes.eye.at[0], d.eyes.eye.at[1], d.eyes.eye.at[2]};
  if (ge::shooter::length(off) < kept.full) return;
  ba::PlacedMesh mesh;
  mesh.material = uint32_t(kept.haste    ? materials_.haste
                           : kept.muzzle ? materials_.muzzle_smoke
                           : kept.nail   ? materials_.nail
                                         : materials_.smoke);
  mesh.colour[0] = mesh.colour[1] = mesh.colour[2] = 255;
  mesh.colour[3] = look.alpha;
  mesh.clock_from = d.clock_at(kept.born_ms);
  d.picture(at, look.radius, float(chance(kept.shown.at, kept.born_ms) % 360u), mesh);
}

void Q3EffectMeshes::drip(Draw& d, const Kept& kept) {
  const float age = float(now_ms_ - kept.born_ms) / float(std::max(1, kept.life_ms));
  const Q3PictureLook look = q3_drip_look(age);
  const Vec3f at = {kept.shown.at.x, kept.shown.at.y,
                    std::max(kept.shown.at.z - kDripSinks * age, kept.floor + look.radius)};
  const Vec3f off = at - Vec3f{d.eyes.eye.at[0], d.eyes.eye.at[1], d.eyes.eye.at[2]};
  if (ge::shooter::length(off) < kDripNear) return;
  ba::PlacedMesh mesh;
  mesh.material = uint32_t(materials_.drip);
  mesh.colour[0] = mesh.colour[1] = mesh.colour[2] = 255;
  mesh.colour[3] = look.alpha;
  mesh.clock_from = d.clock_at(kept.born_ms);
  d.picture(at, look.radius, float(chance(kept.shown.at, kept.born_ms) % 360u), mesh);
}

void Q3EffectMeshes::line(Draw& d, const Q3SceneLine& line, bool begins) {
  if (line.weapon == gc::kQ3Shotgun && !begins) return;
  if (line.cable) return;                     // Quake II's: links, the shared effects'
  if (line.weapon == gc::kQ3GrapplingHook) {  // the hook's line: the bolt, end to end
    ba::PlacedMesh mesh;
    mesh.material = uint32_t(materials_.bolt);
    for (uint8_t& c : mesh.colour) c = 0;
    d.strips(line.from, line.to, kBoltHalf, 4, 1, mesh);
    return;
  }
  if (q3_worn_fx(d.scene.wear, line.weapon)) return;  // the shared effects', as its own game's
  const Q3LineCut cut = q3_line_cut(world_.get(), d.scene, line);
  if (line.weapon == gc::kQ3Shotgun) {
    // A pellet counts on the frame its shot begins: what it leaves is kept here for its life.
    wet_bubbles(line.from, cut.end);
    if (!cut.wall && !cut.body) return;
    if (cut.wall && on_.marks && !shared_.holes) {  // else the shared hit's hole
      marks_.stamp(*d.f.map, Q3Mark::bullet, cut.end, cut.facing, kPelletDent,
                   float(chance(cut.end, now_ms_) % 360u), kOwnColour, now_ms_);
    }
    Kept left;
    left.shown.kind = cut.wall ? Q3EffectKind::burst : Q3EffectKind::blood;
    left.shown.weapon = gc::kQ3Shotgun;
    left.shown.at = cut.end;
    left.shown.facing = cut.facing;
    left.born_ms = now_ms_;
    left.life_ms = cut.wall ? kBurstMs : kHalfSecondMs;
    keep(left);
    return;
  }
  if (line.weapon != gc::kQ3LightningGun || line.fire || shared_.beams)
    return;  // else the shared beam
  const auto held = muzzles_.find(line.owner);
  const Vec3f from =
      held != muzzles_.end() ? Vec3f{held->second[0], held->second[1], held->second[2]} : line.from;
  ba::PlacedMesh mesh;
  mesh.material = uint32_t(materials_.bolt);
  for (uint8_t& c : mesh.colour) c = 0;
  mesh.clock_from = 0;
  d.strips(from, cut.end, kBoltHalf, 4, 1, mesh);
  if (!(cut.wall || cut.body || line.struck) || !has_crackle_) return;
  Vec3f along = cut.end - from;
  ge::shooter::normalize(along);
  // Turned every way by chance, anew each frame.
  const uint32_t roll = chance(cut.end, now_ms_);
  const ge::shooter::ViewAxes turned = ge::shooter::angle_vectors(
      {float(roll % 360u), float((roll >> 9) % 360u), float((roll >> 18) % 360u)});
  const float axis[3][3] = {{turned.forward.x, turned.forward.y, turned.forward.z},
                            {-turned.right.x, -turned.right.y, -turned.right.z},
                            {turned.up.x, turned.up.y, turned.up.z}};
  d.model(crackle_, -1, ge::shooter::mad(cut.end, -kCrackleBack, along), axis, mesh.colour, 0);
}

void Q3EffectMeshes::add(const ThingsFrame& f, const Q3Scene& scene, const ca::Q3FrameEyes& eyes,
                         ca::Q3MeshList& list, const ba::MeshRoom& most) {
  if (f.map == nullptr || f.look == nullptr) return;
  // The read's map is gone with the read: lines are cut by the map the frames are drawn from.
  if (f.map != traced_) {
    world_ = std::make_unique<ge::bsp::BrushTracer>(solids_ ? *solids_ : *f.map);
    traced_ = f.map;
  }
  on_ = f.picture != nullptr ? f.picture->q3fx : ge::classic::Q3FxSwitches{};
  const bool modern = f.picture != nullptr &&
                      ge::classic::look::look_of(*f.picture) == ge::classic::look::Look::modern;
  modern_ = modern;
  // r_blood_gibs: the modern look's blood of a body burst apart, under r_blood (none in the
  // classic picture).
  gib_blood_ = modern && f.picture->ce.blood
                   ? f.picture->blood_gibs * std::clamp(f.picture->blood_amount, 0.0, 1.0)
                   : 0;
  if (gib_blood_ <= 0 || !on_.blood) {
    gib_flights_.clear();
    gib_dropping_.clear();
  }
  shared_ = q3_shared_fx(f.picture, f.classic);
  gibs_hidden_ = f.picture != nullptr && f.picture->gib_filter;
  // Blood switched off takes the pieces in flight and their drips with it.
  if (!on_.blood) {
    gibs_.clear();
    std::erase_if(kept_, [](const Kept& kept) { return kept.drip; });
  }
  if (gibs_hidden_) gibs_.clear(), told_.clear();
  Draw d{f, scene, eyes, list, most};
  for (const Q3SceneFigure& fig : scene.figures) {
    if (fig.own) d.viewer = fig.client;
  }
  trails(scene);
  plasma_sparks(scene);
  // What is kept from earlier frames and still lives, then this frame's own.
  std::erase_if(kept_, [&](const Kept& kept) {
    return kept.born_ms > now_ms_ || now_ms_ - kept.born_ms >= kept.life_ms;
  });
  begins(scene);
  // A clock that ran back: what was in flight belongs to a time not yet come.
  if (scene.time_ms < stamped_ms_) gibs_.clear(), shells_.clear(), shelled_ms_.clear();
  std::erase_if(plums_, [&](const Plum& plum) {
    return plum.born_ms > now_ms_ || now_ms_ - plum.born_ms >= kQ3PlumMs;
  });
  stamped_ms_ = scene.time_ms;
  // A laser: red, six sides four units out.
  constexpr float kBeamRadius = 4;
  constexpr uint32_t kBeamSides = 6;
  for (const Q3SceneBeam& beam : scene.beams) {
    ba::PlacedMesh mesh;
    mesh.material = uint32_t(materials_.beam);
    mesh.colour[0] = mesh.colour[3] = 255;
    mesh.colour[1] = mesh.colour[2] = 0;
    d.tube(beam.from, beam.to, kBeamRadius, kBeamSides, mesh);
  }
  for (const Q3SceneLine& l : scene.lines) {
    // A shotgun's pellets are of the shot its shooter's spread lists.
    bool fired = false;
    for (size_t i = 0; i < scene.effects.size() && !fired; ++i) {
      const Q3SceneEffect& e = scene.effects[i];
      fired = starts_[i] != 0 && e.kind == Q3EffectKind::spread && e.owner == l.owner;
    }
    line(d, l, fired);
  }
  for (size_t i = 0; i < scene.effects.size(); ++i) {
    const Q3SceneEffect& e = scene.effects[i];
    if (starts_[i] == 0 || e.mark == Q3Mark::none || !on_.marks) continue;
    if (q3_worn_fx(scene.wear, e.weapon)) continue;  // its own game's, which leaves none
    if (shared_.scorches && e.kind == Q3EffectKind::burst && e.ball && q3_shared_shot(e.weapon))
      continue;  // the shared blast's scorch
    if (shared_.holes && e.kind == Q3EffectKind::burst && !q3_round_name(e.weapon).empty())
      continue;  // the shared strike's hole
    if (shared_.burns && e.kind == Q3EffectKind::burst && e.weapon == gc::kQ3LightningGun)
      continue;  // the shared beam's burn
    // In the effect's second colour (a rail's is its shooter's; white leaves the mark its own).
    marks_.stamp(*f.map, e.mark, e.at, e.facing, e.mark_radius,
                 float(chance(e.at, int32_t(e.mark)) % 360u), e.colour2, now_ms_);
  }
  fall(*f.map);
  thrown(scene);
  // On the walls and floors first, under whatever bursts in front of them.
  // Marks switched off hide what was made too; the blob under a figure is one of them, and is
  // left out where the lights throw the figure's own shadow. A figure's wake on the water is drawn
  // with any shadows at all, marks or not.
  Q3MarksShown shown;
  shown.marks = on_.marks;
  shown.shadows = on_.marks && on_.shadows == 1 &&
                  (f.picture == nullptr || !ge::classic::look::figures_cast(*f.picture));
  shown.wakes = on_.shadows != 0;
  marks_.add(*f.map, world_.get(), now_ms_, standing_, shown, list, most);
  const uint8_t whole[4] = {255, 255, 255, 255};
  const float upright[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  for (const Q3Gib& gib : gibs_) {
    if (!has_gib_[size_t(gib.part)]) continue;
    // Lit as where it lies, though it sinks into the floor at its end.
    d.model(gib_models_[size_t(gib.part)], -1, q3_gib_shown(gib, now_ms_), upright, whole, 0,
            &gib.seen);
  }
  for (const Q3Gib& shell : shells_) {
    if (!has_gib_[size_t(shell.part)]) continue;
    const ge::shooter::ViewAxes turned = ge::shooter::angle_vectors(q3_gib_turned(shell));
    const float axes[3][3] = {{turned.forward.x, turned.forward.y, turned.forward.z},
                              {-turned.right.x, -turned.right.y, -turned.right.z},
                              {turned.up.x, turned.up.y, turned.up.z}};
    d.model(gib_models_[size_t(shell.part)], -1, q3_gib_shown(shell, now_ms_), axes, whole, 0,
            &shell.seen);
  }
  for (Kept& kept : kept_) {
    if (kept.drip) {
      drip(d, kept);
      continue;
    }
    if (kept.film) {
      const Q3FilmFrame shot = q3_rocket_film(now_ms_ - kept.born_ms);
      if (shot.frame < 0) continue;
      const Vec3f at =
          ge::shooter::mad(kept.shown.at, float(now_ms_ - kept.born_ms) * 0.001f, kept.drift);
      // An eye inside the film does not see it.
      const Vec3f off = at - Vec3f{d.eyes.eye.at[0], d.eyes.eye.at[1], d.eyes.eye.at[2]};
      if (ge::shooter::length(off) < shot.half_wide / 1.5f) continue;
      ba::PlacedMesh mesh;
      mesh.material = uint32_t(materials_.film[size_t(shot.frame)]);
      for (uint8_t& c : mesh.colour) c = 255;
      mesh.clock_from = d.clock_at(kept.born_ms);
      // Its frames stand upside down to a plain picture's.
      d.picture(at, shot.half_wide, kept.film_roll, mesh, false, -shot.half_tall / shot.half_wide);
      continue;
    }
    if (kept.mote) {
      const float age = float(now_ms_ - kept.born_ms) / float(std::max(1, kept.life_ms));
      ba::PlacedMesh mesh;
      mesh.material = uint32_t(kept.mote_material);
      for (size_t k = 0; k < 3; ++k) mesh.colour[k] = kept.mote_rgb[k];
      mesh.colour[3] = byte_of(float(q3_bubble_look(age).alpha) / 255.0f * kept.mote_alpha);
      mesh.clock_from = d.clock_at(kept.born_ms);
      const Q3Mote mote{kept.shown.at, kept.drift, kept.life_ms};
      d.picture(q3_mote_at(mote, now_ms_ - kept.born_ms, kept.mote_falls), kept.mote_radius, 0,
                mesh);
      continue;
    }
    if (kept.full > 0) {
      puff(d, kept);
      continue;
    }
    kept.shown.age = float(now_ms_ - kept.born_ms) / float(std::max(1, kept.life_ms));
    effect(d, kept.shown, kept.born_ms);
  }
  uint32_t drawn = 0;
  for (const Q3SceneEffect& e : scene.effects) {
    if (drawn++ >= kEffectRoom) break;
    effect(d, e, std::min(e.born_ms, now_ms_));
  }
  for (const Plum& plum : plums_) {
    if (!on_.plums) break;
    d.plum(plum.score, plum.from, float(now_ms_ - plum.born_ms) / float(kQ3PlumMs),
           materials_.digits);
  }
}

}  // namespace shooters_edge::client

namespace shooters_edge::client {

bool Q3EffectMeshes::skull_near(const ge::shooter::Vec3f& near, float reach, ge::shooter::Vec3f& at,
                                ge::shooter::Vec3f& angles) const {
  // The newest burst's (later in the list), its skull before its brain.
  const Q3Gib* best = nullptr;
  for (const Q3Gib& gib : gibs_) {
    if (gib.part != Q3GibPart::skull && gib.part != Q3GibPart::brain) continue;
    if (ge::shooter::length(gib.burst - near) > reach) continue;
    if (best == nullptr || gib.part == Q3GibPart::skull || best->part != Q3GibPart::skull ||
        ge::shooter::length(gib.burst - best->burst) > 1)
      best = &gib;
  }
  if (best == nullptr) return false;
  at = q3_gib_shown(*best, now_ms_);
  angles = best->lay;
  return true;
}

}  // namespace shooters_edge::client
