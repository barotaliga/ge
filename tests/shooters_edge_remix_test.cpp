// Classic remix's item table and its map rewrite: a mission pack's own campaign keeps its
// weapons; every game's items name a known game; the classic weapons take Quake II's by role; a
// map rewritten keeps what is not an item; cr_monsters pairs monsters by role; small pickups and
// health resized; strong weapons added and lowered; cr_expansions; cr_items and cr_player.
//
// ge:summary Tests classic remix: the item table, the entity rewrite, the check, cr_items,
// ge:summary cr_player
// ge:keywords test remix cr_items cr_monsters cr_player cr_expansions item-table entity-rewrite
// ge:keywords strong-weapon
// ge:skill shooter testing

#include <algorithm>
#include <bit>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "console/cvar.hpp"
#include "quakec/entity_text.hpp"
#include "quakec/layout.hpp"
#include "quakec/vm.hpp"
#include "shooter/collision_sets.hpp"
#include "shooter/settings.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/remix/remix_arena_map.hpp"
#include "shooters_edge/client/remix/remix_pictures.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/games/q2/client/q2_worn_bar.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/profiles/remix.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/profiles/remix_monsters.hpp"
#include "shooters_edge/profiles/remix_sounds.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;

namespace pf = shooters_edge::profiles;

std::string value(const ge::quakec::EntityBlock& b, const char* key) {
  for (const auto& [k, v] : b.pairs)
    if (k == key) return v;
  return "";
}

std::vector<ge::quakec::EntityBlock> blocks_of(const std::string& text) {
  std::vector<ge::quakec::EntityBlock> b;
  std::string error;
  CHECK(ge::quakec::parse_entity_text(text.c_str(), b, error));
  return b;
}

}  // namespace

TEST(a_mission_pack_s_own_campaign_keeps_its_weapons_and_a_match_over_it_wears) {
  // Dissolution of Eternity's folder with the remix taking the pack in: its own program runs the
  // campaign and fires its own weapons, so the remix wears none (no other game's bar or held set
  // over weapons the rules never hand out); a match there is the engine's rules, which wear them.
  cl::GameContent content;
  const ge::quakec::Progs program;
  content.campaign = &program;
  cl::RemixFiles r;
  r.pack = "rogue";
  cl::ListenOptions next;
  CHECK(cl::rules_keep_own(content, r, next));  // no match's rules set: `map` starts the campaign
  next.console = {std::string(cl::kDefaultRules), "deathmatch 0"};
  CHECK(cl::rules_keep_own(content, r, next));
  next.console = {std::string(cl::kDefaultRules), "deathmatch 1"};  // MULTIPLAYER ▸ NEW GAME
  CHECK(!cl::rules_keep_own(content, r, next));
  // The base game (or the pack left out): the engine's own campaign rules wear them.
  r.pack.clear();
  next.console = {std::string(cl::kDefaultRules), "deathmatch 0"};
  CHECK(!cl::rules_keep_own(content, r, next));
  // A mod's own module keeps its weapons in every mode.
  content.module = {1};
  next.console = {std::string(cl::kDefaultRules), "deathmatch 1"};
  CHECK(cl::rules_keep_own(content, r, next));
}

TEST(every_games_items_name_a_known_game_and_items) {
  for (const pf::GameItems& g : pf::kGameItems) {
    CHECK(ge::classic::content::find_profile(g.game) != nullptr);
    for (const pf::ItemReading& r : g.reads) {
      CHECK(pf::is_item_class(r.class_name));
      CHECK((r.needs & ~pf::kItemBits) == 0);
    }
    for (const pf::ItemSpawn& s : g.spawns) {
      CHECK(pf::is_item_class(s.class_name));
      CHECK((s.bits & ~pf::kItemBits) == 0);
    }
  }
}

TEST(the_classic_games_weapons_take_q2_by_role) {
  const auto to_q2 = [](const char* cls, int flags) {
    const pf::ItemSwap r = pf::remix_item("q1", "q2", cls, flags);
    CHECK(r.known);
    return std::string(r.becomes);
  };
  CHECK(to_q2("weapon_nailgun", 0) == "weapon_machinegun");
  CHECK(to_q2("weapon_supernailgun", 0) == "weapon_chaingun");
  CHECK(to_q2("weapon_lightning", 0) == "weapon_railgun");
  CHECK(to_q2("item_cells", 0) == "ammo_slugs");
  CHECK(to_q2("item_health", 2) == "item_health_mega");
  CHECK(to_q2("item_health", 3) == "item_health_mega");  // the mega's bit wins
  CHECK(to_q2("item_health", 1) == "item_health");
  CHECK(to_q2("item_health", 0) == "item_health_large");
  CHECK(to_q2("item_armorInv", 0) == "item_armor_body");
  // Dissolution of Eternity's ammunition for its weapons' second kinds.
  CHECK(to_q2("item_lava_spikes", 0) == "ammo_bullets");
  CHECK(to_q2("item_multi_rockets", 0) == "ammo_rockets");
  CHECK(to_q2("item_plasma", 0) == "ammo_cells");
  CHECK(!pf::remix_item("q1", "q2", "item_powerup_belt", 0).known);  // no part to play: dropped
  // Scourge of Armagon's, read by the same table (its program runs on Quake's).
  CHECK(to_q2("weapon_laser_gun", 0) == "weapon_hyperblaster");
  CHECK(to_q2("weapon_mjolnir", 0) == "weapon_bfg");
  CHECK(to_q2("weapon_proximity_gun", 0) == "weapon_grenadelauncher");
  CHECK(to_q2("item_artifact_wetsuit", 0) == "item_enviro");
  CHECK(!pf::remix_item("q1", "q2", "item_artifact_empathy_shields", 0).known);  // dropped
  const auto to_classic = [](const char* cls) {
    const pf::ItemSwap r = pf::remix_item("q2", "q1", cls, 0);
    return r.known ? std::string(r.becomes) : std::string("none");
  };
  CHECK(to_classic("weapon_railgun") == "weapon_lightning");
  CHECK(to_classic("weapon_hyperblaster") == "weapon_lightning");
  CHECK(to_classic("item_quad") == "item_artifact_super_damage");
  CHECK(to_classic("item_armor_shard").empty());  // a row that drops it
  CHECK(to_classic("item_no_such") == "none");
  // Ground Zero's, read by Quake II's table (its library runs on Quake II's).
  CHECK(to_classic("weapon_etf_rifle") == "weapon_nailgun");
  CHECK(to_classic("weapon_heatbeam") == "weapon_lightning");
  CHECK(to_classic("weapon_plasmabeam") == "weapon_lightning");
  CHECK(to_classic("weapon_proxlauncher") == "weapon_grenadelauncher");
  CHECK(to_classic("weapon_disintegrator") == "weapon_rocketlauncher");
  CHECK(to_classic("ammo_flechettes") == "item_spikes");
  CHECK(to_classic("ammo_prox") == "item_rockets");
  CHECK(to_classic("item_double") == "item_artifact_super_damage");
  CHECK(to_classic("weapon_chainfist") == "none");    // a fist: dropped
  CHECK(to_classic("ammo_tesla") == "none");          // thrown: dropped
  CHECK(to_classic("item_sphere_hunter") == "none");  // no part in another set
}

