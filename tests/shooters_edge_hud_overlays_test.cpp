// The frag feed and the team overlay fed (games/shooters_edge/client/hud_overlays.hpp): each
// game's death lines read, Quake's item bits as gear, a recording's team lines as rows.
//
// ge:summary Tests the overlays' feeding: each game's death lines, Quake's gear, the team's rows
// ge:keywords hud-overlays game_obituaries overlay_frame classic_gear q1_team_gear test
// ge:skill shooter ui
#include <string>

#include "check.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/hud_overlays.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/q1/defs/q1_team_gear.hpp"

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
