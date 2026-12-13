// Quake III Arena's things in the classic picture, as meshes (q3_things.hpp): a figure with its
// head, legs, weapon and barrel, the carried flags, marks, items, props, the wounds and the shots.
//
// ge:summary Quake III's things as the frame's meshes: figures, flags, items, props, wounds, shots
// ge:keywords q3 q3-things figure item missile shell barrel wounds
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#include "shooters_edge/q3/client/q3_things_internal.hpp"

namespace shooters_edge::client {

using namespace detail::q3_things;

namespace detail::q3_things {

void Q3Things::add_figure(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig) {
  // Team Arena's sphere is seen round its holder, by the holder's own eyes too.
  looks_.add_around(f, scene, fig, eyes_, list_, room_);
  const Figure* look = figure_of(*f.fx, fig.client);
  if (look == nullptr) {
    // No figure was read for the viewer: the weapon in their hands is drawn all the same, at
    // rest.
    if (fig.own && eyes_.through == nullptr) {
      const float roll = q3_barrel_angle(memory_[fig.entity].barrel, scene.time_ms, fig.firing);
      add_own_weapon(f, scene, fig, nullptr, {}, roll);
    }
    return;
  }
  Remembered& memory = memory_[fig.entity];
  gc::Q3FigureInput in = fig.pose;
  in.now_ms = scene.time_ms;
  bool debug_anim = false, debug_position = false;
  if (f.picture != nullptr) {
    in.swing_rate = f.picture->q3fx.swing_rate;
    in.still = f.picture->q3fx.anim_speed == 0 || f.picture->q3fx.no_player_anims;
    debug_anim = f.picture->q3fx.debug_anim;
    debug_position = f.picture->q3fx.debug_position;
  }
  // Seen in the frame before this one, it moves on from where it was; new to the frame (or back
  // in it), it stands whole in the clips its state plays, its parts facing the way it looks.
  const bool carried_on = memory.known && memory.seen_ms >= before_ms_;
  in.frame_ms = carried_on ? std::clamp(scene.time_ms - memory.seen_ms, 0, 1000) : 0;
  if (!carried_on) {
    const Q3BarrelSpin barrel = memory.barrel;
    memory = Remembered{};
    memory.barrel = barrel;
    gc::q3_reset_part(look->files.table, memory.figure.legs, in.legs_anim, scene.time_ms);
    gc::q3_reset_part(look->files.table, memory.figure.torso, in.torso_anim, scene.time_ms);
    memory.figure.legs_yaw.angle = memory.figure.torso_yaw.angle = one_turn(in.view[1]);
    memory.figure.torso_pitch.angle = one_turn(in.view[0]);
    if (debug_position)
      q3_things_said().push_back(std::to_string(fig.entity) + " figure set afresh facing " +
                                 std::to_string(static_cast<int>(memory.figure.torso_yaw.angle)) +
                                 "\n");
  }
  memory.known = true;
  memory.seen_ms = scene.time_ms;
  const int32_t legs_were = memory.figure.legs.playing, torso_were = memory.figure.torso.playing;
  const gc::Q3FigurePose pose = gc::q3_pose_figure(look->files.table, in, memory.figure);
  if (debug_anim)
    for (const auto& [was, part] :
         {std::pair{legs_were, &memory.figure.legs}, std::pair{torso_were, &memory.figure.torso}})
      if (part->playing != was)
        q3_things_said().push_back(std::to_string(fig.entity) + " figure starts animation " +
                                   std::to_string(part->playing & ~gc::kQ3AnimToggle) + "\n");
  const bool limp = limp_on_ && limp_pose(scene, fig, *look, pose, memory);
  // Whoever can be seen casts a shadow, the viewer's own figure too.
  if ((fig.powers & 1 << gc::kQ3PowerInvisibility) == 0) {
    // A limp body's lies under its middle, where it fell.
    Vec3f under = fig.origin;
    if (limp) {
      const size_t n = limp_positions_.size() / 3;
      float x = 0, y = 0;
      for (size_t i = 0; i < n; ++i) x += limp_positions_[i * 3], y += limp_positions_[i * 3 + 1];
      if (n > 0) under = {x / float(n), y / float(n), fig.origin.z};
    }
    effects_.stands(under, memory.figure.legs_yaw.angle);
  }
  // Haste puffs at the feet of a figure running, forward or back.
  const int32_t legs = fig.pose.legs_anim & ~gc::kQ3AnimToggle;
  if (fig.pose.haste && !fig.pose.dead && (legs == gc::kQ3LegsRun || legs == gc::kQ3LegsBack))
    effects_.hurries(fig.entity, fig.origin);
  add_carried_flags(f, fig);
  add_mark(f, fig);

  ca::Q3FigureOnFrame on;
  static_cast<ca::Q3FrameEyes&>(on) = eyes_;
  // The viewer's own stands where the eye is: seen in a mirror or through a portal alone.
  on.shown = fig.own ? 2 : 0;
  Size need = look->size;
  need += arm_size_;
  uint32_t copies = 1;
  if ((fig.powers & 1 << gc::kQ3PowerInvisibility) != 0) {
    on.material = shells_.unseen;
  } else {
    int32_t shells[3] = {-1, -1, -1};
    size_t n = 0;
    // The red team's quad glows in the flag shell's red; the weapon's glow is the same for all.
    if ((fig.powers & 1 << gc::kQ3PowerQuad) != 0)
      shells[n++] = fig.red_team && shells_.red_quad >= 0 ? shells_.red_quad : shells_.quad;
    const bool blink = scene.time_ms / kRegenBlinkMs % 10 == 1;
    if ((fig.powers & 1 << gc::kQ3PowerRegeneration) != 0 && blink) shells[n++] = shells_.regen;
    if ((fig.powers & 1 << gc::kQ3PowerBattleSuit) != 0) shells[n++] = shells_.suit;
    on.shell = shells[0];
    on.more_shells = {shells[1], shells[2]};
    copies += uint32_t(n);
  }
  if (eyes_.through != nullptr && on.shown == 0) copies *= 2;
  if ((fig.own && eyes_.through == nullptr) || !fits(need.times(copies))) {
    // Not drawn, yet its barrel's clock runs on.
    const float roll = q3_barrel_angle(memory.barrel, scene.time_ms, fig.firing);
    if (fig.own && eyes_.through == nullptr)
      add_own_weapon(f, scene, fig, &look->files.table, pose, roll);
    return;
  }
  const std::array<float, 3> origin{fig.origin.x, fig.origin.y, fig.origin.z};
  if (limp) {
    on.limp_positions = limp_positions_;
    on.limp_directions = limp_directions_;
  }
  // Its meshes throw its shadow under the moving lights, as it lies or stands; an unseen one's
  // shimmer throws none.
  const auto first = uint32_t(list_.size());
  const auto casts = [&] {
    if ((fig.powers & 1 << gc::kQ3PowerInvisibility) != 0 || list_.size() <= first) return;
    casters_.push_back({first, uint32_t(list_.size()) - first, fig.entity});
    const int32_t anim = fig.pose.legs_anim & ~gc::kQ3AnimToggle;
    cast_.push_back(
        {fig.client, fig.entity, anim >= gc::kQ3AnimDeath1 && anim <= gc::kQ3AnimDead3});
  };
  const gc::Q3FigurePlaces at = ca::add_q3_figure(list_, f.map->light_grid, *f.look, look->files,
                                                  look->look, pose, origin, on);
  looks_.add_worn(f, scene, fig, at.torso, eyes_, list_, room_);
  if (limp) {
    casts();
    return;  // the weapon fell from its hands: the game drops it as an item
  }
  add_held(f, fig, on, at.torso, look->files.torso, pose.torso_before, pose.torso_frame,
           pose.torso_back, memory, scene.time_ms);
  casts();
}

// A flag carried: its own model behind the carrier's back, upright, side on to the way they
// look. The viewer's own is there too, behind the eye.
void Q3Things::add_carried_flags(const ThingsFrame& f, const Q3SceneFigure& fig) {
  constexpr int32_t kFlags =
      1 << gc::kQ3PowerRedFlag | 1 << gc::kQ3PowerBlueFlag | 1 << gc::kQ3PowerNeutralFlag;
  if ((fig.powers & kFlags) == 0) return;
  const std::span<const gc::Q3Item> table = gc::q3_items(true);
  for (size_t row = 1; row < table.size() && row < items_.size(); ++row) {
    const gc::Q3Item& kind = table[row];
    if (kind.kind != gc::kQ3ItemTeam || (fig.powers & 1 << kind.tag) == 0) continue;
    if (!item_read_[row][0]) continue;
    const Thing& flag = items_[row][0];
    if (!fits(q3_size_of(flag.model).times(eyes_.through != nullptr ? 2 : 1))) return;
    const float yaw = fig.pose.view[1];
    Vec3f at = fig.origin - ge::shooter::angle_vectors({0, yaw, 0}).forward * kFlagBehind;
    at.z += kFlagLift;
    ca::Q3ModelOnFrame on;
    on.model = &flag.model;
    on.look = &flag.look;
    on.place = place_of(at, ge::shooter::angle_vectors({0, yaw + 90, 0}));
    on.lit_at = on.place.origin;
    ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, on, eyes_);
  }
}

// The one mark over a figure's head: the first that holds of a lost connection, talking, an
// award just won, and (alive, in a team game) being on the viewer's team. The viewer's own is
// seen through a mirror or a portal alone.
void Q3Things::add_mark(const ThingsFrame& f, const Q3SceneFigure& fig) {
  static constexpr int32_t kBits[kMarkCount - 1] = {
      gc::kQ3EfConnection,     gc::kQ3EfTalk,          gc::kQ3EfAwardImpressive,
      gc::kQ3EfAwardExcellent, gc::kQ3EfAwardGauntlet, gc::kQ3EfAwardDefend,
      gc::kQ3EfAwardAssist,    gc::kQ3EfAwardCapture};
  size_t which = kMarkCount;
  for (size_t m = 0; m + 1 < kMarkCount && which == kMarkCount; ++m) {
    if ((fig.marks & kBits[m]) != 0) which = m;
  }
  if (which == kMarkCount) {
    const bool friendly = fig.friend_of_viewer && (fig.marks & gc::kQ3EfDead) == 0;
    if (!friendly || (f.picture != nullptr && !f.picture->q3fx.friend_marks)) return;
    which = kMarkCount - 1;
  }
  if (marks_[which] < 0 || !fits(shot_size_.times(2))) return;
  Vec3f at = fig.origin;
  at.z += kMarkLift;
  const bool second = eyes_.through != nullptr;
  if (!fig.own) add_picture(eyes_.eye, at, kMarkRadius, marks_[which], second ? 1 : 0, 255);
  if (second) add_picture(*eyes_.through, at, kMarkRadius, marks_[which], 2, 255);
}

void Q3Things::add_item(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneItem& item) {
  if (item.item <= 0 || size_t(item.item) >= items_.size()) return;
  const size_t row = size_t(item.item);
  if (!item_read_[row][0]) return;
  Size need = q3_size_of(items_[row][0].model);
  need += q3_size_of(items_[row][1].model);
  if (!fits(need.times(eyes_.through != nullptr ? 2 : 1))) return;
  const gc::Q3Item& kind = gc::q3_items(true)[row];
  // Under cg_simpleItems, all but a flag is its icon facing the eye where it rests: no bob, no
  // turn.
  if (f.picture != nullptr && f.picture->q3fx.simple_items && kind.kind != gc::kQ3ItemTeam &&
      icons_[row] >= 0) {
    if (!fits(Size{2, 8, 12})) return;
    add_picture(eyes_.eye, item.origin, kSimpleItemRadius, icons_[row],
                eyes_.through != nullptr ? 1 : 0, 255);
    if (eyes_.through != nullptr)
      add_picture(*eyes_.through, item.origin, kSimpleItemRadius, icons_[row], 2, 255);
    return;
  }
  const Q3ItemClock clock = q3_item_clock(scene.time_ms, item.entity);
  const bool health = kind.kind == gc::kQ3ItemHealth;
  const ge::shooter::ViewAxes turned =
      ge::shooter::angle_vectors({0, health ? clock.turn_fast : clock.turn, 0});
  Vec3f at = item.origin;
  at.z += clock.lift;
  // One that came back for taking grows to its size over a second.
  const float grown =
      item.back_ms >= 0 && item.back_ms < kItemGrowMs ? float(item.back_ms) / kItemGrowMs : 1.0f;
  float scale = grown;
  if (kind.kind == gc::kQ3ItemWeapon && kind.tag > 0 && kind.tag < gc::kQ3TeamArenaWeaponCount) {
    // A weapon's model is made about its grip: it turns about its middle here.
    const std::array<float, 3>& middle = arms_[size_t(kind.tag)].middle;
    at = at - turned.forward * middle[0] + turned.right * middle[1] - turned.up * middle[2];
    at.z += kWeaponItemLift;
    scale = grown * kWeaponItemScale;
  }
  ca::Q3ModelOnFrame on;
  on.model = &items_[row][0].model;
  on.look = &items_[row][0].look;
  on.place = place_of(at, turned, scale);
  on.lit_at = on.place.origin;
  const auto first = uint32_t(list_.size());
  ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, on, eyes_);
  // It throws its shadow under the moving lights (the sphere or ring with it, mostly light, not).
  if (list_.size() > first) thing_casters_.push_back({first, uint32_t(list_.size()) - first});

