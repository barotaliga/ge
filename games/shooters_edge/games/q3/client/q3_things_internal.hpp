// Quake III Arena's things in the classic picture, the parts their files share (q3_things.hpp):
// the models' places, the muzzle's light, and the things' state between frames (`Q3Things`). Not
// part of the public API.
//
// ge:summary Quake III's scene as meshes and lights: the things' state q3_things*.cpp share
// ge:keywords q3 q3-things things-state
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#pragma once

#include "shooters_edge/games/q3/client/q3_things.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "bsp/app/grid_light.hpp"
#include "bsp/trace.hpp"
#include "core/libm/libm.hpp"
#include "detail/vec.hpp"
#include "morph/feet.hpp"
#include "morph/tags.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/held/worn_hand.hpp"
#include "shooters_edge/games/q3/client/q3_effect_meshes.hpp"
#include "shooters_edge/games/q3/client/q3_fallen.hpp"
#include "shooters_edge/games/q3/client/q3_game_screen.hpp"
#include "shooters_edge/games/q3/client/q3_glass_guns.hpp"
#include "shooters_edge/games/q3/client/q3_lent_scene.hpp"
#include "shooters_edge/games/q3/client/q3_marks.hpp"
#include "shooters_edge/games/q3/client/q3_model_meshes.hpp"
#include "shooters_edge/games/q3/client/q3_moved.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/client/q3_strikes.hpp"
#include "shooters_edge/games/q3/client/q3_team_arena_looks.hpp"
#include "shooters_edge/games/q3/client/q3_team_bases.hpp"
#include "shooters_edge/games/q3/client/q3_thing_read.hpp"
#include "shooters_edge/games/q3/client/q3_worn_effects.hpp"
#include "shooters_edge/games/q3/client/q3_worn_figure.hpp"
#include "shooters_edge/games/q3/client/q3_worn_things.hpp"
#include "shooters_edge/games/q3/client/q3_wounds.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_figure.hpp"
#include "shooters_edge/games/q3/defs/q3_figure_files.hpp"
#include "shooters_edge/games/q3/defs/q3_held.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"

