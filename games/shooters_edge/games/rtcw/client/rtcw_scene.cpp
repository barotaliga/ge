// What stands in a level on one frame (rtcw_scene.hpp).
//
// ge:summary The entities a server tells of sorted into figures, models and brush models
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_scene entity-types items missiles movers looks
// ge:skill render
// ge:test tests/rtcw_scene_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string_view>

#include "core/libm/libm.hpp"
#include "gen3/oob.hpp"
#include "gen3/path.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_guest_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_fire.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_casts.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_items.hpp"

#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_hook.hpp"
#endif

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;
namespace g3 = ge::gen3;
using gc::RtcwEntityState;
using gc::RtcwRelease;

// The entity types, by the campaign's numbers.
enum class Type : uint8_t {
  kGeneral = 0,
  kPlayer = 1,
  kItem = 2,
  kMissile = 3,
  kMover = 4,
  kInvisible = 10,
  kBreakable = 12,
  kCoil = 13,
  kSearchlight = 14,
  kEmitter = 15,
  kAlarm = 16,
  kGlow = 17,
  kPole = 18,
  kModel = 19,
  kLocker = 20,
  kMountedGun = 22,
  kBarrel = 24,
  kPart = 26,
  kColumn = 27,
  kSmokyColumn = 28,
  kJet = 29,
  kFlying = 30,
  kLoose = 32,
  kBat = 33,
  kScaledMover = 36,
  kFireTrap = 39,
};
constexpr int32_t kTypes = 40;

// The entity flags read here.
constexpr int32_t kSpins = 0x400, kHangs = 0x80000, kFramesFlow = 0x20000000;
// The solid word of an entity that is a brush model of the map.
constexpr int32_t kBrushSolid = 0xffffff;
// A mover's density word that scales its model by its second angles.
constexpr int32_t kScaled = 36;
// Items that keep their state in the density word, under this.
constexpr int32_t kStates = 1 << 9;

constexpr std::string_view kBarrelModel = "models/furniture/barrel/barrel_a.md3";
constexpr std::string_view kBatModel = "models/players/supersoldier/ssghost.md3";
constexpr std::string_view kHotMeal = "item_health_turkey";

std::span<const gc::RtcwSpItem> items_of(RtcwRelease release) {
  return release == RtcwRelease::kSingle ? gc::rtcw_sp_items() : gc::rtcw_mp_items();
}

// The number of `name` in the book, added when it is new; 0 for no name.
int32_t model_number(RtcwSceneBook& book, std::string_view name) {
  if (name.empty()) return 0;
  const auto own = book.models.begin() + kRtcwSceneNumbered;
  const auto at = std::find(own, book.models.end(), name);
  const auto n = static_cast<int32_t>(at - book.models.begin());
  if (at == book.models.end()) book.models.emplace_back(name);
  return n;
}

// What flies from each weapon.
void list_thrown(RtcwSceneBook& book) {
  struct Row {
    int32_t single, multi;
    std::string_view one, many;
  };
  constexpr std::string_view kStick = "models/ammo/grenade1.md3";
  constexpr std::string_view kPineapple = "models/weapons2/grenade/pineapple.md3";
  constexpr std::string_view kRocket = "models/ammo/rocket/rocket.md3";
  const Row rows[] = {
      {gc::kRtcwWeaponPanzerfaust, gc::kRtcwMpWeaponPanzerfaust, kRocket, kRocket},
      {gc::kRtcwWeaponGrenadeLauncher, gc::kRtcwMpWeaponGrenadeLauncher, kStick, kStick},
      {gc::kRtcwWeaponGrenadePineapple, gc::kRtcwMpWeaponGrenadePineapple, kPineapple, kPineapple},
      {gc::kRtcwWeaponDynamite, gc::kRtcwMpWeaponDynamite, "models/ammo/dynamite.md3",
       "models/multiplayer/dynamite/dynamite.md3"},
      {gc::kRtcwWeaponGrenadeSmoke, gc::kRtcwMpWeaponSmokeGrenade, kPineapple,
       "models/multiplayer/smokegrenade/smokegrenade.md3"},
  };
  const bool single = book.release == RtcwRelease::kSingle;
  book.thrown.assign(64, 0);
  for (const Row& row : rows)
    book.thrown[static_cast<size_t>(single ? row.single : row.multi)] =
        model_number(book, single ? row.one : row.many);
}

void list_items(RtcwSceneBook& book) {
  for (const gc::RtcwSpItem& item : items_of(book.release)) {
    std::array<int32_t, 3> row{};
    // A weapon's second model is the viewer's own hands', never seen lying about.
    for (size_t i = 0; i < row.size(); ++i)
      if (item.kind != gc::kRtcwItemWeapon || i != 1) row[i] = model_number(book, item.models[i]);
    book.items.push_back(row);
    // A gun's stand is named after the gun; most have none, which the pictures' side finds out.
    const std::string_view gun = item.models[0];
    int32_t stand = 0;
    if (item.kind == gc::kRtcwItemWeapon && !gun.empty())
      stand = model_number(book, std::string(gun.substr(0, gun.rfind('.'))) + "_stand.md3");
    book.stands.push_back(stand);
  }
}

// A client's look as a row of the book's figures, 0 when nobody is there.
int32_t list_look(RtcwSceneBook& book, const std::string& text) {
  const std::string model{g3::packet_info_value(text, "model")};
  if (model.empty()) return 0;
  std::string head{g3::packet_info_value(text, "head")};
  if (head.empty()) head = "default";
  std::string look = model;
  if (model.find('/') == std::string::npos) look += "/default";
  look.append("/").append(head);
  const auto at = std::find(book.figures.begin() + 1, book.figures.end(), look);
  const auto n = static_cast<int32_t>(at - book.figures.begin());
  if (at == book.figures.end()) book.figures.push_back(std::move(look));
  return n;
}

const g3::PathKinds& path_kinds() {
  static const g3::PathKinds k = [] {
    using g3::PathKind;
    g3::PathKinds out;
    for (const PathKind p :
         {PathKind::still, PathKind::interpolated, PathKind::linear, PathKind::linear_stop,
          PathKind::linear_stop, PathKind::sine, PathKind::gravity, PathKind::low_gravity,
          PathKind::floating, PathKind::paused, PathKind::accelerate, PathKind::decelerate})
      out.by_number[static_cast<size_t>(out.count++)] = p;
    return out;
  }();
  return k;
}

g3::Path path_of(const gc::RtcwTrajectory& t) {
  return {.kind = path_kinds().of(t.kind),
          .time = t.time,
          .duration = t.duration,
          .base = {t.base[0], t.base[1], t.base[2]},
          .delta = {t.delta[0], t.delta[1], t.delta[2]}};
}

void at_time(const gc::RtcwTrajectory& t, int32_t ms, float (&out)[3]) {
  const ge::shooter::Vec3f at = g3::path_at(path_of(t), ms);
  out[0] = at.x;
  out[1] = at.y;
  out[2] = at.z;
}