TEST(a_map_rewritten_keeps_what_is_not_an_item_and_the_mode_bits) {
  const std::string text =
      "{\n\"classname\" \"worldspawn\"\n\"message\" \"The Hall\"\n}\n"
      "{\n\"classname\" \"info_player_deathmatch\"\n\"origin\" \"0 0 24\"\n}\n"
      "{\n\"classname\" \"item_health\"\n\"spawnflags\" \"2050\"\n\"origin\" \"8 8 0\"\n}\n"
      "{\n\"classname\" \"item_rockets\"\n\"spawnflags\" \"1\"\n\"origin\" \"64 0 0\"\n}\n"
      "{\n\"classname\" \"weapon_lightning\"\n\"origin\" \"128 0 0\"\n}\n"
      "{\n\"classname\" \"item_key1\"\n\"origin\" \"256 0 0\"\n}\n";
  std::string out, error;
  cl::RemixReport rep;
  CHECK(cl::remix_entities(text, "q1", "q2", out, &rep, error));
  const auto b = blocks_of(out);
  CHECK(b.size() == 5);  // the key has no row: left out
  CHECK(value(b[0], "message") == "The Hall");
  CHECK(value(b[1], "classname") == "info_player_deathmatch");
  CHECK(value(b[2], "classname") == "item_health_mega");
  CHECK(value(b[2], "spawnflags") == "2048");  // not in deathmatch: kept; the mega bit: gone
  // The middle of its floor kept: the classic box's corner moved to Quake II's middle, 15 up
  // to its middle and 1 off the floor.
  CHECK(value(b[2], "origin") == "24 24 16");
  CHECK(value(b[4], "origin") == "128 0 16");  // a classic weapon stands on its middle already
  CHECK(value(b[3], "classname") == "ammo_rockets" && value(b[3], "spawnflags") == "0");
  CHECK(value(b[4], "classname") == "weapon_railgun" && value(b[4], "spawnflags").empty());
  CHECK(rep.items == 4 && rep.swapped == 3 && rep.dropped == 1);
  CHECK(rep.swaps.size() == 4 && rep.swaps[3].from == "item_key1" && rep.swaps[3].to.empty());
  CHECK(cl::remix_line(rep, "q2").find("the map's 4 items") != std::string::npos);

  std::string same;
  CHECK(cl::remix_entities(text, "q1", "q1", same, &rep, error) && same == text);
  CHECK(rep.items == 0);
}

// `cr_monsters`: each game's monsters paired by role; a map's are the chosen game's when the played
// game's rules run them (each game's rules run the other's), else the played game's partners.
// Bosses and monsters with no row are kept.
TEST(cr_monsters_pairs_the_monsters_by_role_and_keeps_what_the_rules_cannot_run) {
  CHECK(pf::monster_as("monster_army", "q2") == "monster_soldier");
  CHECK(pf::monster_as("monster_soldier_ss", "q1") == "monster_enforcer");
  CHECK(pf::monster_as("monster_tank_commander", "q1") == "monster_shambler");
  CHECK(pf::monster_as("monster_army", "q1") == "monster_army");
  CHECK(pf::monster_as("monster_boss", "q2") == "monster_boss");  // a boss: no row
  CHECK(pf::runs_monster("q1", "monster_army"));
  CHECK(pf::runs_monster("q1", "monster_soldier"));  // learnt: campaign_q2_kinds.cpp
  CHECK(pf::runs_monster("q2", "monster_army"));     // learnt: q2_monster_kinds.hpp
  CHECK(!pf::runs_monster("q2", "monster_boss"));    // a boss: never
  // A part a game has nobody for goes to the wider one, and there and back is the part's first.
  CHECK(pf::monster_as("monster_medic", "q1") == "monster_hell_knight");
  CHECK(pf::monster_as("monster_medic", "rtcw") == "ai_officer");
  CHECK(pf::monster_as("monster_hell_knight", "q2") == "monster_gladiator");
  CHECK(pf::monster_as("ai_officer", "q1") == "monster_dog");
  for (const pf::MonsterCast& c : pf::kMonsterCasts)
    for (const ge::classic::PlaysPart& r : c.rows) {
      CHECK(r.part != ge::classic::MonsterPart::none);
      for (const pf::MonsterCast& other : pf::kMonsterCasts) {
        const std::string_view who = pf::monster_as(r.classname, other.game);
        if (who == r.classname) continue;
        CHECK(part_of(other.rows, who) != ge::classic::MonsterPart::none);
        CHECK(pf::runs_monster("q1", who) == other.runs_others);
      }
    }
  const std::string classic_map =
      "{\n\"classname\" \"worldspawn\"\n}\n"
      "{\n\"classname\" \"monster_army\"\n\"origin\" \"0 0 24\"\n}\n"
      "{\n\"classname\" \"monster_shambler\"\n\"spawnflags\" \"1\"\n}\n"
      "{\n\"classname\" \"monster_boss\"\n}\n";
  std::string out, error;
  cl::RemixReport rep;
  // Played classic with Quake II's monsters: each becomes Quake II partner.
  CHECK(cl::remix_monsters(classic_map, "q1", "q2", out, &rep, error));
  const auto b = blocks_of(out);
  CHECK(b.size() == 4);
  CHECK(value(b[1], "classname") == "monster_soldier" && value(b[1], "origin") == "0 0 24");
  CHECK(value(b[2], "classname") == "monster_tank" && value(b[2], "spawnflags") == "1");
  CHECK(value(b[3], "classname") == "monster_boss");
  CHECK(rep.swaps.size() == 2);
  // A zombie hung on a wall is scenery and stays; one that walks becomes its partner.
  const std::string hung =
      "{\n\"classname\" \"monster_zombie\"\n\"spawnflags\" \"1\"\n}\n"
      "{\n\"classname\" \"monster_zombie\"\n}\n";
  std::string kept;
  CHECK(cl::remix_monsters(hung, "q1", "q2", kept, nullptr, error));
  CHECK(value(blocks_of(kept)[0], "classname") == "monster_zombie");
  CHECK(value(blocks_of(kept)[1], "classname") != "monster_zombie");
  // Played by Quake II's rules: the classic monsters kept with `cr_monsters q1`, else partners.
  std::string back;
  CHECK(cl::remix_monsters(classic_map, "q2", "q1", back, nullptr, error));
  CHECK(value(blocks_of(back)[1], "classname") == "monster_army");
  CHECK(cl::remix_monsters(classic_map, "q2", "q2", back, nullptr, error));
  CHECK(value(blocks_of(back)[1], "classname") == "monster_soldier");
}

