// THE FRAG FEED: whose side a name is on, lines held and faded, the oldest let go, and the cells
// a line is cut into: killer, the weapon's picture or word, victim.
//
// ge:summary Tests: the frag feed's sides, clock, capacity and strip cells
// ge:keywords test frag-feed kill-feed frag_cells side_of roster cells
// ge:skill shooter testing
#include <array>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooter/frag_feed.hpp"

namespace sh = ge::shooter;
namespace gh = ge::hud;

namespace {

const std::array<std::string, 4> kNames{"anna", "bo", "cy", ""};
const std::array<std::string, 4> kTeams{"red", "blue", "red", ""};

sh::Obituary frag(std::string killer, std::string victim, std::string weapon) {
  sh::Obituary o;
  o.killer = std::move(killer), o.victim = std::move(victim), o.weapon = std::move(weapon);
  return o;
}

}  // namespace

TEST(a_name_is_mine_theirs_or_unknown) {
  sh::Roster r{kNames, kTeams, 0, true};
  CHECK(sh::side_of(r, "anna") == sh::FragSide::mine);
  CHECK(sh::side_of(r, "cy") == sh::FragSide::mine);  // a teammate
  CHECK(sh::side_of(r, "bo") == sh::FragSide::theirs);
  CHECK(sh::side_of(r, "dee") == sh::FragSide::unknown);
  r.teamplay = false;
  CHECK(sh::side_of(r, "cy") == sh::FragSide::theirs);  // every man for himself
  r.me = -1;
  CHECK(sh::side_of(r, "anna") == sh::FragSide::unknown);  // a free spectator has no side
}

TEST(lines_hold_fade_and_go) {
  sh::FragFeed f(2, 4, 1);
  f.push(frag("anna", "bo", "rl"), sh::FragSide::mine, sh::FragSide::theirs, 10);
  CHECK(f.strength(10, 13.9) == 1);
  CHECK(f.strength(10, 14.5) > 0.4 && f.strength(10, 14.5) < 0.6);
  CHECK(f.strength(10, 15.1) == 0);
  f.push(frag("bo", "cy", "lg"), sh::FragSide::theirs, sh::FragSide::mine, 11);
  f.push(frag("cy", "bo", "sg"), sh::FragSide::mine, sh::FragSide::theirs, 12);
  CHECK(f.lines().size() == 2);  // the oldest let go
  CHECK(f.lines()[0].what.weapon == "lg");
  f.expire(16.5);
  CHECK(f.lines().size() == 1 && f.lines()[0].what.weapon == "sg");
  f.configure(1, -1);
  CHECK(f.strength(12, 1e6) == 1);  // never fades
}

TEST(a_line_is_killer_weapon_victim) {
  sh::FragFeed f;
  const sh::Roster r{kNames, kTeams, 0, true};
  f.push(frag("anna", "bo", "rl"), r, 1);
  f.push(frag("", "cy", "fall"), r, 2);
  ge::ui::Image rocket;
  const sh::FragIcon icons[] = {{"rl", &rocket}};
  sh::FragLook look;
  look.icons = icons;
  std::vector<gh::Cell> cells;
  sh::frag_cells(f, 2.5, gh::Face::bitmap(ge::charset::FontId::terminal), look, cells);
  CHECK(cells.size() == 5);
  CHECK(cells[0].text == "anna" && !cells[0].breaks && cells[0].w > 0);
  CHECK(cells[0].text_color.g == look.mine.g);
  CHECK(cells[1].image == &rocket && cells[1].text.empty());
  CHECK(cells[2].text == "bo" && cells[2].text_color.r == look.theirs.r);
  // A death by the level: the victim, then the cause's word (no picture for it).
  CHECK(cells[3].text == "cy" && cells[3].breaks);
  CHECK(cells[4].text == "FALL" && cells[4].image == nullptr);
  look.newest_first = true;
  sh::frag_cells(f, 2.5, gh::Face::bitmap(ge::charset::FontId::terminal), look, cells);
  CHECK(cells[0].text == "cy" && cells[2].breaks && cells[2].text == "anna");
}

TEST(a_faded_line_leaves_no_cells) {
  sh::FragFeed f(4, 1, 1);
  f.push(frag("anna", "bo", "rl"), sh::FragSide::mine, sh::FragSide::theirs, 0);
  std::vector<gh::Cell> cells;
  sh::frag_cells(f, 1.5, gh::Face::bitmap(ge::charset::FontId::terminal), {}, cells);
  CHECK(cells.size() == 3 && cells[0].alpha > 0.4f && cells[0].alpha < 0.6f);
  CHECK(cells[1].text == "RL");  // no picture for it: its word
  sh::frag_cells(f, 3, gh::Face::bitmap(ge::charset::FontId::terminal), {}, cells);
  CHECK(cells.empty());
}