namespace shooters_edge::client {
namespace detail::q3_things {
namespace gc = ge::classic;
namespace cc = ge::classic::content;
namespace ca = ge::classic::app;
namespace ba = ge::bsp::app;
namespace mo = ge::morph;
using ge::shooter::Vec3f;

constexpr double kRadians = 3.14159265358979323846 / 180.0;

// How many of each kind a frame has room for; what does not fit is left out, later entities first.
constexpr uint32_t kFigureRoom = 16, kItemRoom = 64, kShotRoom = 32, kPropRoom = 24;
constexpr size_t kPropNumbers = 256;      // the numbers a frame can name a model with
constexpr float kWeaponItemScale = 1.5f;  // a weapon lying about is drawn half as large again
constexpr float kWeaponItemLift = 8;      // and this much higher, units
constexpr int32_t kItemGrowMs = 1000;     // an item back for taking is this long growing
constexpr float kSimpleItemRadius = 14;   // an item's icon under cg_simpleItems, units to a side
constexpr float kRingLift = 12;           // a power-up's ring over the power-up
constexpr float kQuakeEyeOver = 22;       // Quake's eye over the player's middle, units
constexpr float kHiddenBoltDrop = 8;      // a bolt's start under the eye, own weapon hidden
constexpr float kPlasmaRadius = 16;       // the plasma ball's picture, half its side
constexpr float kMarkLift = 48, kMarkRadius = 10;  // the mark over a figure's head, units
constexpr size_t kMarkCount = 9;
// Wounds on a figure (q3_wounds.hpp): a hit pinned to skin this near where the blood was struck,
// the most kept, and the hole and the stain round it (units).
constexpr float kWoundReach = 16, kWoundHole = 1.6f, kWoundStain = 4.5f, kWoundLift = 0.35f;
constexpr size_t kMostWounds = 64;  // the lost connection, talking, six awards, a friend
constexpr float kFlagBehind = 16,
                kFlagLift = 16;     // a carried flag from its carrier's origin, units
constexpr float kFlashReach = 300;  // the muzzle's light, units
// Where that light stands from its figure's origin: about the muzzle of a weapon held level.
constexpr float kMuzzleAhead = 30, kMuzzleLift = 20;
constexpr float kCarriedReach = 200;          // a rocket's, the quad's and a flag's light, units
constexpr float kOwnEye = 26;                 // the viewer's eye over its figure's place, units
constexpr float kOwnMuzzle[3] = {14, 6, -8};  // its weapon's end from there: ahead, right, up
constexpr int32_t kRegenBlinkMs = 100;  // regeneration's shell shows one tenth of a second in ten

// An angle kept within one turn, in the steps an angle is sent in.
inline float one_turn(float degrees) {
  return float(int32_t(double(degrees) * (65536.0 / 360.0)) & 65535) * (360.0f / 65536.0f);
}

using Thing = Q3Thing;
using Size = Q3ThingSize;

// "railgun.md3" with `tail` before its ending: "railgun_barrel.md3".
inline std::string beside(std::string_view model, std::string_view tail) {
  const size_t dot = model.rfind('.');
  std::string name(model.substr(0, dot));
  name += tail;
  if (dot != std::string_view::npos) name += model.substr(dot);
  return name;
}

inline mo::TagPose place_of(const Vec3f& at, const ge::shooter::ViewAxes& turned, float scale = 1) {
  mo::TagPose p;
  p.origin = {at.x, at.y, at.z};
  p.axis = {{{turned.forward.x * scale, turned.forward.y * scale, turned.forward.z * scale},
             {-turned.right.x * scale, -turned.right.y * scale, -turned.right.z * scale},
             {turned.up.x * scale, turned.up.y * scale, turned.up.z * scale}}};
  return p;
}

// The held weapon seen through a lens of its own (r_viewmodel_fov) in the view's picture: `p`
// widened across and up the view from the eye by `k` (view/hand.hpp's gun_lens_k; 1: as it is),
// and with it everything hung on it.
inline mo::TagPose through_lens(mo::TagPose p, const Vec3f& eye, const ge::shooter::ViewAxes& view,
                                float k) {
  if (k == 1) return p;
  const auto widen = [&](float x, float y, float z) {
    const float ahead = x * view.forward.x + y * view.forward.y + z * view.forward.z;
    const Vec3f along = view.forward * (ahead * (1 - k));
    return std::array<float, 3>{x * k + along.x, y * k + along.y, z * k + along.z};
  };
  const std::array<float, 3> at =
      widen(p.origin[0] - eye.x, p.origin[1] - eye.y, p.origin[2] - eye.z);
  p.origin = {eye.x + at[0], eye.y + at[1], eye.z + at[2]};
  for (auto& a : p.axis) a = widen(a[0], a[1], a[2]);
  return p;
}

// A number 0..31 that changes from frame to frame and from entity to entity: a carried light's
// flicker.

// The colour of the light a weapon's muzzle casts while its flash shows.
inline std::array<float, 3> flash_colour(int32_t weapon) {
  switch (weapon) {
    case gc::kQ3Machinegun:
    case gc::kQ3Shotgun:
    case gc::kQ3Chaingun:
      return {1, 1, 0};
    case gc::kQ3GrenadeLauncher:
    case gc::kQ3ProxLauncher:
      return {1, 0.7f, 0};
    case gc::kQ3RocketLauncher:
    case gc::kQ3Nailgun:
      return {1, 0.75f, 0};
    case gc::kQ3Railgun:
      return {1, 0.5f, 0};
    case gc::kQ3Bfg:
      return {1, 0.7f, 1};
    default:  // the gauntlet, the lightning gun, the plasma gun, the grapple
      return {0.6f, 0.6f, 1};
  }
}

// The same while the slot holds one of Quake's or Quake II's (q3_worn_fx), as its own game lights
// it: Quake's all alike.
inline std::array<float, 3> flash_colour(const server::Q3Wear* wear, int32_t weapon) {
  if (!q3_worn_fx(wear, weapon)) return flash_colour(weapon);
  if (wear->id == "q1") return {1, 1, 1};
  switch (weapon) {
    case gc::kQ3GrenadeLauncher:
      return {1, 0.5f, 0};
    case gc::kQ3RocketLauncher:
      return {1, 0.5f, 0.2f};
    case gc::kQ3Railgun:
      return {0.5f, 0.5f, 1};
    case gc::kQ3Bfg:
      return {0, 1, 0};
    default:  // the blasters, the machinegun, the super shotgun, the chaingun
      return {1, 1, 0};
  }
}

inline float flicker(int32_t time_ms, int32_t entity) {
  uint32_t h = uint32_t(time_ms) * 2654435761u ^ uint32_t(entity) * 40503u;
  h ^= h >> 15;
  return float(h & 31u);
}

struct Figure {
  std::string key;  // the figure asked for, as one line (q3_figure_key)
  cc::Q3FigureFiles files;
  ca::Q3FigureLook look;
  Size size;
  uint32_t fallen = 0;              // its row of the fallen's looks
  std::unique_ptr<Q3HeadCut> head;  // its face cut for a film; null: none marked
};

// A weapon in a figure's hands: its item's model with what hangs on it.
struct Arm {
  int32_t item = 0;  // the item table's row whose first model is the weapon; 0: not read
  Thing barrel, flash;
  Thing hands;  // the tags the viewer's own weapon hangs on
  bool has_barrel = false, has_flash = false, has_hands = false;
  std::array<float, 3> middle{};  // of the weapon's model, what it turns about lying on the floor
  Size size;
};

struct Remembered {
  gc::Q3FigureMemory figure;
  Q3WornClock worn;  // its clock on another game's figure (cr_player)
  Q3BarrelSpin barrel;
  int32_t seen_ms = 0;
  bool known = false;
  ge::shooter::Vec3f at{};  // where it stood when last drawn (v_deathcam's burst is looked up here)
};

// While it stands the list's models cast no shadow (cg_shadows 2), then as before; `wanted` false:
// it changes nothing.
class CastsNone {
 public:
  explicit CastsNone(ca::Q3MeshList& list, bool wanted = true) : list_(list), was_(list.casts) {
    if (wanted) list_.casts = false;
  }
  ~CastsNone() { list_.casts = was_; }
  CastsNone(const CastsNone&) = delete;
  CastsNone& operator=(const CastsNone&) = delete;

