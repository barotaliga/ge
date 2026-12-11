// Quake III Arena's things in the classic picture: the read of their models and the frame's
// meshes and lights (q3_things.hpp).
//
// ge:summary Quake III's scene as the classic picture's meshes and lights: the read, the frame
// ge:keywords q3 q3-things make_q3_things figure item missile shell barrel flash light room
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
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

#include "brush/trace.hpp"
#include "core/libm/libm.hpp"
#include "detail/vec.hpp"
#include "morph/tags.hpp"
#include "ragdoll/shapes.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/classic/app/q3_model_meshes.hpp"
#include "shooters_edge/classic/content/q3_figure_files.hpp"
#include "shooters_edge/client/ragdolls.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/q3/client/q3_effect_meshes.hpp"
#include "shooters_edge/q3/client/q3_game_screen.hpp"
#include "shooters_edge/q3/client/q3_marks.hpp"
#include "shooters_edge/q3/client/q3_scene.hpp"
#include "shooters_edge/q3/client/q3_team_arena_looks.hpp"
#include "shooters_edge/q3/client/q3_team_bases.hpp"
#include "shooters_edge/q3/client/q3_thing_read.hpp"
#include "shooters_edge/q3/client/q3_wounds.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_figure.hpp"
#include "shooters_edge/q3/defs/q3_held.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"