TEST(q2_small_pickups_are_gathered_into_the_classic_games_sizes) {
  const std::string text =
      "{\n\"classname\" \"item_pack\"\n\"spawnflags\" \"1\"\n\"origin\" \"0 0 0\"\n}\n"
      // Four stimpacks and a box of ten together: 18, one fifteen.
      "{\n\"classname\" \"item_health_small\"\n\"origin\" \"1000 0 0\"\n}\n"
      "{\n\"classname\" \"item_health_small\"\n\"origin\" \"1032 0 0\"\n}\n"
      "{\n\"classname\" \"item_health_small\"\n\"origin\" \"1064 0 0\"\n}\n"
      "{\n\"classname\" \"item_health_small\"\n\"origin\" \"1096 0 0\"\n}\n"
      "{\n\"classname\" \"item_health\"\n\"origin\" \"1128 0 0\"\n}\n"
      // Three large boxes in a row: 75, three twenty-fives.
      "{\n\"classname\" \"item_health_large\"\n\"origin\" \"0 2000 0\"\n}\n"
      "{\n\"classname\" \"item_health_large\"\n\"origin\" \"0 2100 0\"\n}\n"
      "{\n\"classname\" \"item_health_large\"\n\"origin\" \"0 2200 0\"\n}\n"
      // A lone stimpack: too small for the smallest box. Ten shards together: a green armour.
      "{\n\"classname\" \"item_health_small\"\n\"origin\" \"-3000 0 0\"\n}\n";
  std::string shards;
  for (int i = 0; i < 10; i++)
    shards += "{\n\"classname\" \"item_armor_shard\"\n\"origin\" \"" + std::to_string(16 * i) +
              " -3000 0\"\n}\n";
  std::string out, error;
  cl::RemixReport rep;
  CHECK(cl::remix_entities(text + shards, "q2", "q1", out, &rep, error));
  const auto b = blocks_of(out);
  CHECK_MSG(b.size() == 6, std::to_string(b.size()) + " blocks");
  if (b.size() != 6) return;
  CHECK(value(b[0], "classname") == "item_rockets" && value(b[0], "spawnflags") == "1");
  CHECK(value(b[1], "classname") == "item_health" && value(b[1], "spawnflags") == "1");
  // On the pool's first spot, Quake II's middle moved to the classic box's corner, 1 up.
  CHECK(value(b[1], "origin") == "984 -16 -14");
  for (int i = 2; i <= 4; i++)
    CHECK(value(b[i], "classname") == "item_health" && value(b[i], "spawnflags").empty());
  CHECK(value(b[5], "classname") == "item_armor1");
  CHECK(rep.pooled == 19 && rep.laid == 5);
  CHECK(cl::remix_line(rep, "q1").find("19 small pickups gathered into 5") != std::string::npos);
}

TEST(the_classic_games_health_is_split_into_q2s_sizes_keeping_the_total) {
  const std::string text =
      // A lone fifteen (the rotten box): a box of ten and two stimpacks on its spot, 14.
      "{\n\"classname\" \"item_health\"\n\"spawnflags\" \"1\"\n\"origin\" \"0 0 0\"\n}\n"
      // A fifteen and a twenty-five together: 40, four tens (Quake II's 25 would leave it odd).
      "{\n\"classname\" \"item_health\"\n\"spawnflags\" \"1\"\n\"origin\" \"2000 0 0\"\n}\n"
      "{\n\"classname\" \"item_health\"\n\"origin\" \"2064 0 0\"\n}\n"
      // A lone twenty-five stays one, and the mega health is swapped by role.
      "{\n\"classname\" \"item_health\"\n\"origin\" \"4000 0 0\"\n}\n"
      "{\n\"classname\" \"item_health\"\n\"spawnflags\" \"2\"\n\"origin\" \"6000 0 0\"\n}\n";
  std::string out, error;
  cl::RemixReport rep;
  CHECK(cl::remix_entities(text, "q1", "q2", out, &rep, error));
  const auto b = blocks_of(out);
  std::vector<std::string> names;
  names.reserve(b.size());
  for (const auto& block : b) names.emplace_back(value(block, "classname"));
  std::string got;
  for (const std::string& n : names) got += n + " ";
  const std::vector<std::string> want = {
      "item_health",       "item_health_small", "item_health_small",  // 15: 10 + 2 + 2
      "item_health",       "item_health",       "item_health",
      "item_health",  // 40: four tens
      "item_health_large", "item_health_mega"};
  CHECK_MSG(names == want, got);
  if (names != want) return;
  // The stacked pickups stand on their pool's spot.
  CHECK(value(b[1], "origin") == value(b[0], "origin"));
  CHECK(value(b[2], "origin") == value(b[0], "origin"));
  CHECK(value(b[4], "origin") == value(b[3], "origin"));
  CHECK(rep.pool_total == 15 + 40 + 25);
  CHECK_MSG(rep.pool_laid == 14 + 40 + 25, std::to_string(rep.pool_laid));
}

TEST(q2s_health_is_pooled_into_the_classic_games_sizes_nearest_the_total) {
  // Twenty stimpacks in a row (40): a twenty-five and a fifteen, the total kept.
  std::string text;
  for (int i = 0; i < 20; i++)
    text += "{\n\"classname\" \"item_health_small\"\n\"origin\" \"" + std::to_string(32 * i) +
            " 0 0\"\n}\n";
  std::string out, error;
  cl::RemixReport rep;
  CHECK(cl::remix_entities(text, "q2", "q1", out, &rep, error));
  CHECK(blocks_of(out).size() == 2);
  CHECK(rep.pool_total == 40 && rep.pool_laid == 40 && rep.pool_dropped == 18);
}

TEST(a_map_with_no_strong_weapon_gets_one_and_one_with_too_many_loses_some) {
  const auto weapons = [](std::initializer_list<const char*> names) {
    std::string t;
    int x = 0;
    for (const char* n : names) {
      t += "{\n\"classname\" \"" + std::string(n) + "\"\n\"origin\" \"" + std::to_string(x) +
           " 0 0\"\n}\n";
      x += 1000;
    }
    return t;
  };
  std::string out, error;
  cl::RemixReport rep;
  CHECK(
      cl::remix_entities(weapons({"weapon_supershotgun", "weapon_nailgun", "weapon_supernailgun"}),
                         "q1", "q2", out, &rep, error));
  auto b = blocks_of(out);
  CHECK(rep.weapons == 3 && rep.strong_by_role == 0 && rep.strong == 1);
  // The best weak one (the chaingun the super nailgun became) raised to the rocket launcher.
  CHECK(b.size() == 3 && value(b[2], "classname") == "weapon_rocketlauncher");
  CHECK(rep.notes.size() == 1);
  CHECK(cl::remix_entities(weapons({"weapon_rocketlauncher", "weapon_rocketlauncher",
                                    "weapon_lightning", "weapon_lightning", "weapon_nailgun"}),
                           "q1", "q2", out, &rep, error));
  b = blocks_of(out);
  CHECK(rep.strong_by_role == 4 && rep.strong == 2);  // two of five at most
  CHECK(b.size() == 5 && value(b[0], "classname") == "weapon_rocketlauncher" &&
        value(b[3], "classname") == "weapon_chaingun" &&
        value(b[2], "classname") == "weapon_grenadelauncher");  // each to a weak one it lacks
  shooters_edge::profiles::RemixBalance free;
  free.strong_min = 0;
  free.strong_share = 1;
  CHECK(cl::remix_entities(weapons({"weapon_supershotgun", "weapon_nailgun"}), "q1", "q2", out,
                           &rep, error, free));
  CHECK(rep.strong == 0 && rep.notes.empty());  // the settings turn the balance off
}