 private:
  ca::Q3MeshList& list_;
  bool was_;
};

class Q3Things final : public WorldThings {
 public:
  bool read(const ThingsRead& r);
  ba::MeshRoom room() const override { return room_; }
  ThingsDrawn frame(const ThingsFrame& frame) override;
  bool stood_in() const override { return stood_in_; }
  ThingsMuzzle own_muzzle() const override {
    ThingsMuzzle m = own_muzzle_;
    m.end_drawn = tip_drawn_now_;
    m.end[0] = tip_now_.x, m.end[1] = tip_now_.y, m.end[2] = tip_now_.z;
    return m;
  }
  ThingsGun glass_gun() const override { return glass_gun_; }
  // Lent to another game's rules (q3_lent_scene.hpp), their dead are not ours to lay down.
  const FallenBodies* fallen() const override { return lent_ ? nullptr : &fallen_.bodies(); }
  bool draws_model(int modelindex) const override;
  bool draws_hand(std::string_view model) const override;
  bool draws_hits() const override { return lent_; }
  bool draws_missile(int modelindex) const override;
  bool beam_muzzle(int entity, float at[3]) const override {
    return !lent_ && effects_.muzzle_of(entity - 1, at);
  }
  void list_models(std::vector<ThingRow>& out) const override;
  void list_skins(std::vector<ThingRow>& out) const override;