  // What goes with it: a health's sphere standing still, a power-up's ring turning the other way.
  const bool power = kind.kind == gc::kQ3ItemPowerup;
  if (!item_read_[row][1] || (!health && !power)) return;
  if (power) at.z += kRingLift;
  ca::Q3ModelOnFrame with;
  with.model = &items_[row][1].model;
  with.look = &items_[row][1].look;
  with.place = place_of(at, ge::shooter::angle_vectors({0, power ? clock.ring : 0, 0}), grown);
  with.lit_at = with.place.origin;
  ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, with, eyes_);
}

// A model stood as its entity stands: one of its own, or the second one a platform carries.
void Q3Things::add_prop(const ThingsFrame& f, const Q3SceneProp& prop) {
  if (prop.model <= 0 || size_t(prop.model) >= props_.size()) return;
  const Thing* thing = props_[size_t(prop.model)].get();
  if (thing == nullptr) return;
  if (!fits(q3_size_of(thing->model).times(eyes_.through != nullptr ? 2 : 1))) return;
  ca::Q3ModelOnFrame on;
  on.model = &thing->model;
  on.look = &thing->look;
  on.place = place_of(prop.origin, ge::shooter::angle_vectors(prop.angles));
  on.lit_at = on.place.origin;
  ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, on, eyes_);
}

