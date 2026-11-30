// engine/menupages/servers_page: the directory's games as rows in the sort's order, FIND typed
// narrows them, a full game dimmed, a locked one marked, a pick gives the route to join.
//
// ge:summary Tests the servers page: rows from the directory, sort, find, the route picked
// ge:keywords test servers-page server-browser directory sort find
// ge:skill ui net testing
#include <cstring>

#include "check.hpp"
#include "menupages/servers_page.hpp"

namespace mp = ge::menupages;
using namespace ge::net;
using namespace ge::ui;

namespace {

DirectoryEntry game(const char* name, int seated, int max, int ping, uint8_t from) {
  DirectoryEntry e;
  e.from = from;
  std::strncpy(e.advert.name, name, kMaxAdvertName);
  e.advert.seated = seated;
  e.advert.max_players = max;
  e.advert.session = 77;
  e.ping_ms = ping;
  e.lan = sim_address(3, 2750);
  return e;
}

std::string text_at(const Menu& m, size_t i) { return m.page("servers")->items[i].text; }

}  // namespace

TEST(games_are_rows_sorted_found_and_picked) {
  Directory d;
  d.entries = {game("Alps", 3, 8, 40, kFoundLan), game("Bergen", 8, 8, 12, kFoundListed),
               game("Chamonix", 1, 4, -1, kFoundListed)};
  d.entries[2].advert.flags = kAdvertLocked;
  CHECK(mp::server_row(d.entries[0]) == "Alps  3/8  40 ms");
  CHECK(mp::server_row(d.entries[2]) == "Chamonix  1/4  -- (password)");
  Menu m;
  m.add_page("root");
  mp::ServersPage page;
  page.fill(m, "servers", "SERVERS", d, 0);
  CHECK(m.page("servers")->items[0].id == "sort" && m.page("servers")->items[1].id == "find");
  CHECK_MSG(text_at(m, 2).starts_with("Bergen") && text_at(m, 3).starts_with("Alps"),
            text_at(m, 2));                     // by ping, the unpinged last
  CHECK(m.page("servers")->items[2].disabled);  // full
  // By name.
  m.open("servers");
  CHECK(m.focus("sort"));
  for (const MenuEvent& e : m.input(MenuInput{.left = true})) CHECK(page.event(e, m));
  CHECK(page.sort() == DirectorySort::name);
  page.fill(m, "servers", "SERVERS", d, 0);
  CHECK(text_at(m, 2).starts_with("Alps") && text_at(m, 4).starts_with("Chamonix"));
  // FIND typed: one row left.
  CHECK(m.focus("find"));
  for (const MenuEvent& e : m.input(MenuInput{.typed = "mon"})) CHECK(page.event(e, m));
  page.fill(m, "servers", "SERVERS", d, 0);
  CHECK_MSG(text_at(m, 2).starts_with("Chamonix") && m.page("servers")->items[3].id == "back",
            text_at(m, 2));
  CHECK(m.page("servers")->find("find")->entry == "mon");
  // Picked: through the rendezvous, by the session's id.
  CHECK(m.focus("server:0"));
  for (const MenuEvent& e : m.input(MenuInput{.accept = true})) CHECK(page.event(e, m));
  const auto route = page.take_picked();
  CHECK(route.has_value() && !route->lan && route->session == 77);
  CHECK(!page.take_picked().has_value());
  // Nothing passes: one line saying so.
  CHECK(m.focus("find"));
  for (const MenuEvent& e : m.input(MenuInput{.typed = "zzz"})) page.event(e, m);
  page.fill(m, "servers", "SERVERS", d, 0);
  CHECK(m.page("servers")->find("none") != nullptr);
}