 private:
  // The frame of things lent to another game's rules (q3_lent_things.cpp).
  ThingsDrawn lent_frame(const ThingsFrame& f);
  // The gun's shift where the player moved it (r_viewmodel_x/y/z), map units.
  Vec3f gun_shift_of(const ThingsFrame& f) const;
  struct Shells {
    int32_t quad = -1, red_quad = -1, quad_weapon = -1, suit = -1, suit_weapon = -1, unseen = -1,
            regen = -1, hologram = -1;
  };
  const Figure* figure_of(const FxFrame& fx, int32_t client);
  bool fits(const Size& more) const;
  void light(const Vec3f& at, float reach, float r, float g, float b);
  void collect_lights(const Q3Scene& scene, std::span<const size_t> order);
  // What another game's worn weapons light (q3_worn_effects.hpp), off the shared effects.
  void collect_worn_lights(const FxFrame& fx);
  void add_figure(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig);
  // `fig` drawn as another game's figure (cr_player), its frame picked by its clips.
  void add_worn_figure(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
                       const Q3WornFigure& body, Remembered& memory);
  // The bodies of the dead (fallen_), each with the row its shadow and its wounds go by.
  void add_fallen(const ThingsFrame& f, const Q3Scene& scene);
  void add_held(const ThingsFrame& f, const Q3SceneFigure& fig, const ca::Q3FigureOnFrame& on,
                const mo::TagPose& torso, const cc::Q3Model& torso_model, int torso_before,
                int torso_frame, float torso_back, Remembered& memory, int32_t now_ms);
  void add_own_weapon(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
                      const gc::Q3AnimTable* table, const gc::Q3FigurePose& pose, float roll);
  void draw_own_weapon(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
                       const gc::Q3AnimTable* table, const gc::Q3FigurePose& pose, float roll);
  void add_worn_view(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
                     const Q3WornArm& worn);
  // `material` 0 or more: every surface drawn in it (an item coming back, as its hologram).
  void add_item(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneItem& item,
                int32_t material = -1);
  // r_respawns: the scene's items coming back, as holograms where they will lie.
  void add_returning(const ThingsFrame& f, const Q3Scene& scene);
  bool powers_drawn_ =
      false;                // r_powerups: the frame draws them (world_draw_powers.cpp), no shells
  bool holograms_ = false;  // r_respawns in the modern look: items come back with no grow
  void add_carried_flags(const ThingsFrame& f, const Q3SceneFigure& fig);
  void add_mark(const ThingsFrame& f, const Q3SceneFigure& fig);
  void add_shot(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneShot& shot);
  void add_prop(const ThingsFrame& f, const Q3SceneProp& prop);
  void add_picture(const ba::SceneEye& eye, const Vec3f& at, float radius, int32_t material,
                   uint8_t shown, uint8_t tint = 0);
  void add_wounds(const Q3Scene& scene);
  // r_warps: the figures the shared effects say are coming into being (FxFrame::game_bodies)
  // dissolve in.
  void warp_arrivals(const ThingsFrame& f);
  // r_burning: the figures burnt in lava or eaten by slime (ThingsFrame::burning) char.
  void char_burning(const ThingsFrame& f);
  // The scene with the player's own shots drawn from the gun he moved (r_viewmodel_x/y/z,
  // client/held/own_shots.hpp): his missiles fading onto their paths, his rails' starts moved;
  // `scene` itself when his gun is where the game holds it.
  const Q3Scene* with_own_shots(const ThingsFrame& f, const Q3Scene& scene);

  std::vector<Figure> figures_;
  std::vector<std::array<Thing, 2>> items_;  // by the item table's row
  std::vector<std::array<bool, 2>> item_read_;
  std::vector<int32_t> icons_;  // by the item table's row: its icon, drawn under cg_simpleItems
  // By the row too, for the flags: the picture over their carrier's head (r_carrier_mark).
  std::vector<int32_t> banners_;
  std::array<Arm, gc::kQ3TeamArenaWeaponCount> arms_{};
  std::array<Thing, gc::kQ3TeamArenaWeaponCount> missiles_{};
  // The rocket the shared flame burns behind (r_trails): q3_burning_rocket's body.
  Thing burning_rocket_;
  bool burning_rocket_read_ = false;
  std::array<bool, gc::kQ3TeamArenaWeaponCount> missile_read_{};
  // Another game's weapons in the slots (q3_worn_things.hpp): every wear the files can draw, and
  // the one the frame's scene wears (null: the slots' own).
  std::vector<Q3WornSet> worn_;
  std::vector<Q3WornFigure> worn_figures_;  // the others' figures the players may wear
  const server::Q3Wear* wear_ = nullptr;
  const Q3WornArm* worn_arm(int32_t weapon) const { return q3_worn_arm(worn_, wear_, weapon); }
  Thing blue_mine_;  // a mine the blue side laid
  bool blue_mine_read_ = false;
  std::vector<std::unique_ptr<Thing>> props_;  // by the number a frame names a model with
  int32_t plasma_ = -1;
  std::array<int32_t, kMarkCount> marks_{};
  Shells shells_;
  Size figure_size_, arm_size_, item_size_, shot_size_, prop_size_;
  ba::MeshRoom room_;