namespace shooters_edge::client {

namespace {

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
float one_turn(float degrees) {
  return float(int32_t(double(degrees) * (65536.0 / 360.0)) & 65535) * (360.0f / 65536.0f);
}

using Thing = Q3Thing;
using Size = Q3ThingSize;

// "railgun.md3" with `tail` before its ending: "railgun_barrel.md3".
std::string beside(std::string_view model, std::string_view tail) {
  const size_t dot = model.rfind('.');
  std::string name(model.substr(0, dot));
  name += tail;
  if (dot != std::string_view::npos) name += model.substr(dot);
  return name;
}

mo::TagPose place_of(const Vec3f& at, const ge::shooter::ViewAxes& turned, float scale = 1) {
  mo::TagPose p;
  p.origin = {at.x, at.y, at.z};
  p.axis = {{{turned.forward.x * scale, turned.forward.y * scale, turned.forward.z * scale},
             {-turned.right.x * scale, -turned.right.y * scale, -turned.right.z * scale},
             {turned.up.x * scale, turned.up.y * scale, turned.up.z * scale}}};
  return p;
}

// A number 0..31 that changes from frame to frame and from entity to entity: a carried light's
// flicker.
}  // namespace

void q3_rail_glow(const Q3SceneFigure& fig, uint8_t colour[4]) {
  if (fig.weapon != gc::kQ3Railgun) return;
  // Dark as it fires, back to the holder's colour over a second and a half.
  constexpr int32_t kRechargeMs = 1500;
  const float share =
      fig.fired_ms >= 0 && fig.fired_ms < kRechargeMs ? float(fig.fired_ms) / kRechargeMs : 1.0f;
  for (size_t k = 0; k < 3; ++k) colour[k] = uint8_t(float(fig.glow[k]) * share);
  colour[3] = 255;
}

namespace {

// The colour of the light a weapon's muzzle casts while its flash shows.
std::array<float, 3> flash_colour(int32_t weapon) {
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

float flicker(int32_t time_ms, int32_t entity) {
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
  Q3BarrelSpin barrel;
  int32_t seen_ms = 0;
  bool known = false;
};

class Q3Things final : public WorldThings {
 public:
  bool read(const ThingsRead& r);
  ba::MeshRoom room() const override { return room_; }
  ThingsDrawn frame(const ThingsFrame& frame) override;
  bool stood_in() const override { return stood_in_; }

 private:
  struct Shells {
    int32_t quad = -1, red_quad = -1, quad_weapon = -1, suit = -1, suit_weapon = -1, unseen = -1,
            regen = -1;
  };
  const Figure* figure_of(const FxFrame& fx, int32_t client);
  bool fits(const Size& more) const;
  void light(const Vec3f& at, float reach, float r, float g, float b);
  void collect_lights(const Q3Scene& scene, std::span<const size_t> order);
  void add_figure(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig);
  void begin_limp(const ThingsFrame& f, const Q3Scene& scene);
  bool limp_pose(const Q3Scene& scene, const Q3SceneFigure& fig, const Figure& look,
                 const gc::Q3FigurePose& pose, const Remembered& memory);
  void add_held(const ThingsFrame& f, const Q3SceneFigure& fig, const ca::Q3FigureOnFrame& on,
                const mo::TagPose& torso, const cc::Q3Model& torso_model, int torso_before,
                int torso_frame, float torso_back, Remembered& memory, int32_t now_ms);
  void add_own_weapon(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
                      const gc::Q3AnimTable* table, const gc::Q3FigurePose& pose, float roll);
  void add_item(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneItem& item);
  void add_carried_flags(const ThingsFrame& f, const Q3SceneFigure& fig);
  void add_mark(const ThingsFrame& f, const Q3SceneFigure& fig);
  void add_shot(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneShot& shot);
  void add_prop(const ThingsFrame& f, const Q3SceneProp& prop);
  void add_picture(const ba::SceneEye& eye, const Vec3f& at, float radius, int32_t material,
                   uint8_t shown, uint8_t tint = 0);
  void add_wounds(const Q3Scene& scene);

  std::vector<Figure> figures_;
  std::vector<std::array<Thing, 2>> items_;  // by the item table's row
  std::vector<std::array<bool, 2>> item_read_;
  std::vector<int32_t> icons_;  // by the item table's row: its icon, drawn under cg_simpleItems
  std::array<Arm, gc::kQ3TeamArenaWeaponCount> arms_{};
  std::array<Thing, gc::kQ3TeamArenaWeaponCount> missiles_{};
  std::array<bool, gc::kQ3TeamArenaWeaponCount> missile_read_{};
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
  std::unique_ptr<ge::brush::BrushTracer> tracer_;
  const ge::brush::Map* tracer_map_ = nullptr;
  std::vector<LimpBlow> blows_;
  RagdollWorld limp_world_;
  mo::Blended limp_scratch_;
  std::vector<float> limp_points_, limp_positions_, limp_directions_;
  std::vector<uint32_t> limp_tris_;
  std::vector<ge::core::Vec3> limp_in_, limp_out_, limp_normals_;
};

bool Q3Things::read(const ThingsRead& r) {
  const std::span<const gc::Q3Item> table = gc::q3_items(true);
  items_.resize(table.size());
  item_read_.assign(table.size(), {false, false});
  icons_.assign(table.size(), -1);
  const auto read_item = [&](size_t row) {
    if (icons_[row] < 0 && !table[row].icon.empty())
      icons_[row] = q3_material_of(r, std::string(table[row].icon));
    for (size_t m = 0; m < 2; ++m) {
      if (item_read_[row][m] || table[row].models[m].empty()) continue;
      item_read_[row][m] = q3_read_thing(r, std::string(table[row].models[m]), items_[row][m]);
      if (!item_read_[row][m]) continue;
      Size both = q3_size_of(items_[row][0].model);
      both += q3_size_of(items_[row][1].model);
      item_size_ = item_size_.larger(both);
    }
  };
  // What the map lays out, and every weapon (one may be dropped or held wherever the map has
  // none of it).
  for (const ge::brush::Entity& e : r.map->entities) {
    const int32_t row = gc::q3_find_item(e.get("classname"), true);
    if (row > 0) read_item(size_t(row));
  }
  for (int32_t w = gc::kQ3Gauntlet; w < gc::kQ3TeamArenaWeaponCount; ++w) {
    const int32_t row = gc::q3_find_item(gc::kQ3ItemWeapon, w, true);
    if (row <= 0) continue;
    read_item(size_t(row));
    if (!item_read_[size_t(row)][0]) continue;
    Arm& arm = arms_[size_t(w)];
    arm.item = row;
    const std::string model(table[size_t(row)].models[0]);
    arm.has_barrel = q3_read_thing(r, beside(model, "_barrel"), arm.barrel);
    arm.has_flash = q3_read_thing(r, beside(model, "_flash"), arm.flash);
    arm.has_hands = q3_read_thing(r, beside(model, "_hand"), arm.hands);
    const cc::Q3Model& weapon = items_[size_t(row)][0].model;
    if (!weapon.levels.empty() && !weapon.levels[0].frames.empty()) {
      const mo::Frame& first = weapon.levels[0].frames[0];
      for (size_t k = 0; k < 3; ++k) arm.middle[k] = (first.min[k] + first.max[k]) * 0.5f;
    }
    arm.size = q3_size_of(weapon);
    arm.size += q3_size_of(arm.barrel.model);
    arm.size += q3_size_of(arm.flash.model);
    arm_size_ = arm_size_.larger(arm.size);
  }
  // The missiles, by the weapon that throws them.
  const std::pair<int32_t, const char*> thrown[] = {
      {gc::kQ3RocketLauncher, "models/ammo/rocket/rocket.md3"},
      {gc::kQ3GrapplingHook, "models/ammo/rocket/rocket.md3"},
      {gc::kQ3GrenadeLauncher, "models/ammo/grenade1.md3"},
      {gc::kQ3Bfg, "models/weaphits/bfg.md3"},
      {gc::kQ3Nailgun, "models/weaphits/nail.md3"},
      {gc::kQ3ProxLauncher, "models/weaphits/proxmine.md3"},
  };
  for (const auto& [weapon, name] : thrown) {
    missile_read_[size_t(weapon)] = q3_read_thing(r, name, missiles_[size_t(weapon)]);
    if (missile_read_[size_t(weapon)]) {
      shot_size_ = shot_size_.larger(q3_size_of(missiles_[size_t(weapon)].model));
    }
  }
  blue_mine_read_ = q3_read_thing(r, "models/weaphits/proxmineb.md3", blue_mine_);
  if (blue_mine_read_) shot_size_ = shot_size_.larger(q3_size_of(blue_mine_.model));
  plasma_ = q3_material_of(r, "sprites/plasma1");
  static constexpr const char* kMarkNames[kMarkCount] = {
      "disconnected", "sprites/balloon3", "medal_impressive", "medal_excellent", "medal_gauntlet",
      "medal_defend", "medal_assist",     "medal_capture",    "sprites/foe"};
  for (size_t m = 0; m < kMarkCount; ++m) marks_[m] = q3_material_of(r, kMarkNames[m]);
  shot_size_ = shot_size_.larger({1, 4, 6});
  shells_.quad = q3_material_of(r, "powerups/quad");
  shells_.red_quad = q3_material_of(r, "powerups/blueflag");
  shells_.quad_weapon = q3_material_of(r, "powerups/quadWeapon");
  shells_.suit = q3_material_of(r, "powerups/battleSuit");
  shells_.suit_weapon = q3_material_of(r, "powerups/battleWeapon");
  shells_.unseen = q3_material_of(r, "powerups/invisibility");
  shells_.regen = q3_material_of(r, "powerups/regen");

  // The figures the match shows, each once; and, a level read before anyone in it is known (a
  // server just joined), the default one, which whoever is met first wears until the level is
  // read again.
  std::vector<std::string> wanted(r.figures.begin(), r.figures.end());
  if (std::all_of(wanted.begin(), wanted.end(), [](const std::string& n) { return n.empty(); })) {
    wanted.emplace_back("sarge/default");
  }
  for (const std::string& name : wanted) {
    if (name.empty()) continue;
    const cc::Q3FigureAsk ask = cc::q3_figure_ask_of(name);
    Figure fig;
    fig.key = cc::q3_figure_key(ask);
    const bool have = std::any_of(figures_.begin(), figures_.end(),
                                  [&](const Figure& f) { return f.key == fig.key; });
    if (have) continue;
    std::string why;
    bool other = false;
    if (!cc::open_q3_figure_or_default(*r.files, ask, fig.files, &other, why)) continue;
    fig.look = ca::q3_figure_look(*r.scene, *r.book, *r.pictures, fig.files);
    fig.size = q3_size_of(fig.files.legs);
    fig.size += q3_size_of(fig.files.torso);
    fig.size += q3_size_of(fig.files.head);
    figure_size_ = figure_size_.larger(fig.size);
    figures_.push_back(std::move(fig));
  }
  // What a frame may stand by its model alone: every model the match numbers that is a file.
  props_.resize(std::min(r.models.size(), kPropNumbers));
  for (size_t n = 1; n < props_.size(); ++n) {
    const std::string& name = r.models[n];
    if (name.empty() || name[0] == '*') continue;
    auto thing = std::make_unique<Thing>();
    if (!q3_read_thing(r, name, *thing)) continue;
    prop_size_ = prop_size_.larger(q3_size_of(thing->model));
    props_[n] = std::move(thing);
  }
  // With no figure read the items, the shots and the viewer's own weapon are drawn all the same.
  effects_.read(r);
  bases_.read(r);
  looks_.read(r);
  wound_hole_ = q3_material_of(r, "gfx/damage/bullet_mrk");
  wound_stain_ = q3_material_of(r, "bloodMark");

  // A figure may be drawn twice over (a shell, or a second view's level of detail).
  Size all = figure_size_;
  all += arm_size_;
  all = all.times(2 * kFigureRoom);
  all += arm_size_.times(3);  // the viewer's own weapon and its shells
  all += item_size_.times(kItemRoom);
  all += shot_size_.times(kShotRoom);
  all += prop_size_.times(kPropRoom);
  all += effects_.room();
  all += bases_.room();
  all += looks_.room();
  all += Size{2, uint32_t(4 * kMostWounds), uint32_t(6 * kMostWounds)};  // a hole and a stain each
  room_.meshes = all.meshes;
  room_.vertices = all.vertices;
  room_.indices = all.indices;
  room_.lights = uint32_t(ba::kMostMovingLights);
  return true;
}

const Figure* Q3Things::figure_of(const FxFrame& fx, int32_t client) {
  if (figures_.empty()) return nullptr;
  if (client >= 0 && size_t(client) < fx.q3_figures.size()) {
    // A whole figure's line, or a body's name with its skin beside it.
    const std::string& name = fx.q3_figures[size_t(client)];
    std::string key;
    if (name.find('/') != std::string::npos) {
      key = cc::q3_figure_key(cc::q3_figure_ask_of(name));
    } else {
      cc::Q3FigureAsk ask;
      ask.model = name;
      if (size_t(client) < fx.q3_skins.size() && !fx.q3_skins[size_t(client)].empty())
        ask.skin = ask.head_skin = fx.q3_skins[size_t(client)];
      key = cc::q3_figure_key(ask);
    }
    for (const Figure& f : figures_) {
      if (f.key == key) return &f;
    }
  }
  stood_in_ = true;
  return &figures_[0];
}

bool Q3Things::fits(const Size& more) const {
  const ba::MeshRoom now = list_.room();
  return now.meshes + more.meshes <= room_.meshes &&
         now.vertices + more.vertices <= room_.vertices &&
         now.indices + more.indices <= room_.indices;
}

void Q3Things::light(const Vec3f& at, float reach, float r, float g, float b) {
  if (lights_.size() >= ba::kMostMovingLights || !(reach > 0)) return;
  ba::MovingLight l;
  l.origin[0] = at.x;
  l.origin[1] = at.y;
  l.origin[2] = at.z;
  l.radius = reach;
  l.colour[0] = r;
  l.colour[1] = g;
  l.colour[2] = b;
  lights_.push_back(l);
}

// The frame's lights in the order its entities stand in: for each, the light the scene says it
// carries, then what the game casts round it; the lights no entity carries (a burst's) last.
void Q3Things::collect_lights(const Q3Scene& scene, std::span<const size_t> order) {
  const auto carried = [&](int32_t entity) {
    for (const Q3SceneLight& l : scene.lights) {
      if (l.entity == entity) light(l.origin, l.reach, l.colour[0], l.colour[1], l.colour[2]);
    }
  };
  const size_t figures = scene.figures.size(), items = scene.items.size();
  for (const size_t at : order) {
    if (at < figures) {
      const Q3SceneFigure& fig = scene.figures[at];
      carried(fig.entity);
      const float reach = kCarriedReach + flicker(scene.time_ms, fig.entity);
      if ((fig.powers & 1 << gc::kQ3PowerQuad) != 0) light(fig.origin, reach, 0.2f, 0.2f, 1);
      if ((fig.powers & 1 << gc::kQ3PowerRedFlag) != 0) light(fig.origin, reach, 1, 0.2f, 0.2f);
      if ((fig.powers & 1 << gc::kQ3PowerBlueFlag) != 0) light(fig.origin, reach, 0.2f, 0.2f, 1);
      if ((fig.powers & 1 << gc::kQ3PowerNeutralFlag) != 0) light(fig.origin, reach, 1, 1, 1);
      // The muzzle's light, for as long as the flash shows.
      if (gc::q3_flash_shown(fig.weapon, fig.firing, fig.fired_ms)) {
        const std::array<float, 3> c = flash_colour(fig.weapon);
        const ge::shooter::ViewAxes way =
            ge::shooter::angle_vectors({fig.pose.view[0], fig.pose.view[1], 0});
        Vec3f muzzle = fig.origin + way.forward * kMuzzleAhead;
        muzzle.z += kMuzzleLift;
        light(muzzle, kFlashReach + flicker(scene.time_ms, fig.entity), c[0], c[1], c[2]);
      }
    } else if (at < figures + items) {
      carried(scene.items[at - figures].entity);
    } else {
      const Q3SceneShot& shot = scene.shots[at - figures - items];
      carried(shot.entity);
      if (shot.weapon == gc::kQ3RocketLauncher || shot.weapon == gc::kQ3GrapplingHook) {
        light(shot.origin, kCarriedReach, 1, 0.75f, 0);
      }
    }
  }
  const auto listed = [&](int32_t entity) {
    const auto is = [entity](const auto& thing) { return thing.entity == entity; };
    return std::any_of(scene.figures.begin(), scene.figures.end(), is) ||
           std::any_of(scene.items.begin(), scene.items.end(), is) ||
           std::any_of(scene.shots.begin(), scene.shots.end(), is);
  };
  for (const Q3SceneLight& l : scene.lights) {
    if (listed(l.entity)) continue;
    // A burst's light fades at the pace its fireball is drawn at, so the two end together.
    const float reach = l.effect >= 0 && size_t(l.effect) < scene.effects.size()
                            ? q3_effect_light_reach(scene.effects[size_t(l.effect)],
                                                    effects_.pace(scene.effects[size_t(l.effect)]))
                            : l.reach;
    light(l.origin, reach, l.colour[0], l.colour[1], l.colour[2]);
  }
}

void Q3Things::add_held(const ThingsFrame& f, const Q3SceneFigure& fig,
                        const ca::Q3FigureOnFrame& on, const mo::TagPose& torso,
                        const cc::Q3Model& torso_model, int torso_before, int torso_frame,
                        float torso_back, Remembered& memory, int32_t now_ms) {
  if (fig.weapon <= gc::kQ3WeaponNone || fig.weapon >= gc::kQ3TeamArenaWeaponCount) return;
  const Arm& arm = arms_[size_t(fig.weapon)];
  // The barrel's clock runs whether it is drawn or not.
  const float roll = q3_barrel_angle(memory.barrel, now_ms, fig.firing);
  if (arm.item == 0 || torso_model.levels.empty()) return;
  mo::TagPose hand;
  if (!mo::tag_between(torso_model.levels[0], "tag_weapon", torso_before, torso_frame,
                       1 - torso_back, &hand)) {
    return;
  }
  const bool unseen = (fig.powers & 1 << gc::kQ3PowerInvisibility) != 0;
  const int32_t over[2] = {
      (fig.powers & 1 << gc::kQ3PowerBattleSuit) != 0 ? shells_.suit_weapon : -1,
      (fig.powers & 1 << gc::kQ3PowerQuad) != 0 ? shells_.quad_weapon : -1,
  };
  const auto add = [&](ca::Q3ModelOnFrame part) {
    part.shown = on.shown;
    part.lit_at = {fig.origin.x, fig.origin.y, fig.origin.z};
    if (unseen) {
      part.material = shells_.unseen;
      ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, part, on);
      return;
    }
    ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, part, on);
    for (const int32_t shell : over) {
      if (shell < 0) continue;
      part.material = shell;
      ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, part, on);
    }
  };
  const Thing& weapon = items_[size_t(arm.item)][0];
  ca::Q3ModelOnFrame gun;
  gun.model = &weapon.model;
  gun.look = &weapon.look;
  gun.place = mo::hung_on(torso, hand);
  q3_rail_glow(fig, gun.colour);
  add(gun);