// Angles read as if they were a way, one long.
void way_of_angles(const float (&angles)[3], float (&way)[3]) {
  ge::shooter::Vec3f v{angles[0], angles[1], angles[2]};
  ge::shooter::normalize(v);
  way[0] = v.x, way[1] = v.y, way[2] = v.z;
}

void lengthen(g3::FigureAxes& axes, const float (&by)[3]) {
  for (size_t i = 0; i < 3; ++i)
    for (float& c : axes[i]) c *= by[i];
}

// One entity on the frame.
struct Told {
  const RtcwSceneBook& book;
  const RtcwSceneIn& in;
  const RtcwEntityState& s;
  Type type;
  float origin[3] = {}, angles[3] = {};
  RtcwScene& out;
};

// The frame a thing is drawn at. A mover flows from frame to frame only where it says so; what
// stands always does.
RtcwPosed posed(const RtcwEntityState& s, bool mover, float between) {
  RtcwPosed p{.frame = s.frame, .before = s.frame};
  if (s.frame <= 0 || (mover && (s.flags & kFramesFlow) == 0)) return p;
  --p.before;
  p.part = 1.0f - between;
  return p;
}

void add_model(Told& t, int32_t model, const g3::FigureAxes& axes, bool frames, bool shone) {
  if (model <= 0 || static_cast<size_t>(model) >= t.book.models.size()) return;
  RtcwSceneModel m;
  m.entity = t.s.number;
  m.model = model;
  for (size_t i = 0; i < 3; ++i) m.origin[i] = t.origin[i];
  m.axes = axes;
  if (frames) {
    const RtcwPosed p = posed(t.s, t.type == Type::kMover, t.in.between);
    m.frame = p.frame, m.before = p.before, m.back = p.part;
  }
  m.shone = shone;
  constexpr int32_t kWrecked = 2;
  // A match's wrecked gun smokes by its flag instead (add_fumes).
  const bool gun = t.type == Type::kMountedGun && t.book.release == RtcwRelease::kSingle;
  m.steams = (t.type == Type::kModel || gun) && t.s.frame == kWrecked;
  t.out.models.push_back(m);
}

// The dead that burn breathe fire.
void breathe_fire(const Told& t, RtcwSceneFigure& f) {
  if (f.character != static_cast<int32_t>(gc::RtcwCastCharacter::kZombie) || f.dead) return;
  const gc::RtcwBreath breath = gc::rtcw_zombie_breath(t.s, t.in.time_ms);
  f.burning = breath.burns;
  f.fire = breath.force;
}

// Zombies and Helga call spirits.
void add_haunt(const Told& t, const RtcwSceneFigure& f) {
  constexpr int32_t kCalls = 0x8, kOtherPower = 0x10000;
  const bool ghosts = f.character == static_cast<int32_t>(gc::RtcwCastCharacter::kHelga);
  if (!ghosts && f.character != static_cast<int32_t>(gc::RtcwCastCharacter::kZombie)) return;
  RtcwHaunt& h = t.out.haunts.emplace_back();
  h.entity = f.entity;
  h.kind = ghosts ? RtcwSpiritKind::kGhost : RtcwSpiritKind::kSkull;
  std::copy_n(f.origin, 3, h.at);
  std::copy_n(t.s.origin2, 3, h.prey);
  h.prey_entity = t.s.other_entity2;
  h.after_viewer = h.prey_entity == t.in.own_client;
  h.calls = (t.s.flags & kCalls) != 0;
  h.busy = (t.s.flags & kOtherPower) != 0 || t.s.effect_times[0] < t.s.effect_times[2];
  h.dead = f.dead;
  h.called_ms = t.s.effect_times[0];
}

// How much of a body burns: it catches and goes out over 1.5 seconds. Burning dead always do.
float flames_on(const gc::RtcwEntityState& s, RtcwSceneFigure& f, int32_t now) {
  constexpr float kOverMs = 1500;
  constexpr int32_t kLongLit = 1000;
  if (f.guest == 0 && f.character == static_cast<int32_t>(gc::RtcwCastCharacter::kZombie) &&
      s.frame == 1 && s.time2 == 0) {
    f.fire_from_ms = now - kLongLit;
    return 1;
  }
  f.fire_from_ms = s.fire_start, f.fire_until_ms = s.fire_end;
  if (now <= s.fire_start || now >= s.fire_end) return 0;
  return std::min({static_cast<float>(now - s.fire_start) / kOverMs,
                   static_cast<float>(s.fire_end - now) / kOverMs, 1.0f});
}

void add_figure(Told& t) {
  if (t.s.client < 0 || static_cast<size_t>(t.s.client) >= t.book.look_of.size()) return;
  RtcwSceneFigure f;
  f.look = t.book.look_of[static_cast<size_t>(t.s.client)];
  if (f.look <= 0) return;
  static_cast<gc::RtcwFigureTold&>(f) = gc::rtcw_figure_told(t.s, t.origin, t.angles, t.in.wire);
  if (t.book.release == RtcwRelease::kSingle) f.guest = rtcw_told_guest(t.s);
  f.guest_frame = f.guest != 0 ? t.s.frame : 0;
  f.damage = t.s.damage_flags;
  f.large = t.s.density != 0;
  f.own = t.s.number == t.in.own_client;
  // The dead of the warriors' tombs go down into the floor.
  constexpr float kDeep = 64, kDeepIn = 12000;
  const int32_t sinks = t.s.effect_times[2];
  if (f.dead && f.character == static_cast<int32_t>(gc::RtcwCastCharacter::kWarriorZombie) &&
      sinks != 0 && t.in.time_ms > sinks)
    f.origin[2] -= kDeep * static_cast<float>(t.in.time_ms - sinks) / kDeepIn;
  f.team = t.s.team;
  constexpr float kCommon = 18;  // half as wide as a body is
  f.girth = static_cast<float>(t.s.solid & 0xff) / kCommon;
  f.stands = t.s.ground_entity != gc::kRtcwEntityNone;
  f.alight = flames_on(t.s, f, t.in.time_ms);
  f.carries =
      t.book.release == gc::RtcwRelease::kMulti && (t.s.powerups & kRtcwDocumentsMark.effect) != 0;
  if (f.guest == 0) {
    breathe_fire(t, f);
    add_haunt(t, f);
  }
  t.out.figures.push_back(f);
}

// What of the game worn lies in this item's place: upright.
RtcwSceneWornItem worn_lying(const Told& t) {
  RtcwSceneWornItem out;
  const gc::RtcwWornItem* row = gc::rtcw_worn_item(t.in.worn, t.s.model);
  if (row == nullptr || row->gift == gc::RtcwWornGift::kPack) return out;
  out.item = t.s.model;
  out.lift = row->lift;
  out.yaw = t.angles[1];
  return out;
}