TEST(a_third_copy_of_a_strong_weapon_is_lowered_the_one_nearest_a_strong_armour_first) {
  // Quake II's hyperblaster, railgun and BFG all become the lightning gun: three of a kind.
  const std::string map =
      "{\n\"classname\" \"weapon_hyperblaster\"\n\"origin\" \"0 0 0\"\n}\n"
      "{\n\"classname\" \"weapon_railgun\"\n\"origin\" \"1000 0 0\"\n}\n"
      "{\n\"classname\" \"weapon_bfg\"\n\"origin\" \"2000 0 0\"\n}\n"
      "{\n\"classname\" \"item_armor_body\"\n\"origin\" \"1100 0 0\"\n}\n";
  shooters_edge::profiles::RemixBalance keep_share;
  keep_share.strong_share = 1;  // only the copies' limit at work
  std::string out, error;
  cl::RemixReport rep;
  CHECK(cl::remix_entities(map, "q2", "q1", out, &rep, error, keep_share));
  auto b = blocks_of(out);
  CHECK(rep.strong_by_role == 3 && rep.strong == 2);
  // The railgun's spot lies beside the body armour: its lightning gun is the one lowered.
  CHECK(b.size() == 4 && value(b[1], "classname") == "weapon_supernailgun");
  CHECK(value(b[0], "classname") == "weapon_lightning" &&
        value(b[2], "classname") == "weapon_lightning");
  CHECK(rep.notes.size() == 1 && rep.notes[0].find("strong armour") != std::string::npos);
  // With no strong pickup on the map, the last copy is the one lowered.
  const std::string bare = map.substr(0, map.rfind("{\n\"classname\" \"item_armor_body"));
  CHECK(cl::remix_entities(bare, "q2", "q1", out, &rep, error, keep_share));
  b = blocks_of(out);
  CHECK(b.size() == 3 && value(b[2], "classname") == "weapon_supernailgun");
  keep_share.strong_same = 0;  // no limit
  CHECK(cl::remix_entities(bare, "q2", "q1", out, &rep, error, keep_share));
  CHECK(rep.strong == 3);
}

TEST(a_third_copy_of_a_weak_weapon_is_laid_down_as_its_ammunition) {
  // Quake II's shotgun and super shotgun both become the classic double-barrelled one: four
  // copies of a weak weapon, of which two are kept and the last two become shells.
  const std::string map =
      "{\n\"classname\" \"weapon_shotgun\"\n\"origin\" \"0 0 0\"\n}\n"
      "{\n\"classname\" \"weapon_supershotgun\"\n\"origin\" \"500 0 0\"\n}\n"
      "{\n\"classname\" \"weapon_shotgun\"\n\"origin\" \"1000 0 0\"\n}\n"
      "{\n\"classname\" \"weapon_supershotgun\"\n\"origin\" \"1500 0 0\"\n}\n"
      "{\n\"classname\" \"weapon_rocketlauncher\"\n\"origin\" \"2000 0 0\"\n}\n";
  std::string out, error;
  cl::RemixReport rep;
  CHECK(cl::remix_entities(map, "q2", "q1", out, &rep, error));
  auto b = blocks_of(out);
  CHECK(b.size() == 5 && rep.to_ammo == 2);
  CHECK(value(b[0], "classname") == "weapon_supershotgun" &&
        value(b[1], "classname") == "weapon_supershotgun");
  CHECK(value(b[2], "classname") == "item_shells" && value(b[3], "classname") == "item_shells");
  CHECK(value(b[4], "classname") == "weapon_rocketlauncher");
  // `cr_items_weak_same 0`: no limit.
  shooters_edge::profiles::RemixBalance no_limit;
  no_limit.weak_same = 0;
  CHECK(cl::remix_entities(map, "q2", "q1", out, &rep, error, no_limit));
  CHECK(rep.to_ammo == 0 && value(blocks_of(out)[3], "classname") == "weapon_supershotgun");
}

// cr_expansions: with it on, a map remixed for a played mission pack gets the pack's own weapon
// where its role has none of the base game's (Scourge of Armagon's laser cannon and Mjolnir in
// the lightning gun's two places), after the balance; with it off, a pack's own items are not read.
TEST(cr_expansions_lays_the_played_packs_weapons_and_reads_the_packs_items) {
  namespace pf = shooters_edge::profiles;
  const auto weapons = [](std::initializer_list<const char*> names) {
    std::string t;
    int x = 0;
    for (const char* n : names) {
      t += "{\n\"classname\" \"" + std::string(n) + "\"\n\"origin\" \"" + std::to_string(x) +
           " 0 0\"\n}\n";
      x += 1000;
    }
    return t;
  };
  const std::string map =
      weapons({"weapon_hyperblaster", "weapon_bfg", "weapon_shotgun", "weapon_machinegun"});
  std::string out, error;
  cl::RemixReport rep;
  // The base game: both become the lightning gun (the room-clearer kept strong).
  CHECK(cl::remix_entities(map, "q2", "q1", out, &rep, error));
  auto b = blocks_of(out);
  CHECK(b.size() == 4 && value(b[0], "classname") == "weapon_lightning" &&
        value(b[1], "classname") == "weapon_lightning");
  // Scourge of Armagon played: its own two in their places.
  CHECK(cl::remix_entities(map, "q2", "q1", out, &rep, error, {}, {true, "hipnotic"}));
  b = blocks_of(out);
  CHECK_MSG(b.size() == 4 && value(b[0], "classname") == "weapon_laser_gun" &&
                value(b[1], "classname") == "weapon_mjolnir",
            out);
  // Off: the played pack's spawns are not used.
  CHECK(cl::remix_entities(map, "q2", "q1", out, &rep, error, {}, {false, "hipnotic"}));
  b = blocks_of(out);
  CHECK(value(b[0], "classname") == "weapon_lightning");
  // Off: a pack's own items in a map are not read (dropped); the base game's stand.
  CHECK(pf::remix_item("q1", "q2", "weapon_laser_gun", 0).known);
  CHECK(!pf::remix_item("q1", "q2", "weapon_laser_gun", 0, {false, {}}).known);
  CHECK(!pf::remix_item("q2", "q1", "weapon_etf_rifle", 0, {false, {}}).known);
  CHECK(!pf::remix_item("q1", "q2", "item_plasma", 0, {false, {}}).known);
  CHECK(pf::remix_item("q1", "q2", "weapon_nailgun", 0, {false, {}}).known);
  // The setting: on by default, a player's word.
  ge::console::Cvars cvars;
  cl::RemixSettings s;
  cl::bind_remix(cvars, &s);
  CHECK(s.expansions);
  cvars.set("cr_expansions", "0", ge::console::Source::local);
  CHECK(!s.expansions);
  s.enabled = true;
  const std::vector<cl::KnownGame> both = {{"q1", "/games/one", cl::Edition::full},
                                           {"q2", "/games/two", cl::Edition::full}};
  CHECK(!cl::remix_check(s, "q1", both).expansions);
  // Every pack item and pack spawn names a pack of its game.
  for (const pf::PackItem& p : pf::kPackItems) {
    const ge::classic::content::Profile* g = ge::classic::content::find_profile(p.game);
    bool known = false;
    for (const ge::classic::content::MissionPack& m : g->packs) known = known || m.folder == p.pack;
    CHECK_MSG(known, std::string(p.class_name));
  }
}