  // Where the weapon ends, for what is drawn from there (a bolt): the flash's tag, or for the
  // viewer's own, whose weapon the eye looks along, a place under the eye.
  mo::TagPose tag;
  if (fig.own) {
    const ge::shooter::ViewAxes aim =
        ge::shooter::angle_vectors({fig.pose.view[0], fig.pose.view[1], fig.pose.view[2]});
    const Vec3f under = fig.origin + Vec3f{0, 0, kOwnEye} + aim.forward * kOwnMuzzle[0] +
                        aim.right * kOwnMuzzle[1] + aim.up * kOwnMuzzle[2];
    effects_.muzzle(fig.client, {under.x, under.y, under.z});
  } else if (mo::tag_between(weapon.model.levels[0], "tag_flash", 0, 0, 1, &tag)) {
    effects_.muzzle(fig.client, mo::hung_on(gun.place, tag).origin);
  }
  if (arm.has_barrel && mo::tag_between(weapon.model.levels[0], "tag_barrel", 0, 0, 1, &tag)) {
    ca::Q3ModelOnFrame barrel;
    barrel.model = &arm.barrel.model;
    barrel.look = &arm.barrel.look;
    barrel.place =
        mo::hung_on(gun.place, tag, place_of({}, ge::shooter::angle_vectors({0, 0, roll})));
    add(barrel);
  }
  // The flash at the muzzle: while a weapon that fires without pause does, or just after a
  // single shot.
  if (gc::q3_flash_shown(fig.weapon, fig.firing, fig.fired_ms) && arm.has_flash &&
      mo::tag_between(weapon.model.levels[0], "tag_flash", 0, 0, 1, &tag)) {
    const float sway = (flicker(now_ms, fig.entity) - 15.5f) * (10.0f / 15.5f);
    ca::Q3ModelOnFrame flash;
    flash.model = &arm.flash.model;
    flash.look = &arm.flash.look;
    flash.place =
        mo::hung_on(gun.place, tag, place_of({}, ge::shooter::angle_vectors({0, 0, sway})));
    flash.shown = on.shown;
    flash.lit_at = {fig.origin.x, fig.origin.y, fig.origin.z};
    ca::add_q3_model_by_eye(list_, f.map->light_grid, *f.look, flash, on);
  }
}