// A picture `radius` to each side, turned to face `eye`, in no colour of its own.
void Q3Things::add_picture(const ba::SceneEye& eye, const Vec3f& at, float radius, int32_t material,
                           uint8_t shown, uint8_t tint) {
  if (material < 0) return;
  ba::PlacedMesh mesh;
  mesh.material = uint32_t(material);
  mesh.shown = shown;
  for (uint8_t& c : mesh.colour) c = tint;
  add_q3_picture(list_, eye, at, radius, 0, mesh);
}

// The frame's fresh blood pinned to the skin of the figure it was struck from, and every wound
// drawn where its figure's skin stands now: a dark hole, the blood stained round it. A figure that
// got up again (a respawn) is whole.
void Q3Things::add_wounds(const Q3Scene& scene) {
  const std::span<const ba::PlacedMesh> placed = list_.placed();
  const auto skin = [&](size_t row) {
    const ThingsCaster& c = casters_[row];
    return placed.subspan(c.first, c.count);
  };
  for (size_t row = 0; row < cast_.size(); ++row) {
    const Cast& c = cast_[row];
    bool& dead = was_dead_[c.entity];
    if (dead && !c.dead)
      std::erase_if(wounds_, [&](const Wound& w) { return w.entity == c.entity; });
    dead = c.dead;
  }
  for (const Q3SceneEffect& e : scene.effects) {
    if (e.kind != Q3EffectKind::blood || !e.fresh || e.owner < 0) continue;
    for (size_t row = 0; row < cast_.size(); ++row) {
      if (cast_[row].client != e.owner) continue;
      const float at[3] = {e.at.x, e.at.y, e.at.z};
      Wound w;
      w.entity = cast_[row].entity;
      w.born_ms = e.born_ms;
      if (!q3_wound_pin(skin(row), at, kWoundReach, &w.pin)) break;
      if (wounds_.size() >= kMostWounds) wounds_.erase(wounds_.begin());
      wounds_.push_back(w);
      break;
    }
  }
  std::erase_if(wounds_, [&](const Wound& w) {
    return scene.time_ms - w.born_ms > kQ3MarkLifeMs || w.born_ms > scene.time_ms;
  });
  // Where each is now, read before the list grows (its meshes move as it does).
  struct Spot {
    float at[3], facing[3];
    int32_t age_ms;
  };
  std::vector<Spot> spots;
  for (const Wound& w : wounds_) {
    for (size_t row = 0; row < cast_.size(); ++row) {
      if (cast_[row].entity != w.entity) continue;
      Spot s{};
      s.age_ms = scene.time_ms - w.born_ms;
      if (q3_wound_place(skin(row), w.pin, s.at, s.facing)) spots.push_back(s);
      break;
    }
  }
  if (spots.empty()) return;
  const auto lay = [&](int32_t material, float radius, bool stain) {
    if (material < 0 || !fits(Size{1, uint32_t(4 * spots.size()), uint32_t(6 * spots.size())}))
      return;
    ba::PlacedMesh mesh;
    mesh.material = uint32_t(material);
    const ca::Q3MeshList::Open open =
        list_.add(mesh, uint32_t(4 * spots.size()), uint32_t(6 * spots.size()));
    for (size_t n = 0; n < spots.size(); ++n) {
      const Spot& s = spots[n];
      // Two ways along the skin, square to its facing.
      const float* f = s.facing;
      const float up[3] = {std::abs(f[2]) < 0.9f ? 0.0f : 1.0f, 0,
                           std::abs(f[2]) < 0.9f ? 1.0f : 0};
      float u[3] = {up[1] * f[2] - up[2] * f[1], up[2] * f[0] - up[0] * f[2],
                    up[0] * f[1] - up[1] * f[0]};
      const float ul = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
      for (float& c : u) c /= ul;
      const float v[3] = {f[1] * u[2] - f[2] * u[1], f[2] * u[0] - f[0] * u[2],
                          f[0] * u[1] - f[1] * u[0]};
      const std::array<uint8_t, 4> rgba =
          stain ? q3_stain_colour(s.age_ms) : q3_mark_colour(Q3Mark::bullet, s.age_ms, {1, 1, 1});
      static constexpr float kCorner[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
      for (uint32_t c = 0; c < 4; ++c) {
        ba::SceneVertex& out = open.vertices[n * 4 + c];
        for (size_t k = 0; k < 3; ++k) {
          out.pos[k] =
              s.at[k] + f[k] * kWoundLift + radius * (kCorner[c][0] * u[k] + kCorner[c][1] * v[k]);
          out.nrm[k] = f[k];
        }
        out.st[0] = 0.5f + 0.5f * kCorner[c][0];
        out.st[1] = 0.5f + 0.5f * kCorner[c][1];
        out.lm[0] = out.lm[1] = 0;
        std::copy(rgba.begin(), rgba.end(), out.rgba);
      }
      const auto v0 = uint32_t(n * 4);
      const uint32_t tri[6] = {v0, v0 + 1, v0 + 2, v0, v0 + 2, v0 + 3};
      std::copy(std::begin(tri), std::end(tri), open.indices.begin() + std::ptrdiff_t(n * 6));
    }
  };
  lay(wound_stain_, kWoundStain, true);
  lay(wound_hole_, kWoundHole, false);
}

void Q3Things::add_shot(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneShot& shot) {
  if (shot.weapon <= gc::kQ3WeaponNone || shot.weapon >= gc::kQ3TeamArenaWeaponCount) return;
  if (!fits(shot_size_.times(2))) return;
  if (shot.weapon == gc::kQ3PlasmaGun) {
    // Each view sees it face on.
    add_picture(eyes_.eye, shot.origin, kPlasmaRadius, plasma_, eyes_.through != nullptr ? 1 : 0);
    if (eyes_.through != nullptr) {
      add_picture(*eyes_.through, shot.origin, kPlasmaRadius, plasma_, 2);
    }
    return;
  }
  if (!missile_read_[size_t(shot.weapon)]) return;
  const bool blue = shot.weapon == gc::kQ3ProxLauncher && shot.team == gc::kQ3TeamBlue;
  const Thing& missile = blue && blue_mine_read_ ? blue_mine_ : missiles_[size_t(shot.weapon)];
  ca::Q3ModelOnFrame on;
  on.model = &missile.model;
  on.look = &missile.look;
  on.place.origin = {shot.origin.x, shot.origin.y, shot.origin.z};
  // Along the way it left (a grenade keeps that through its arc; one at rest points up), and
  // turning a whole degree every four milliseconds; a hook and a shot at rest do not turn.
  const Vec3f way = shot.resting ? Vec3f{} : shot.launch == Vec3f{} ? shot.velocity : shot.launch;
  const float flight[3] = {way.x, way.y, way.z};
  float axis[3][3];
  const bool still = shot.hook || shot.resting;
  q3_shot_axes(flight, still ? 0.0f : float(scene.time_ms >> 2), axis);
  for (size_t a = 0; a < 3; ++a) {
    for (size_t k = 0; k < 3; ++k) on.place.axis[a][k] = axis[a][k];
  }
  // A mine at rest is drawn by its entity's own turn, not along the way it flew.
  if (shot.resting && shot.weapon == gc::kQ3ProxLauncher)
    on.place = place_of(shot.origin, ge::shooter::angle_vectors(shot.angles));
  on.lit_at = on.place.origin;
  const auto first = uint32_t(list_.size());
  ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, on, eyes_);
  // A rocket or a grenade going by throws its shadow too.
  if (list_.size() > first) thing_casters_.push_back({first, uint32_t(list_.size()) - first});
}

}  // namespace detail::q3_things

}  // namespace shooters_edge::client