void add_item(Told& t) {
  const std::span<const gc::RtcwSpItem> rows = items_of(t.book.release);
  if (t.s.model <= 0 || static_cast<size_t>(t.s.model) >= rows.size()) return;
  const auto n = static_cast<size_t>(t.s.model);
  const gc::RtcwSpItem& item = rows[n];
  const std::array<int32_t, 3>& models = t.book.items[n];
  float angles[3] = {t.angles[0], t.angles[1], t.angles[2]};
  if ((t.s.flags & kSpins) != 0 && t.s.ground_entity <= 0) {
    angles[0] = angles[2] = 0;
    angles[1] = static_cast<float>(t.in.time_ms & 2047) * 360.0f / 2048.0f;
  }
  const g3::FigureAxes upright = g3::figure_axes(angles);
  float on_side[3] = {angles[0], angles[1], angles[2]};
  int32_t model = models[0];
  float size = 1;
  RtcwSceneStand stand;
  if (item.kind == gc::kRtcwItemWeapon) {
    size = 1.5f;
    stand = {t.book.stands[n], t.s.frame, g3::figure_axes(angles)};
    lengthen(stand.axes, {size, size, size});
    on_side[2] += 90;
    if (models[2] != 0) {
      model = models[2];
    } else {
      std::ranges::copy(on_side, std::begin(angles));
    }
  } else if (item.kind == gc::kRtcwItemHealth || item.kind == gc::kRtcwItemAmmo ||
             item.kind == gc::kRtcwItemPowerup) {
    if (t.s.density >= 0 && t.s.density < kStates)
      model = t.s.density < 3 ? models[static_cast<size_t>(t.s.density)] : 0;
  }
  int32_t instead = model == models[2] ? models[0] : 0;
  if (t.s.model2 != 0) instead = models[0], model = t.s.model2;
  g3::FigureAxes axes = g3::figure_axes(angles), instead_axes = g3::figure_axes(on_side);
  lengthen(axes, {size, size, size});
  lengthen(instead_axes, {size, size, size});
  const size_t before = t.out.models.size();
  add_model(t, model, axes, false, true);
  if (t.out.models.size() == before) return;
  t.out.models.back().item = t.out.models.back().casts = true;
  t.out.models.back().upright = upright;
  t.out.models.back().lies = worn_lying(t);
  t.out.models.back().treasure = item.kind == gc::kRtcwItemTreasure;
  t.out.models.back().stand = stand;
  t.out.models.back().instead = instead;
  t.out.models.back().instead_axes = instead_axes;
  t.out.models.back().steams = item.class_name == kHotMeal && t.s.density < kStates;
}

// The light it throws, by a word of its own or by the levels told of it.
void add_lamp(Told& t) {
  RtcwSceneLamp lamp;
  const auto word = static_cast<uint32_t>(t.s.constant_light);
  for (size_t i = 0; i < 3; ++i) {
    lamp.origin[i] = t.origin[i];
    lamp.colour[i] = static_cast<float>((word >> (8 * i)) & 255) / 255.0f;
  }
  lamp.reach = static_cast<float>((word >> 24) * 4);
  for (const RtcwLampLevels& told : t.book.lamps)
    if (told.entity == t.s.number) lamp.reach = rtcw_lamp_reach(told, t.in.time_ms);
  if (lamp.reach > 0) t.out.lamps.push_back(lamp);
}

void add_coil(Told& t) {
  const gc::RtcwEntityState& s = t.s;
  RtcwBoltSource& coil =
      t.out.coils.emplace_back(RtcwBoltSource{.kind = RtcwBoltKind::kCoil,
                                              .entity = s.number,
                                              .round = s.angles2[0],
                                              .wide = static_cast<float>(s.frame),
                                              .stays_ms = s.time2,
                                              .count = s.density,
                                              .wavers = s.time2});
  std::copy_n(s.origin, 3, coil.at.begin());
  std::copy_n(s.origin2, 3, coil.toward.begin());
  if (s.light_intensity == 0) return;
  coil.shines = static_cast<float>(s.time);
  for (size_t i = 0; i < 3; ++i)
    coil.colour[i] = static_cast<float>(s.light_intensity >> (8 * i) & 255) / 255;
}

void add_flame(Told& t) {
  gc::RtcwNozzle n;
  if (gc::rtcw_level_fire(t.s, {t.angles[0], t.angles[1], t.angles[2]}, n))
    t.out.flames.push_back(n);
}

// What is broken sparks along its angles, read as if they were a way.
void add_wreck(Told& t, bool smokes) {
  RtcwSceneWreck& w = t.out.wrecks.emplace_back();
  w.smokes = smokes;
  std::copy_n(t.origin, 3, w.at);
  way_of_angles(t.angles, w.way);
}

void add_searchlight(Told& t) {
  constexpr int32_t kBroken = 1;
  RtcwSceneBeam& b = t.out.beams.emplace_back();
  b.entity = t.s.number;
  std::copy_n(t.s.origin, 3, b.origin);
  std::copy_n(t.s.origin2, 3, b.aim);
  if (t.s.density > 0 && static_cast<size_t>(t.s.density) < t.book.sweeps.size())
    b.path = t.book.sweeps[static_cast<size_t>(t.s.density)];
  if (t.s.frame != kBroken) return;
  b.broken_ms = t.s.time2;
  add_wreck(t, true);
  constexpr int32_t kBursts = 100, kGlass = 1, kMuch = 50;  // ms, by RtcwSceneHit
  if (t.in.time_ms - t.s.time2 >= kBursts) return;
  RtcwSceneHit& h = t.out.hits.emplace_back();
  h.entity = t.s.number, h.turn = t.s.time2;
  h.kind = RtcwHitKind::kLampGone;
  h.stuff = kGlass, h.mass = kMuch, h.light = true;
  std::copy_n(t.origin, 3, h.at);
  for (size_t i = 0; i < 3; ++i) h.way[i] = b.aim[i] - b.origin[i];
}

void add_bat(Told& t) {
  for (size_t i = 0; i < 3; ++i) t.angles[i] = t.s.angles[i];
  add_model(t, t.book.bat, g3::figure_axes(t.angles), false, true);
}

// What sent it, when that was another game's weapon worn over this one's.
const RtcwWornLook* worn_sender(const RtcwSceneIn& in, const RtcwEntityState& s) {
  return s.damage_flags == gc::kRtcwWornMissile ? rtcw_worn_look(in.worn, s.weapon) : nullptr;
}

void add_worn_flight(Told& t, const RtcwWornLook& look) {
  constexpr float kLit = 200;
  if (!look.smokes && look.ball == RtcwWornBall::kNone &&
      look.shines[0] + look.shines[1] + look.shines[2] <= 0)
    return;
  RtcwSceneFlight& f = t.out.flights.emplace_back();
  f.entity = t.s.number;
  f.worn = t.s.weapon;
  f.path = path_of(t.s.pos);
  if (look.smokes) f.trail = RtcwTrailKind::kSmoke;
  std::ranges::copy(look.shines, std::begin(f.light));
  f.reach = kLit;
  std::copy_n(t.origin, 3, f.origin);
}