// The weapon the eye looks along: its hands' tag at the eye, turned as the view is and swayed
// by the stride, the weapon on it with its barrel and, firing without pause, its flash. Seen
// by the frame's own view alone, and not drawn in a frame that looks through a portal first.
void Q3Things::add_own_weapon(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
                              const gc::Q3AnimTable* table, const gc::Q3FigurePose& pose,
                              float roll) {
  if (fig.pose.dead || fig.weapon <= gc::kQ3WeaponNone ||
      fig.weapon >= gc::kQ3TeamArenaWeaponCount) {
    return;
  }
  const ge::classic::Q3FxSwitches on =
      f.picture != nullptr ? f.picture->q3fx : ge::classic::Q3FxSwitches{};
  const ge::shooter::ViewAxes view =
      ge::shooter::angle_vectors({f.eye->pitch, f.eye->yaw, f.eye->roll});
  const Vec3f at_eye{f.eye->eye[0], f.eye->eye[1], f.eye->eye[2]};
  if (!on.draw_gun) {
    // The weapon hidden: a bolt starts a little under the eye instead.
    const Vec3f under = at_eye - view.up * kHiddenBoltDrop;
    effects_.muzzle(fig.client, {under.x, under.y, under.z});
    return;
  }
  const Arm& arm = arms_[size_t(fig.weapon)];
  if (arm.item == 0 || !arm.has_hands || arm.hands.model.levels.empty()) return;
  Size need = arm.size;
  if (!fits(need.times(3))) return;  // itself and two shells at most
  const float floor_speed = std::sqrt(fig.pose.velocity[0] * fig.pose.velocity[0] +
                                      fig.pose.velocity[1] * fig.pose.velocity[1]);
  const std::array<float, 3> sway = gc::q3_held_sway(floor_speed, fig.bob_cycle, scene.time_ms);
  const Vec3f eye = at_eye + view.forward * on.gun_ahead - view.right * on.gun_left +
                    view.up * (on.gun_up + gc::q3_held_drop(f.eye->fov_x) +
                               gc::kQ3HeldLandShare *
                                   gc::q3_land_dip(fig.land_dip, scene.time_ms - fig.landed_ms));
  const mo::TagPose held =
      place_of(eye, ge::shooter::angle_vectors(
                        {f.eye->pitch + sway[0], f.eye->yaw + sway[1], f.eye->roll + sway[2]}));
  mo::TagPose grip;
  // The hands follow the torso's clips; with no figure read they rest.
  const int before = table != nullptr ? gc::q3_hands_frame(*table, pose.torso_before) : 0;
  const int now = table != nullptr ? gc::q3_hands_frame(*table, pose.torso_frame) : 0;
  if (!mo::tag_between(arm.hands.model.levels[0], "tag_weapon", before, now, 1 - pose.torso_back,
                       &grip)) {
    return;
  }
  const bool unseen = (fig.powers & 1 << gc::kQ3PowerInvisibility) != 0;
  const int32_t over[2] = {
      (fig.powers & 1 << gc::kQ3PowerBattleSuit) != 0 ? shells_.suit_weapon : -1,
      (fig.powers & 1 << gc::kQ3PowerQuad) != 0 ? shells_.quad_weapon : -1,
  };
  const auto add = [&](ca::Q3ModelOnFrame part) {
    part.shown = 1;
    part.lit_at = {fig.origin.x, fig.origin.y, fig.origin.z};
    if (unseen) part.material = shells_.unseen;
    ca::add_q3_model(list_, f.map->light_grid, *f.look, part);
    for (const int32_t shell : over) {
      if (unseen || shell < 0) continue;
      part.material = shell;
      ca::add_q3_model(list_, f.map->light_grid, *f.look, part);
    }
  };
  const Thing& weapon = items_[size_t(arm.item)][0];
  ca::Q3ModelOnFrame gun;
  gun.model = &weapon.model;
  gun.look = &weapon.look;
  gun.place = mo::hung_on(held, grip);
  q3_rail_glow(fig, gun.colour);
  add(gun);
  mo::TagPose tag;
  if (arm.has_barrel && mo::tag_between(weapon.model.levels[0], "tag_barrel", 0, 0, 1, &tag)) {
    ca::Q3ModelOnFrame barrel;
    barrel.model = &arm.barrel.model;
    barrel.look = &arm.barrel.look;
    barrel.place =
        mo::hung_on(gun.place, tag, place_of({}, ge::shooter::angle_vectors({0, 0, roll})));
    add(barrel);
  }
  if (gc::q3_flash_shown(fig.weapon, fig.firing, fig.fired_ms) && arm.has_flash &&
      mo::tag_between(weapon.model.levels[0], "tag_flash", 0, 0, 1, &tag)) {
    const float turn = (flicker(scene.time_ms, fig.entity) - 15.5f) * (10.0f / 15.5f);
    ca::Q3ModelOnFrame flash;
    flash.model = &arm.flash.model;
    flash.look = &arm.flash.look;
    flash.place =
        mo::hung_on(gun.place, tag, place_of({}, ge::shooter::angle_vectors({0, 0, turn})));
    flash.shown = 1;
    flash.lit_at = {fig.origin.x, fig.origin.y, fig.origin.z};
    ca::add_q3_model(list_, f.map->light_grid, *f.look, flash);
  }
}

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
    casters_.push_back({first, uint32_t(list_.size()) - first});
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