  Q3EffectMeshes effects_;
  WornHand worn_hand_;          // the viewer's hand on another game's weapon
  Q3WornEffects worn_effects_;  // another game's weapons' own, in the classic picture
  Q3TeamBases bases_;
  Q3TeamArenaLooks looks_;
  ca::Q3MeshList list_;
  std::vector<ba::MovingLight> lights_;
  // Where `legs`' feet are in the pose drawn, standing at `at`, and the height the player whose
  // middle is at `middle_z` stands at, into `out`; the feet of each model found once.
  void place_feet(const mo::Model& legs, int before, int frame, float back, const mo::TagPose& at,
                  float middle_z, ThingsCaster& out);
  std::unordered_map<const mo::Model*, mo::Feet> feet_;
  std::vector<ThingsCaster> casters_;  // the figures' meshes, for their shadows
  // The items' and the shots' meshes, which throw theirs too: after the figures' in the frame's
  // list, so `cast_` keeps the figures' rows.
  std::vector<ThingsCaster> thing_casters_;
  std::vector<FigureBox> touches_;     // what a slime meets that has no mesh of its own there
  std::vector<LiquidStrike> strikes_;  // and the shots
  // Each caster's figure (by `casters_`' row): its entity (a fallen body: `body_id`) and whether
  // it lies dying or dead.
  struct Cast {
    int32_t client = -1, entity = 0;
    bool dead = false;
  };
  std::vector<Cast> cast_;
  // The wounds on the figures (q3_wounds.hpp), and where they are drawn this frame.
  static int32_t body_id(uint32_t serial) { return -1 - int32_t(serial); }
  struct Wound {
    int32_t entity = 0;  // Cast::entity
    Q3WoundPin pin;
    int32_t born_ms = 0;
  };
  std::vector<Wound> wounds_;
  std::unordered_map<int32_t, bool> was_dead_;  // by entity, as last drawn
  int32_t wound_hole_ = -1, wound_stain_ = -1;
  std::vector<size_t> order_;
  std::unordered_map<int32_t, Remembered> memory_;
  ca::Q3FrameEyes eyes_;
  bool stood_in_ = false;
  int32_t before_ms_ = 0, now_ms_ = 0;  // the frame before this one's clock, and this one's
  uint32_t jumps_ = 0;                  // FxFrame::jumps as the last frame had it

  bool lent_ = false;  // to another game's rules (ThingsRead::lent)
  Q3LentTable lends_;
  Q3LentState lent_state_;
  Q3Scene lent_scene_;
  std::vector<size_t> holograms_at_;  // the rows of the frame's models coming back
  Q3LentHands lent_hands_;            // the hands' frames this frame, where no torso leads them
  Q3Moved moved_figures_;             // those a film moves
  Q3Fallen fallen_;                   // the dead as they fall (v_ragdoll)
  Q3SharedFx shared_;                 // what the shared effects light in place of ours this frame
  ThingsMuzzle own_muzzle_;  // the viewer's gun's muzzle the shared fire burns on (own_muzzle)
  ThingsGun glass_gun_;      // the viewer's gun left out for the glass (glass_gun)
  // v_deathcam: where `entity`'s (0: the viewer's) head is: his fallen body's, else the
  // skull of the burst where he last stood. False: neither is drawn.
  bool head_of(int entity, ThingsHead& out) const;
  int32_t own_entity_ = 0;  // the viewer's own figure's entity, as last listed (head_of)
  OwnShots own_shots_;      // his own shots drawn from the gun he holds (with_own_shots)
  Q3Scene moved_;           // the scene with them, this frame
  Vec3f gun_shift_{};       // the gun's shift this frame, map units
  // The end of his view weapon as drawn (its flash tag, map units), the frame before and this one,
  // for his shots in the modern look (with_own_shots); `tip_drawn_`: a weapon of the game's own.
  Vec3f tip_{}, tip_now_{};
  bool tip_drawn_ = false, tip_drawn_now_ = false;
  uint32_t held_first_ = 0, held_count_ = 0;  // the gun before his eyes, among the frame's meshes
  // What its carrier wears, and how many of those meshes are the gun itself, not its flash.
  uint32_t held_powers_ = 0, held_solid_ = 0;
  bool own_plain_ = false;  // his weapon stopped being built up: he fired
};

}  // namespace detail::q3_things

}  // namespace shooters_edge::client