// What a missile leaves behind it and the light it carries, by its kind or its weapon.
void add_flight(Told& t) {
  const bool single = t.book.release == RtcwRelease::kSingle;
  const auto from = [&](int32_t sp, int32_t mp) { return t.s.weapon == (single ? sp : mp); };
  RtcwSceneFlight f;
  if (t.type == Type::kPart) {
    f.trail = RtcwTrailKind::kPart;
  } else if (t.type == Type::kColumn) {
    f.trail = RtcwTrailKind::kColumn;
  } else if (t.type == Type::kSmokyColumn) {
    f.trail = RtcwTrailKind::kSmokyColumn;
  } else if (t.type == Type::kJet) {
    f.trail = RtcwTrailKind::kJet;
  } else if (from(gc::kRtcwWeaponPanzerfaust, gc::kRtcwMpWeaponPanzerfaust)) {
    f.trail = t.type == Type::kBarrel ? RtcwTrailKind::kBurning : RtcwTrailKind::kSmoke;
    f.light[0] = 0.75f, f.light[1] = 0.3f;
    f.reach = 200;
  } else if (from(gc::kRtcwWeaponGrenadeLauncher, gc::kRtcwMpWeaponGrenadeLauncher) ||
             from(gc::kRtcwWeaponGrenadePineapple, gc::kRtcwMpWeaponGrenadePineapple) ||
             from(gc::kRtcwWeaponMortar, gc::kRtcwMpWeaponMortar)) {
    f.trail = RtcwTrailKind::kRibbon;
  } else if (from(gc::kRtcwWeaponGrenadeSmoke, gc::kRtcwMpWeaponSmokeGrenade) ||
             (!single && t.s.weapon == gc::kRtcwMpWeaponSmoketrail)) {
    f.trail = RtcwTrailKind::kDye;
    f.blue = t.s.other_entity2 == 0;
  } else if (!single && t.s.weapon == gc::kRtcwMpWeaponDynamite) {
    f.charge = true;
    // One not armed yet carries its side past these.
    f.armed_ms = t.s.team < 4 ? t.s.effect_times[0] : -1;
  } else {
    return;
  }
  // The campaign's leave no bubbles.
  if (!single && f.trail == RtcwTrailKind::kRibbon)
    f.bubble = 2;
  else if (!single && f.trail != RtcwTrailKind::kDye && !f.charge)
    f.bubble = 3;
  f.entity = t.s.number;
  f.path = path_of(t.s.pos);
  f.weave = static_cast<float>(t.s.density);
  f.lasts_ms = static_cast<int32_t>(t.s.angles[0]);
  f.size = std::trunc(t.s.angles[1]), f.grown = std::trunc(t.s.angles[2]);
  for (size_t i = 0; i < 3; ++i) {
    f.origin[i] = t.origin[i];
    f.weave_about[i] = t.s.apos.base[i];
  }
  t.out.flights.push_back(f);
}

int32_t rocket_of(RtcwRelease release) {
  return release == RtcwRelease::kSingle ? int32_t{gc::kRtcwWeaponPanzerfaust}
                                         : gc::kRtcwMpWeaponPanzerfaust;
}

// A monster's own: one that is thrown leaves nothing behind it, one that bursts smoke.
void add_guest_flight(Told& t, const gc::RtcwGuestAttack& sent) {
  if (sent.charge.thrown || sent.charge.blast <= 0) return;
  constexpr float kLit = 200;
  RtcwSceneFlight& f = t.out.flights.emplace_back();
  f.entity = t.s.number;
  f.path = path_of(t.s.pos);
  f.trail = RtcwTrailKind::kSmoke;
  f.light[0] = 0.75f, f.light[1] = 0.3f;
  f.reach = kLit;
  std::copy_n(t.origin, 3, f.origin);
}

void add_missile(Told& t) {
  const gc::RtcwGuestAttack* sent =
      t.type == Type::kMissile ? gc::rtcw_guest_sender(t.s.damage_flags) : nullptr;
  const RtcwWornLook* worn = t.type == Type::kMissile ? worn_sender(t.in, t.s) : nullptr;
  if (sent != nullptr)
    add_guest_flight(t, *sent);
  else if (worn != nullptr)
    add_worn_flight(t, *worn);
  else
    add_flight(t);
  if (t.type == Type::kColumn || t.type == Type::kSmokyColumn || t.type == Type::kJet) return;
  int32_t model = 0;
  if (t.type == Type::kPart || t.type == Type::kFlying) {
    model = t.s.model;
  } else if (t.type == Type::kBarrel) {
    model = t.book.thrown[0];
  } else if (t.s.weapon > 0 && static_cast<size_t>(t.s.weapon) < t.book.thrown.size()) {
    model = t.book.thrown[static_cast<size_t>(t.s.weapon)];
    // Only another game's weapon sends something from a gun that sends nothing itself.
    if (model == 0) model = t.book.thrown[static_cast<size_t>(rocket_of(t.book.release))];
  }
  const bool still = t.s.pos.kind == gc::kRtcwTrStationary;
  const float roll = static_cast<float>((still ? t.s.time : t.in.time_ms / 4) % 360);
  const size_t before = t.out.models.size();
  add_model(t, model, rtcw_flying_axes(t.s.pos.delta, roll), false, false);
  if (t.out.models.size() == before) return;
  if (worn != nullptr) t.out.models.back().worn = t.s.weapon;
  const int32_t smoke = t.book.release == RtcwRelease::kSingle
                            ? int32_t{gc::kRtcwWeaponGrenadeSmoke}
                            : gc::kRtcwMpWeaponSmokeGrenade;
  t.out.models.back().flies = t.type == Type::kMissile && t.s.weapon != smoke;
  if (sent != nullptr) t.out.models.back().guest_shot = t.s.damage_flags;
}

void add_mover(Told& t) {
  const bool brush = t.s.solid == kBrushSolid;
  // What breaks stands as it was placed, whatever its path says.
  if (t.type == Type::kBreakable)
    for (size_t i = 0; i < 3; ++i) t.angles[i] = t.s.angles[i];
  if (brush) {
    RtcwSceneBrush b{.entity = t.s.number, .brush = t.s.model};
    for (size_t i = 0; i < 3; ++i) b.origin[i] = t.origin[i], b.angles[i] = t.angles[i];
    (t.s.model2 == 0 ? t.out.brushes : t.out.standins).push_back(b);
    if (t.s.model2 == 0) return;
  }
  g3::FigureAxes axes = g3::figure_axes(t.angles);
  if (t.s.density == kScaled) lengthen(axes, t.s.angles2);
  add_model(t, t.s.model2 != 0 ? t.s.model2 : t.s.model, axes, true, t.type == Type::kAlarm);
  constexpr int32_t kShot = 2;
  if (t.type == Type::kAlarm && t.s.frame == kShot) add_wreck(t, false);
  // Its density word tells of a plane.
  constexpr int32_t kFlies = 7, kFires = 8;
  if (t.type != Type::kMover || t.out.models.empty() || t.out.models.back().entity != t.s.number)
    return;
  if (t.s.density == kFlies) t.out.models.back().plane = RtcwPlane::kFlies;
  if (t.s.density == kFires) t.out.models.back().plane = RtcwPlane::kFires;
}