TEST(the_remix_wants_two_full_games_and_cr_enabled) {
  cl::RemixSettings s;
  const std::vector<cl::KnownGame> both = {{"q1", "/games/one", cl::Edition::full},
                                           {"q2", "/games/two", cl::Edition::full}};
  CHECK(!cl::remix_check(s, "q1", both).on);  // off by default
  CHECK(cl::remix_check(s, "q1", both).why.empty());
  s.enabled = true;
  const cl::RemixState on = cl::remix_check(s, "q1", both);
  CHECK(on.on && on.other == "q2" && on.other_basedir == "/games/two");
  const std::vector<cl::KnownGame> demo = {{"q1", "/games/one", cl::Edition::full},
                                           {"q2", "/games/two", cl::Edition::shareware}};
  const cl::RemixState no = cl::remix_check(s, "q1", demo);
  CHECK(!no.on && no.why.find("second classic game") != std::string::npos);
  const std::vector<cl::KnownGame> mine_demo = {{"q1", "/games/one", cl::Edition::shareware},
                                                {"q2", "/games/two", cl::Edition::full}};
  CHECK(!cl::remix_check(s, "q1", mine_demo).on);
  const cl::RemixState title = cl::remix_check(s, "q1", {});  // no game's files yet
  CHECK(!title.on && title.why.find("shareware") == std::string::npos);
  // A player's line: no command syntax in it.
  CHECK(no.why.find("next:") == std::string::npos && no.why.find('`') == std::string::npos);
}

// Every game installed in full lends its maps and its parts to the one played, whichever server
// it runs on; a game with a server of its own (Quake III Arena) is told them by its settings.
TEST(every_classic_game_installed_lends_the_others_its_maps_and_parts) {
  cl::RemixSettings s;
  s.enabled = true;
  const std::vector<cl::KnownGame> q3_and_q1 = {{"q1", "/games/one", cl::Edition::full},
                                                {"q3", "/games/three", cl::Edition::full}};
  const cl::RemixState on = cl::remix_check(s, "q3", q3_and_q1);
  CHECK(on.on && on.other == "q1" && on.other_basedir == "/games/one");
  const cl::RemixState back = cl::remix_check(s, "q1", q3_and_q1);
  CHECK(back.on && back.other == "q3" && back.more.empty());
  // With all three, the one the others share a server with is the first, and the third is kept.
  const std::vector<cl::KnownGame> all = {{"q1", "/games/one", cl::Edition::full},
                                          {"q2", "/games/two", cl::Edition::full},
                                          {"q3", "/games/three", cl::Edition::full}};
  const cl::RemixState three = cl::remix_check(s, "q1", all);
  CHECK(three.on && three.other == "q2");
  CHECK(three.more.size() == 1 && three.more[0].id == "q3");
  // Its server takes the parts by its own settings, each "" while off, so it goes back to its own.
  cl::RemixFiles r;
  for (const auto& [name, value] : cl::own_server_remix(r))
    CHECK_MSG(value.empty() || value == "0" || name == "cr_expansions", name);
  CHECK(cl::own_server_remix(r).size() == 7);
#if SE_BUILT_Q3
  // Ours need no other game, and a mod's rules or an off switch are the caller's to weigh.
  r.ours = pf::own_remix("q3");
  CHECK(cl::own_server_remix(r)[0] == std::make_pair(std::string("sv_wear"), std::string("se")));
  r.ours = nullptr;
#endif
#if SE_REMIX_Q1_Q3
  r.state = on;
  r.arms = pf::remix_arms("q3", "q1");
  r.physics = pf::remix_physics("q3", "q1");
  r.body = "q1";
  const std::vector<std::pair<std::string, std::string>> set = cl::own_server_remix(r);
  CHECK(set[0] == std::make_pair(std::string("sv_wear"), std::string("q1")));
  CHECK(set[1] == std::make_pair(std::string("sv_physics"), std::string("q1")));
  CHECK(set[2] == std::make_pair(std::string("sv_body"), std::string("q1")));
  CHECK(set[5] == std::make_pair(std::string("cr_enabled"), std::string("1")));
  CHECK(set[7] == std::make_pair(std::string("fs_basedir_q1"), std::string("/games/one")));
  r.mod_rules = true;  // a mod's own rules keep their weapons
  CHECK(cl::own_server_remix(r)[0].second.empty());
#endif
}

#if SE_BUILT_RTCW
// `cr_items` reaches Return to Castle Wolfenstein's rules as `sv_wear`, for each game built with
// it, and is taken off again.
TEST(return_to_castle_wolfenstein_takes_the_others_weapons) {
  for (const std::string_view items : {"q1", "q2", "q3"}) {
    if (!pf::built_game(items)) continue;
    cl::RemixSettings s;
    s.enabled = true;
    s.items = std::string(items);
    cl::RemixFiles r;
    r.state.on = true;
    CHECK_MSG(cl::remix_dress(r, s, "rtcw"), std::string(items));
    CHECK(r.arms != nullptr && r.worn == nullptr && r.looks == nullptr);
    CHECK(cl::own_server_remix(r)[0] == std::make_pair(std::string("sv_wear"), std::string(items)));
    s.items.clear();
    CHECK(cl::remix_dress(r, s, "rtcw") && r.arms == nullptr);
  }
}

// `cr_items se` changes nothing in its rules: the server is told what its things look like.
TEST(return_to_castle_wolfenstein_draws_ours_and_keeps_its_rules) {
  cl::RemixSettings s;
  s.enabled = true;
  s.items = ge::classic::kOwnThings;
  cl::RemixFiles r;
  r.played = "rtcw";
  const auto look = [&r] {
    for (const auto& [name, value] : cl::own_server_remix(r))
      if (name == "cr_items_look") return value;
    return std::string("not told");
  };
  CHECK(cl::remix_dress(r, s, "rtcw") && r.ours != nullptr && r.ours->drawn);
  CHECK(r.ours == pf::own_drawn("rtcw") && pf::own_remix_lines(*r.ours).empty());
  CHECK(cl::own_server_remix(r)[0].second.empty());
  CHECK_MSG(look() == "se", look());
  s.items.clear();
  CHECK(cl::remix_dress(r, s, "rtcw") && r.ours == nullptr && look().empty());
}