namespace {

constexpr double kUnitM = 0.025;       // a map unit, m
constexpr int32_t kLimpStartMs = 200;  // a death seen this soon after it began falls limp

// The map's units and axes (z up) to the world's metres (y up), and back.
ge::core::Vec3 world_of(float x, float y, float z) {
  return {double(x) * kUnitM, double(z) * kUnitM, double(y) * kUnitM};
}

}  // namespace

void Q3Things::begin_limp(const ThingsFrame& f, const Q3Scene& scene) {
  limp_on_ = f.picture != nullptr && f.picture->ce.ragdolls;
  if (!limp_on_) {
    if (!ragdolls_.bodies.empty()) clear_ragdolls(ragdolls_);
    return;
  }
  const double t = double(scene.time_ms) / 1000;
  if (t < ragdolls_.t) clear_ragdolls(ragdolls_);  // the clock went back: a demo sought
  begin_ragdolls(ragdolls_, t);
  if (tracer_map_ != f.map || tracer_ == nullptr) {
    clear_ragdolls(ragdolls_);
    tracer_ = std::make_unique<ge::brush::BrushTracer>(*f.map);
    tracer_map_ = f.map;
  }
  // An explosion pushes the bodies near it, a corpse already lying too.
  std::erase_if(blows_, [t](const LimpBlow& b) { return b.t > t || t - b.t > kBlowKeepS; });
  for (const Q3SceneEffect& e : scene.effects) {
    if (e.kind != Q3EffectKind::burst || !e.ball || !e.fresh) continue;
    const ge::core::Vec3 at = world_of(e.at.x, e.at.y, e.at.z);
    const double p[3] = {at.x, at.y, at.z};
    blows_.push_back(blast_blow(p, t));
  }
  limp_world_.hull = nullptr;
  limp_world_.brushes = tracer_.get();
  limp_world_.brush_mask = uint32_t(gc::kQ3MaskDeadSolid);
  limp_world_.blows = blows_;
  limp_world_.gravity_m = kGravityUnits * kUnitM;
}