void add_standing(Told& t) {
  g3::FigureAxes axes = g3::figure_axes(t.angles);
  if (t.type == Type::kModel && (t.s.angles2[0] != 0 || t.s.angles2[1] != 0 || t.s.angles2[2] != 0))
    lengthen(axes, t.s.angles2);
  const size_t before = t.out.models.size();
  add_model(t, t.s.model, axes, true, false);
  if (t.out.models.size() == before) return;
  RtcwSceneModel& m = t.out.models.back();
  m.scenery = t.type == Type::kModel;
  if (t.type == Type::kGeneral && t.s.model != 0 && t.s.model == t.book.hook) {
    RtcwSceneHook& hook = t.out.hooks.emplace_back();
    hook.entity = t.s.number, hook.owner = t.s.other_entity;
    m.hook = true;
    std::copy_n(t.origin, 3, hook.at);
  }
  m.casts = true;
  if (t.type != Type::kMountedGun || !t.in.wire || t.s.other_entity == t.s.number) return;
  m.gunner = t.s.other_entity;
  // The viewer's own follows the eye with no wait for the server.
  const auto own = std::ranges::find(t.in.entities, t.in.own_client, &RtcwEntityState::number);
  if (m.gunner != t.in.own_client || own == t.in.entities.end() ||
      (own->flags & gc::kRtcwFlagMountedGun) == 0)
    return;
  float turned[3];
  at_time(own->apos, t.in.time_ms, turned);
  m.axes = g3::figure_axes(turned);
}

// A match's flag on its pole. The campaign's things of this number are in none of its levels.
void add_pole(Told& t) {
  if (t.book.release != RtcwRelease::kMulti) return;
  const size_t before = t.out.models.size();
  add_model(t, t.s.model, g3::figure_axes(t.angles), false, false);
  if (t.out.models.size() == before) return;
  RtcwSceneModel& m = t.out.models.back();
  const RtcwPosed p =
      rtcw_pole_posed(t.s.frame, t.in.time_ms - rtcw_pole_from(t.in.poles, t.s.number));
  m.frame = p.frame, m.before = p.before, m.back = p.part;
  m.casts = true;
}

// Its box off the solid word: half its width, how far down and, 32 more than that, how far up.
void add_body(Told& t) {
  const int32_t solid = t.s.solid;
  if (solid == 0 || solid == kBrushSolid || t.type == Type::kItem || t.s.number == t.in.own_client)
    return;
  constexpr int32_t kByte = 0xff, kUnder = 32;
  const float reach[3] = {static_cast<float>(solid & kByte), static_cast<float>(solid & kByte),
                          static_cast<float>(solid >> 8 & kByte)};
  const float up = static_cast<float>((solid >> 16 & kByte) - kUnder);
  RtcwSceneBox& box = t.out.bodies.emplace_back();
  for (size_t i = 0; i < 3; ++i) {
    box.least[i] = t.origin[i] - reach[i];
    box.most[i] = t.origin[i] + (i == 2 ? up : reach[i]);
  }
}

// A match's entity says by its flags that it smokes; one may do both.
void add_fumes(Told& t) {
  for (const bool black : {false, true}) {
    if ((t.s.flags & (black ? gc::kRtcwMpFlagSmokesBlack : gc::kRtcwMpFlagSmokes)) == 0) continue;
    RtcwSceneFume& f = t.out.fumes.emplace_back();
    f.entity = t.s.number;
    f.black = black;
    std::copy_n(t.origin, 3, f.origin);
  }
}

// A lamp's glow: its colour a byte each from the lowest, its size in 255ths.
void add_glow(Told& t) {
  RtcwSceneGlow g;
  g.entity = t.s.number;
  g.size = static_cast<float>(t.s.density) / 255.0f;
  for (size_t i = 0; i < 3; ++i) {
    g.origin[i] = t.origin[i];
    g.colour[i] = static_cast<uint8_t>((t.s.light_intensity >> (8 * i)) & 255);
  }
  t.out.glows.push_back(g);
}

// The event a number stands for here, 0: none read.
constexpr int32_t kFleshHit = 70, kWallHit = 71, kMissileHit = 72, kMissileMiss = 73, kHatOff = 78,
                  kAlarmGone = 85, kInPieces = 90, kApart = 101, kEffect = 102, kSmallBlast = 107,
                  kSmoke = 95, kGreatBlast = 108, kShards = 114, kLeak = 116, kSlick = 118,
                  kSlickGone = 119, kDust = 131, kGate = 140, kMortar = 103;
int32_t struck_by(const RtcwSceneIn& in, int32_t number) {
  if (number == 0) return 0;
  // A match tells a mounted gun's rounds apart; they strike as any other's.
  constexpr int32_t kMountedFlesh = 141, kMountedWall = 142;
  if (in.wire && number == kMountedFlesh) return kFleshHit;
  if (in.wire && number == kMountedWall) return kWallHit;
  for (const int32_t e : {kFleshHit, kWallHit, kMissileHit, kMissileMiss, kHatOff, kAlarmGone,
                          kInPieces, kApart, kEffect, kSmallBlast, kGreatBlast, kShards, kSmoke,
                          kDust, kLeak, kSlick, kSlickGone, kGate, kMortar})
    if ((in.wire ? gc::rtcw_mp_event(e) : e) == number) return e;
  return 0;
}

// What bursts as a missile of `weapon` strikes; false: nothing shows.
bool blast_of(RtcwRelease release, int32_t weapon, RtcwHitKind* out) {
  const bool single = release == RtcwRelease::kSingle;
  struct Row {
    int32_t single, multi;
    RtcwHitKind kind;
  };
  constexpr Row kRows[] = {
      {gc::kRtcwWeaponGrenadeLauncher, gc::kRtcwMpWeaponGrenadeLauncher, RtcwHitKind::kGrenade},
      {gc::kRtcwWeaponGrenadePineapple, gc::kRtcwMpWeaponGrenadePineapple, RtcwHitKind::kGrenade},
      {gc::kRtcwWeaponPanzerfaust, gc::kRtcwMpWeaponPanzerfaust, RtcwHitKind::kRocket},
      {gc::kRtcwWeaponDynamite, gc::kRtcwMpWeaponDynamite, RtcwHitKind::kDynamite},
      {gc::kRtcwWeaponMortar, gc::kRtcwMpWeaponMortar, RtcwHitKind::kMortar},
  };
  for (const Row& row : kRows)
    if (weapon == (single ? row.single : row.multi)) return *out = row.kind, true;
  return false;
}

// What a level blows out or spills, told whole by an entity of its own.
RtcwSceneHit blown(int32_t event, const RtcwEntityState& s, RtcwSceneHit h) {
  h.kind = event == kSmoke   ? RtcwHitKind::kSmoke
           : event == kDust  ? RtcwHitKind::kDust
           : event == kLeak  ? RtcwHitKind::kLeak
           : event == kSlick ? RtcwHitKind::kSlick
                             : RtcwHitKind::kSlickGone;
  std::copy_n(s.origin, 3, h.at);
  std::copy_n(event == kDust ? s.angles : s.origin2, 3, h.way);
  h.stuff = event == kLeak ? s.team : s.density;
  h.mass = s.density;
  h.blown = {.size = s.angles2[0],
             .grown = s.angles2[1],
             .rise = s.angles2[2],
             .for_ms = event == kSlick ? static_cast<int32_t>(s.angles2[2]) : s.time,
             .holds_ms = s.time2,
             .falls = s.frame == 1};
  return h;
}