// `cr_physics` and `cr_player_collision` reach the same rules as `sv_physics` and `sv_body`.
TEST(return_to_castle_wolfenstein_takes_the_others_physics_and_boxes) {
  for (const std::string_view game : {"q1", "q2", "q3"}) {
    if (!pf::built_game(game)) continue;
    cl::RemixSettings s;
    s.enabled = true;
    s.physics = std::string(game);
    s.collision = std::string(game);
    cl::RemixFiles r;
    r.state.on = true;
    CHECK_MSG(cl::remix_dress(r, s, "rtcw"), std::string(game));
    CHECK(r.physics == pf::remix_physics("rtcw", game) && r.physics != nullptr);
    const std::string line = "set sv_physics \"" + std::string(game) + "\"";
    CHECK(r.physics->lines.size() == 1 && r.physics->lines[0] == line);
    const std::vector<std::pair<std::string, std::string>> set = cl::own_server_remix(r);
    CHECK(set[1] == std::make_pair(std::string("sv_physics"), std::string(game)));
    CHECK(set[2] == std::make_pair(std::string("sv_body"), std::string(game)));
  }
}

// `cr_player`: its players wear each older game's figure, and theirs its soldier.
TEST(return_to_castle_wolfensteins_players_wear_the_others_figures) {
  if (const pf::RemixFigure* ranger = pf::remix_figure("rtcw", "q1"); pf::built_game("q1"))
    CHECK(ranger != nullptr && ranger->folder == "q1" && ranger->file == "progs/player.mdl");
  if (const pf::RemixFigure* grunt = pf::remix_figure("rtcw", "q2"); pf::built_game("q2"))
    CHECK(grunt != nullptr && grunt->folder == "male" && grunt->file.empty() &&
          grunt->skin == "grunt");
  if (const pf::RemixFigure* sarge = pf::remix_figure("rtcw", "q3"); pf::built_game("q3"))
    CHECK(sarge != nullptr && sarge->folder == "sarge" && sarge->file == "models/players/sarge/");
  for (const std::string_view played : {"q1", "q2", "q3"}) {
    const pf::RemixFigure* soldier = pf::remix_figure(played, "rtcw");
    CHECK((soldier != nullptr) == pf::built_game(played));
    if (soldier != nullptr)
      CHECK(soldier->file == "models/players/multi/" && soldier->skin == "bluesoldier1");
  }
  CHECK(pf::remix_figure("rtcw", "rtcw") == nullptr);
}
#endif

#if SE_REMIX_Q1_Q3
// The settings a map asked for inside a running match sends are the ones typed since it started,
// not the ones the window last opened its files for.
TEST(a_running_match_s_next_map_takes_the_remix_settings_as_they_stand_now) {
  const std::vector<cl::KnownGame> games = {{"q1", "/games/one", cl::Edition::full},
                                            {"q3", "/games/three", cl::Edition::full}};
  cl::RemixSettings s;
  for (const auto& [name, value] : cl::own_server_remix(s, "q3", games, false))
    CHECK_MSG(value.empty() || value == "0" || name == "cr_expansions", name);
  s.enabled = true;
  s.physics = "q1";
  const auto physics = [&](bool mod_rules) {
    for (const auto& [name, value] : cl::own_server_remix(s, "q3", games, mod_rules))
      if (name == "sv_physics") return value;
    return std::string("missing");
  };
  CHECK(physics(false) == "q1");
  CHECK(physics(true).empty());  // a mod keeps its own
  s.physics = "q3";
  CHECK(physics(false).empty());
}
#endif

// A Quake III Arena map as Quake's rules read it: a pad pushes to the top of the flight its target
// marks, whoever a teleporter lands is as high as there, a mover keeps its own game's pace, and a
// match's leavings are gone.
TEST(an_arena_map_s_pads_teleporters_and_movers_are_the_played_game_s) {
  ge::bsp::Map map;
  map.models.resize(2);
  for (int k = 0; k < 3; k++) map.models[1].mins[k] = 0, map.models[1].maxs[k] = 64;
  const char* text = R"({"classname" "worldspawn"}
{"classname" "trigger_push" "model" "*1" "target" "top"}
{"classname" "target_position" "targetname" "top" "origin" "32 32 488"}
{"classname" "trigger_teleport" "model" "*1" "target" "there"}
{"classname" "misc_teleporter_dest" "targetname" "there" "origin" "0 0 100"}
{"classname" "func_door" "model" "*1"}
{"classname" "func_static" "model" "*1"}
{"classname" "misc_model" "origin" "0 0 0"}
{"classname" "info_player_deathmatch" "notfree" "1" "origin" "1 2 3"}
{"classname" "info_player_deathmatch" "origin" "4 5 6" "angle" "90"})";
  std::string out, error;
  CHECK_MSG(cl::arena_map_entities(text, map, "q1", out, error), error);
  std::vector<std::string> classes;
  for (const ge::quakec::EntityBlock& b : blocks_of(out)) {
    const std::string cls = value(b, "classname");
    classes.push_back(cls);
    if (cls == "trigger_push") {
      // 400 up under a gravity of 800 starts at 800 a second, a tenth of it written.
      CHECK(value(b, "speed") == "80" && value(b, "angles") == "-90 0 0");
    } else if (cls == "info_teleport_destination") {
      CHECK(value(b, "origin") == "0 0 74");
    } else if (cls == "func_door") {
      CHECK(value(b, "speed") == "400" && value(b, "wait") == "2");
    } else if (cls == "info_player_start") {  // a game alone starts where the match first does
      CHECK(value(b, "origin") == "4 5 6" && value(b, "angle") == "90");
    }
  }
  CHECK(classes == std::vector<std::string>({"worldspawn", "trigger_push", "trigger_teleport",
                                             "info_teleport_destination", "func_door", "func_wall",
                                             "info_player_deathmatch", "info_player_start"}));
}

TEST(cr_items_names_whose_items_a_map_gets) {
  ge::console::Cvars cvars;
  cl::RemixSettings s;
  cl::bind_remix(cvars, &s);
  CHECK(!s.enabled && s.items.empty());
  CHECK(std::string(cl::items_game(s, "q2")) == "q2");
  CHECK(cvars.set("cr_items", "q2", ge::console::Source::local) == ge::console::SetResult::changed);
  CHECK(s.items == "q2" && std::string(cl::items_game(s, "q1")) == "q2");
  cvars.set("cr_items", "q1", ge::console::Source::local);
  CHECK(std::string(cl::items_game(s, "q2")) == "q1");
  cvars.set("cr_enabled", "1", ge::console::Source::local);
  CHECK(s.enabled);
}

