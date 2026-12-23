// Quake III Arena's things in the classic picture, the parts their files share (q3_things.hpp):
// the models' places, the muzzle's light, and the things' state between frames (`Q3Things`). Not
// part of the public API.
//
// ge:summary Quake III's scene as meshes and lights: the things' state q3_things*.cpp share
// ge:keywords q3 q3-things things-state
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#pragma once

#include "shooters_edge/q3/client/q3_things.hpp"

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

#include "brush/app/grid_light.hpp"
#include "brush/trace.hpp"
#include "core/libm/libm.hpp"
#include "detail/vec.hpp"
#include "morph/tags.hpp"
#include "ragdoll/shapes.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/client/ragdoll_gore.hpp"
#include "shooters_edge/client/ragdolls.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/q3/client/q3_corpse_gibs.hpp"
#include "shooters_edge/q3/client/q3_effect_meshes.hpp"
#include "shooters_edge/q3/client/q3_game_screen.hpp"
#include "shooters_edge/q3/client/q3_marks.hpp"
#include "shooters_edge/q3/client/q3_model_meshes.hpp"
#include "shooters_edge/q3/client/q3_scene.hpp"
#include "shooters_edge/q3/client/q3_strikes.hpp"
#include "shooters_edge/q3/client/q3_team_arena_looks.hpp"
#include "shooters_edge/q3/client/q3_team_bases.hpp"
#include "shooters_edge/q3/client/q3_thing_read.hpp"
#include "shooters_edge/q3/client/q3_worn_figure.hpp"
#include "shooters_edge/q3/client/q3_worn_things.hpp"
#include "shooters_edge/q3/client/q3_wounds.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_figure.hpp"
#include "shooters_edge/q3/defs/q3_figure_files.hpp"
#include "shooters_edge/q3/defs/q3_held.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"

namespace shooters_edge::client {
namespace detail::q3_things {
namespace gc = ge::classic;
namespace cc = ge::classic::content;
namespace ca = ge::classic::app;
namespace ba = ge::brush::app;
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
constexpr float kHiddenBoltDrop = 8;      // a bolt's start under the eye, own weapon hidden
constexpr float kPlasmaRadius = 16;       // the plasma ball's picture, half its side
constexpr float kMarkLift = 48, kMarkRadius = 10;  // the mark over a figure's head, units
constexpr size_t kMarkCount = 9;
// Wounds on a figure (q3_wounds.hpp): a hit pinned to skin this near where the blood was struck,
// the most kept, and the hole and the stain round it (units).
constexpr float kWoundReach = 16, kWoundHole = 1.6f, kWoundStain = 4.5f, kWoundLift = 0.35f;
// r_gore: the torn pieces kept and drawn at once (q3_things_meshes.cpp); a new one past it drops
// the oldest.
constexpr uint32_t kGorePieceRoom = 16;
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
  ThingsMuzzle own_muzzle() const override { return own_muzzle_; }
  bool beam_muzzle(int entity, float at[3]) const override {
    return effects_.muzzle_of(entity - 1, at);
  }
  void list_models(std::vector<ThingRow>& out) const override;
  void list_skins(std::vector<ThingRow>& out) const override;

 private:
  struct Shells {
    int32_t quad = -1, red_quad = -1, quad_weapon = -1, suit = -1, suit_weapon = -1, unseen = -1,
            regen = -1, hologram = -1;
  };
  const Figure* figure_of(const FxFrame& fx, int32_t client);
  bool fits(const Size& more) const;
  void light(const Vec3f& at, float reach, float r, float g, float b);
  void collect_lights(const Q3Scene& scene, std::span<const size_t> order);
  void add_figure(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig);
  // `fig` drawn as another game's figure (cr_player), its frame picked by its clips.
  void add_worn_figure(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
                       const Q3WornFigure& body, Remembered& memory);
  void begin_limp(const ThingsFrame& f, const Q3Scene& scene);
  bool limp_pose(const Q3Scene& scene, const Q3SceneFigure& fig, const Figure& look,
                 const gc::Q3FigurePose& pose, const Remembered& memory);
  void add_held(const ThingsFrame& f, const Q3SceneFigure& fig, const ca::Q3FigureOnFrame& on,
                const mo::TagPose& torso, const cc::Q3Model& torso_model, int torso_before,
                int torso_frame, float torso_back, Remembered& memory, int32_t now_ms);
  void add_own_weapon(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
                      const gc::Q3AnimTable* table, const gc::Q3FigurePose& pose, float roll);
  void add_worn_view(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
                     const Q3WornArm& worn);
  // `material` 0 or more: every surface drawn in it (an item coming back, as its hologram).
  void add_item(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneItem& item,
                int32_t material = -1);
  // r_respawns: the scene's items coming back, as holograms where they will lie.
  void add_returning(const ThingsFrame& f, const Q3Scene& scene);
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
  // r_gore (client/ragdoll_gore.hpp, q3_things_gore.cpp): the bodies the game burst this frame torn
  // from their own figures, then every torn piece drawn with its caps.
  void begin_gore(const ThingsFrame& f, const Q3Scene& scene);
  void note_alive(const Q3SceneFigure& fig, const Figure& look, const gc::Q3FigurePose& pose);
  void add_gore(const ThingsFrame& f);
  void add_caps(const Ragdoll& b, const ba::EntityLight& light, uint32_t corners);
  // The scene with the player's own shots drawn from the gun he moved (r_viewmodel_x/y/z,
  // client/own_shots.hpp): his missiles fading onto their paths, his rails' starts moved; `scene`
  // itself when his gun is where the game holds it.
  const Q3Scene* with_own_shots(const ThingsFrame& f, const Q3Scene& scene);