// A gate of the last fight lets a ghost through at the player.
void add_gate(const RtcwSceneIn& in, const RtcwEntityState& s, int32_t turn, RtcwScene& out) {
  constexpr float kEyes = 40;
  RtcwGate& gate = out.gates.emplace_back();
  gate.turn = turn;
  gate.haunt.entity = s.number;
  gate.haunt.kind = RtcwSpiritKind::kWarrior;
  gate.haunt.prey_entity = s.other_entity2;
  gate.haunt.after_viewer = s.other_entity2 == in.own_client;
  std::copy_n(s.origin, 3, gate.haunt.at);
  for (const RtcwEntityState& who : in.entities) {
    if (who.number != s.other_entity2) continue;
    at_time(who.pos, in.time_ms, gate.haunt.prey);
    gate.haunt.prey[2] += kEyes;
  }
}

// What an entity tells struck: a round or a blade by an entity of its own, a missile by itself.
void add_hit(const RtcwSceneBook& book, const RtcwSceneIn& in, const RtcwEntityState& s,
             RtcwScene& out) {
  RtcwSceneHit h{.entity = s.number};
  int32_t event = 0, parm = s.event_parm;
  const bool own = s.type >= kTypes;
  if (own) {
    event = struck_by(in, (s.type - kTypes) & 0xff);
    // Its number goes from one telling to the next: where it lies tells them apart.
    h.turn = s.type * 31 + parm;
    for (const float at : s.pos.base) h.turn = (h.turn & 0xffffff) * 67 + static_cast<int32_t>(at);
  } else {
    constexpr int32_t kKept = gc::kRtcwMaxEvents;
    for (int32_t n = std::max(0, s.event_sequence - kKept); n < s.event_sequence; ++n) {
      const auto at = static_cast<size_t>(n % kKept);
      const int32_t told = struck_by(in, s.events[at] & 0xff);
      if (told >= kMissileHit) event = told, parm = s.event_parms[at], h.turn = n;
    }
  }
  const auto scoped = [&](int32_t weapon) {
    const bool single = book.release == RtcwRelease::kSingle;
    return weapon ==
               (single ? int32_t{gc::kRtcwWeaponSniperrifle} : gc::kRtcwMpWeaponSniperrifle) ||
           weapon ==
               (single ? int32_t{gc::kRtcwWeaponSnooperscope} : gc::kRtcwMpWeaponSnooperscope) ||
           weapon == (single ? int32_t{gc::kRtcwWeaponFg42scope} : gc::kRtcwMpWeaponFg42scope);
  };
  switch (event) {
    case kFleshHit:
    case kWallHit:
      h.kind = event == kWallHit ? RtcwHitKind::kRound : RtcwHitKind::kInBody;
      h.shooter = s.other_entity;
      if (event == kFleshHit) h.body = parm;
      if (event == kWallHit && s.other_entity2 != gc::kRtcwEntityNone) h.off = s.other_entity2;
      for (const RtcwEntityState& who : in.entities)
        if (who.number == h.shooter) h.scoped = scoped(who.weapon);
      break;
    case kMissileHit:
    case kMissileMiss:
      if (event == kMissileHit) h.body = s.other_entity;
      if (const RtcwWornLook* worn = own ? nullptr : worn_sender(in, s); worn != nullptr) {
        h.worn = s.weapon;
        h.kind = !worn->blast.empty() && worn->smokes
                     ? worn->bounce.empty() ? RtcwHitKind::kRocket : RtcwHitKind::kGrenade
                     : RtcwHitKind::kBlade;
        break;
      }
      if (blast_of(book.release, s.weapon, &h.kind)) break;
      if (!own && event != kMissileHit) return;
      h.kind = RtcwHitKind::kBlade;
      break;
    case kInPieces:
      h.kind = RtcwHitKind::kInPieces;
      h.body = s.number;
      h.hard = s.frame;
      break;
    case kHatOff:
      h.kind = RtcwHitKind::kHatOff;
      h.body = s.number;
      break;
    case kAlarmGone:
      // Only an alarm box's going is seen; any other's breaking is told elsewhere.
      if (s.type != static_cast<int32_t>(Type::kAlarm)) return;
      h.kind = RtcwHitKind::kAlarmGone;
      break;
    case kApart:
    case kEffect: {
      constexpr int32_t kOwnPicture = 0x100;
      h.kind = event == kApart ? RtcwHitKind::kApart : RtcwHitKind::kEffect;
      h.stuff = s.effect_times[2], h.mass = s.density;
      h.light = s.weapon != 0, h.crushes = s.team != 0;
      if (event == kEffect) h.shows = parm;
      if (event == kApart && (s.flags & kOwnPicture) != 0 && s.solid == kBrushSolid)
        h.wears = s.model;
      break;
    }
    case kShards:
      h.kind = RtcwHitKind::kShards;
      h.stuff = s.density, h.count = s.frame;
      break;
    case kSmoke:
    case kDust:
    case kLeak:
    case kSlick:
    case kSlickGone:
      return out.hits.push_back(blown(event, s, h));
    case kGate:
      return add_gate(in, s, h.turn, out);
    case kMortar:
      h.kind = RtcwHitKind::kLobbed;
      h.shows = s.density;
      break;
    case kSmallBlast:
      h.kind = RtcwHitKind::kSmall;
      break;
    case kGreatBlast:
      h.kind = RtcwHitKind::kGreat;
      break;
    default:
      return;
  }
  at_time(s.pos, in.time_ms, h.at);
  const auto& ways = gc::protocol::directions();
  if (parm >= 0 && static_cast<size_t>(parm) < ways.size())
    std::copy_n(std::begin(ways[static_cast<size_t>(parm)]), 3, h.way);
  if (event == kAlarmGone) way_of_angles(s.apos.base, h.way);
  if (event == kApart) std::copy_n(s.origin2, 3, h.at);
  if (event == kEffect) std::fill_n(h.way, 3, 0.0f);
  out.hits.push_back(h);
}

// The campaign's number of a type told by multiplayer's; what neither shares is never drawn.
int32_t from_wire(int32_t type) {
  for (int32_t n = 0; n < kTypes; ++n)
    if (gc::rtcw_mp_type(n) == type && (n == 0 || gc::rtcw_mp_type(n) != 0)) return n;
  return static_cast<int32_t>(Type::kInvisible);
}

}  // namespace

