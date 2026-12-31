// The frag feed and the team overlay fed (games/shooters_edge/client/hud/hud_overlays.hpp): each
// game's death lines read, Quake's item bits as gear, a recording's team lines as rows.
//
// ge:summary Tests the overlays' feeding: each game's death lines, Quake's gear, the team's rows
// ge:keywords hud-overlays game_obituaries overlay_frame classic_gear q1_team_gear test
// ge:skill shooter ui
#include <string>

#include "check.hpp"
#include "shooters_edge/client/demos/demo_caption.hpp"
#include "shooters_edge/client/hud/hud_overlays.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/q1/defs/q1_team_gear.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace se = shooters_edge::hud;
namespace sh = ge::shooter;
namespace sp = shooters_edge::profiles;

}  // namespace

TEST(quakes_death_lines_are_read_as_killer_weapon_and_victim) {
  se::Hud hud = se::make_hud();
  cl::game_obituaries(hud, *sp::find_game("q1"));
  CHECK(hud.obituaries.size() > 20);
  const auto o = hud.obituaries.read("Bo rides Anna's rocket\n");
  CHECK(o && o->kind == sh::FragKind::frag && o->victim == "Bo" && o->killer == "Anna");
  CHECK(o && o->weapon == "rl");
  CHECK(!hud.obituaries.read("Anna: nice shot\n"));
}

TEST(quake_iis_death_lines_come_from_its_module_when_it_is_built) {
  const sp::GameProfile* q2 = sp::find_game("q2");
  if (q2 == nullptr || cl::client_module("q2") == nullptr) return;
  se::Hud hud = se::make_hud();
  cl::game_obituaries(hud, *q2);
  CHECK(hud.obituaries.size() > 20);
  const auto o = hud.obituaries.read("Bo was railed by Anna\n");
  CHECK(o && o->victim == "Bo" && o->killer == "Anna" && o->weapon == "rg");
  const auto self = hud.obituaries.read("Bo cratered.\n");
  CHECK(self && self->victim == "Bo" && self->killer.empty());
}

TEST(quakes_item_bits_say_rlg_for_both_big_guns) {
  using namespace ge::classic::q1_team_bits;
  CHECK(ge::classic::q1_team_gear(kRocketLauncher | kLightning | kShotgun).weapons == "RLG");
  CHECK(ge::classic::q1_team_gear(kRocketLauncher | kShotgun).weapons == "RL");
  CHECK(ge::classic::q1_team_gear(kLightning).weapons == "LG");
  CHECK(ge::classic::q1_team_gear(kSuperNailgun | kShotgun).weapons == "SNG");
  CHECK(ge::classic::q1_team_gear(0).weapons.empty());
  const sh::TeamGear g = ge::classic::q1_team_gear(kArmour3 | kQuad | kPentagram);
  CHECK(g.armour_class == 3 && g.powers == "QP");
  const int ammo[4] = {25, 50, 6, 40};
  CHECK(ge::classic::q1_team_ammo(kRocketLauncher | kLightning, ammo) == 6);
  CHECK(ge::classic::q1_team_ammo(kLightning | kShotgun, ammo) == 40);
  CHECK(ge::classic::q1_team_ammo(kShotgun, ammo) == 25);
  CHECK(ge::classic::q1_team_ammo(0, ammo) == -1);
}

TEST(a_recordings_team_lines_become_the_viewers_teams_rows) {
  se::Hud hud = se::make_hud();
  cl::DemoState s;
  s.names[0] = "me", s.names[1] = "mate", s.names[2] = "foe";
  s.teams[0] = "red", s.teams[1] = "red", s.teams[2] = "blue";
  s.player = 0;
  s.serverinfo = {{"teamplay", "2"}};
  s.time = 10;
  for (const char* line :
       {"//tinfo 1 10 20 30 80 150 32864 \"\"", "//tinfo 2 10 20 30 100 0 1 \"\""})
    if (const auto told = sh::parse_team_info(line)) s.team.take(*told, 9.8);
  cl::PlaceNames places;
  cl::overlay_frame(hud, s, places);
  CHECK(hud.me == 0 && hud.teamplay);
  CHECK(hud.team_rows.empty());  // the overlay is off until the player turns it on
  const int team = hud.layout.find("team");
  CHECK(team >= 0);
  hud.layout[static_cast<size_t>(team)].place.show = true;
  cl::overlay_frame(hud, s, places);
  CHECK(hud.team_rows.size() == 1);
  CHECK(hud.team_rows[0].name == "mate" && hud.team_rows[0].health == 80);
  CHECK(hud.team_rows[0].weapons == "RLG" && hud.team_rows[0].armour_class == 3);
  cl::overlay_frame(hud, s, places, false);  // a ruleset's match: none
  CHECK(hud.team_rows.empty());
  s.time = 20;  // the lines grown old: no row
  cl::overlay_frame(hud, s, places);
  CHECK(hud.team_rows.empty());
}

