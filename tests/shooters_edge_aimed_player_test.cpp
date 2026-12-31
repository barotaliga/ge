// WHO IS AIMED AT AND WHO HURT THE PLAYER where no server says (client/chat/aimed_player.hpp): the
// player nearest the view's line and never a cloaked one, the player a blow came from, the killer
// a death line names, for Quake's and Quake II's lines alike, and the words said to them.
//
// ge:summary Tests: the player aimed at, the last attacker off blows and death lines, the words
// ge:keywords test aimed_player hurt_frame attacker blow obituary tell_target tell_attacker
// ge:skill shooter console testing
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/chat/aimed_player.hpp"
#include "shooters_edge/client/chat/team_point.hpp"
#include "shooters_edge/hud/layout.hpp"

namespace cl = shooters_edge::client;
namespace hud = shooters_edge::hud;

namespace {

cl::PointThing player(const char* name, float x, float y, const char* model) {
  cl::PointThing t;
  t.model = model;
  t.origin = {x, y, -30};
  t.player = true;
  t.name = name;
  return t;
}

struct Match {
  ge::console::Console con{false};
  cl::TeamChat chat;
  hud::Hud hud = hud::make_hud();
  cl::PointScene now;
  std::vector<std::string> sent;
  explicit Match(const char* figure = "progs/player.mdl") {
    now.on = true;
    now.things = {player("Rex", 300, 0, figure), player("Ann", 200, 150, figure)};
    chat.send = [this](const std::string& line) {
      sent.push_back(line);
      return true;
    };
    chat.scene = [this] { return now; };
    cl::add_team_chat(con, chat);
    cl::add_aimed_words(con, chat, nullptr);
    con.execute("set cl_floodprot 0");
    const std::vector<std::string> names = {"Me", "Rex", "Ann"}, teams(3);
    hud::set_roster(hud, names, teams, 0, false);
  }
};

}  // namespace

TEST(the_player_by_the_view_s_line_is_aimed_at_and_a_cloaked_one_is_not_named) {
  Match m;
  cl::PointThing armour;
  armour.model = "progs/armor.mdl";
  armour.origin = {150, 0, -16};
  m.now.things.push_back(armour);  // nearer the line: an item is nobody to talk to
  CHECK(cl::aimed_player(m.con, m.chat) == "Rex");
  m.con.execute("tell_target your quad");
  CHECK_MSG(m.sent.size() == 1 && m.sent[0] == "say \"Rex: your quad\"",
            m.sent.empty() ? "nothing" : m.sent[0]);
  m.now.things = {player("Rex", 300, 0, "progs/eyes.mdl")};
  CHECK(cl::aimed_player(m.con, m.chat).empty());
}

TEST(a_blow_from_where_a_player_stands_is_his_and_a_missile_s_names_nobody) {
  Match m;
  cl::hurt_frame(m.chat, m.hud, 1, {250, 40, -26});  // a rocket's burst between them
  CHECK(m.chat.attacker.empty());
  cl::hurt_frame(m.chat, m.hud, 2, {202, 148, -26});
  CHECK(m.chat.attacker == "Ann");
  cl::hurt_frame(m.chat, m.hud, 2, {300, 0, -26});  // no new blow: the place is an old one's
  CHECK(m.chat.attacker == "Ann");
  m.con.execute("tell_attacker nice shot");
  CHECK(m.sent.size() == 1 && m.sent[0] == "say \"Ann: nice shot\"");
}

TEST(a_death_line_names_the_killer_in_each_game_s_words) {
  struct Game {
    const char *figure, *key, *text, *line;
  };
  constexpr Game kGames[] = {
      {"progs/player.mdl", "obit_rl", "%1 rides %2's rocket%n", "Me rides Rex's rocket\n"},
      {"players/male/tris.md2", "obit_rg", "%1 was railed by %2%n", "Me was railed by Rex\n"}};
  for (const Game& g : kGames) {
    Match m(g.figure);
    CHECK(m.hud.obituaries.add(g.key, g.text));
    hud::told_frag(m.hud, g.line, 1);
    cl::hurt_frame(m.chat, m.hud, 0, {});
    CHECK_MSG(m.chat.attacker == "Rex", g.line);
    CHECK(cl::aimed_player(m.con, m.chat) == "Rex");
  }
  // Another's death, and his own doing, name nobody new.
  Match m;
  m.hud.obituaries.add("obit_rl", "%1 rides %2's rocket%n");
  hud::told_frag(m.hud, "Ann rides Rex's rocket\n", 1);
  cl::hurt_frame(m.chat, m.hud, 0, {});
  CHECK(m.chat.attacker.empty());
}
