// A classic game's game half (games/shooters_edge/profiles/game_profile.hpp): every game row has
// its content row; Quake's multiplayer program files put the multiplayer form's own
// name first; the dedicated server's base folder is the content row's; and the item rows give the
// bots a map's items (variants first, ammunition doubled, any other armour), their call and heard
// words, and the sound table.
//
// ge:summary Tests the game profile rows: content rows, program names, the items and sounds
// ge:keywords test shooters-edge game-profile program qwprogs multiplayer items
// ge:skill shooter testing
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "bot/brain/ears.hpp"
#include "bot/brain/knowledge.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/games/q1/bots/q1_arsenal.hpp"
#include "shooters_edge/games/q1/server/rules_campaign.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/server/dedicated.hpp"

namespace pf = shooters_edge::profiles;

TEST(every_game_row_has_its_content_row) {
  for (const pf::GameProfile& g : pf::kGameProfiles) {
    CHECK(ge::classic::content::find_profile(g.id) != nullptr);
    CHECK(&pf::content_of(g) == ge::classic::content::find_profile(g.id));
    CHECK(g.module_rules || (!g.multiplayer_programs.empty() && !g.single_player_programs.empty()));
  }
  CHECK(pf::find_game(pf::q1_game().id) == &pf::q1_game());
  CHECK(pf::find_game("no-such-game") == nullptr);
  CHECK(pf::q1_game().multiplayer_programs[0].name == "qwprogs.dat");
  CHECK(pf::q1_game().fallback_map.empty());  // no start map: the title, never the arena
  CHECK(pf::q1_game().demo_extensions[0] == ".dem");
  CHECK(std::string(shooters_edge::server::dedicated_game().base_dir) ==
        std::string(ge::classic::content::q1_profile().base_dir));
}

TEST(every_game_lists_the_matches_our_own_servers_record) {
  for (const pf::GameProfile& g : pf::kGameProfiles)
    for (const std::string_view own : {".ged", ".geds"})
      CHECK_MSG(std::ranges::find(g.demo_extensions, own) != g.demo_extensions.end(),
                std::string(g.id) + " does not list " + std::string(own));
}

TEST(the_item_rows_read_a_maps_items_and_their_words) {
  namespace bt = shooters_edge::bots;
  const auto item = [](const char* cn, int flags) {
    bt::ItemSpot it;
    CHECK(bt::item_of(cn, flags, it, bt::first_arsenal()));
    return it;
  };
  const bt::ItemSpot mega = item("item_health", 3);  // the mega's bit wins over the small one's
  CHECK(mega.kind == pf::ItemKind::mega && mega.amount == 100 && mega.name == "mega health");
  CHECK(item("item_health", 1).amount == 15 && item("item_health", 0).amount == 25);
  CHECK(item("item_rockets", 1).amount == 10 && item("item_rockets", 0).amount == 5);
  const bt::ItemSpot ra = item("item_armorInv", 0);
  CHECK(ra.kind == pf::ItemKind::armor3 && ra.name == "item_armorInv");
  CHECK(std::string(bt::item_call(ra)) == "ra" && std::string(bt::hears_as(ra)) == "armor");
  const bt::ItemSpot odd = item("item_armorX", 0);  // any other armour: the bot's default kind
  CHECK(odd.kind == bt::ItemSpot{}.kind && odd.name == "item_armorX");
  const bt::ItemSpot rl = item("weapon_rocketlauncher", 0);
  CHECK(rl.weapon == 32 && rl.respawn_s == 30 && std::string(bt::item_call(rl)) == "rl");
  CHECK(std::string(bt::item_call(item("weapon_lightning", 0))) == "lg");
  CHECK(item("item_artifact_super_damage", 0).respawn_s == 60);
  bt::ItemSpot none;
  CHECK(!bt::item_of("info_player_start", 0, none, bt::first_arsenal()));
  CHECK(pf::q1_game().tables.sounds.data() == bt::sound_table(bt::first_arsenal()).data());
}

// The game's item names as the server's lines: one per name, under its class name, quoted, and
// every class name one of the game's items (so a pickup finds it).
TEST(the_item_names_become_the_servers_local_info) {
  const pf::ItemTables& t = pf::q1_game().tables;
  const std::vector<std::string> lines = pf::item_name_lines(t.names);
  CHECK(lines.size() == t.names.size());
  CHECK(!lines.empty() && lines[0] == "localinfo item_shells \"shells\"");
  bool tb = false;
  for (const std::string& l : lines) tb = tb || l == "localinfo weapon_lightning \"Thunderbolt\"";
  CHECK(tb);
  for (const pf::ItemName& n : t.names) {
    const bool power = std::string_view(n.class_name).substr(0, 14) == "item_artifact_";
    CHECK_MSG(power || pf::item_row(t.items, n.class_name, 0) != nullptr,
              "no item row for " + std::string(n.class_name));
  }
}

// Quake's arsenal: a row a slot, written as server lines, and our programs' own rows
// the same text (so a game with no arsenal and Quake's play alike).
TEST(the_arsenal_rows_become_server_lines_our_programs_read) {
  const pf::Arsenal& a = pf::q1_game().arsenal;
  CHECK(a.weapons.size() == 8 && a.armour.size() == 3);
  for (size_t i = 0; i < a.weapons.size(); i++) CHECK(a.weapons[i].slot == int(i) + 1);
  const std::vector<std::string> lines = pf::arsenal_lines(a);
  CHECK(lines.size() == 11);
  CHECK_MSG(lines[0] ==
                "set arsenal_weapon1 \"melee none 0 0.5 1 20 0 64 0 0 progs/v_axe.mdl "
                "weapons/ax1.wav - player/axhit2.wav - - 0\"",
            lines[0]);
  CHECK_MSG(lines[8] == "set arsenal_armour1 \"0.3 100 0 progs/armor.mdl items/armor1.wav\"",
            lines[8]);
  // Our programs' rows are strings of their declaration (games/shooters_edge/games/q1/server/).
  const auto holds = [](const std::string& t) {
    const se_rules_v1& r = shooters_edge::server::campaign_rules();
    for (uint32_t k = 0; k < r.string_count; k++)
      if (t == r.strings[k]) return true;
    return false;
  };
  for (const pf::WeaponRow& w : a.weapons) CHECK_MSG(holds(pf::weapon_text(w)), pf::weapon_text(w));
  for (const pf::ArmourRow& r : a.armour) CHECK_MSG(holds(pf::armour_text(r)), pf::armour_text(r));
}
