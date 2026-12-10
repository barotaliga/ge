// games/shooters_edge/classic/server_sheet: a stock QuakeWorld server's info gives its sheet (a
// missing limit reads 0, the match mod's rules with their words, votes marked), the match mod's
// listings fill the rules the info leaves out, and a Quake II server's `info` lines give its sheet
// (a row a deathmatch flag; the match mod's votes and `settings` listing). A stock server's own
// settings are its owner's, each changed by its console line over the remote console.
//
// ge:summary Test: a stock classic server's settings sheet from its info and listings
// ge:keywords test server-settings settings-sheet qw_sheet_from_info qw_match_listing_read
// ge:keywords q2_info_read q2_sheet_from_info q2_match_listing_read
// ge:skill classic net testing
#include "check.hpp"
#include "shooters_edge/classic/server_sheet.hpp"

using namespace ge::classic;
namespace gs = ge::server;

namespace {

std::string value_of(const gs::SettingsSheet& s, std::string_view name) {
  const gs::SheetRow* r = gs::sheet_find(s, name);
  return r != nullptr ? r->value : std::string("<none>");
}

}  // namespace

TEST(a_plain_quakeworld_server_shows_its_info_as_the_owners) {
  gs::SettingsSheet s;
  const std::string info = "\\maxfps\\77\\deathmatch\\3\\map\\dm3\\maxclients\\16\\hostname\\Arena";
  CHECK(qw_sheet_source(info, false) == SheetSource::qw_plain);
  qw_sheet_from_info(s, info);
  CHECK(s.whole);
  CHECK(value_of(s, "map") == "dm3" && value_of(s, "deathmatch") == "3");
  CHECK(value_of(s, "timelimit") == "0" && value_of(s, "fraglimit") == "0");  // left out: 0
  CHECK(gs::sheet_find(s, "mode") == nullptr);
  // No word a player may say: every setting is the owner's, its line the server's console's.
  for (const gs::SheetRow& r : s.rows)
    CHECK_MSG(r.how == (r.name == "*version" ? gs::SheetHow::fixed : gs::SheetHow::admin), r.name);
  CHECK(gs::sheet_change_lines(*gs::sheet_find(s, "timelimit"), "20") ==
        std::vector<std::string>{"timelimit 20"});
  CHECK(gs::sheet_change_line(*gs::sheet_find(s, "map"), "dm4") == "map dm4");
  CHECK(gs::sheet_change_line(*gs::sheet_find(s, "hostname"), "Big Arena") ==
        "hostname \"Big Arena\"");
  // The info sent again after the change: the new value.
  qw_sheet_from_info(s, info + "\\timelimit\\20");
  CHECK(value_of(s, "timelimit") == "20");
}

TEST(the_match_mod_shows_its_mode_and_its_words) {
  gs::SettingsSheet s;
  const std::string info =
      "\\maxfps\\77\\deathmatch\\3\\map\\dm2\\timelimit\\20\\teamplay\\2\\ktxver\\1.48\\mode\\4on4-"
      "midair\\sv_antilag\\2";
  CHECK(qw_sheet_source(info, false) == SheetSource::qw_match);
  CHECK(qw_mode_base("4on4-midair") == "4on4" && qw_mode_has("4on4-midair", "midair"));
  CHECK(!qw_mode_has("4on4-midair", "ra") && !qw_mode_has("ffa", "ffa"));
  qw_sheet_from_info(s, info);
  CHECK(value_of(s, "mode") == "4on4" && value_of(s, "midair") == "on");
  CHECK(value_of(s, "antilag") == "on");
  const gs::SheetRow* tl = gs::sheet_find(s, "timelimit");
  CHECK(tl != nullptr && tl->how == gs::SheetHow::direct);
  CHECK(gs::sheet_change_lines(*tl, "22") == std::vector<std::string>({"timeup1", "timeup1"}));
  const gs::SheetRow* dm = gs::sheet_find(s, "deathmatch");
  CHECK(gs::sheet_change_lines(*dm, "4") == std::vector<std::string>({"dmm4"}));
  const gs::SheetRow* mode = gs::sheet_find(s, "mode");
  CHECK(gs::sheet_change_lines(*mode, "1on1") == std::vector<std::string>({"1on1"}));
  const gs::SheetRow* map = gs::sheet_find(s, "map");
  CHECK(map->how == gs::SheetHow::vote &&
        gs::sheet_change_lines(*map, "e1m2")[0] == "votemap e1m2");
  const gs::SheetRow* lag = gs::sheet_find(s, "antilag");
  CHECK(lag->how == gs::SheetHow::vote && gs::sheet_change_lines(*lag, "off")[0] == "antilag");
  // A switch not yet read turns with one press.
  const gs::SheetRow* dis = gs::sheet_find(s, "discharge");
  CHECK(dis->value.empty() &&
        gs::sheet_change_lines(*dis, "on") == std::vector<std::string>({"discharge"}));
}