g3::FigureAxes rtcw_flying_axes(const float (&along)[3], float degrees) {
  float f[3] = {along[0], along[1], along[2]};
  const float square = f[0] * f[0] + f[1] * f[1] + f[2] * f[2];
  if (square > 0) {
    const float by = 1.0f / static_cast<float>(std::sqrt(static_cast<double>(square)));
    for (float& c : f) c *= by;
  } else {
    f[2] = 1;
  }
  // Any direction across the flight to start from: the world axis least along it.
  size_t least = 0;
  for (size_t i = 1; i < 3; ++i)
    if (f[i] * f[i] < f[least] * f[least]) least = i;
  float side[3] = {};
  side[least] = 1;
  const float along_it = f[least];
  float length = 0;
  for (size_t i = 0; i < 3; ++i) {
    side[i] -= along_it * f[i];
    length += side[i] * side[i];
  }
  length = static_cast<float>(std::sqrt(static_cast<double>(length)));
  for (float& c : side) c /= length;
  const float up[3] = {f[1] * side[2] - f[2] * side[1], f[2] * side[0] - f[0] * side[2],
                       f[0] * side[1] - f[1] * side[0]};
  const double turn = static_cast<double>(degrees) * (3.14159265358979323846 / 180.0);
  const auto s = static_cast<float>(ge::core::libm::sin(turn));
  const auto c = static_cast<float>(ge::core::libm::cos(turn));
  g3::FigureAxes out{};
  for (size_t i = 0; i < 3; ++i) {
    out[0][i] = f[i];
    out[1][i] = c * side[i] + s * up[i];
    out[2][i] = c * up[i] - s * side[i];
  }
  return out;
}

const RtcwWornLook* rtcw_struck_by(const RtcwScene& scene, const RtcwSceneHit& hit) {
  constexpr int32_t kAtAStand = 0x40;  // the flag of one at a mounted gun, which stays itself
  if (scene.worn == nullptr) return nullptr;
  if (hit.worn != 0) return rtcw_worn_look(scene.worn, hit.worn);
  if (hit.kind != RtcwHitKind::kRound && hit.kind != RtcwHitKind::kInBody) return nullptr;
  const auto who = std::ranges::find(scene.figures, hit.shooter, &RtcwSceneFigure::entity);
  const bool theirs =
      who != scene.figures.end() && who->character == 0 && (who->flags & kAtAStand) == 0;
  return theirs ? rtcw_worn_look(scene.worn, who->weapon) : nullptr;
}

RtcwSceneBook rtcw_scene_book(std::span<const std::string> texts, RtcwRelease release,
                              int32_t brush_models) {
  RtcwSceneBook book;
  book.release = release;
  const bool single = release == RtcwRelease::kSingle;
  const auto models = static_cast<size_t>(single ? 32 : gc::rtcw_mp_text(32));
  const auto players = static_cast<size_t>(single ? 544 : gc::rtcw_mp_text(544));
  constexpr size_t kClients = 64;
  book.models.resize(size_t{kRtcwSceneNumbered});
  // A number's first text names nothing: 0 is "no model".
  for (size_t n = 1; n < book.models.size() && models + n < texts.size(); ++n) {
    const std::string& name = texts[models + n];
    if (!name.starts_with('*')) book.models[n] = name;
  }
  book.brushes.emplace_back();
  for (int32_t n = 1; n < brush_models; ++n)
    book.brushes.push_back(std::string("*").append(std::to_string(n)));
  book.figures.emplace_back(single ? "single" : "multi");
  book.look_of.assign(kClients, 0);
  for (size_t n = 0; n < kClients && players + n < texts.size(); ++n)
    book.look_of[n] = list_look(book, texts[players + n]);
  list_items(book);
  list_thrown(book);
  book.thrown[0] = model_number(book, kBarrelModel);
  book.bat = model_number(book, kBatModel);
#if SE_BUILT_Q2
  // The server numbers it when it lends the hook out.
  const auto hook = std::ranges::find(book.models, gc::kQ2HookFiles.hook);
  if (hook != book.models.end()) book.hook = static_cast<int32_t>(hook - book.models.begin());
#endif
  const auto lamps = static_cast<size_t>(single ? 880 : gc::rtcw_mp_text(880));
  constexpr size_t kLamps = 128;
  for (size_t n = 1; n < kLamps && lamps + n < texts.size(); ++n)
    if (RtcwLampLevels lamp = rtcw_lamp_levels(texts[lamps + n]); lamp.entity >= 0)
      book.lamps.push_back(std::move(lamp));
  const auto columns = static_cast<size_t>(single ? 736 : gc::rtcw_mp_text(736));
  constexpr size_t kColumns = 128;
  for (size_t n = 1; n < kColumns && columns + n < texts.size(); ++n)
    if (const RtcwColumn c = rtcw_column(texts[columns + n]); c.count > 0)
      book.columns.push_back(c);
  constexpr size_t kSweeps = 64, kFirstSweep = 1072;
  for (size_t n = 0; single && n < kSweeps && kFirstSweep + n < texts.size(); ++n)
    book.sweeps.push_back(texts[kFirstSweep + n]);
  book.hung = rtcw_hung_list(texts, release);
  return book;
}

namespace {

// The weapons that burn powder, by each release's numbers.
constexpr auto kGuns = std::to_array<int32_t>(
    {gc::kRtcwWeaponLuger, gc::kRtcwWeaponMp40, gc::kRtcwWeaponMauser, gc::kRtcwWeaponFg42,
     gc::kRtcwWeaponVenom, gc::kRtcwWeaponColt, gc::kRtcwWeaponThompson, gc::kRtcwWeaponGarand,
     gc::kRtcwWeaponSniperrifle, gc::kRtcwWeaponSnooperscope, gc::kRtcwWeaponFg42scope,
     gc::kRtcwWeaponSten, gc::kRtcwWeaponSilencer, gc::kRtcwWeaponAkimbo});
constexpr auto kMpGuns = std::to_array<int32_t>(
    {gc::kRtcwMpWeaponLuger, gc::kRtcwMpWeaponMp40, gc::kRtcwMpWeaponMauser, gc::kRtcwMpWeaponFg42,
     gc::kRtcwMpWeaponVenom, gc::kRtcwMpWeaponColt, gc::kRtcwMpWeaponThompson,
     gc::kRtcwMpWeaponGarand, gc::kRtcwMpWeaponSniperrifle, gc::kRtcwMpWeaponSnooperscope,
     gc::kRtcwMpWeaponFg42scope, gc::kRtcwMpWeaponSten, gc::kRtcwMpWeaponSilencer,
     gc::kRtcwMpWeaponAkimbo});

// What shows at a weapon's muzzle as it fires.
void set_fire(RtcwRelease release, int32_t weapon, RtcwSceneHeld& held) {
  const bool single = release == RtcwRelease::kSingle;
  const auto is = [&](int32_t sp, int32_t mp) { return weapon == (single ? sp : mp); };
  const auto lit = [&held](float r, float g, float b) {
    held.light[0] = r, held.light[1] = g, held.light[2] = b;
  };
  const std::span<const int32_t> guns = single ? std::span(kGuns) : std::span(kMpGuns);
  if (std::find(guns.begin(), guns.end(), weapon) != guns.end()) {
    const bool sten = is(gc::kRtcwWeaponSten, gc::kRtcwMpWeaponSten);
    held.flashes = !sten;
    if (sten) held.barrel = RtcwBarrel::kSmokes;
    if (is(gc::kRtcwWeaponVenom, gc::kRtcwMpWeaponVenom)) held.barrel = RtcwBarrel::kSwirls;
    // A match throws no cases out of the guns its classes do not carry.
    static constexpr std::array kNoCases{gc::kRtcwMpWeaponFg42,         gc::kRtcwMpWeaponGarand,
                                         gc::kRtcwMpWeaponSnooperscope, gc::kRtcwMpWeaponFg42scope,
                                         gc::kRtcwMpWeaponSilencer,     gc::kRtcwMpWeaponAkimbo};
    const bool none =
        !single && std::find(kNoCases.begin(), kNoCases.end(), weapon) != kNoCases.end();
    if (!none) held.spent = RtcwSpent::kCase;
    lit(1, 0.6f, 0.23f);
  } else if (is(gc::kRtcwWeaponPanzerfaust, gc::kRtcwMpWeaponPanzerfaust)) {
    held.flashes = true;
    held.barrel = RtcwBarrel::kTube;
    held.spent = RtcwSpent::kTube;
    lit(0.75f, 0.3f, 0);
  } else if (is(gc::kRtcwWeaponTesla, gc::kRtcwMpWeaponTesla)) {
    held.steady = true;
    held.bolts = single;
    lit(0.2f, 0.6f, 1);
  } else if (is(gc::kRtcwWeaponFlamethrower, gc::kRtcwMpWeaponFlamethrower)) {
    held.burns = true;
  }
}

}  // namespace

