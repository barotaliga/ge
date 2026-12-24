// Another game's items in this game's places (rtcw_worn_items.hpp).
//
// ge:summary The rows of Quake's, Quake II's and Quake III Arena's items, and what taking one does
// ge:keywords rtcw classic-remix worn-items item-rows ammo-box armour-rule found-rounds
// ge:skill classic shooter
// ge:test tests/rtcw_worn_items_test.cpp
#include "shooters_edge/rtcw/defs/rtcw_worn_items.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "shooters_edge/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_pickup.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_pickup.hpp"
#include "shooters_edge/rtcw/defs/rtcw_worn_hands.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/q1/defs/q1_body.hpp"
#endif
#if SE_BUILT_Q2
#include "shooters_edge/q2/defs/q2_body.hpp"
#endif

namespace ge::classic {

namespace {

// What a kind of ammunition of the worn game's comes in, and who burns it.
struct Box {
  std::array<std::string_view, 2> arms;  // RtcwWornArm::name
  int32_t small = 0, large = 0, most = 0;
  std::array<int32_t, 2> found{};  // with each of the weapons
  std::string_view model, large_model;
};

// The worn armour after a piece of `tier` is picked up over `had`; none: it is left lying.
struct Armour {
  int32_t tier = 0, count = 0;
};

struct Game {
  std::string_view id;
  std::array<RtcwWornItem, 3> health;  // small, plain, large
  RtcwWornItem light, heavy;
  std::span<const Box> boxes;
  std::string_view box_sound, weapon_sound;
  float lift = 0;           // its models have their middle this high over the floor
  bool boxes_turn = false;  // its ammunition goes round as its weapons do
  float (*share)(int32_t tier) = nullptr;
  std::optional<Armour> (*add)(const Armour& had, const RtcwWornItem& piece) = nullptr;
};

#if SE_BUILT_Q1 || SE_BUILT_Q2 || SE_BUILT_Q3
constexpr RtcwWornItem healing(int32_t points, std::string_view model, std::string_view sound,
                               int32_t past = 0) {
  RtcwWornItem i;
  i.amount = points;
  i.past = past;
  i.model = model;
  i.sound = sound;
  return i;
}
constexpr RtcwWornItem plate(int32_t tier, int32_t points, std::string_view model,
                             std::string_view sound, int32_t skin = 0) {
  RtcwWornItem i;
  i.gift = RtcwWornGift::kArmour;
  i.tier = tier;
  i.amount = points;
  i.model = model;
  i.sound = sound;
  i.skin = skin;
  i.turns = true;
  return i;
}
#endif

#if SE_BUILT_Q1
constexpr Box kQuakeBoxes[] = {
    {.arms = {"shotgun", "super shotgun"},
     .small = 20,
     .large = 40,
     .most = 100,
     .found = {5, 5},
     .model = "maps/b_shell0.bsp",
     .large_model = "maps/b_shell1.bsp"},
    {.arms = {"nailgun", "super nailgun"},
     .small = 25,
     .large = 50,
     .most = 200,
     .found = {30, 30},
     .model = "maps/b_nail0.bsp",
     .large_model = "maps/b_nail1.bsp"},
    {.arms = {"grenade launcher", "rocket launcher"},
     .small = 5,
     .large = 10,
     .most = 100,
     .found = {5, 5},
     .model = "maps/b_rock0.bsp",
     .large_model = "maps/b_rock1.bsp"},
    {.arms = {"lightning gun"},
     .small = 6,
     .large = 12,
     .most = 100,
     .found = {15},
     .model = "maps/b_batt0.bsp",
     .large_model = "maps/b_batt1.bsp"},
};

float quake_share(int32_t tier) { return kQ1Armours[size_t(tier)].share; }

std::optional<Armour> quake_adds(const Armour& had, const RtcwWornItem& piece) {
  if (!q1_takes_armour(had.tier, had.count, piece.tier)) return {};
  return Armour{piece.tier, piece.amount};
}

const Game& quake() {
  static constexpr std::string_view kArmour = "progs/armor.mdl", kPlated = "sound/items/armor1.wav",
                                    kHealed = "sound/items/health1.wav";
  static constexpr Game kGame{
      .id = "q1",
      .health = {healing(kQ1HealthSmall, "maps/b_bh10.bsp", "sound/items/r_item1.wav"),
                 healing(kQ1HealthPlain, "maps/b_bh25.bsp", kHealed),
                 healing(kQ1HealthPlain, "maps/b_bh25.bsp", kHealed)},
      .light = plate(1, kQ1Armours[1].value, kArmour, kPlated, 0),
      .heavy = plate(3, kQ1Armours[3].value, kArmour, kPlated, 2),
      .boxes = kQuakeBoxes,
      .box_sound = "sound/weapons/lock4.wav",
      .weapon_sound = "sound/weapons/pkup.wav",
      .share = quake_share,
      .add = quake_adds,
  };
  return kGame;
}
#endif

#if SE_BUILT_Q2
constexpr Box box2(std::string_view arm, std::string_view other, int32_t rounds, int32_t most,
                   std::string_view model) {
  // It has one size of box, and each weapon is found with one.
  return {.arms = {arm, other},
          .small = rounds,
          .large = rounds,
          .most = most,
          .found = {rounds, rounds},
          .model = model,
          .large_model = model};
}
constexpr Box kQuake2Boxes[] = {
    box2("shotgun", "super shotgun", kQ2AmmoShells, kQ2MostShells,
         "models/items/ammo/shells/medium/tris.md2"),
    box2("machinegun", "chaingun", kQ2AmmoBullets, kQ2MostBullets,
         "models/items/ammo/bullets/medium/tris.md2"),
    box2("grenade launcher", "", kQ2AmmoGrenades, kQ2MostGrenades,
         "models/items/ammo/grenades/medium/tris.md2"),
    box2("rocket launcher", "", kQ2AmmoRockets, kQ2MostRockets,
         "models/items/ammo/rockets/medium/tris.md2"),
    box2("hyperblaster", "bfg10k", kQ2AmmoCells, kQ2MostCells,
         "models/items/ammo/cells/medium/tris.md2"),
    box2("railgun", "", kQ2AmmoSlugs, kQ2MostSlugs, "models/items/ammo/slugs/medium/tris.md2"),
};

float quake2_share(int32_t tier) { return kQ2Armours[size_t(tier)].normal; }

std::optional<Armour> quake2_adds(const Armour& had, const RtcwWornItem& piece) {
  const Q2Armour now = q2_take_armour(had.tier, had.count, piece.tier);
  if (!now.taken) return {};
  return Armour{now.tier, now.count};
}

const Game& quake2() {
  constexpr int32_t kNoEnd = 999;
  static constexpr std::string_view kPlated = "sound/misc/ar1_pkup.wav";
  static constexpr Game kGame{
      .id = "q2",
      .health = {healing(kQ2HealthStim, "models/items/healing/stimpack/tris.md2",
                         "sound/items/s_health.wav", kNoEnd),
                 healing(kQ2HealthMedium, "models/items/healing/medium/tris.md2",
                         "sound/items/n_health.wav"),
                 healing(kQ2HealthLarge, "models/items/healing/large/tris.md2",
                         "sound/items/l_health.wav")},
      .light = plate(1, kQ2Armours[1].base, "models/items/armor/jacket/tris.md2", kPlated),
      .heavy = plate(3, kQ2Armours[3].base, "models/items/armor/body/tris.md2", kPlated),
      .boxes = kQuake2Boxes,
      .box_sound = "sound/misc/am_pkup.wav",
      .weapon_sound = "sound/misc/w_pkup.wav",
      .lift = 15,
      .share = quake2_share,
      .add = quake2_adds,
  };
  return kGame;
}
#endif

#if SE_BUILT_Q3
constexpr Box box3(std::string_view arm, int32_t rounds, int32_t found, std::string_view model) {
  constexpr int32_t kMost = 200;
  return {.arms = {arm},
          .small = rounds,
          .large = rounds,
          .most = kMost,
          .found = {found},
          .model = model,
          .large_model = model};
}
constexpr Box kArenaBoxes[] = {
    box3("machinegun", 50, 40, "models/powerups/ammo/machinegunam.md3"),
    box3("shotgun", 10, 10, "models/powerups/ammo/shotgunam.md3"),
    box3("grenade launcher", 5, 10, "models/powerups/ammo/grenadeam.md3"),
    box3("rocket launcher", 5, 10, "models/powerups/ammo/rocketam.md3"),
    box3("lightning gun", 60, 100, "models/powerups/ammo/lightningam.md3"),
    box3("railgun", 10, 10, "models/powerups/ammo/railgunam.md3"),
    box3("plasma gun", 30, 50, "models/powerups/ammo/plasmaam.md3"),
    box3("bfg10k", 15, 20, "models/powerups/ammo/bfgam.md3"),
};

float arena_share(int32_t /*tier*/) {
  constexpr float kTakes = 0.66f;
  return kTakes;
}

std::optional<Armour> arena_adds(const Armour& had, const RtcwWornItem& piece) {
  constexpr int32_t kMost = 200;
  if (had.count >= kMost) return {};
  return Armour{1, std::min(had.count + piece.amount, kMost)};
}

const Game& arena() {
  constexpr int32_t kTwice = 200;  // the player's most
  static constexpr std::string_view kPlated = "sound/misc/ar2_pkup.wav";
  static constexpr Game kGame = [] {
    Game g{
        .id = "q3",
        .health = {healing(5, "models/powerups/health/small_cross.md3", "sound/items/s_health.wav",
                           kTwice),
                   healing(25, "models/powerups/health/medium_cross.md3",
                           "sound/items/n_health.wav"),
                   healing(50, "models/powerups/health/large_cross.md3",
                           "sound/items/l_health.wav")},
        .light = plate(1, 50, "models/powerups/armor/armor_yel.md3", kPlated),
        .heavy = plate(1, 100, "models/powerups/armor/armor_red.md3", kPlated),
        .boxes = kArenaBoxes,
        .box_sound = "sound/misc/am_pkup.wav",
        .weapon_sound = "sound/misc/w_pkup.wav",
        .lift = 15,
        .boxes_turn = true,
        .share = arena_share,
        .add = arena_adds,
    };
    for (RtcwWornItem& i : g.health) i.turns = true;
    return g;
  }();
  return kGame;
}
#endif

const Game* game_of(const RtcwWorn& worn) {
  [[maybe_unused]] const std::string_view id = rtcw_worn_id(worn);
#if SE_BUILT_Q1
  if (id == "q1") return &quake();
#endif
#if SE_BUILT_Q2
  if (id == "q2") return &quake2();
#endif
#if SE_BUILT_Q3
  if (id == "q3") return &arena();
#endif
  return nullptr;
}

std::span<const RtcwSpItem> items_of(RtcwRelease release) {
  return release == RtcwRelease::kSingle ? rtcw_sp_items() : rtcw_mp_items();
}

// The weapon a kind of rounds is mostly for, where several burn it.
int32_t mostly_for(int32_t rounds, RtcwRelease release) {
  const bool single = release == RtcwRelease::kSingle;
  if (rounds == (single ? int32_t(kRtcwWeaponLuger) : int32_t(kRtcwMpWeaponLuger)))
    return single ? int32_t(kRtcwWeaponMp40) : int32_t(kRtcwMpWeaponMp40);
  if (rounds == (single ? int32_t(kRtcwWeaponColt) : int32_t(kRtcwMpWeaponColt)))
    return single ? int32_t(kRtcwWeaponThompson) : int32_t(kRtcwMpWeaponThompson);
  return rounds;
}

struct BoxOf {
  const Box* box = nullptr;
  int32_t found = 0;
};
BoxOf box_of(const Game& g, const RtcwWorn& worn, int32_t weapon) {
  const RtcwWornArm* arm = rtcw_worn_arm(&worn, weapon);
  if (arm == nullptr || arm->cost == 0) return {};
  for (const Box& b : g.boxes)
    for (size_t n = 0; n < b.arms.size(); ++n)
      if (b.arms[n] == arm->name) return {&b, b.found[n]};
  return {};
}

enum class Stands : uint8_t { kItself, kSmall, kPlain, kLarge, kLight, kHeavy };
struct Place {
  std::string_view class_name;
  Stands as;
};
constexpr Place kPlaces[] = {
    {"item_health_small", Stands::kSmall},    {"item_health", Stands::kPlain},
    {"item_health_turkey", Stands::kPlain},   {"item_health_breadandmeat", Stands::kPlain},
    {"item_health_large", Stands::kLarge},    {"item_armor_head", Stands::kLight},
    {"item_armor_body_hang", Stands::kHeavy}, {"item_armor_body", Stands::kHeavy},
};

// The row of `item`; none: it stays itself.
std::optional<RtcwWornItem> row_of(const Game& g, const RtcwWorn& worn, const RtcwSpItem& item,
                                   RtcwRelease release) {
  RtcwWornItem row;
  if (item.kind == kRtcwItemHealth || item.kind == kRtcwItemArmor) {
    const auto* const at = std::ranges::find(kPlaces, item.class_name, &Place::class_name);
    if (at == std::end(kPlaces)) return {};
    row = at->as == Stands::kLight   ? g.light
          : at->as == Stands::kHeavy ? g.heavy
                                     : g.health[size_t(at->as) - size_t(Stands::kSmall)];
    row.lift = g.lift;
    return row;
  }
  if (release == RtcwRelease::kMulti && item.kind == kRtcwItemWeapon &&
      item.tag == kRtcwMpWeaponAmmo) {
    row.gift = RtcwWornGift::kPack;
    return row;
  }
  if (item.kind != kRtcwItemWeapon && item.kind != kRtcwItemAmmo) return {};
  const bool weapon = item.kind == kRtcwItemWeapon;
  const BoxOf of = box_of(g, worn, weapon ? item.tag : mostly_for(item.tag, release));
  // All that share the rounds are full at the one count.
  const Box* kept = box_of(g, worn, mostly_for(item.ammo_of, release)).box;
  if (of.box == nullptr || kept == nullptr) return {};
  const bool large = item.class_name.ends_with("_large");
  row.gift = weapon ? RtcwWornGift::kWeapon : RtcwWornGift::kRounds;
  row.amount = weapon ? of.found : large ? of.box->large : of.box->small;
  row.most = kept->most;
  row.model = weapon ? std::string_view() : large ? of.box->large_model : of.box->model;
  row.sound = weapon ? g.weapon_sound : g.box_sound;
  row.lift = g.lift;
  row.turns = weapon || g.boxes_turn;
  return row;
}

struct Rows {
  const RtcwWorn* worn = nullptr;
  const Game* game = nullptr;
  RtcwRelease release = RtcwRelease::kSingle;
  std::vector<std::optional<RtcwWornItem>> items;
};

const Rows* rows_of(const RtcwWorn* worn) {
  static const std::vector<Rows> all = [] {
    std::vector<Rows> made;
    for (const std::string_view id : {"q1", "q2", "q3"})
      for (const RtcwRelease release : {RtcwRelease::kSingle, RtcwRelease::kMulti}) {
        const RtcwWorn* w = rtcw_worn(id, release);
        if (w == nullptr) continue;
        Rows& r = made.emplace_back();
        r.worn = w;
        r.game = game_of(*w);
        r.release = release;
        for (const RtcwSpItem& item : items_of(release))
          r.items.push_back(row_of(*r.game, *w, item, release));
      }
    return made;
  }();
  const auto at = std::ranges::find(all, worn, &Rows::worn);
  return worn == nullptr || at == all.end() ? nullptr : &*at;
}

// What the player's armour is worth to the worn game.
Armour armour_of(const RtcwPlayerState& ps) {
  const int32_t count = std::max(ps.stats[kRtcwStatArmor], 0);
  return {count == 0 ? 0 : std::clamp(ps.stats[kRtcwStatWornArmour], 1, 3), count};
}

bool holds(const RtcwPlayerState& ps, int32_t weapon) {
  return ((uint32_t(ps.weapons[weapon / 32]) >> (weapon % 32)) & 1U) != 0;
}

bool heals(const RtcwWornItem& row, RtcwPlayerState& ps) {
  int32_t& health = ps.stats[kRtcwStatHealth];
  const int32_t most = std::max(ps.stats[kRtcwStatMaxHealth], row.past);
  if (health >= most) return false;
  health = std::min(health + row.amount, most);
  return true;
}

// The release's own taking, all but the rounds it would give.
void taken_dry(const RtcwWornOffer& o, RtcwRelease release, const RtcwSpItem& item,
               RtcwPlayerState& ps, core::Rng& dice) {
  RtcwPlayerState after = ps;
  if (release == RtcwRelease::kSingle)
    rtcw_sp_take({.item = &item, .now = o.now}, after, dice);
  else
    rtcw_mp_take({.item = &item, .count = o.count, .let_go = o.let_go, .now = o.now}, after);
  std::ranges::copy(ps.ammo, std::begin(after.ammo));
  std::ranges::copy(ps.ammo_clip, std::begin(after.ammo_clip));
  ps = after;
}

// The lieutenant's pack: this game's grenade, and a box for each gun with a trigger.
void opens(const RtcwWornOffer& o, const Rows& all, const RtcwSpItem& item, RtcwPlayerState& ps) {
  static constexpr int32_t kNotFed[] = {kRtcwMpWeaponGrenadeLauncher, kRtcwMpWeaponGrenadePineapple,
                                        kRtcwMpWeaponPanzerfaust};
  const RtcwPlayerState was = ps;
  rtcw_mp_take({.item = &item, .now = o.now}, ps);
  std::array<bool, kRtcwMpWeaponCount> fed{};
  for (int32_t w = 1; w < kRtcwMpWeaponCount; ++w) {
    if (!holds(was, w) || std::ranges::count(kNotFed, w) != 0) continue;
    const BoxOf of = box_of(*all.game, *o.worn, w);
    const RtcwMpWeaponRow& slots = rtcw_mp_weapon(w);
    if (of.box == nullptr || std::exchange(fed[size_t(slots.ammo_of)], true)) continue;
    ps.ammo[slots.ammo_of] = was.ammo[slots.ammo_of];
    ps.ammo_clip[slots.clip_of] = was.ammo_clip[slots.clip_of];
    const Box& box = *box_of(*all.game, *o.worn, mostly_for(slots.ammo_of, all.release)).box;
    rtcw_worn_carry(ps, w, all.release, box.small, box.most);
  }
}

}  // namespace

const RtcwWornItem* rtcw_worn_item(const RtcwWorn* worn, int32_t row) {
  const Rows* all = rows_of(worn);
  if (all == nullptr || row <= 0 || size_t(row) >= all->items.size()) return nullptr;
  const std::optional<RtcwWornItem>& item = all->items[size_t(row)];
  return item ? &*item : nullptr;
}

int32_t rtcw_worn_item_weapon(const RtcwWorn* worn, int32_t row) {
  const RtcwWornItem* item = rtcw_worn_item(worn, row);
  if (item == nullptr || item->gift != RtcwWornGift::kWeapon) return 0;
  return items_of(rows_of(worn)->release)[size_t(row)].tag;
}

bool rtcw_worn_take(const RtcwWornOffer& o, RtcwPlayerState& ps, core::Rng& dice) {
  const Rows* all = rows_of(o.worn);
  const RtcwWornItem* row = rtcw_worn_item(o.worn, o.row);
  if (row == nullptr || o.helpings == kRtcwItemSpent) return false;
  const RtcwSpItem& item = items_of(all->release)[size_t(o.row)];
  switch (row->gift) {
    case RtcwWornGift::kHealth:
      return heals(*row, ps);
    case RtcwWornGift::kArmour: {
      const std::optional<Armour> now = all->game->add(armour_of(ps), *row);
      if (!now) return false;
      ps.stats[kRtcwStatArmor] = now->count;
      ps.stats[kRtcwStatWornArmour] = now->tier;
      return true;
    }
    case RtcwWornGift::kPack:
      opens(o, *all, item, ps);
      return true;
    case RtcwWornGift::kRounds:
    case RtcwWornGift::kWeapon:
      break;
  }
  const bool weapon = row->gift == RtcwWornGift::kWeapon;
  const bool room = rtcw_worn_rounds(ps, item.tag, all->release) < row->most;
  if (weapon && all->release == RtcwRelease::kMulti) {
    if (!rtcw_mp_wants({.item = &item, .count = o.count, .let_go = o.let_go, .now = o.now}, ps))
      return false;
  } else if (!room && (!weapon || holds(ps, item.tag))) {
    return false;
  }
  taken_dry(o, all->release, item, ps, dice);
  const int32_t rounds = o.let_go || o.count < 0 ? std::max(o.count, 0) : row->amount;
  rtcw_worn_carry(ps, item.tag, all->release, rounds, row->most);
  return true;
}

int32_t rtcw_worn_armour_keeps(const RtcwWorn& worn, const RtcwPlayerState& ps, int32_t damage) {
  const Rows* all = rows_of(&worn);
  const Armour had = armour_of(ps);
  if (all == nullptr || had.count == 0) return 0;
  const float share = all->game->share(had.tier);
  return std::min(int32_t(std::ceil(float(damage) * share)), had.count);
}

}  // namespace ge::classic