// The players' figure (M18u5): `cr_player` names the game whose figure every player is drawn as,
// read from the remix's files: Quake II's marine on Quake's players,
// Quake's own figure (which stands alone, outside players/) on Quake II's.
TEST(cr_player_names_the_figure_every_player_is_drawn_as) {
  ge::console::Cvars cvars;
  cl::RemixSettings s;
  cl::bind_remix(cvars, &s);
  cl::RemixState state;
  state.on = true;
  CHECK(s.player.empty() && cl::worn_figure(s, state, "q1") == nullptr);
  cvars.set("cr_player", "q2", ge::console::Source::local);
  const shooters_edge::profiles::RemixFigure* marine = cl::worn_figure(s, state, "q1");
  CHECK(marine != nullptr && marine->folder == "male" && marine->file.empty());
  CHECK(cl::worn_figure(s, state, "q2") == nullptr);  // its own figure
  cvars.set("cr_player", "q1", ge::console::Source::local);
  const shooters_edge::profiles::RemixFigure* ranger = cl::worn_figure(s, state, "q2");
  CHECK(ranger != nullptr && ranger->file == "progs/player.mdl");
  state.on = false;
  CHECK(cl::worn_figure(s, state, "q2") == nullptr);  // the remix off: each their own
  state.on = true;
  // Dressing the players alone reads from the remix's files, while the rules wear their own.
  cl::RemixFiles r;
  r.state = state;
  CHECK(cl::remix_dress(r, s, "q2") && r.figure == ranger && r.wearing());
  CHECK(r.worn == nullptr && r.looks == nullptr);
  CHECK(!cl::remix_dress(r, s, "q2"));  // nothing changed
  CHECK(cl::worn_line(r).find("the players are " +
                              std::string(ge::classic::content::find_profile("q1")->what) +
                              "'s and move as its own.") != std::string::npos);
  r.undress();
  // A level's models are read from the remix's files as soon as any of them is another game's:
  // its monsters alone too, which would otherwise hunt the player unseen.
  const ge::classic::content::SearchPath own;
  r.monsters = "q2";
  CHECK(&r.level_from(own, false) == &own && &r.level_from(own, true) == &r.files);
  r.monsters = "q1";
  CHECK(!r.wearing() && &r.level_from(own, false) == &r.files);
  r.state.on = false;
  CHECK(&r.level_from(own, true) == &own);
  r.state.on = true;
  r.monsters = {};
  CHECK(!r.wearing() && cl::worn_line(r).ends_with("the players are the game's own and move as "
                                                   "its own."));
  // The console hears of a change, never of the game's own things at the window's first open.
  std::string said;
  CHECK(cl::worn_news(r, said).empty() && said.empty());
  CHECK(cl::remix_dress(r, s, "q2") && cl::worn_news(r, said) == cl::worn_line(r));
  CHECK(cl::worn_news(r, said).empty());  // told once
  r.undress();
  CHECK(cl::worn_news(r, said).find("the players are the game's own") != std::string::npos);
}

// The players' boxes (M118): `cr_player_collision` names the game whose standing, crouched and
// dead boxes the rules give every player, as the server line `sv_body` and the server's info.
TEST(cr_player_collision_names_the_boxes_the_rules_give_the_players) {
  ge::console::Cvars cvars;
  cl::RemixSettings s;
  cl::bind_remix(cvars, &s);
  cl::RemixState state;
  state.on = true;
  CHECK(cl::worn_body(s, state, "q2", false).empty());
  cvars.set("cr_player_collision", "q3", ge::console::Source::local);
  CHECK(cl::worn_body(s, state, "q2", false) == "q3");
  CHECK(cl::worn_body(s, state, "q3", false).empty());  // its own
  CHECK(cl::worn_body(s, state, "q2", true).empty());   // a mod sizes its own players
  cl::RemixFiles r;
  r.state = state;
  CHECK(cl::remix_dress(r, s, "q2") && r.body == "q3");
  const std::vector<std::string> lines = cl::worn_lines(r, {});
  CHECK(std::find(lines.begin(), lines.end(), "set sv_body \"q3\"") != lines.end());
  const std::vector<std::string> told = cl::remix_info_lines(r);
  CHECK(std::find(told.begin(), told.end(), "serverinfo cr_player_collision q3") != told.end());
  const std::pair<std::string, std::string> info[] = {{"cr_enabled", "1"},
                                                      {"cr_player_collision", "q3"}};
  CHECK(cl::remix_told(info).collision == "q3");
}

// `cr_sounds`: each multiplayer sound is heard as the chosen game's by its row, a sound that
// game does not make is silent, and a name no row knows is heard as it is.
TEST(cr_sounds_pairs_each_games_multiplayer_sounds) {
  // A weapon's own sounds stay its own: the weapon that fired them is its game's whole.
  CHECK(pf::heard_as("weapons/rocklf1a.wav", "q1") == "weapons/rocklf1a.wav");
  CHECK(pf::heard_as("weapons/sgun1.wav", "q2") == "weapons/sgun1.wav");
  CHECK(pf::heard_as("weapons/machgf4b.wav", "q1") == "weapons/machgf4b.wav");
  CHECK(pf::heard_as("misc/w_pkup.wav", "q1") == "weapons/pkup.wav");
  CHECK(pf::heard_as("MISC/W_PKUP.WAV", "q1") == "weapons/pkup.wav");  // any case
  CHECK(pf::heard_as("weapons/pkup.wav", "q2") == "misc/w_pkup.wav");
  CHECK(pf::heard_as("player/step3.wav", "q1").empty());  // no footsteps in Quake
  CHECK(pf::heard_as("player/male/jump1.wav", "q1") == "player/plyrjmp8.wav");
  CHECK(pf::heard_as("misc/talk.wav", "q1") == "misc/talk.wav");              // both games' name
  CHECK(pf::heard_as("weapons/rocklf1a.wav", "") == "weapons/rocklf1a.wav");  // no game
  for (const pf::SoundMatch& m : pf::kSoundMatches) {
    CHECK(!m.q2.empty() && !m.what.empty() && m.classic != m.q2);
    CHECK(m.classic.empty() || pf::heard_as(pf::heard_as(m.classic, "q2"), "q1") != "");
  }
}

// Quake III Arena's sounds in the older games: each row is heard, but a weapon's own never.
TEST(cr_sounds_hears_the_older_games_as_quake_three_arena) {
  for (const auto& row : pf::kHeardAsArena)
    CHECK_MSG(pf::heard_as(row.named, "q3") == row.heard, std::string(row.named));
  CHECK(pf::heard_as("weapons/rocklf1a.wav", "q3") == "weapons/rocklf1a.wav");
  CHECK(pf::heard_as("items/n_health.wav", "q3") == "items/n_health.wav");  // both games' name
}

// Return to Castle Wolfenstein's sounds in the older games: each of its rows is a sound of those
// games, and a sound it has no answer to stays the game's own.
TEST(cr_sounds_hears_the_older_games_as_return_to_castle_wolfenstein) {
  for (const auto& row : pf::kHeardAsRtcw) {
    const std::string heard(pf::heard_as(row.named, "rtcw"));
    CHECK_MSG(heard == row.heard, heard);
  }
  CHECK(pf::heard_as("weapons/rocklf1a.wav", "rtcw") == "weapons/rocklf1a.wav");
}