std::vector<RtcwSceneHeld> rtcw_scene_held(RtcwRelease release) {
  const int32_t venom = release == RtcwRelease::kSingle ? int32_t{gc::kRtcwWeaponVenom}
                                                        : int32_t{gc::kRtcwMpWeaponVenom};
  std::vector<RtcwSceneHeld> out(64);
  for (const gc::RtcwSpItem& item : items_of(release)) {
    if (item.kind != gc::kRtcwItemWeapon || item.tag <= 0 ||
        static_cast<size_t>(item.tag) >= out.size())
      continue;
    RtcwSceneHeld& held = out[static_cast<size_t>(item.tag)];
    if (!held.gun.empty()) continue;  // the first row of a weapon is the one shown
    held.gun = item.models[0];
    // The campaign's figures hold the same gun whatever their body is.
    if (release == RtcwRelease::kMulti) held.skeletal = gc::rtcw_mp_hand_model(item.tag);
    held.spun_barrel = item.tag == venom;
    set_fire(release, item.tag, held);
  }
  return out;
}

namespace {

int32_t type_of(const RtcwSceneBook& book, const RtcwSceneIn& in, const RtcwEntityState& s) {
  return in.wire && book.release == RtcwRelease::kMulti ? from_wire(s.type) : s.type;
}

// Where `s` stands, what it hangs on taken along. False: it hangs on something not in the frame.
bool place(const RtcwSceneBook& book, const RtcwSceneIn& in, const RtcwEntityState& s, int32_t deep,
           float (&origin)[3], float (&angles)[3]) {
  constexpr int32_t kDeepest = 8;
  at_time(s.pos, in.time_ms, origin);
  at_time(s.apos, in.time_ms, angles);
  if ((s.flags & kHangs) == 0 || in.tags == nullptr) return true;
  const auto hung = std::ranges::find(book.hung, s.number, &RtcwHung::entity);
  if (hung == book.hung.end()) return true;
  const auto owner = std::ranges::find(in.entities, hung->on, &RtcwEntityState::number);
  if (deep >= kDeepest || owner == in.entities.end()) return false;
  const float own[3] = {angles[0], angles[1], angles[2]};
  if (!place(book, in, *owner, deep + 1, origin, angles)) return false;
  const int32_t model = owner->model2 != 0 ? owner->model2 : owner->model;
  ge::morph::TagPose tag;
  if (model > 0 && static_cast<size_t>(model) < book.models.size()) {
    const bool mover = type_of(book, in, *owner) == static_cast<int32_t>(Type::kMover);
    in.tags->find(book.models[static_cast<size_t>(model)], hung->tag,
                  posed(*owner, mover, in.between), &tag);
  }
  rtcw_hang_at(tag, own, origin, angles);
  return true;
}

}  // namespace

void rtcw_scene(const RtcwSceneBook& book, const RtcwSceneIn& in, RtcwScene* out) {
  out->time_ms = in.time_ms;
  out->figures.clear();
  out->models.clear();
  out->hooks.clear();
  out->brushes.clear();
  out->standins.clear();
  out->looks = static_cast<int32_t>(book.figures.size());
  out->glows.clear();
  out->bodies.clear();
  out->lamps.clear();
  out->flames.clear();
  out->coils.clear();
  out->columns = book.columns;
  out->worn = in.worn;
  out->flights.clear();
  out->hits.clear();
  out->beams.clear();
  out->wrecks.clear();
  out->fumes.clear();
  out->haunts.clear();
  out->gates.clear();
  out->guest_lines.clear();
  for (const RtcwEntityState& s : in.entities) {
    add_hit(book, in, s, *out);
    if (book.release == RtcwRelease::kSingle) rtcw_guest_line(s, &out->guest_lines);
    if ((s.flags & gc::kRtcwFlagNoDraw) != 0) continue;
    const int32_t type = type_of(book, in, s);
    if (type < 0 || type >= kTypes) continue;
    Told t{.book = book, .in = in, .s = s, .type = static_cast<Type>(type), .out = *out};
    if (!place(book, in, s, 0, t.origin, t.angles)) continue;
    if (s.constant_light != 0) add_lamp(t);
    add_body(t);
    if (book.release == RtcwRelease::kMulti && t.type != Type::kPlayer) add_fumes(t);
    switch (t.type) {
      case Type::kPlayer:
        add_figure(t);
        break;
      case Type::kItem:
        add_item(t);
        break;
      case Type::kMissile:
      case Type::kBarrel:
      case Type::kPart:
      case Type::kColumn:
      case Type::kSmokyColumn:
      case Type::kJet:
      case Type::kFlying:
        add_missile(t);
        break;
      case Type::kMover:
      case Type::kBreakable:
      case Type::kAlarm:
      case Type::kLoose:
      case Type::kScaledMover:
        add_mover(t);
        break;
      case Type::kGlow:
        add_glow(t);
        break;
      case Type::kPole:
        add_pole(t);
        break;
      case Type::kCoil:
        add_coil(t);
        break;
      case Type::kSearchlight:
        add_searchlight(t);
        break;
      case Type::kFireTrap:
      case Type::kEmitter:
        add_flame(t);
        break;
      case Type::kBat:
        add_bat(t);
        break;
      case Type::kGeneral:
      case Type::kModel:
      case Type::kLocker:
      case Type::kMountedGun:
        add_standing(t);
        break;
      default:
        break;
    }
  }
}

}  // namespace shooters_edge::client
