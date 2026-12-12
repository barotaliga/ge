// Quake's menu table (q1_menu.hpp).
//
// ge:summary Quake's menu table: the shell's classic pages with its quit jokes and episodes
// ge:keywords q1 menu q1_menu quit-box quit-joke
// ge:skill ui
// ge:test tests/shooters_edge_q1_menu_test.cpp
#include "shooters_edge/q1/menu/q1_menu.hpp"

#include "shooters_edge/q1/menu/q1_episodes.hpp"

namespace shooters_edge::menu {

namespace {

constexpr QuitJoke kJokes[] = {
    {"  Are you gonna quit    ", "  this game just like   ", "   everything else?     ",
     "                        "},
    {" Milord, methinks that  ", "   thou art a lowly     ", " quitter. Is this true? ",
     "                        "},
    {" Do I need to bust your ", "  face open for trying  ", "        to quit?        ",
     "                        "},
    {" Man, I oughta smack you", "   for trying to quit!  ", "     Press Y to get     ",
     "      smacked out.      "},
    {" Press Y to quit like a ", "   big loser in life.   ", "  Press N to stay proud ",
     "    and successful!     "},
    {"   If you press Y to    ", "  quit, I will summon   ", "  Satan all over your   ",
     "      hard drive!       "},
    {"  Um, Asmodeus dislikes ", " his children trying to ", " quit. Press Y to return",
     "   to your Tinkertoys.  "},
    {"  If you quit now, I'll ", "  throw a blanket-party ", "   for you next time!   ",
     "                        "},
};

}  // namespace

std::span<const QuitJoke> q1_quit_jokes() { return kJokes; }

const MenuTable& q1_menu() {
  static const MenuTable table = [] {
    MenuTable t = classic_menu();
    t.quit_jokes = kJokes;
    t.episodes = &q1_episodes;
    return t;
  }();
  return table;
}

}  // namespace shooters_edge::menu