// One of Return to Castle Wolfenstein's maps under an older game's rules (M77gi): told from Quake
// III Arena's by its version, its entities put in those rules' words, the played game's items at
// its own.
TEST(a_return_to_castle_wolfenstein_map_is_played_by_the_older_games) {
  namespace br = ge::bsp;
  br::BrushWorld floor;
  floor.models.resize(2);
  const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
  floor.models[0].push_back(br::box_brush(lo, hi, 1, "textures/hall/floor"));
  const float door_lo[3] = {64, 0, 0}, door_hi[3] = {72, 64, 96};
  floor.models[1].push_back(br::box_brush(door_lo, door_hi, 1, "textures/hall/floor"));
  const auto put = [&](std::vector<std::pair<std::string, std::string>> pairs) {
    br::Entity e;
    e.pairs = std::move(pairs);
    floor.entities.push_back(std::move(e));
  };
  put({{"classname", "team_CTF_redspawn"}, {"origin", "0 0 24"}});
  put({{"classname", "team_CTF_bluespawn"}, {"origin", "300 0 24"}});
  put({{"classname", "weapon_mp40"}, {"origin", "200 200 15"}});
  put({{"classname", "func_door"}, {"model", "*1"}, {"angle", "90"}});
  put({{"classname", "ai_soldier"}, {"origin", "100 100 24"}});
  std::string error;
  std::vector<uint8_t> bytes;
  CHECK_MSG(br::write_brush_world(floor, &bytes, &error, br::Family::v46), error);
  bytes[4] = 47;  // the version, after the four letters
  std::vector<uint8_t> archive;
  CHECK_MSG(ge::vfs::write_pak({{"maps/yard.bsp", bytes}}, &archive, &error), error);
  for (const std::string_view played : {"q1", "q2", "q3"}) {
    cl::RemixFiles remix;
    remix.played = std::string(played);
    remix.state.on = true;
    remix.state.other = "rtcw";
    CHECK(cl::add_archive(remix.files, "pak0.pak", archive, error));
    const std::unique_ptr<cl::LoadedMap> map =
        cl::load_remixed_map({}, "yard", &remix, error, nullptr);
    CHECK_MSG(map != nullptr, error);
    if (map == nullptr) continue;
    CHECK(map->from_game == "rtcw" && map->played_by == played && map->spec.brushes != nullptr);
    if (played == "q3") continue;  // its own server makes the entities its own
    const std::string& text = map->spec.entities;
    CHECK(text.find("info_player_deathmatch") != std::string::npos);
    CHECK(text.find("func_door") != std::string::npos);
    CHECK(text.find("team_CTF") == std::string::npos && text.find("ai_") == std::string::npos);
    CHECK_MSG(
        text.find(played == "q1" ? "weapon_nailgun" : "weapon_machinegun") != std::string::npos,
        text);
  }
}

// Another game's map for Return to Castle Wolfenstein (M77gn): its server makes the entities its
// own, so the window's copy keeps the map's text, whatever game it is of. Quake's map gets brushes
// off its point tree; Quake III Arena's has them, and they stay as they are.
// Two games of one family keep different pictures under one name: in the remix's files the played
// game's covers the other's, so what is drawn as the other game's is read from its install alone.
TEST(another_games_pictures_are_read_from_its_own_install_alone) {
  namespace fs = std::filesystem;
  constexpr const char* kName = "gfx/2d/crosshaira.tga";
  const fs::path root = fs::temp_directory_path() / "ge_se_lone_files";
  fs::remove_all(root);
  for (const auto& [dir, words] : {std::pair("arena/baseq3", "theirs"), {"played/main", "ours"}}) {
    const fs::path file = root / dir / kName;
    fs::create_directories(file.parent_path());
    std::ofstream(file) << words;
  }
  cl::RemixState state;
  state.on = true;
  state.other = "q3";
  state.other_basedir = (root / "arena").string();
  cl::RemixFiles r;
  std::string why;
  CHECK(cl::open_remix(r, state, "rtcw", (root / "played").string(), "main", why));
  const auto read = [&](const cl::SearchPath& files) {
    std::vector<uint8_t> store;
    const auto found = ge::classic::content::find_file(files, kName, store);
    return std::string(found.begin(), found.end());
  };
  CHECK(read(r.files) == "ours");
  cl::SearchPath lone;
  CHECK(cl::lone_game_files(r, "q3", lone) && read(lone) == "theirs");
  CHECK(!cl::lone_game_files(r, "q2", lone));  // no install of it known
  fs::remove_all(root);
}

TEST(a_map_for_rtcw_has_brushes_and_keeps_its_own_entity_text) {
  namespace br = ge::bsp;
  br::Fixture f = br::sample_fixture();
  br::Entity start;
  start.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "256 192 32"}};
  br::Entity rocket;
  rocket.pairs = {{"classname", "weapon_rocketlauncher"}, {"origin", "300 300 24"}};
  f.entities = {start, rocket};
  std::string error;
  const auto load = [&](const std::vector<uint8_t>& bytes, const std::string& other) {
    std::vector<uint8_t> archive;
    CHECK_MSG(ge::vfs::write_pak({{"maps/yard.bsp", bytes}}, &archive, &error), error);
    cl::RemixFiles remix;
    remix.played = "rtcw";
    remix.state.on = true;
    remix.state.other = other;
    CHECK(cl::add_archive(remix.files, "pak0.pak", archive, error));
    std::string said = "before";
    std::unique_ptr<cl::LoadedMap> map = cl::load_remixed_map({}, "yard", &remix, error, &said);
    CHECK_MSG(map != nullptr, error);
    CHECK(said.empty());  // nothing swapped here
    return map;
  };

  std::vector<uint8_t> bytes;
  CHECK_MSG(br::write_bsp(f, br::Family::v29, &bytes, &error), error);
  const std::unique_ptr<cl::LoadedMap> quake = load(bytes, "q1");
  if (quake == nullptr) return;
  CHECK(quake->from_game == "q1" && quake->played_by == "rtcw" && !quake->program_rules);
  CHECK(quake->bsp.map.brushes.empty());  // the file holds none
  CHECK(quake->spec.brushes != nullptr && !quake->spec.brushes->brushes.empty());
  CHECK(quake->spec.entities == quake->bsp.map.entity_text);
  CHECK(quake->spec.entities.find("weapon_rocketlauncher") != std::string::npos);

  br::BrushWorld floor;
  floor.models.resize(1);
  const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
  floor.models[0].push_back(br::box_brush(lo, hi, 1, "textures/hall/floor"));
  floor.entities = f.entities;
  CHECK_MSG(br::write_brush_world(floor, &bytes, &error, br::Family::v46), error);
  const std::unique_ptr<cl::LoadedMap> arena = load(bytes, "q3");
  if (arena == nullptr || arena->spec.brushes == nullptr) return;
  CHECK(arena->from_game == "q3" && arena->played_by == "rtcw" && !arena->program_rules);
  CHECK(arena->spec.entities == arena->bsp.map.entity_text);
  const br::Map &has = arena->bsp.map, &gets = *arena->spec.brushes;
  CHECK(!has.brushes.empty() && gets.brushes.size() == has.brushes.size());
  for (size_t i = 0; i < std::min(has.brushes.size(), gets.brushes.size()); i++)
    CHECK(gets.brushes[i].contents == has.brushes[i].contents);
}