  std::vector<Figure> figures_;
  std::vector<std::array<Thing, 2>> items_;  // by the item table's row
  std::vector<std::array<bool, 2>> item_read_;
  std::vector<bool> item_own_;  // drawn as one of ours (q3_own_items.hpp)
  std::vector<int32_t> icons_;  // by the item table's row: its icon, drawn under cg_simpleItems
  // By the row too, for the flags: the picture over their carrier's head (r_carrier_mark).
  std::vector<int32_t> banners_;
  std::array<Arm, gc::kQ3TeamArenaWeaponCount> arms_{};
  std::array<Thing, gc::kQ3TeamArenaWeaponCount> missiles_{};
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
  Q3TeamBases bases_;
  Q3TeamArenaLooks looks_;
  ca::Q3MeshList list_;
  std::vector<ba::MovingLight> lights_;
  std::vector<ThingsCaster> casters_;  // the figures' meshes, for their shadows
  // The items' and the shots' meshes, which throw theirs too: after the figures' in the frame's
  // list, so `cast_` keeps the figures' rows.
  std::vector<ThingsCaster> thing_casters_;
  std::vector<FigureBox> touches_;     // what a slime meets that has no mesh of its own there
  std::vector<LiquidStrike> strikes_;  // and the shots
  // Each caster's figure (by `casters_`' row): its entity and whether it lies dying or dead.
  struct Cast {
    int32_t client = -1, entity = 0;
    bool dead = false;
  };
  std::vector<Cast> cast_;
  // The wounds on the figures (q3_wounds.hpp), and where they are drawn this frame.
  struct Wound {
    int32_t entity = 0;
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

  // The dead fall limp (v_ragdoll, client/ragdolls.hpp): the bodies, the map's brushes they fall
  // through, the explosions that push them, and the scratch a body's vertices are worked in.
  Ragdolls ragdolls_;
  bool limp_on_ = false;
  Q3SharedFx shared_;        // what the shared effects light in place of ours this frame
  ThingsMuzzle own_muzzle_;  // the viewer's gun's muzzle the shared fire burns on (own_muzzle)
  // v_deathcam: where `entity`'s (0: the viewer's) head is: his limp body's head bone, else the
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
  std::unique_ptr<ge::brush::BrushTracer> tracer_;
  const ge::brush::Map* tracer_map_ = nullptr;
  std::vector<LimpBlow> blows_;
  RagdollWorld limp_world_;
  mo::Blended limp_scratch_;
  std::vector<float> limp_points_, limp_positions_, limp_directions_;
  std::vector<uint32_t> limp_tris_;
  std::vector<ge::core::Vec3> limp_in_, limp_out_, limp_normals_;

  // r_gore under v_ragdoll_gibs in the modern look: a body the game bursts is torn from its own
  // figure. Each figure as last drawn standing (a gib kill tears it from that pose), each look's
  // triangles (by its row of `figures_`), the flesh the caps show, and a piece's cap corners.
  struct Alive {
    uint32_t key = 0;  // its row of `figures_`
    gc::Q3FigurePose pose;
    Vec3f origin{};
    std::array<float, 3> velocity{};
    int32_t seen_ms = 0;
  };
  std::unordered_map<int32_t, Alive> alive_;  // by entity
  std::unordered_map<uint32_t, std::vector<uint32_t>> gore_tris_;
  bool gore_on_ = false;
  int32_t gore_flesh_ = -1;
  std::vector<ge::core::Vec3> gore_caps_;
  // Each piece's meshes as last built (its figure and caps), by its number: drawn again as they
  // are while none of its points has moved and its light is the same, so a piece at rest costs a
  // copy (`add_gore`). Dropped when the piece is no longer drawn.
  struct GoreKept {
    ca::Q3MeshList meshes;
    std::vector<ge::core::Vec3> at;  // its body's points it was built at
    ba::EntityLight light;
    uint64_t frame = 0;  // the frame it was last drawn
  };
  std::unordered_map<uint64_t, GoreKept> gore_kept_;
  uint64_t gore_frame_ = 0;
};

}  // namespace detail::q3_things

}  // namespace shooters_edge::client
