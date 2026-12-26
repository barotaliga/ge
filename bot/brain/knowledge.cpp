// What a fighter knows of the map's items (knowledge.hpp): sight of their spots, the beliefs it
// keeps, the timing by how well it knows the map, and the novice's walk to learn it.
//
// ge:summary A fighter's item knowledge: sight of each spot, beliefs, timing, recall, exploring
// ge:keywords knowledge_init knowledge_update item_in_mind explore_node map_sense_of item_call
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_team_test.cpp
#include "bot/brain/knowledge.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

#include "shooter/trace.hpp"
#include "shooterbots/senses.hpp"

namespace sb = ge::shooterbots;

namespace ge::shooterbots {

namespace {

constexpr float kOwnPickup = 64;   // an item gone this near the player is its own pickup, units
constexpr double kOwnLag_s = 0.3;  // a view this old may still send the item it took
constexpr double kNotThisLife_s = 3600;  // `ItemSpot::stays`: a weapon owned, not back this life
constexpr float kOwnReach =
    112;  // a gain on the bar is an item this near (a think at a run), units
constexpr float kExploreFar = 600;  // a novice explores to a node at least this far, units
// A rocket arena's round: the foe looked for at a node this far off at least and at most, units
// (an arena is a room or two; the nodes past it are other arenas the walk never reaches).
constexpr float kArenaSearchNear = 256;
constexpr float kArenaSearchFar = 1400;

float dist(sh::Vec3f a, sh::Vec3f b) {
  const sh::Vec3f d = a - b;
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}

// Whether a fallen player's backpack gives what an item of kind `k` does: weapons and ammunition.
bool pack_gives(ItemKind k) {
  switch (k) {
    case ItemKind::health:
    case ItemKind::mega:
    case ItemKind::armor1:
    case ItemKind::armor2:
    case ItemKind::armor3:
    case ItemKind::quad:
    case ItemKind::pent:
      return false;
    default:
      return true;
  }
}

// How far item spot `at` lies from a player at `self` for a rise on its bar: as `dist`, less up to
// kOwnOver of the player's height over standing beside it (24 over the spot), so an item under a
// hop's flight counts as near as one walked over (one taken 67 over its spot at 30 across read 74
// off, past kOwnPickup). Not for an item seen going: a hop over another's pickup is no rise.
constexpr float kOwnOver = 48;  // a jump's height, units
float own_dist(sh::Vec3f at, sh::Vec3f self) {
  const float over = self.z - at.z - 24;
  if (over <= 0) return dist(at, self);
  const float dx = self.x - at.x, dy = self.y - at.y;
  const float dz = 24 + (over > kOwnOver ? over - kOwnOver : 0.f);
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// An item that was not out yet when he joined: its time from now, and its entity once one of its
// model is sent at its spot.
void late_come(const Fighter& f, const ge::shooterbots::BotView& s, ItemSpot& it, double t) {
  constexpr float kAtSpot = 48;  // the entity's origin from the map's place, across, units
  if (it.back_at <= 0) it.back_at = t + it.late_s;
  for (const sb::ViewEntity& v : f.bot.view.entities) {
    if (v.modelindex <= 0 || static_cast<size_t>(v.modelindex) >= s.models.size() ||
        s.models[static_cast<size_t>(v.modelindex)] != it.model)
      continue;
    const float dx = v.origin.x - it.at.x, dy = v.origin.y - it.at.y;
    if (dx * dx + dy * dy < kAtSpot * kAtSpot) it.ent = v.ent;
  }
}

}  // namespace

bool parse_vec(const char* text, sh::Vec3f& out) {
  if (!text) return false;
  char* end = nullptr;
  out.x = std::strtof(text, &end);
  out.y = std::strtof(end, &end);
  out.z = std::strtof(end, &end);
  return true;
}

// The map's item from its classname, by the game's rows (`BotArsenal::tables`), or false.
bool item_of(const char* cn, int spawnflags, ItemSpot& it, const BotArsenal& a) {
  const ge::shooterbots::ItemRow* r = ge::shooterbots::item_row(a.tables->items, cn, spawnflags);
  if (r == nullptr) return false;
  if (r->sets_kind) it.kind = r->kind;
  if (r->amount >= 0) it.amount = r->amount * (r->doubles && (spawnflags & 1) != 0 ? 2.f : 1.f);
  if (r->respawn_s >= 0) it.respawn_s = r->respawn_s;
  it.late_s = r->late_s;
  it.model = r->model;
  if (r->weapon != 0) it.weapon = r->weapon;
  it.role = role_of(a, it.weapon);
  it.name = r->name.empty() ? std::string(cn) : std::string(r->name);
  if (const ge::shooterbots::ItemWords* w =
          ge::shooterbots::item_words(a.heard->words, it.kind, it.weapon)) {
    it.call = w->call.data();
    it.heard = w->heard.data();
  }
  return true;
}

// The callout for an enemy at `there`: by the landmark nearest it that the player knows (a key item
// or a weapon: "enemy at RA", "enemy at RL"), the key items counted nearer; empty with none near.
std::string enemy_call(const Fighter& f, sh::Vec3f there) {
  int32_t best = -1;
  float best_d = kCallNear;
  for (size_t i = 0; i < f.items.size(); i++) {
    const ItemSpot& it = f.items[i];
    if (!it.known || (!key_item(it) && it.kind != ItemKind::weapon)) continue;
    const float d = dist(it.at, there) * (key_item(it) ? 0.5f : 1.f);
    if (d < best_d) {
      best_d = d;
      best = static_cast<int32_t>(i);
    }
  }
  return best < 0 ? std::string()
                  : std::string("enemy at ") + item_call(f.items[static_cast<size_t>(best)]);
}

MapSense map_sense_of(sb::AimSkill skill) {
  switch (skill) {
    case sb::AimSkill::novice:
      return MapSense::novice;
    case sb::AimSkill::average:
      return MapSense::average;
    default:
      return MapSense::expert;
  }
}

const char* map_sense_name(MapSense s) {
  switch (s) {
    case MapSense::novice:
      return "novice";
    case MapSense::average:
      return "average";
    case MapSense::expert:
      break;
  }
  return "expert";
}

bool key_item(const ItemSpot& it) {
  return it.kind == ItemKind::armor2 || it.kind == ItemKind::armor3 || it.kind == ItemKind::mega ||
         it.kind == ItemKind::quad || it.kind == ItemKind::pent ||
         (it.kind == ItemKind::weapon && it.role == WeaponRole::launcher);
}

const char* item_call(const ItemSpot& it) { return it.call; }

void knowledge_init(Fighter& f) {
  for (ItemSpot& it : f.items) {
    // Every item stands at the match's start, as every player knows, but the late ones.
    it.present = it.confirmed = it.ent >= 0;
    it.timed = false;
    it.known = f.sense != MapSense::novice;
    it.sightings = 0;
    it.last_seen = -1e9;
    it.in_sight = it.watched = false;
  }
  f.explore_node = -1;
  map_weights(f);
}

bool quad_glow_seen(Fighter& f, double t) {
  bool news = false;
  for (ItemSpot& it : f.items) {
    if (it.kind != ItemKind::quad) continue;
    const double earliest = t - kPowerTime_s + it.respawn_s;
    news = news || it.present || t - f.quad_glow_t > kGlowNews_s;
    if (it.present || (!it.timed && it.back_at < earliest)) {
      it.present = it.confirmed = it.watched = false;
      it.timed = false;
      it.back_at = earliest;
    }
  }
  f.quad_glow_t = t;
  return news;
}

void mega_taken(Fighter& f, int32_t i, double t, bool by_me) {
  ItemSpot& it = f.items[static_cast<size_t>(i)];
  if (it.kind != ItemKind::mega) return;
  // Its clock starts when its taker is back down to 100: nobody else can know when that is.
  it.timed = false;
  it.back_at = t + kMegaGuess_s;
  if (by_me && f.timing == MapSense::expert) f.mega_watch = i;
}

void mega_watch(Fighter& f, float health, double t) {
  if (f.mega_watch < 0) return;
  ItemSpot& it = f.items[static_cast<size_t>(f.mega_watch)];
  if (health > 100) {
    it.back_at = std::fmax(it.back_at, t + it.respawn_s + 1);  // not before its clock starts
    return;
  }
  it.back_at = t + it.respawn_s;  // down to 100 (or dead): back after its own wait, to the second
  it.timed = true;
  f.mega_watch = -1;
}

void map_weights(Fighter& f) {
  for (ItemSpot& it : f.items) it.weight = 1;
  if (f.sense != MapSense::expert) return;  // the rest rate an item the same on every map
  int n[ge::shooterbots::kItemKinds] = {};
  int launchers = 0;
  bool lg = false;
  for (const ItemSpot& it : f.items) {
    n[static_cast<int>(it.kind)]++;
    launchers += it.kind == ItemKind::weapon && it.role == WeaponRole::launcher;
    lg |= it.kind == ItemKind::weapon && it.role == WeaponRole::beam;
  }
  const bool rl = launchers > 0;
  const int ra = n[static_cast<int>(ItemKind::armor3)], ya = n[static_cast<int>(ItemKind::armor2)];
  for (ItemSpot& it : f.items) {
    const int same = n[static_cast<int>(it.kind)];
    switch (it.kind) {
      case ItemKind::armor3:
        it.weight = same == 1 ? 1.4f : 1.f;  // the one 200 on the map: whoever holds it wins
        break;
      case ItemKind::armor2:
        if (ra == 0) it.weight = same == 1 ? 1.6f : 1.3f;  // the best armour there is
        break;
      case ItemKind::mega:
        if (ra + ya == 0) it.weight = 1.5f;  // no big armour: the mega is the stack
        break;
      case ItemKind::weapon:
        if (!rl && it.role == WeaponRole::lob) it.weight = 2.f;  // the splash there is
        if (!rl && it.role == WeaponRole::beam) it.weight = 1.4f;
        if (it.role == WeaponRole::launcher)
          it.weight = (lg ? 1.f : 1.2f) * (launchers == 1 ? 1.2f : 1.f);
        break;
      default:
        break;
    }
  }
  // (`itemworth`) WHAT WINNERS TAKE: where the game's book has the winners' share of an item's
  // pickups on this map (a duel's, or a team game's once the player is on a team), its weight is
  // that share against an even half: 0.72 rates it 1.44, 0.37 rates it 0.74.
  if (!f.features[sb::Feature::itemworth]) return;
  for (ItemSpot& it : f.items)
    if (const float won = f.team != nullptr ? it.won_team : it.won_duel; won > 0)
      it.weight = std::clamp(won / 0.5f, 0.7f, 1.6f);
}

constexpr double kBare_s = 0.3;  // an empty spot stood on this long is no late frame, s

ItemNews knowledge_update(Fighter& f, const ge::shooterbots::BotView& s, int me, sh::Vec3f eye,
                          const Stats& st, double t) {
  ItemNews news;
  const sh::Vec3f self = s.world.entities[static_cast<size_t>(me)].origin;
  // ITS OWN PICKUP, off the status bar: what rose since the last think (not across a respawn).
  bool pack_now = false;  // a backpack in the view within a pickup's reach
  for (const sb::ViewEntity& v : f.bot.view.entities)
    pack_now |= v.modelindex > 0 && static_cast<size_t>(v.modelindex) < s.models.size() &&
                s.models[static_cast<size_t>(v.modelindex)] == "progs/backpack.mdl" &&
                dist(v.origin, self) < kOwnReach;
  for (ItemSpot& it : f.items)
    it.stays = f.weapons_stay && !f.weapons_go && it.kind == ItemKind::weapon;
  const Stats was = f.bar;
  f.bar = st;
  if (was.health > 0 && st.health > 0) {
    // The item bits gained, less the held ammunition's icon (256..2048: it moves with the weapon).
    const int32_t new_bits = st.items & ~was.items & ~0xf00;
    bool ammo = false;
    for (int a = 0; a < st.arsenal->ammo_count && a < kMaxAmmo; a++)
      ammo |= st.ammo[a] > was.ammo[a];
    // An item gives what the bar shows: its own amount (a box's, a pack's is any), or up to the
    // cap; a weapon its bit (or, held already, ammunition and no new bit). Health may show less
    // than the box gave, a blow taken in the same moment; never less than half (a big box's rise
    // is not laid to a small one, nor a small one's to the big).
    const auto rose_by = [](float was_v, float now, float amount, float cap) {
      if (now <= was_v) return false;
      if (amount <= 0) return true;  // no amount read off the map: any gain
      return std::fabs(now - was_v - amount) < 0.5f || now >= cap - 0.5f;
    };
    const auto hurt_too = [&](float amount) {
      const float rise = st.health - was.health;
      return rise >= amount * 0.5f && rise < amount;
    };
    const auto gives = [&](const ItemSpot& it) {
      switch (it.kind) {
        case ItemKind::health:
          return rose_by(was.health, st.health, it.amount, 100) || hurt_too(it.amount);
        case ItemKind::mega:
          return rose_by(was.health, st.health, it.amount, 250) || hurt_too(it.amount);
        case ItemKind::armor1:
        case ItemKind::armor2:
        case ItemKind::armor3:
          return st.armor > was.armor;
        case ItemKind::weapon:
          return (new_bits & it.weapon) != 0 || (new_bits == 0 && ammo && !it.stays);
        case ItemKind::quad:
        case ItemKind::pent:
          return new_bits != 0;
        default: {
          // Ammunition, by the arsenal's index of it and its cap.
          const int a = st.arsenal->item_ammo ? st.arsenal->item_ammo(it.kind) : -1;
          if (a < 0 || a >= kMaxAmmo) return false;
          return rose_by(was.ammo[a], st.ammo[a], it.amount, st.arsenal->ammo_max[a]);
        }
      }
    };
    // A backpack in the view within a pickup's reach now or a moment ago: a rise beside an item
    // believed gone is the pack's (no map item), not the item's.
    const bool pack_by = pack_now || t - f.pack_seen_t < kOwnLag_s;
    int32_t mine = -1;
    float best = kOwnReach;
    for (size_t i = 0; i < f.items.size(); i++) {
      const ItemSpot& it = f.items[i];
      if (it.ent < 0 || t - it.mine_at < kOwnLag_s || !gives(it)) continue;
      // One believed gone (a novice's guess, a sighting the view undid) only underfoot: a
      // dead player's pack dropped beside an item gives too.
      // Health, armour and a power come from no pack: the item itself gave them, back sooner than
      // he thought.
      const float d = own_dist(it.at, self);
      if (!it.present && pack_gives(it.kind) && (d >= kOwnPickup || pack_by)) continue;
      // Its own pickup there not a respawn ago: the spot is still empty (a pack on it gave).
      if (!it.present && t - it.mine_at < it.respawn_s) continue;
      if (d < best) {
        best = d;
        mine = static_cast<int32_t>(i);
      }
    }
    if (mine >= 0) {
      ItemSpot& it = f.items[static_cast<size_t>(mine)];
      const bool times =
          f.timing == MapSense::expert || (f.timing == MapSense::average && !key_item(it));
      it.present = it.confirmed = it.watched = false;
      it.mine_at = t;
      it.timed = times;
      it.back_at = t + it.respawn_s * (times ? 1.f : kGuessLate);
      f.stats.taken++;
      f.stats.pickups++;
      f.stats.took[static_cast<size_t>(it.kind)]++;
      news.taken = mine;
      news.by_me = true;
      mega_taken(f, mine, t, true);
    }
  }
  if (pack_now) f.pack_seen_t = t;
  sb::SenseSettings look = f.bot.senses.set;
  look.range = kItemSight;
  const sh::Vec3f angles{f.bot.pitch, f.bot.yaw, 0};
  for (size_t i = 0; i < f.items.size(); i++) {
    ItemSpot& it = f.items[i];
    if (it.ent < 0) late_come(f, s, it, t);
    bool sent = false;
    for (const sb::ViewEntity& v : f.bot.view.entities) sent |= v.ent == it.ent;
    // Its own pickup is not undone by the view still sending it a frame or two after the bar rose.
    if (t - it.mine_at < kOwnLag_s || (it.ent >= 0 && hidden_there(s, it.ent))) sent = false;
    // The spot in sight (as a player's middle, a little over the floor), or underfoot.
    const bool underfoot = dist(it.at, self) < kOwnPickup;
    const sh::Vec3f spot{it.at.x, it.at.y, it.at.z + 8};
    const bool looks = underfoot || sb::sees_player(s.sv, look, me, eye, angles,
                                                    {spot.x, spot.y, spot.z - look.view_height});
    it.in_sight = looks;
    if (looks && sent) {
      if (t - it.last_seen >= kSightingGap_s) it.sightings++;
      it.last_seen = t;
      it.present = it.confirmed = true;
      it.timed = false;
      if (!it.known && it.sightings >= kLearnSightings) {
        it.known = true;
        news.learned = static_cast<int32_t>(i);
      }
    } else if (looks && it.present && !it.stays) {
      // Gone from its spot in sight: taken now (seen going, or its own pickup), or found gone.
      // Seen going only when it was there at the last look (one found gone is not timed).
      const bool saw_it_go = it.watched;
      const bool times =
          f.timing == MapSense::expert || (f.timing == MapSense::average && !key_item(it));
      it.present = it.confirmed = false;
      it.timed = saw_it_go && times;
      it.back_at = t + it.respawn_s * (it.timed ? 1.f : kGuessLate);
      f.stats.taken++;
      news.taken = static_cast<int32_t>(i);
      news.by_me = underfoot && saw_it_go;
      if (news.by_me) {
        f.stats.pickups++;
        f.stats.took[static_cast<size_t>(it.kind)]++;
      }
      mega_taken(f, static_cast<int32_t>(i), t, news.by_me);
    } else if (!it.present && t >= it.back_at) {
      // Out of sight and its time come (or the guess's): believed back, not yet seen back.
      it.present = true;
      it.confirmed = it.timed;
      it.timed = false;
    }
    it.watched = looks && sent;
    // Stood on the spot of a weapon he lacks, and none there: this server's do not stay, whatever
    // its mode says (an arena's own rules), and he waits for one as for any other item.
    if (!it.stays || !underfoot || sent || (st.items & it.weapon) != 0) {
      it.bare_s = -1;
    } else if (it.bare_s < 0) {
      it.bare_s = t;
    } else if (t - it.bare_s > kBare_s) {
      f.weapons_go = true;
    }
    // One that stays is there for whoever lacks it, whoever took it; its owner gets nothing there.
    if (it.stays) {
      it.present = it.confirmed = (st.items & it.weapon) == 0;
      it.timed = false;
      it.back_at = it.present ? t : t + kNotThisLife_s;
    }
    // A campaign's items lie there once: nobody waits where one was, or comes back for it.
    if (f.items_once && !it.present) it.back_at = t + kNotThisLife_s;
  }
  return news;
}

void item_glance_offer(Fighter& f, const sb::BotView& s, int me, sh::Vec3f eye, double t,
                       ge::ai::Why* why) {
  f.bot.item_glance = false;
  if (!f.features[sb::Feature::itemglance]) return;
  const double odds = kItemGlanceOdds[static_cast<size_t>(f.sense)];
  int32_t pick = -1;
  for (size_t i = 0; i < f.items.size(); i++) {
    ItemSpot& it = f.items[i];
    if (!key_item(it) || !item_in_mind(f, static_cast<int32_t>(i))) continue;
    const sh::Vec3f spot{it.at.x, it.at.y, it.at.z + 8};
    const float d = dist(eye, spot);
    const float reach = it.glance_pass ? kItemGlanceFar : kItemGlanceNear;
    const bool line =
        d <= reach &&
        sh::trace_move(s.sv, eye, {}, {}, spot, sh::kTraceNoMonsters, me).fraction >= 1;
    if (line) {
      it.glance_line_at = t;
      if (!it.glance_pass) {
        // A pass starts: drawn once whether it looks (only off the screen and not seen lately).
        it.glance_pass = true;
        it.glance_want = !it.in_sight && t - it.last_seen > kItemGlanceFresh_s &&
                         ge::core::next(f.glance_rng) < odds;
        if (why) {
          why->decide("item_glance");
          why->fact("item", static_cast<double>(i));
          why->fact("odds", odds);
          why->fact("in_sight", it.in_sight ? 1 : 0);
          why->fact("present", it.present ? 1 : 0);
          why->choose(it.glance_want ? "look" : "let_be", it.in_sight ? "on the screen already"
                                                          : t - it.last_seen <= kItemGlanceFresh_s
                                                              ? "seen lately"
                                                          : it.glance_want ? "drawn"
                                                                           : "not drawn");
        }
      }
    } else if (it.glance_pass && (d > kItemGlanceFar || t - it.glance_line_at > kItemGlanceGap_s)) {
      it.glance_pass = it.glance_want = false;
      continue;
    }
    if (it.in_sight) it.glance_want = false;  // seen: what it was for
    if (!it.glance_want || !line) continue;
    if (pick < 0 || it.weight > f.items[static_cast<size_t>(pick)].weight)
      pick = static_cast<int32_t>(i);
  }
  if (pick < 0) return;
  const ItemSpot& it = f.items[static_cast<size_t>(pick)];
  f.bot.item_glance = true;
  f.bot.item_glance_at = {it.at.x, it.at.y, it.at.z + 8};
}

bool item_in_mind(const Fighter& f, int32_t i) {
  if (f.arena_round) return false;  // a rocket arena's round: nothing on the floor to go for
  const ItemSpot& it = f.items[static_cast<size_t>(i)];
  return it.known || it.in_sight;
}

int32_t items_known(const Fighter& f) {
  int32_t n = 0;
  for (const ItemSpot& it : f.items) n += it.known ? 1 : 0;
  return n;
}

int32_t explore_node(Fighter& f, sh::Vec3f me) {
  const sb::NavGraph& g = *f.bot.pilot.pilot.g;
  const auto ok = [&](int32_t n) {
    return n >= 0 && static_cast<size_t>(n) < g.nodes.size() &&
           (f.reach_at < 0 || f.reach.reached(n));
  };
  if (ok(f.explore_node) && dist(g.nodes[static_cast<size_t>(f.explore_node)].origin, me) > 96)
    return f.explore_node;
  // A new far node: draws off the fighter's own stream until one is reachable and far enough.
  if (g.nodes.empty()) return -1;
  if (f.arena_round) {
    // In an arena's round: a node of the arena it stands in, read from a drawn start on (a draw
    // over the whole map seldom lands in one room), so it walks the arena to find its foe.
    const size_t n = g.nodes.size();
    const size_t from = ge::core::pick_index(f.rng, n);
    for (size_t k = 0; k < n; k++) {
      const auto c = static_cast<int32_t>((from + k) % n);
      const float d = dist(g.nodes[static_cast<size_t>(c)].origin, me);
      if (ok(c) && d >= kArenaSearchNear && d <= kArenaSearchFar) {
        f.explore_node = c;
        return c;
      }
    }
  }
  for (int k = 0; k < 64; k++) {
    const auto c = static_cast<int32_t>(ge::core::pick_index(f.rng, g.nodes.size()));
    if (ok(c) && dist(g.nodes[static_cast<size_t>(c)].origin, me) >= kExploreFar) {
      f.explore_node = c;
      return c;
    }
  }
  f.explore_node = -1;
  return -1;
}

}  // namespace ge::shooterbots
