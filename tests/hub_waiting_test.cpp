// engine/hub/waiting.hpp: the hub's loading screen. The scene names the map, what is played and who
// plays; a wait whose size is known has a bar with its share and any other one that runs; a wait
// that cannot end well says why with what to do; the page of a wait asks again by itself, or by its
// refresh with script off.
//
// ge:summary Test: the hub's loading screen (scene, bar, reason, the page that follows a wait)
// ge:keywords test hub loading-screen waiting progress noscript
// ge:skill net testing
#include "hub/waiting.hpp"

#include <string>

#include "check.hpp"
#include "hub/page_parts.hpp"

using namespace ge::hub;

namespace {

bool has(const std::string& s, const std::string& what) {
  return s.find(what) != std::string::npos;
}

HubSpec spec() {
  HubSpec s;
  s.game = "Test Game";
  s.id = "test_game";
  return s;
}

}  // namespace

TEST(the_scene_shows_the_map_and_who_plays) {
  ge::net::Status s;
  s.mode = "duel";
  for (const auto& [name, score] : {std::pair{"low", 3}, std::pair{"<top>", 9}}) {
    ge::net::StatusPlayer p;
    p.name = name;
    p.score = score;
    s.players.push_back(p);
  }
  s.players.push_back(s.players.front());
  s.players.back().name = "watcher";
  s.players.back().flags = ge::net::kPlayerSpectator;
  LoadingLook look;
  look.map = "dm2";
  look.status = &s;
  const std::string h = loading_scene(spec(), look);
  CHECK(has(h, "class=\"mapname\">dm2</span>") && has(h, ">duel</span>"));
  CHECK(h.find("&lt;top&gt;") < h.find("low") && !has(h, "watcher"));
}

TEST(a_wait_has_a_bar_and_a_stop_has_its_reason) {
  const LoadingLook look{"dm2", "", nullptr, nullptr};
  const std::string known = loading_wait(spec(), look, {"Fetching...", 25, 100});
  CHECK(has(known, "max=\"100\" value=\"25\"") && !has(known, "class=\"run\""));
  CHECK(has(loading_wait(spec(), look, {"Starting...", 5, 0}), "class=\"run\""));
  const std::string stop = loading_stop(spec(), look, "No room.", "<a href=\"/\">Back</a>");
  CHECK(has(stop, "No room.") && has(stop, ">Back</a>") && !has(stop, "id=\"loading\""));
}

TEST(a_waits_page_asks_again_by_itself) {
  const std::string top = head(spec(), "Watch", false);
  const Answer a = loading_page(spec(), "Watch", top, top + "<main>x</main>" + foot(), 2);
  CHECK(a.code == 200 && a.max_age_s == 0);
  CHECK(has(a.body, "<noscript><meta http-equiv=\"refresh\" content=\"2\"></noscript>"));
  CHECK(has(a.body, "</main><script>") && has(a.body, "setTimeout(ask,2000)"));
}