// A figure that has started to die: its three parts' vertices as the animation stands them, fallen
// limp (`limp_positions_`, `limp_directions_` in the map's units). False: drawn as animated.
bool Q3Things::limp_pose(const Q3Scene& scene, const Q3SceneFigure& fig, const Figure& look,
                         const gc::Q3FigurePose& pose, const Remembered& memory) {
  const int32_t anim = fig.pose.legs_anim & ~gc::kQ3AnimToggle;
  const bool dying = anim >= gc::kQ3AnimDeath1 && anim <= gc::kQ3AnimDead3;
  const bool falling =
      anim == gc::kQ3AnimDeath1 || anim == gc::kQ3AnimDeath2 || anim == gc::kQ3AnimDeath3;
  LimpPoints in;
  in.entity = fig.entity;
  in.key = uint32_t(&look - figures_.data());
  in.step = !dying                                                                   ? 0
            : falling && scene.time_ms - memory.figure.legs.clip_from < kLimpStartMs ? 1
                                                                                     : 3;
  if (in.step == 0 && !ragdoll_falling(ragdolls_, fig.entity)) return false;
  const std::array<float, 3> origin{fig.origin.x, fig.origin.y, fig.origin.z};
  ca::q3_figure_points(look.files, pose, origin, limp_points_, limp_tris_, limp_scratch_);
  const size_t n = limp_points_.size() / 3;
  limp_in_.resize(n);
  for (size_t v = 0; v < n; ++v) {
    limp_in_[v] = world_of(limp_points_[v * 3], limp_points_[v * 3 + 1], limp_points_[v * 3 + 2]);
  }
  in.shape = &ge::ragdoll::biped();
  in.verts = limp_in_;
  in.tris = limp_tris_;
  in.origin = world_of(origin[0], origin[1], origin[2]);
  in.up = {0, 1, 0};
  const std::array<float, 3>& ahead = pose.legs[0];
  in.forward = ge::detail::normalized(world_of(ahead[0], ahead[1], 0));
  in.has_velocity = true;  // the game's own speed of it, the killing blow's push in it
  in.velocity = world_of(fig.pose.velocity[0], fig.pose.velocity[1], fig.pose.velocity[2]);
  if (!ragdoll_points(ragdolls_, limp_world_, in, double(scene.time_ms) / 1000, limp_out_,
                      limp_normals_)) {
    return false;
  }
  limp_positions_.resize(n * 3);
  limp_directions_.resize(n * 3);
  for (size_t v = 0; v < n; ++v) {
    const ge::core::Vec3& p = limp_out_[v];
    const ge::core::Vec3& d = limp_normals_[v];
    limp_positions_[v * 3] = float(p.x / kUnitM);
    limp_positions_[v * 3 + 1] = float(p.z / kUnitM);
    limp_positions_[v * 3 + 2] = float(p.y / kUnitM);
    limp_directions_[v * 3] = float(d.x);
    limp_directions_[v * 3 + 1] = float(d.z);
    limp_directions_[v * 3 + 2] = float(d.y);
  }
  return true;
}