TEST(the_match_mods_listings_fill_the_rest) {
  gs::SettingsSheet s;
  qw_sheet_from_info(s, "\\ktxver\\1.48\\mode\\2on2\\map\\dm4");
  // Coloured labels (bit 7 set) as the listing prints them.
  std::string label = "Discharge";
  for (char& c : label) c = static_cast<char>(c | 0x80);
  CHECK(qw_match_listing_read(s, "Powerups      qp  " + label + "     on\n"));
  CHECK(value_of(s, "powerups") == "on" && value_of(s, "discharge") == "on");
  CHECK(qw_match_listing_read(s, "Drop Quad     off Drop Ring     on"));
  CHECK(value_of(s, "dropquad") == "off" && value_of(s, "dropring") == "on");
  CHECK(qw_match_listing_read(s, "Fair Backpacks lst Drop Backpacks on"));
  CHECK(value_of(s, "fairpacks") == "lst" && value_of(s, "droppack") == "on");
  CHECK(qw_match_listing_read(s, "KTX2 respawns") && value_of(s, "spawn") == "5");
  CHECK(qw_match_listing_read(s, "Overtime: sudden death") && value_of(s, "overtime") == "2");
  CHECK(qw_match_listing_read(s, "Spectalk: off") && value_of(s, "spectalk") == "off");
  CHECK(qw_match_listing_read(s, "Server locking: team") && value_of(s, "lockmode") == "team");
  CHECK(!qw_match_listing_read(s, "Ann: hello there"));
  CHECK(qw_match_listing_asks() == std::vector<std::string>({"status1", "status2"}));
}

TEST(a_quake_ii_server_shows_its_info_and_flags) {
  std::pair<std::string, std::string> kv;
  CHECK(q2_info_read("dmflags             1040\n", kv) && kv.first == "dmflags" &&
        kv.second == "1040");
  CHECK(!q2_info_read("Ann: hello", kv) && !q2_info_read("   indented            x", kv));
  std::vector<std::pair<std::string, std::string>> info = {{"mapname", "q2dm1"},
                                                           {"deathmatch", "1"},
                                                           {"dmflags", "1040"},
                                                           {"fraglimit", "25"},
                                                           {"gamename", "baseq2"}};
  CHECK(q2_sheet_source(info) == SheetSource::q2_plain);
  gs::SettingsSheet s;
  q2_sheet_from_info(s, info);
  CHECK(value_of(s, "map") == "q2dm1" && value_of(s, "fraglimit") == "25");
  CHECK(value_of(s, "timelimit") == "0");
  CHECK(value_of(s, "dmflags:16") == "on" && value_of(s, "dmflags:1024") == "on");
  CHECK(value_of(s, "dmflags:4") == "off");
  // The owner's over the remote console: the map, deathmatch, the limits, the name; the slots
  // (taken at the next map), the program and the flags fixed.
  for (const char* owners : {"map", "deathmatch", "timelimit", "fraglimit", "hostname"})
    CHECK_MSG(gs::sheet_find(s, owners)->how == gs::SheetHow::admin, owners);
  for (const char* fixed : {"maxclients", "version", "gamename", "dmflags:16"})
    CHECK_MSG(gs::sheet_find(s, fixed)->how == gs::SheetHow::fixed, fixed);
  CHECK(gs::sheet_change_line(*gs::sheet_find(s, "fraglimit"), "30") == "fraglimit 30");
}

TEST(quake_iis_match_mod_votes_and_lists_its_settings) {
  std::vector<std::pair<std::string, std::string>> info = {
      {"mapname", "q2dm1"}, {"gamename", "OpenTDM"}, {"match_type", "TDM"}};
  CHECK(q2_sheet_source(info) == SheetSource::q2_match);
  gs::SettingsSheet s;
  q2_sheet_from_info(s, info);
  CHECK(value_of(s, "mode") == "tdm");
  CHECK(q2_match_listing_read(s, "Timelimit: 15 minutes"));
  CHECK(value_of(s, "timelimit") == "15");
  const gs::SheetRow* tl = gs::sheet_find(s, "timelimit");
  CHECK(tl->how == gs::SheetHow::vote &&
        gs::sheet_change_lines(*tl, "20")[0] == "vote timelimit 20");
  CHECK(q2_match_listing_read(s, "Weapon switch: faster") && value_of(s, "switchmode") == "fast");
  CHECK(!q2_match_listing_read(s, "Ann: gg"));
}

TEST(every_pair_no_row_holds_is_listed_after_them_fixed_in_its_group) {
  gs::SettingsSheet s;
  gs::SheetRow map;
  map.name = "map";
  map.value = "q3dm6";
  gs::sheet_put(s, map);
  info_sheet_rest(s, "\\map\\q3dm6\\version\\Q3 1.32\\g_needpass\\0", "Server");
  CHECK(s.rows.size() == 3);
  CHECK(s.rows[1].name == "version" && s.rows[1].words == "version" &&
        s.rows[1].value == "Q3 1.32" && s.rows[1].group == "Server" &&
        s.rows[1].how == gs::SheetHow::fixed);
  CHECK(s.rows[2].name == "g_needpass" && s.rows[2].value == "0");
  info_sheet_rest(s, "\\odd", "Server");  // malformed: nothing more
  CHECK(s.rows.size() == 3);
}
