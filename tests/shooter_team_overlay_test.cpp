// THE TEAM OVERLAY: the stuffed team line written and read back (the eight classic fields and
// our four), the book, the rows picked for the viewer's team, and the cells in aligned columns.
//
// ge:summary Tests: the //tinfo line, the team book's rows and the overlay's strip cells
// ge:keywords test team-overlay teaminfo tinfo parse_team_info team_info_line team_rows team_cells
// ge:skill shooter testing
#include <array>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooter/team_overlay.hpp"

namespace sh = ge::shooter;
namespace gh = ge::hud;

namespace {

const std::array<std::string, 5> kNames{"anna", "bo", "cy", "", "dee"};
const std::array<std::string, 5> kTeams{"red", "blue", "red", "", "red"};

sh::TeamGear bits_gear(uint32_t items) {
  sh::TeamGear g;
  if ((items & 32) != 0) g.weapons = "RL";
  g.armour_class = (items & 8192) != 0 ? 1 : 0;
  return g;
}

std::string place(void*, const sh::Vec3f& at) { return at.x > 1000 ? "quad" : "ra-mega"; }

}  // namespace

TEST(the_classic_line_reads_its_eight_fields) {
  const auto t = sh::parse_team_info("//tinfo 13 2723 -1699 120 100 150 5247 \"\"\n");
  CHECK(t.has_value());
  if (!t) return;
  CHECK(t->slot == 13 && t->origin.x == 2723 && t->origin.y == -1699 && t->origin.z == 120);
  CHECK(t->health == 100 && t->armour == 150 && t->items == 5247 && t->nick.empty());
  CHECK(!t->geared && t->ammo == -1);
  const auto n = sh::parse_team_info("//tinfo 1 0 0 0 55 0 1 \"an na\"");
  CHECK(n.has_value() && n->nick == "an na");
}

TEST(our_line_round_trips_its_gear) {
  sh::TeamInfo t;
  t.slot = 3, t.origin = {10.4f, -20.6f, 30}, t.health = 108, t.armour = 79, t.items = 96;
  t.geared = true, t.gear = {"RLG", 2, "Q"}, t.ammo = 9;
  const std::string line = sh::team_info_line(t);
  CHECK(line == "//tinfo 3 10 -21 30 108 79 96 \"\" RLG 9 2 Q\n");
  const auto back = sh::parse_team_info(line);
  CHECK(back.has_value() && back->geared && back->gear.weapons == "RLG" && back->ammo == 9);
  if (!back) return;
  CHECK(back->gear.armour_class == 2 && back->gear.powers == "Q");
  t.gear = {"", 0, ""}, t.ammo = -1;
  const auto bare = sh::parse_team_info(sh::team_info_line(t));
  CHECK(bare.has_value() && bare->geared && bare->gear.weapons.empty() && bare->ammo == -1);
}

TEST(a_damaged_line_or_another_line_is_refused) {
  CHECK(!sh::parse_team_info("//tinfo 40 0 0 0 1 1 1 \"\"").has_value());  // no such slot
  CHECK(!sh::parse_team_info("//tinfo 1 0 0").has_value());
  CHECK(!sh::parse_team_info("//tinfox 1 0 0 0 1 1 1 \"\"").has_value());
  CHECK(!sh::parse_team_info("//ktx matchstart").has_value());
  CHECK(!sh::parse_team_info("//tinfo 1 a 0 0 1 1 1 \"\"").has_value());
}

TEST(the_rows_are_the_viewers_team_by_name) {
  sh::TeamBook book;
  for (const int slot : {4, 0, 1, 2}) {
    sh::TeamInfo t;
    t.slot = slot, t.health = 50 + slot, t.armour = 100, t.items = slot == 2 ? 32u | 8192u : 0u;
    t.origin = {slot == 2 ? 2000.0f : 0.0f, 0, 0};
    book.take(t, 10);
  }
  sh::TeamRead read;
  read.gear = bits_gear, read.place_of = place;
  std::vector<sh::TeamRow> rows;
  sh::team_rows(book, {kNames, kTeams, 0, true}, read, 11, rows);
  CHECK(rows.size() == 3);  // anna, cy, dee: red; bo is blue
  CHECK(rows[0].name == "anna" && rows[0].me && rows[1].name == "cy" && rows[2].name == "dee");
  CHECK(rows[1].weapons == "RL" && rows[1].armour_class == 1 && rows[1].place == "quad");
  CHECK(rows[0].place == "ra-mega" && rows[0].ammo == -1);
  read.show_me = false;
  sh::team_rows(book, {kNames, kTeams, 0, true}, read, 11, rows);
  CHECK(rows.size() == 2 && rows[0].name == "cy");
  // A stale line drops its row; a viewer with no team to go by sees everyone he was told of (the
  // server tells a player of his team alone, a spectator of everyone).
  read.fresh_s = 5;
  sh::team_rows(book, {kNames, kTeams, 0, true}, read, 30, rows);
  CHECK(rows.empty());
  read.fresh_s = 0, read.show_me = true;
  sh::team_rows(book, {kNames, kTeams, -1, true}, read, 11, rows);
  CHECK(rows.size() == 4);
  sh::team_rows(book, {kNames, kTeams, 0, false}, read, 11, rows);
  CHECK(rows.size() == 4);
}

TEST(the_cells_stand_in_columns) {
  std::vector<sh::TeamRow> rows(2);
  rows[0].name = "anna", rows[0].place = "ra-mega-long", rows[0].health = 108, rows[0].armour = 79;
  rows[0].armour_class = 2, rows[0].weapons = "RLG", rows[0].ammo = 9, rows[0].me = true;
  rows[1].name = "bartholomew", rows[1].health = 20, rows[1].armour = 0;
  const gh::Face face = gh::Face::bitmap(ge::charset::FontId::terminal);
  sh::TeamLook look;
  std::vector<gh::Cell> cells;
  sh::team_cells(rows, face, look, cells);
  // Six columns show (no powerups anywhere): name, place, health, armour, weapons, rounds.
  CHECK(cells.size() == 12);
  CHECK(!cells[0].breaks && cells[6].breaks);
  for (size_t c = 0; c < 6; ++c) CHECK(cells[c].w == cells[6 + c].w);
  CHECK(cells[0].text == "anna" && cells[6].text == "bartholo");  // cut to eight
  CHECK(cells[1].text == "[ra-meg]" && cells[7].text == "[]");
  CHECK(cells[2].text == "108/" && cells[3].text == "79");
  CHECK(cells[3].text_color.g == look.armour[2].g);
  CHECK(cells[8].text_color.r == look.low.r);  // 20 health: the alarm colour
  CHECK(cells[4].text == "RLG" && cells[5].text == "9" && cells[11].text.empty());
  CHECK(cells[0].text_color.g == look.own.g);
  rows[1].dead = true;
  sh::team_cells(rows, face, look, cells);
  CHECK(cells[8].text == "dead" && cells[9].text.empty());
  sh::team_cells({}, face, look, cells);
  CHECK(cells.empty());
}