TEST(a_watcher_reads_whose_eyes_and_the_score_and_each_line_is_the_players_to_hide) {
  se::Hud hud = se::make_hud();
  cl::DemoState s;
  s.format = cl::DemoFormat::multiview;
  s.names[0] = "anna", s.names[1] = "bo";
  s.teams[0] = "red", s.teams[1] = "blue";
  s.frags[0] = 3, s.frags[1] = 5;
  s.player = 0;
  cl::PlaceNames places;
  cl::overlay_frame(hud, s, places);  // a recording: watched
  CHECK(hud.watching == "watching anna, 3 frags");
  CHECK(hud.teamscores == "blue 5  red 3");
  // A watcher's team is no team of the match.
  s.names[5] = "cam", s.teams[5] = "tv", s.spectator[5] = true;
  cl::overlay_frame(hud, s, places);
  CHECK(hud.teamscores == "blue 5  red 3");
  const int watching = hud.layout.find("watching"), scores = hud.layout.find("teamscores");
  CHECK(watching >= 0 && scores >= 0);
  if (watching < 0 || scores < 0) return;
  CHECK(hud.layout[static_cast<size_t>(watching)].place.show);  // on until turned off
  CHECK(hud.layout[static_cast<size_t>(scores)].place.show);
  // The corner's caption leaves the two lines to the HUD when asked.
  CHECK(cl::demo_caption(s, "", 0, false).size() + 2 == cl::demo_caption(s, "", 0).size());
  s.format = cl::DemoFormat::single;  // nobody is watched in a single-player recording
  cl::overlay_frame(hud, s, places);
  CHECK(hud.watching.empty() && hud.teamscores.empty());
}

TEST(short_names_cut_a_teams_tag_on_the_feed_the_rows_and_the_watching_line) {
  se::Hud hud = se::make_hud();
  cl::DemoState s;
  s.format = cl::DemoFormat::multiview;
  s.names[0] = "[sa]razor", s.names[1] = "[sa]bps", s.names[2] = "koff.milton";
  s.teams[0] = "sa", s.teams[1] = "sa", s.teams[2] = "koff";
  s.frags[2] = 9;
  s.player = 0;
  cl::PlaceNames places;
  cl::overlay_frame(hud, s, places);
  CHECK(hud.watching == "watching [sa]razor, 0 frags");  // off until asked for
  hud.names_short = 1;
  cl::overlay_frame(hud, s, places);
  CHECK(hud.watching == "watching razor, 0 frags");
  CHECK(se::shown_name(hud, "[sa]bps") == "bps");
  CHECK(se::shown_name(hud, "koff.milton") == "koff.milton");  // alone in his team: no tag known
  CHECK(se::shown_name(hud, "nobody") == "nobody");
  // The player's own list cuts where no team tells.
  hud.names_short = 0, hud.names_prefixes = "koff.";
  s.player = 2;
  cl::overlay_frame(hud, s, places);
  CHECK(hud.watching == "watching milton, 9 frags");
  CHECK(se::shown_name(hud, "[sa]bps") == "[sa]bps");
}

TEST(the_place_line_is_filled_only_while_the_hud_shows_it) {
  se::Hud hud = se::make_hud();
  cl::DemoState s;
  s.format = cl::DemoFormat::multiview;
  cl::PlaceNames places;
  places.locs.points.push_back({"quad", {10, 0, 0}, "quad"});
  places.where = [](sh::Vec3f& at) {
    at = {0, 0, 0};
    return true;
  };
  cl::overlay_frame(hud, s, places);
  CHECK(hud.place.empty());  // off until asked for
  for (size_t i = 0; i < hud.layout.size(); i++)
    if (hud.layout[i].id == "place") hud.layout[i].place.show = true;
  CHECK(se::place_line_on(hud));
  cl::overlay_frame(hud, s, places);
  CHECK_MSG(hud.place == "You are near quad", hud.place);
}