ThingsDrawn Q3Things::frame(const ThingsFrame& f) {
  list_.clear();
  lights_.clear();
  casters_.clear();
  thing_casters_.clear();
  cast_.clear();
  stood_in_ = false;
  const Q3Scene* scene = f.fx != nullptr ? f.fx->q3 : nullptr;
  if (scene == nullptr || f.map == nullptr || f.look == nullptr || f.eye == nullptr) return {};
  // The scene's clock a frame ago; the same clock drawn twice is one frame.
  if (scene->time_ms != now_ms_) {
    before_ms_ = now_ms_;
    now_ms_ = scene->time_ms;
  }

  // The order the game goes through a frame's entities in: the viewer's own figure, then by
  // entity number. Rows of `order_`: figures, then items, then shots.
  const size_t figures = scene->figures.size(), items = scene->items.size();
  const size_t all = figures + items + scene->shots.size();
  order_.resize(all);
  for (size_t i = 0; i < all; ++i) order_[i] = i;
  const auto key = [&](size_t at) {
    if (at < figures) {
      const Q3SceneFigure& fig = scene->figures[at];
      return std::pair<int, int32_t>(fig.own ? 0 : 1, fig.entity);
    }
    if (at < figures + items) return std::pair<int, int32_t>(1, scene->items[at - figures].entity);
    return std::pair<int, int32_t>(1, scene->shots[at - figures - items].entity);
  };
  std::stable_sort(order_.begin(), order_.end(),
                   [&](size_t a, size_t b) { return key(a) < key(b); });

  // Every light before any mesh: a model is lit by all of the frame's.
  collect_lights(*scene, order_);
  list_.lights = lights_;
  list_.fogs = f.map->fogs;
  eyes_.eye = ba::eye_of(*f.eye);
  eyes_.fov_y = f.eye->fov_y;
  eyes_.through = f.through;
  effects_.begin(*scene);
  begin_limp(f, *scene);
  for (const size_t at : order_) {
    if (at < figures) {
      add_figure(f, *scene, scene->figures[at]);
    } else if (at < figures + items) {
      add_item(f, *scene, scene->items[at - figures]);
    } else {
      add_shot(f, *scene, scene->shots[at - figures - items]);
    }
  }
  for (const Q3SceneProp& prop : scene->props) add_prop(f, prop);
  bases_.add(f, *scene, eyes_, list_, room_);
  looks_.add_blasts(f, *scene, eyes_, list_, room_);
  add_wounds(*scene);
  // What the frame's events left, after everything that stands in it.
  effects_.add(f, *scene, eyes_, list_, room_);
  // A figure gone from the match is forgotten after a while.
  if (memory_.size() > size_t{4} * kFigureRoom) {
    std::erase_if(memory_, [&](const auto& kept) {
      return scene->time_ms - kept.second.seen_ms > 10000 || kept.second.seen_ms > scene->time_ms;
    });
  }
  casters_.insert(casters_.end(), thing_casters_.begin(), thing_casters_.end());
  return {list_.placed(), lights_, casters_};
}

}  // namespace

