// Quake III Arena's things in the classic picture, as meshes (q3_things.hpp): a figure with its
// head, legs, weapon and barrel, the carried flags, marks, items, props, the wounds and the shots.
//
// ge:summary Quake III's things as the frame's meshes: figures, flags, items, props, wounds, shots
// ge:keywords q3 q3-things figure item missile shell barrel wounds fallen
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#include "shooter/body_boxes.hpp"
#include "shooter/signs.hpp"
#include "shooters_edge/client/world/item_motion.hpp"
#include "shooters_edge/games/q3/client/q3_things_internal.hpp"

#include <bit>
#include <cmath>

#include <cstring>
#include <numbers>
#include "core/libm/libm.hpp"

#include "prof/zones.hpp"
#include "shooters_edge/classic/enhance/hologram.hpp"
#include "shooters_edge/client/effects/burning.hpp"
#include "shooters_edge/client/figures/model_filters.hpp"
#include "shooters_edge/games/q3/defs/q3_worn_powers.hpp"

namespace shooters_edge::client {

using namespace detail::q3_things;

namespace detail::q3_things {

// v_body: what of the viewer's own figure is its arms, units from its origin and over it: reaching
// out to the gun in front (`Q3OwnCut::ahead`, `over_z`) or out to a side past the chest
// (`Q3OwnCut::side`; the player models' chests are 12 to 14 across).
constexpr float kOwnReachUnits = 7, kOwnReachOver = 2, kOwnSideUnits = 7;

// A death that began this long ago or less is one the viewer saw begin (ms).
constexpr int32_t kDyingMs = 200;

void Q3Things::place_feet(const mo::Model& legs, int before, int frame, float back,
                          const mo::TagPose& at, float middle_z, ThingsCaster& out) {
  if (legs.frames.empty()) return;
  const auto [found, fresh] = feet_.try_emplace(&legs);
  if (fresh) {
    std::vector<std::span<const float>> frames;
    frames.reserve(legs.frames.size());
    for (const mo::Frame& f : legs.frames) frames.emplace_back(f.positions);
    found->second = mo::find_feet(frames, mo::kFileAxes);
  }
  const mo::Feet& feet = found->second;
  const auto positions = [&](int f) {
    return legs.frames[size_t(std::clamp(f, 0, int(legs.frames.size()) - 1))].positions.data();
  };
  const auto world = [&](const std::array<float, 3>& p, size_t k) {
    return (at.origin[k] + p[0] * at.axis[0][k] + p[1] * at.axis[1][k] + p[2] * at.axis[2][k]) *
           float(ge::bsp::kUnitM);
  };
  out.foot_count = int(std::min(feet.feet.size(), out.foot.size()));
  out.stands_at = (middle_z + ge::shooter::kPlayerMins.z) * float(ge::bsp::kUnitM);
  for (size_t i = 0; i < size_t(out.foot_count); ++i) {
    // `back`: the share of the frame before still seen.
    const mo::FootPose in =
        mo::foot_in(feet, i, positions(frame), positions(before), back, mo::kFileAxes);
    out.foot[i] = {{world(in.at, 0), world(in.at, 2), world(in.at, 1)},
                   in.lift * float(ge::bsp::kUnitM)};
  }
}

void Q3Things::add_figure(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig) {
  // Team Arena's sphere is seen round its holder, by the holder's own eyes too.
  looks_.add_around(f, scene, fig, eyes_, list_, room_);
  const Figure* look = figure_of(*f.fx, fig.client);
  if (look == nullptr) {
    // No figure was read for the viewer: the weapon in their hands is drawn all the same, at
    // rest (in front of the eye alone, whatever a mirror or a portal shows).
    if (fig.own) {
      const float roll = q3_barrel_angle(memory_[fig.entity].barrel, scene.time_ms, fig.firing);
      add_own_weapon(f, scene, fig, nullptr, {}, roll);
    }
    return;
  }
  Remembered& memory = memory_[fig.entity];
  memory.at = fig.origin;
  if (fig.own) own_entity_ = fig.entity;
  gc::Q3FigureInput in = fig.pose;
  in.now_ms = scene.time_ms;
  // His own body seen from his eyes (v_body): the torso stays upright while the head looks down.
  if (fig.own && eyes_.through == nullptr && f.fx != nullptr && f.fx->body.on) in.view[0] = 0;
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
    // A film's dead come to later: as far into its clip as it was.
    const int32_t into = fig.death.told() ? int32_t(fig.death.pose_s * 1000) : 0;
    gc::q3_reset_part(look->files.table, memory.figure.legs, in.legs_anim, scene.time_ms - into);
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
  // cl_deadbodyfilter: a body is gone once it has come down, limp or not (fallen_hidden).
  const int32_t lies = fig.pose.legs_anim & ~gc::kQ3AnimToggle;
  const bool falling =
      lies == gc::kQ3AnimDeath1 || lies == gc::kQ3AnimDeath2 || lies == gc::kQ3AnimDeath3;
  if (!fig.own && f.picture != nullptr && f.picture->dead_body_filter &&
      lies >= gc::kQ3AnimDeath1 && lies <= gc::kQ3AnimDead3 &&
      (!falling || scene.time_ms - memory.figure.legs.clip_from >= int32_t(kBodyShownS * 1000)))
    return;
  // Every player in another game's figure (cr_player): its one piece, no ragdoll, no wounds.
  if (const Q3WornFigure* worn =
          f.picture != nullptr ? q3_worn_figure(worn_figures_, f.picture->all_figures) : nullptr) {
    if ((fig.powers & 1 << gc::kQ3PowerInvisibility) == 0)
      effects_.stands(fig.origin, memory.figure.legs_yaw.angle);
    add_carried_flags(f, fig);
    add_mark(f, fig);
    const float roll = q3_barrel_angle(memory.barrel, scene.time_ms, fig.firing);
    // The gun in the viewer's hands stays in front of his eyes while a mirror or a portal shows
    // his figure.
    if (fig.own) add_own_weapon(f, scene, fig, &look->files.table, pose, roll);
    if (fig.own && eyes_.through == nullptr) return;
    add_worn_figure(f, scene, fig, *worn, memory);
    return;
  }
  // The body he left: drawn with the others (add_fallen).
  const int32_t anim = fig.pose.legs_anim & ~gc::kQ3AnimToggle;
  const bool dying =
      anim == gc::kQ3AnimDeath1 || anim == gc::kQ3AnimDeath2 || anim == gc::kQ3AnimDeath3;
  const int32_t body =
      fig.death.told()
          ? fallen_.meet_told(fig, look->fallen, pose)
          : fallen_.meet(
                {.entity = fig.entity,
                 .look = look->fallen,
                 .pose = &pose,
                 .origin = fig.origin,
                 .velocity = {fig.pose.velocity[0], fig.pose.velocity[1], fig.pose.velocity[2]},
                 .dead = anim >= gc::kQ3AnimDeath1 && anim <= gc::kQ3AnimDead3,
                 .dying = dying && scene.time_ms - memory.figure.legs.clip_from < kDyingMs});
  // Whoever can be seen casts a shadow, the viewer's own figure too.
  const bool in_pieces = fig.death.told() && fig.death.gibbed;
  if ((fig.powers & 1 << gc::kQ3PowerInvisibility) == 0 && !in_pieces) {
    // A fallen body's lies under its middle.
    Vec3f under = fig.origin;
    if (body >= 0) {
      const Vec3f middle = fallen_.middle(body);
      under.x = middle.x, under.y = middle.y;
    }
    effects_.stands(under, memory.figure.legs_yaw.angle);
  }
  // Haste puffs at the feet of a figure running, forward or back.
  const int32_t legs = fig.pose.legs_anim & ~gc::kQ3AnimToggle;
  if (fig.pose.haste && !powers_drawn_ && !fig.pose.dead &&
      (legs == gc::kQ3LegsRun || legs == gc::kQ3LegsBack))
    effects_.hurries(fig.entity, fig.origin);
  add_carried_flags(f, fig);
  add_mark(f, fig);
  if (body < 0 && in_pieces) return;  // his pieces are all there is
  if (body >= 0) {
    // The weapon fell from his hands: the game drops it as an item. The gun in front of his own
    // eyes stays, unless they ride his body (v_deathcam).
    if (fig.own && !f.fx->own_body)
      add_own_weapon(f, scene, fig, &look->files.table, pose,
                     q3_barrel_angle(memory.barrel, scene.time_ms, fig.firing));
    return;
  }

  ca::Q3FigureOnFrame on;
  static_cast<ca::Q3FrameEyes&>(on) = eyes_;
  // The viewer's own stands where the eye is: seen in a mirror or through a portal alone. With
  // v_body (FxFrame::body) and no such view this frame, he sees it below him: no head, nothing
  // held but the gun in his hands.
  const bool own_body = fig.own && eyes_.through == nullptr && f.fx != nullptr && f.fx->body.on;
  on.shown = fig.own && !own_body ? 2 : 0;
  on.headless = own_body;
  if (own_body) {  // cut at the neck and the arms left out (the held weapon's hands are there)
    const double yaw = double(memory.figure.torso_yaw.angle) * (std::numbers::pi / 180.0);
    on.cut.on = true;
    on.cut.neck_z = float(f.fx->body.cut_y / ge::bsp::kUnitM);
    on.cut.at[0] = fig.origin.x;
    on.cut.at[1] = fig.origin.y;
    on.cut.forward[0] = float(std::cos(yaw));
    on.cut.forward[1] = float(std::sin(yaw));
    on.cut.ahead = kOwnReachUnits;
    on.cut.over_z = fig.origin.z + kOwnReachOver;
    on.cut.side = kOwnSideUnits;
  }
  Size need = look->size;
  need += arm_size_;
  uint32_t copies = 1;
  if ((fig.powers & 1 << gc::kQ3PowerInvisibility) != 0) {
    on.material = shells_.unseen;
  } else if (!powers_drawn_) {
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
  // The viewer's own is drawn from his eyes only under v_body.
  const bool own_view = fig.own && !own_body;
  const bool own_hidden = own_view && eyes_.through == nullptr;
  // A mirror or a portal in view shows his figure, and the gun in his hands stays in front of his
  // eyes all the same (the frame's own view alone draws it).
  if (own_view && eyes_.through != nullptr)
    add_own_weapon(f, scene, fig, &look->files.table, pose,
                   q3_barrel_angle(memory.barrel, scene.time_ms, fig.firing));
  if (own_hidden || !fits(need.times(copies))) {
    // Not drawn, yet its barrel's clock runs on.
    const float roll = q3_barrel_angle(memory.barrel, scene.time_ms, fig.firing);
    if (own_hidden) add_own_weapon(f, scene, fig, &look->files.table, pose, roll);
    return;
  }
  const std::array<float, 3> origin{fig.origin.x, fig.origin.y, fig.origin.z};
  // Its meshes throw its shadow under the moving lights, as it lies or stands; an unseen one's
  // shimmer throws none.
  const auto first = uint32_t(list_.size());
  const auto casts = [&](const mo::TagPose& at_legs) {
    if ((fig.powers & 1 << gc::kQ3PowerInvisibility) != 0 || list_.size() <= first) return;
    casters_.push_back({.first = first,
                        .count = uint32_t(list_.size()) - first,
                        .entity = fig.entity,
                        .powers = gc::q3_worn(fig.powers, fig.red_team)});
    if (!look->files.legs.levels.empty())
      place_feet(look->files.legs.levels[0], pose.legs_before, pose.legs_frame, pose.legs_back,
                 at_legs, fig.origin.z, casters_.back());
    cast_.push_back(
        {fig.client, fig.entity, anim >= gc::kQ3AnimDeath1 && anim <= gc::kQ3AnimDead3});
  };
  mo::TagPose gun;
  if (fig.moved != nullptr) {
    gun = gc::q3_place_figure(pose, look->files.legs.levels[0], look->files.torso.levels[0], origin)
              .torso;
    on.moved = moved_figures_.wear({.entity = fig.entity,
                                    .files = &look->files,
                                    .head = look->head.get(),
                                    .body = fallen_.bones(look->fallen),
                                    .pose = &pose,
                                    .origin = origin},
                                   *fig.moved, gun);
  }
  const gc::Q3FigurePlaces at = ca::add_q3_figure(list_, f.map->light_grid, *f.look, look->files,
                                                  look->look, pose, origin, on);
  if (own_body) {
    casts(at.legs);
    add_own_weapon(f, scene, fig, &look->files.table, pose,
                   q3_barrel_angle(memory.barrel, scene.time_ms, fig.firing));
    return;
  }
  looks_.add_worn(f, scene, fig, at.torso, eyes_, list_, room_);
  add_held(f, fig, on, fig.moved != nullptr ? gun : at.torso, look->files.torso, pose.torso_before,
           pose.torso_frame, pose.torso_back, memory, scene.time_ms);
  casts(at.legs);
}

void Q3Things::add_fallen(const ThingsFrame& f, const Q3Scene& scene) {
  // A film's pictures are often through nobody's eyes: no body is the viewer's own then.
  const bool nobodys =
      f.fx->told_deaths && std::ranges::none_of(scene.figures, [](const auto& g) { return g.own; });
  fallen_.draw(f, list_, room_, eyes_, nobodys ? -1 : own_entity_, f.fx->own_body);
  for (const Q3Fallen::Laid& l : fallen_.laid())  // the wounds he had are his body's
    for (Wound& w : wounds_)
      if (w.entity == l.entity) w.entity = body_id(l.serial);
  for (const FallenMeshes::Drawn& d : fallen_.drawn()) {
    casters_.push_back({d.first, d.count, d.entity});
    cast_.push_back({d.entity, body_id(d.serial), true});
  }
}

void Q3Things::add_worn_figure(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
                               const Q3WornFigure& body, Remembered& memory) {
  const Q3WornPose pose =
      q3_worn_pose(body.runs, fig.pose.legs_anim, fig.pose.torso_anim, memory.worn, scene.time_ms);
  // A power's shell is the figure drawn again in its material, as over the game's own figure.
  std::array<int32_t, 4> drawn_as{-1, -1, -1, -1};
  size_t copies = 1;
  if ((fig.powers & 1 << gc::kQ3PowerInvisibility) != 0) {
    drawn_as[0] = shells_.unseen;
  } else if (!powers_drawn_) {
    if ((fig.powers & 1 << gc::kQ3PowerQuad) != 0)
      drawn_as[copies++] = fig.red_team && shells_.red_quad >= 0 ? shells_.red_quad : shells_.quad;
    if ((fig.powers & 1 << gc::kQ3PowerRegeneration) != 0 &&
        scene.time_ms / kRegenBlinkMs % 10 == 1)
      drawn_as[copies++] = shells_.regen;
    if ((fig.powers & 1 << gc::kQ3PowerBattleSuit) != 0) drawn_as[copies++] = shells_.suit;
  }
  Size need = q3_size_of(body.body.model);
  if (body.has_weapon) need += q3_size_of(body.weapon.model);
  if (!fits(need.times(uint32_t(copies) * (eyes_.through != nullptr ? 2 : 1)))) return;
  // It faces the way its legs do; the view's pitch tips none of it.
  const ge::shooter::ViewAxes turned =
      ge::shooter::angle_vectors({0, memory.figure.legs_yaw.angle, 0});
  const auto first = uint32_t(list_.size());
  for (size_t copy = 0; copy < copies; ++copy) {
    for (const Thing* part : {&body.body, body.has_weapon ? &body.weapon : nullptr}) {
      if (part == nullptr) continue;
      ca::Q3ModelOnFrame on;
      on.model = &part->model;
      on.look = &part->look;
      on.before = pose.before, on.frame = pose.frame, on.back = pose.back;
      on.place = place_of(fig.origin, turned);
      on.lit_at = on.place.origin;
      on.shown = fig.own ? 2 : 0;  // the viewer's own: seen in a mirror or through a portal alone
      on.material = drawn_as[copy];
      ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, on, eyes_);
    }
  }
  if ((fig.powers & 1 << gc::kQ3PowerInvisibility) != 0 || list_.size() <= first) return;
  casters_.push_back({.first = first,
                      .count = uint32_t(list_.size()) - first,
                      .entity = fig.entity,
                      .powers = gc::q3_worn(fig.powers, fig.red_team)});
  if (!body.body.model.levels.empty())
    place_feet(body.body.model.levels[0], pose.before, pose.frame, pose.back,
               place_of(fig.origin, turned), fig.origin.z, casters_.back());
  const int32_t anim = fig.pose.legs_anim & ~gc::kQ3AnimToggle;
  cast_.push_back({fig.client, fig.entity, anim >= gc::kQ3AnimDeath1 && anim <= gc::kQ3AnimDead3});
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

// The one mark over a figure's head, by the table every game's signs go by (shooter/signs.hpp):
// the first that holds of a lost connection, talking, an award just won, and (alive, in a team
// game) being on the viewer's team. The viewer's own is seen through a mirror or a portal alone.
// Under r_carrier_mark the banner of a flag he carries hangs there too, below it.
void Q3Things::add_mark(const ThingsFrame& f, const Q3SceneFigure& fig) {
  namespace sh = ge::shooter;
  static constexpr sh::SignRule kRules[kMarkCount] = {
      {gc::kQ3EfConnection, 0},
      {gc::kQ3EfTalk, 1},
      {gc::kQ3EfAwardImpressive, 2},
      {gc::kQ3EfAwardExcellent, 3},
      {gc::kQ3EfAwardGauntlet, 4},
      {gc::kQ3EfAwardDefend, 5},
      {gc::kQ3EfAwardAssist, 6},
      {gc::kQ3EfAwardCapture, 7},
      {0, int(kMarkCount) - 1, sh::SignSeen::side, true}};  // a team mate's own
  const auto hang = [&](int32_t material, float lift, float radius) {
    if (material < 0 || !fits(shot_size_.times(2))) return;
    const Vec3f at = fig.origin + Vec3f{0, 0, lift};
    const bool second = eyes_.through != nullptr;
    if (!fig.own) add_picture(eyes_.eye, at, radius, material, second ? 1 : 0, 255);
    if (second) add_picture(*eyes_.through, at, radius, material, 2, 255);
  };
  const bool dead = (fig.marks & gc::kQ3EfDead) != 0;
  float carried = 0;  // the height a carrier's mark takes
  constexpr int32_t kFlags =
      1 << gc::kQ3PowerRedFlag | 1 << gc::kQ3PowerBlueFlag | 1 << gc::kQ3PowerNeutralFlag;
  if (f.picture != nullptr && f.picture->overhead.carriers && !dead && (fig.powers & kFlags) != 0) {
    const std::span<const gc::Q3Item> table = gc::q3_items(true);
    const int32_t legs = fig.pose.legs_anim & ~gc::kQ3AnimToggle;
    const bool low = legs == gc::kQ3LegsWalkCrouched || legs == gc::kQ3LegsIdleCrouched;
    constexpr sh::SignShape kShape{.radius = 9, .gap = 5};
    for (size_t row = 1; row < table.size() && row < banners_.size() && carried == 0; ++row) {
      if (table[row].kind != gc::kQ3ItemTeam || (fig.powers & 1 << table[row].tag) == 0) continue;
      hang(banners_[row],
           sh::sign_lift(low ? sh::kQ3Body.crouch_top : sh::kQ3Body.stand_top, kShape),
           kShape.radius);
      carried = sh::sign_height(kShape);
    }
  }
  const bool friends = f.picture == nullptr || f.picture->q3fx.friend_marks;
  const int which = sh::sign_over(
      kRules,
      {.marks = uint32_t(fig.marks), .ally = fig.friend_of_viewer && friends, .dead = dead});
  if (which != sh::kNoSign) hang(marks_[size_t(which)], kMarkLift + carried, kMarkRadius);
}

void Q3Things::add_item(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneItem& item,
                        int32_t material) {
  if (item.item <= 0 || size_t(item.item) >= items_.size()) return;
  const size_t row = size_t(item.item);
  // Another game's look in this place (classic remix, q3_worn_things.hpp): its one model alone.
  const Q3WornLook* worn = q3_worn_look(worn_, wear_, item.item);
  if (!item_read_[row][0] && worn == nullptr) return;
  const Thing& drawn = worn != nullptr ? worn->thing : items_[row][0];
  Size need = q3_size_of(drawn.model);
  if (worn == nullptr) need += q3_size_of(items_[row][1].model);
  if (!fits(need.times(eyes_.through != nullptr ? 2 : 1))) return;
  const gc::Q3Item& kind = gc::q3_items(true)[row];
  // Under cg_simpleItems, all but a flag is its icon facing the eye where it rests: no bob, no
  // turn.
  if (f.picture != nullptr && f.picture->q3fx.simple_items && kind.kind != gc::kQ3ItemTeam &&
      icons_[row] >= 0) {
    if (material >= 0 || !fits(Size{2, 8, 12})) return;  // an icon comes back as it is
    add_picture(eyes_.eye, item.origin, kSimpleItemRadius, icons_[row],
                eyes_.through != nullptr ? 1 : 0, 255);
    if (eyes_.through != nullptr)
      add_picture(*eyes_.through, item.origin, kSimpleItemRadius, icons_[row], 2, 255);
    return;
  }
  const Q3ItemClock clock = q3_item_clock(scene.time_ms, item.entity);
  const bool health = kind.kind == gc::kQ3ItemHealth;
  // Another game's item turns as that game's do, or lies still, and never bobs.
  const bool own_motion = worn != nullptr && worn->own_motion;
  const float own_turn =
      worn != nullptr && worn->turns ? item_turn(double(scene.time_ms) * 0.001) : item.angles.y;
  const ge::shooter::ViewAxes turned = ge::shooter::angle_vectors({0,
                                                                   own_motion ? own_turn
                                                                   : health   ? clock.turn_fast
                                                                              : clock.turn,
                                                                   0});
  Vec3f at = item.origin;
  if (!own_motion) at.z += clock.lift;
  // One that came back for taking grows to its size over a second (not after its hologram).
  const float grown = !holograms_ && item.back_ms >= 0 && item.back_ms < kItemGrowMs
                          ? float(item.back_ms) / kItemGrowMs
                          : 1.0f;
  float scale = grown;
  if (worn != nullptr) {
    at.z += float(worn->lift);
  } else if (kind.kind == gc::kQ3ItemWeapon && kind.tag > 0 &&
             kind.tag < gc::kQ3TeamArenaWeaponCount) {
    // A weapon's model is made about its grip: it turns about its middle here.
    const std::array<float, 3>& middle = arms_[size_t(kind.tag)].middle;
    at = at - turned.forward * middle[0] + turned.right * middle[1] - turned.up * middle[2];
    at.z += kWeaponItemLift;
    scale = grown * kWeaponItemScale;
  }
  ca::Q3ModelOnFrame on;
  on.model = &drawn.model;
  on.look = &drawn.look;
  on.place = place_of(at, turned, scale);
  on.lit_at = on.place.origin;
  on.material = material;
  if (worn != nullptr && worn->glows) {  // its light's pulse
    const float gain = 1 + item_pulse(double(scene.time_ms) * 0.001);
    const auto lit = uint8_t(std::lround(255 * gain / (1 + kItemPulse)));
    on.colour[0] = on.colour[1] = on.colour[2] = lit;
  }
  const auto first = uint32_t(list_.size());
  ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, on, eyes_);
  // It throws its shadow under the moving lights (the sphere or ring with it, mostly light, not);
  // a hologram none.
  if (material < 0 && list_.size() > first)
    thing_casters_.push_back({.first = first,
                              .count = uint32_t(list_.size()) - first,
                              .thing = item.entity,
                              .power = gc::item_power(kind.models[0])});

  // What goes with it: a health's sphere standing still, a power-up's ring turning the other way.
  const bool power = kind.kind == gc::kQ3ItemPowerup;
  if (worn != nullptr || !item_read_[row][1] || (!health && !power)) return;
  if (power) at.z += kRingLift;
  ca::Q3ModelOnFrame with;
  with.model = &items_[row][1].model;
  with.look = &items_[row][1].look;
  with.place = place_of(at, ge::shooter::angle_vectors({0, power ? clock.ring : 0, 0}), grown);
  with.lit_at = with.place.origin;
  with.material = material;
  ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, with, eyes_);
}

// Each item coming back within the hologram's lead (classic/enhance/hologram.hpp): its likeness in
// the blue shell where it will lie, and over the last of it the item itself under that shell, so
// the real one takes its place with no step.
void Q3Things::add_returning(const ThingsFrame& f, const Q3Scene& scene) {
  if (!holograms_ || shells_.hologram < 0) return;
  for (const Q3SceneReturning& r : scene.returning) {
    const ge::classic::HologramLook h =
        ge::classic::hologram_look(double(r.left_ms) / 1000.0, double(scene.time_ms) / 1000.0);
    if (!h.shown) continue;
    Q3SceneItem item;
    item.entity = r.entity;
    item.item = r.item;
    item.origin = r.origin;
    item.angles = r.angles;
    add_item(f, scene, item, shells_.hologram);
    if (h.blue < 0.5f) add_item(f, scene, item);
  }
}

// A model stood as its entity stands: one of its own, or the second one a platform carries.
void Q3Things::add_prop(const ThingsFrame& f, const Q3SceneProp& prop) {
  if (prop.model <= 0 || size_t(prop.model) >= props_.size()) return;
  const Thing* thing = props_[size_t(prop.model)].get();
  if (thing == nullptr) return;
  if (!fits(q3_size_of(thing->model).times(eyes_.through != nullptr ? 2 : 1))) return;
  const CastsNone none(list_, prop.moves);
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

void Q3Things::warp_arrivals(const ThingsFrame& f) {
  if (f.fx == nullptr || f.classic) return;
  for (const Placed& body : f.fx->game_bodies) {
    if (body.warp.shown >= 1) continue;
    // The shared effects number a figure one past the game's entity.
    for (const ThingsCaster& c : casters_) {
      if (c.entity + 1 != body.entity) continue;
      // Its sweep in the map's axes (z up), where the shared effects' are the engine's (y up).
      ge::render::MorphWarp warp = body.warp;
      warp.axis[1] = body.warp.axis[2];
      warp.axis[2] = body.warp.axis[1];
      const float from[3] = {body.origin.x, body.origin.y, body.origin.z};
      list_.warp(c.first, c.count, warp, from);
      break;
    }
  }
}

void Q3Things::char_burning(const ThingsFrame& f) {
  if (f.burning == nullptr || f.classic) return;
  for (const ThingsCaster& c : casters_) {
    if (c.entity < 0) continue;
    // The burning number a figure as the shared effects do, one past the game's entity.
    const ge::render::MorphBurn burn = burn_skin_of(*f.burning, c.entity + 1);
    if (burn.charred > 0 || burn.embers > 0 || burn.etched > 0) list_.burn(c.first, c.count, burn);
  }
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
      if (!q3_wound_pin(skin(row), at, kWoundReach, &w.pin)) continue;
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
  // Quake II's hook (classic remix): the model its entity names.
  const Thing* const named = shot.model > 0 && size_t(shot.model) < props_.size()
                                 ? props_[size_t(shot.model)].get()
                                 : nullptr;
  if (!fits(shot_size_.times(2))) return;
  const CastsNone none(list_);  // nothing that flies as a shot casts a shadow
  // Another game's missile in the slot's place: its own model, along the way it flies.
  const Q3WornArm* worn = worn_arm(shot.weapon);
  if (worn != nullptr && !worn->has_missile) worn = nullptr;
  // The shared ball of light flies in its place (world_fx_orbs.cpp).
  if (worn == nullptr && shared_.trails && !shot.hook &&
      (shot.weapon == gc::kQ3PlasmaGun || shot.weapon == gc::kQ3Bfg))
    return;
  if (worn == nullptr && shot.weapon == gc::kQ3PlasmaGun) {
    constexpr double kBoltM = 0.1;
    const float map[3] = {shot.origin.x, shot.origin.y, shot.origin.z};
    double at[3];
    ge::bsp::to_engine(map, at);
    touches_.push_back(small_figure(shot.entity + 1, at, kBoltM, ge::water::Matter::energy));
    // Each view sees it face on.
    add_picture(eyes_.eye, shot.origin, kPlasmaRadius, plasma_, eyes_.through != nullptr ? 1 : 0);
    if (eyes_.through != nullptr) {
      add_picture(*eyes_.through, shot.origin, kPlasmaRadius, plasma_, 2);
    }
    return;
  }
  if (worn == nullptr && named == nullptr && !missile_read_[size_t(shot.weapon)]) return;
  const bool blue = shot.weapon == gc::kQ3ProxLauncher && shot.team == gc::kQ3TeamBlue;
  const bool burning =
      shared_.trails && burning_rocket_read_ && !shot.hook && shot.weapon == gc::kQ3RocketLauncher;
  const Thing& missile = named != nullptr          ? *named
                         : worn != nullptr         ? worn->missile
                         : burning                 ? burning_rocket_
                         : blue && blue_mine_read_ ? blue_mine_
                                                   : missiles_[size_t(shot.weapon)];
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
  if (named != nullptr) on.place = place_of(shot.origin, ge::shooter::angle_vectors(shot.angles));
  // A mine at rest is drawn by its entity's own turn, not along the way it flew.
  if (shot.resting && shot.weapon == gc::kQ3ProxLauncher)
    on.place = place_of(shot.origin, ge::shooter::angle_vectors(shot.angles));
  on.lit_at = on.place.origin;
  const auto first = uint32_t(list_.size());
  ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, on, eyes_);
  // A rocket or a grenade going by throws its shadow too.
  if (list_.size() <= first) return;
  const bool charge = worn == nullptr && shot.weapon == gc::kQ3Bfg;
  thing_casters_.push_back({first, uint32_t(list_.size()) - first, -1, shot.entity,
                            charge ? ge::water::Matter::energy : ge::water::Matter::metal});
}

}  // namespace detail::q3_things

}  // namespace shooters_edge::client