std::unique_ptr<WorldThings> make_q3_things(const ThingsRead& read) {
  if (read.files == nullptr || read.scene == nullptr || read.book == nullptr ||
      read.pictures == nullptr || read.map == nullptr) {
    return nullptr;
  }
  auto things = std::make_unique<Q3Things>();
  if (!things->read(read)) return nullptr;
  return things;
}

Q3ItemClock q3_item_clock(int32_t time_ms, int32_t entity) {
  Q3ItemClock c;
  // Each entity bobs at a rate a little its own, so a row of items does not rise as one.
  const double rate = 0.005 + double(entity) * 0.00001;
  c.lift = float(4.0 + ge::core::libm::cos(double(time_ms + 1000) * rate) * 4.0);
  c.turn = float(double(time_ms & 2047) * 360.0 / 2048.0);
  c.turn_fast = float(time_ms & 1023) * 360.0f / 1024.0f;
  c.ring = -c.turn_fast;
  return c;
}

float q3_barrel_angle(Q3BarrelSpin& spin, int32_t now_ms, bool held) {
  constexpr float kTurn = 0.9f;     // degrees a millisecond while the trigger is held
  constexpr float kCoastMs = 1000;  // and how long it runs down after
  const auto since = float(now_ms - spin.since_ms);
  float angle = spin.from;
  if (spin.turning) {
    angle += since * kTurn;
  } else {
    // Running down: the mean of the full rate and what is left of the coast.
    const float run = std::min(since, kCoastMs);
    angle += run * 0.5f * (kTurn + (kCoastMs - run) / kCoastMs);
  }
  if (spin.turning != held) {
    spin.since_ms = now_ms;
    spin.from = one_turn(angle);
    spin.turning = held;
  }
  return angle;
}

void q3_shot_axes(const float flight[3], float degrees, float axis[3][3]) {
  const double length = std::sqrt(double(flight[0]) * flight[0] + double(flight[1]) * flight[1] +
                                  double(flight[2]) * flight[2]);
  float along[3] = {0, 0, 1};
  if (length > 0) {
    for (int k = 0; k < 3; ++k) along[k] = float(double(flight[k]) / length);
  }
  // A side to start from: the map's axis the flight leans on least, with the flight's share of
  // it taken out.
  int least = 0;
  float lean = 1;
  for (int k = 0; k < 3; ++k) {
    if (std::fabs(along[k]) < lean) {
      lean = std::fabs(along[k]);
      least = k;
    }
  }
  float side[3];
  for (int k = 0; k < 3; ++k) side[k] = (k == least ? 1.0f : 0.0f) - along[least] * along[k];
  const double side_length =
      std::sqrt(double(side[0]) * side[0] + double(side[1]) * side[1] + double(side[2]) * side[2]);
  if (side_length > 0) {
    for (float& s : side) s = float(double(s) / side_length);
  }
  const float across[3] = {along[1] * side[2] - along[2] * side[1],
                           along[2] * side[0] - along[0] * side[2],
                           along[0] * side[1] - along[1] * side[0]};
  const auto c = float(ge::core::libm::cos(double(degrees) * kRadians));
  const auto s = float(ge::core::libm::sin(double(degrees) * kRadians));
  for (int k = 0; k < 3; ++k) {
    axis[0][k] = along[k];
    axis[1][k] = side[k] * c + across[k] * s;
  }
  axis[2][0] = along[1] * axis[1][2] - along[2] * axis[1][1];
  axis[2][1] = along[2] * axis[1][0] - along[0] * axis[1][2];
  axis[2][2] = along[0] * axis[1][1] - along[1] * axis[1][0];
}

}  // namespace shooters_edge::client
